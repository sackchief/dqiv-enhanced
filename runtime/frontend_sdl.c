/* Window frontend (SDL2): the two DS screens, keyboard / mouse / gamepad, sound,
 * frame pacing, settings.ini, save states, screenshots, bug reports and (on
 * Windows) a menu bar. Smaller than DQIX Enhanced's frontend; same keys.
 *
 * Design rules (README): the two DS screens stay two screens, never merged;
 * sharp scaling; the game's own camera (nothing here turns or zooms it).
 *
 * Keys (settings.ini can change the game buttons: key_a = X, ...):
 *   X = A   Z = B   S = X   A = Y   Q = L   W = R   Enter = Start   Right Shift / Backspace = Select
 *   arrows = D-pad, mouse on the bottom screen = touch
 *   Tab (hold) = fast   P = pause   F2 = layout   F9 = swap screens   F3 = window size
 *   F11 / Alt+Enter = full screen   - / = = volume   Ctrl+F5 = save state   Ctrl+F7 = load state
 *   F12 = screenshot   F10 = bug report   F1 = this list
 * A game controller works too (Nintendo layout by position: right face button = A);
 * its left stick is a D-pad. */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_syswm.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "nds.h"
#include "frontend.h"
#include "snapshot.h"
#include "version.h"
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir(p, 0755)
#endif

/* ---------------------------------------------------------------- settings */
enum { LAY_STACKED, LAY_SIDE, LAY_BIG_TOP, LAY_BIG_BOTTOM, LAY_COUNT };
static const char* const k_layouts[LAY_COUNT] = { "stacked", "side_by_side", "large_top", "large_bottom" };
static const char* const k_layout_names[LAY_COUNT] = { "Stacked", "Side by side", "Top screen large", "Bottom screen large" };

static struct {
    int layout, swap, gap, integer, fullscreen, win_w, win_h, volume, pause_unfocused;
} g_opt = { LAY_STACKED, 0, 0, 1, 0, 512, 768, 100, 0 };

enum { B_A, B_B, B_SELECT, B_START, B_RIGHT, B_LEFT, B_UP, B_DOWN, B_R, B_L, B_X, B_Y, B_COUNT };
static const char* const k_bnames[B_COUNT] = { "a", "b", "select", "start", "right", "left", "up", "down", "r", "l", "x", "y" };
static SDL_Scancode g_key[B_COUNT][2] = {
    { SDL_SCANCODE_X }, { SDL_SCANCODE_Z }, { SDL_SCANCODE_RSHIFT, SDL_SCANCODE_BACKSPACE }, { SDL_SCANCODE_RETURN },
    { SDL_SCANCODE_RIGHT }, { SDL_SCANCODE_LEFT }, { SDL_SCANCODE_UP }, { SDL_SCANCODE_DOWN },
    { SDL_SCANCODE_W }, { SDL_SCANCODE_Q }, { SDL_SCANCODE_S }, { SDL_SCANCODE_A },
};
static const SDL_GameControllerButton k_pad[B_COUNT] = {
    SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START,
    SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN,
    SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_X,
};

static const char* const k_settings = "settings.ini";

static void trim(char* s) {
    char* e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
    char* b = s; while (*b == ' ' || *b == '\t') b++;
    if (b != s) memmove(s, b, strlen(b) + 1);
}

static void load_settings(void) {
    FILE* f = fopen(k_settings, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char* eq = strchr(line, '=');
        if (line[0] == '#' || line[0] == ';' || line[0] == '[' || !eq) continue;
        *eq = 0; char* key = line; char* val = eq + 1; trim(key); trim(val);
        if (!strcmp(key, "layout")) { for (int i = 0; i < LAY_COUNT; i++) if (!strcmp(val, k_layouts[i])) g_opt.layout = i; }
        else if (!strcmp(key, "swap_screens")) g_opt.swap = atoi(val) != 0;
        else if (!strcmp(key, "screen_gap")) g_opt.gap = atoi(val) != 0;
        else if (!strcmp(key, "integer_scaling")) g_opt.integer = atoi(val) != 0;
        else if (!strcmp(key, "fullscreen")) g_opt.fullscreen = atoi(val) != 0;
        else if (!strcmp(key, "window_width")) g_opt.win_w = atoi(val);
        else if (!strcmp(key, "window_height")) g_opt.win_h = atoi(val);
        else if (!strcmp(key, "volume")) g_opt.volume = atoi(val);
        else if (!strcmp(key, "pause_when_unfocused")) g_opt.pause_unfocused = atoi(val) != 0;
        else if (!strncmp(key, "key_", 4)) {
            for (int i = 0; i < B_COUNT; i++) if (!strcmp(key + 4, k_bnames[i])) {
                char* comma = strchr(val, ',');
                if (comma) { *comma = 0; char* v2 = comma + 1; trim(v2); g_key[i][1] = SDL_GetScancodeFromName(v2); }
                else g_key[i][1] = SDL_SCANCODE_UNKNOWN;
                trim(val); g_key[i][0] = SDL_GetScancodeFromName(val);
            }
        }
    }
    fclose(f);
    if (g_opt.volume < 0) g_opt.volume = 0;
    if (g_opt.volume > 100) g_opt.volume = 100;
    if (g_opt.win_w < 256) g_opt.win_w = 256;
    if (g_opt.win_h < 192) g_opt.win_h = 192;
}

static void save_settings(void) {
    FILE* f = fopen(k_settings, "w");
    if (!f) return;
    fprintf(f, "# DQIV Enhanced settings (written when the game closes)\n[screen]\n");
    fprintf(f, "layout = %s\nswap_screens = %d\nscreen_gap = %d\ninteger_scaling = %d\nfullscreen = %d\nwindow_width = %d\nwindow_height = %d\n",
            k_layouts[g_opt.layout], g_opt.swap, g_opt.gap, g_opt.integer, g_opt.fullscreen, g_opt.win_w, g_opt.win_h);
    fprintf(f, "\n[sound]\nvolume = %d\n\n[game]\npause_when_unfocused = %d\n", g_opt.volume, g_opt.pause_unfocused);
    fprintf(f, "\n[keys]\n# key names as SDL writes them (e.g. X, Return, Left Shift, Keypad 8); two keys: key_a = X, Space\n");
    for (int i = 0; i < B_COUNT; i++) {
        fprintf(f, "key_%s = %s", k_bnames[i], SDL_GetScancodeName(g_key[i][0]));
        if (g_key[i][1]) fprintf(f, ", %s", SDL_GetScancodeName(g_key[i][1]));
        fputc('\n', f);
    }
    fclose(f);
}

/* ---------------------------------------------------------------- state */
static SDL_Window* g_win;
static SDL_Renderer* g_ren;
static SDL_Texture* g_tex[2];
static SDL_AudioDeviceID g_audio;
static SDL_GameController* g_pad;
static int g_paused, g_fast, g_quit, g_focused = 1;
static char g_msg[160];
static uint32_t g_msg_until;
static SDL_Rect g_dst[2];            /* where the top / bottom screen are drawn in the window */
/* A tap shorter than a frame would be lost (the keyboard and mouse are read once a frame):
 * each press is kept for at least this many frames. */
#define MIN_PRESS 3
static uint8_t g_key_hold[B_COUNT];
static int g_tap_frames, g_tap_x, g_tap_y;

static void message(const char* fmt, ...) {
    va_list ap; va_start(ap, fmt); vsnprintf(g_msg, sizeof g_msg, fmt, ap); va_end(ap);
    g_msg_until = SDL_GetTicks() + 3000;
    fprintf(stderr, "frontend: %s\n", g_msg);
}

static void update_title(void) {
    char t[256];
    snprintf(t, sizeof t, "DQIV Enhanced %s%s%s%s%s", DQIV_VERSION, g_paused ? "  [paused]" : "", g_fast ? "  [fast]" : "",
             g_msg[0] && SDL_GetTicks() < g_msg_until ? "  -  " : "", g_msg[0] && SDL_GetTicks() < g_msg_until ? g_msg : "");
    static char last[256];
    if (strcmp(t, last)) { strcpy(last, t); SDL_SetWindowTitle(g_win, t); }
}

/* ---------------------------------------------------------------- layout */
/* The canvas size in DS pixels for a layout (unscaled), and the screens' places on it. */
static void canvas(int* cw, int* ch, SDL_Rect r[2], int small_div) {
    int gap = g_opt.gap ? 90 : 0;                    /* (the real distance between the DS's screens, in its pixels) */
    int a = g_opt.swap ? 1 : 0, b = 1 - a;           /* a = first (top / left / large), b = second */
    switch (g_opt.layout) {
    case LAY_SIDE:
        *cw = 512 + (gap ? 16 : 0); *ch = 192;
        r[a] = (SDL_Rect){ 0, 0, 256, 192 }; r[b] = (SDL_Rect){ 256 + (gap ? 16 : 0), 0, 256, 192 }; break;
    case LAY_BIG_TOP: case LAY_BIG_BOTTOM: {
        int big = g_opt.layout == LAY_BIG_TOP ? 0 : 1;
        if (g_opt.swap) big = 1 - big;
        int sw = 256 / small_div, sh = 192 / small_div;
        *cw = 256 + sw; *ch = 192;
        r[big] = (SDL_Rect){ 0, 0, 256, 192 }; r[1 - big] = (SDL_Rect){ 256, 192 - sh, sw, sh }; break; }
    default:
        *cw = 256; *ch = 384 + gap;
        r[a] = (SDL_Rect){ 0, 0, 256, 192 }; r[b] = (SDL_Rect){ 0, 192 + gap, 256, 192 }; break;
    }
}

static void place(int ww, int wh) {
    int cw, ch; SDL_Rect r[2];
    canvas(&cw, &ch, r, 2);
    float sx = (float)ww / cw, sy = (float)wh / ch, s = sx < sy ? sx : sy;
    if (g_opt.integer && s >= 1.0f) s = (float)(int)s;
    if (g_opt.layout == LAY_BIG_TOP || g_opt.layout == LAY_BIG_BOTTOM) {
        /* the small screen at half the large one's scale, whole pixels (sharp) when the large is a whole number */
        int big = (int)s;
        if (g_opt.integer && big >= 2) {
            int small = big / 2;
            int bw = 256 * big, sw = 256 * small, sh = 192 * small;
            int tw = bw + sw, th = 192 * big;
            if (tw > ww) { big = ww / (256 + 128); if (big < 1) big = 1; small = big / 2 > 0 ? big / 2 : 1; bw = 256 * big; sw = 256 * small; sh = 192 * small; tw = bw + sw; th = 192 * big; }
            int ox = (ww - tw) / 2, oy = (wh - th) / 2;
            int bi = g_opt.layout == LAY_BIG_TOP ? 0 : 1; if (g_opt.swap) bi = 1 - bi;
            g_dst[bi] = (SDL_Rect){ ox, oy, bw, th };
            g_dst[1 - bi] = (SDL_Rect){ ox + bw, oy + th - sh, sw, sh };
            return;
        }
    }
    int ox = (int)((ww - cw * s) / 2), oy = (int)((wh - ch * s) / 2);
    for (int i = 0; i < 2; i++)
        g_dst[i] = (SDL_Rect){ ox + (int)(r[i].x * s), oy + (int)(r[i].y * s), (int)(r[i].w * s + 0.5f), (int)(r[i].h * s + 0.5f) };
}

#ifdef _WIN32
static HMENU g_menu;
static HWND g_hwnd;
#endif

/* Make the picture area w x h. On Windows the menu bar takes its height from the picture, so the
 * window is made that much taller (else the picture shrank by the menu's height, below 2x). */
static void set_client_size(int w, int h) {
    SDL_SetWindowSize(g_win, w, h);
#ifdef _WIN32
    if (g_hwnd && g_menu && !g_opt.fullscreen) {
        RECT rc; GetClientRect(g_hwnd, &rc);
        int lost = h - (int)(rc.bottom - rc.top);
        if (lost > 0 && lost < 200) { RECT wr; GetWindowRect(g_hwnd, &wr); SetWindowPos(g_hwnd, NULL, 0, 0, wr.right - wr.left, wr.bottom - wr.top + lost, SWP_NOMOVE | SWP_NOZORDER); }
    }
#endif
}

/* At start: a window a little short of a whole-number size (as saved by older versions, which
 * lost the menu bar's height) grows to it, so the picture is sharp and as big as meant. */
static void snap_window(void) {
    int cw, ch; SDL_Rect r[2]; canvas(&cw, &ch, r, 2);
    int w = g_opt.win_w, h = g_opt.win_h;
    int s = w / cw < h / ch ? w / cw : h / ch;
    int n = s + 1;
    if (cw * n * 10 <= w * 11 && ch * n * 10 <= h * 11) { w = w > cw * n ? w : cw * n; h = h > ch * n ? h : ch * n; }
    g_opt.win_w = w; g_opt.win_h = h;
    set_client_size(w, h);
}

static void window_size_step(void) {
    int cw, ch; SDL_Rect r[2]; canvas(&cw, &ch, r, 2);
    int ww, wh; SDL_GetWindowSize(g_win, &ww, &wh);
    int cur = ww / cw < wh / ch ? ww / cw : wh / ch;
    SDL_DisplayMode dm; SDL_GetDesktopDisplayMode(SDL_GetWindowDisplayIndex(g_win), &dm);
    int next = cur + 1;
    if (cw * next > dm.w * 9 / 10 || ch * next > dm.h * 9 / 10) next = 1;
    set_client_size(cw * next, ch * next);
    message("window %dx", next);
}

static void set_fullscreen(int on) {
    g_opt.fullscreen = on;
    SDL_SetWindowFullscreen(g_win, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);   /* borderless: no mode change */
}

/* ---------------------------------------------------------------- actions */
static void screenshot(void) {
    MKDIR("screenshots");
    time_t t = time(NULL); struct tm* tm = localtime(&t);
    char path[128]; strftime(path, sizeof path, "screenshots/dqiv-%Y%m%d-%H%M%S.bmp", tm);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 256, 384, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return;
    memcpy(s->pixels, g_screen[0], sizeof g_screen[0]);
    memcpy((uint8_t*)s->pixels + sizeof g_screen[0], g_screen[1], sizeof g_screen[1]);
    for (int i = 0; i < 256 * 384; i++) ((uint32_t*)s->pixels)[i] |= 0xFF000000u;
    if (SDL_SaveBMP(s, path) == 0) message("screenshot: %s", path); else message("screenshot failed");
    SDL_FreeSurface(s);
}

static void bug_report(void) {
    report_write("F10 in the game");
    char out[512];
    if (report_zip("reports", 1, out, sizeof out) == 0) message("bug report: %s", out);
    else message("bug report written to the reports folder");
}

static const char k_state[] = "states/quick.state";
static void save_state(void) { MKDIR("states"); snapshot_take(k_state); message("saving state..."); }
static void load_state(void) { snapshot_load(k_state, "states/before-load.state"); message("loading state..."); }

static void show_help(void) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "DQIV Enhanced - controls",
        "DS buttons:  X = A   Z = B   S = X   A = Y   Q = L   W = R\n"
        "Enter = Start   Right Shift / Backspace = Select   arrows = D-pad\n"
        "Mouse on the bottom screen = touch.  A controller works too.\n"
        "Party chat: B (Z) while walking about, or Talk with no one in front of you.\n\n"
        "Tab (hold) = fast   P = pause   F2 = layout   F9 = swap screens\n"
        "F3 = window size   F11 or Alt+Enter = full screen   - / = = volume\n"
        "Ctrl+F5 = save state   Ctrl+F7 = load state\n"
        "F12 = screenshot   F10 = bug report\n\n"
        "The game buttons can be changed in settings.ini.", g_win);
}

static void about(void) {
    char t[512];
    snprintf(t, sizeof t, "DQIV Enhanced %s (%s)\n\nThe Nintendo DS Dragon Quest IV, recompiled for PC from your own ROM.\n"
             "DS core from DQIX Enhanced. Function maps made with dsd (ds-decomp).\n\nGPL-3.0. No game content is included.", DQIV_VERSION, DQIV_VERSION_DATE);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "About DQIV Enhanced", t, g_win);
}

static void set_layout(int l) { g_opt.layout = l; message("%s", k_layout_names[l]); }
static void volume_step(int d) { g_opt.volume += d; if (g_opt.volume < 0) g_opt.volume = 0; if (g_opt.volume > 100) g_opt.volume = 100; message("volume %d%%", g_opt.volume); }

/* ---------------------------------------------------------------- the Windows menu bar */
enum { M_SAVE = 100, M_LOAD, M_PAUSE, M_RESET_UNUSED, M_QUIT, M_LAY0 = 120, M_SWAP = 130, M_GAP, M_INTEGER, M_WINSIZE, M_FULL,
       M_VOLUP = 150, M_VOLDOWN, M_MUTE, M_PAUSEUNF = 160, M_SHOT = 170, M_HELP = 180, M_REPORT, M_ABOUT, M_FOLDER };
#ifdef _WIN32
static HMENU g_menu_screen, g_menu_game;
static void menu_build(void) {
    SDL_SysWMinfo wi; SDL_VERSION(&wi.version);
    if (!SDL_GetWindowWMInfo(g_win, &wi)) return;
    g_hwnd = wi.info.win.window;
    g_menu = CreateMenu();
    g_menu_game = CreatePopupMenu();
    AppendMenuA(g_menu_game, MF_STRING, M_SAVE, "Save state\tCtrl+F5");
    AppendMenuA(g_menu_game, MF_STRING, M_LOAD, "Load state\tCtrl+F7");
    AppendMenuA(g_menu_game, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_menu_game, MF_STRING, M_PAUSE, "Pause\tP");
    AppendMenuA(g_menu_game, MF_STRING, M_PAUSEUNF, "Pause when the window isn't active");
    AppendMenuA(g_menu_game, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_menu_game, MF_STRING, M_SHOT, "Screenshot\tF12");
    AppendMenuA(g_menu_game, MF_STRING, M_FOLDER, "Open the game folder");
    AppendMenuA(g_menu_game, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_menu_game, MF_STRING, M_QUIT, "Quit");
    g_menu_screen = CreatePopupMenu();
    for (int i = 0; i < LAY_COUNT; i++) AppendMenuA(g_menu_screen, MF_STRING, M_LAY0 + i, k_layout_names[i]);
    AppendMenuA(g_menu_screen, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_menu_screen, MF_STRING, M_SWAP, "Swap the screens\tF9");
    AppendMenuA(g_menu_screen, MF_STRING, M_GAP, "Gap between the screens");
    AppendMenuA(g_menu_screen, MF_STRING, M_INTEGER, "Sharp scaling (whole pixels)");
    AppendMenuA(g_menu_screen, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_menu_screen, MF_STRING, M_WINSIZE, "Window size\tF3");
    AppendMenuA(g_menu_screen, MF_STRING, M_FULL, "Full screen\tF11");
    HMENU snd = CreatePopupMenu();
    AppendMenuA(snd, MF_STRING, M_VOLUP, "Louder\t=");
    AppendMenuA(snd, MF_STRING, M_VOLDOWN, "Quieter\t-");
    AppendMenuA(snd, MF_STRING, M_MUTE, "Mute");
    HMENU help = CreatePopupMenu();
    AppendMenuA(help, MF_STRING, M_HELP, "Controls\tF1");
    AppendMenuA(help, MF_STRING, M_REPORT, "Make a bug report\tF10");
    AppendMenuA(help, MF_SEPARATOR, 0, NULL);
    AppendMenuA(help, MF_STRING, M_ABOUT, "About");
    AppendMenuA(g_menu, MF_POPUP, (UINT_PTR)g_menu_game, "Game");
    AppendMenuA(g_menu, MF_POPUP, (UINT_PTR)g_menu_screen, "Screen");
    AppendMenuA(g_menu, MF_POPUP, (UINT_PTR)snd, "Sound");
    AppendMenuA(g_menu, MF_POPUP, (UINT_PTR)help, "Help");
    SetMenu(g_hwnd, g_menu);
    SDL_EventState(SDL_SYSWMEVENT, SDL_ENABLE);
}
static void menu_checks(void) {
    if (!g_menu) return;
    for (int i = 0; i < LAY_COUNT; i++) CheckMenuItem(g_menu_screen, M_LAY0 + i, g_opt.layout == i ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_menu_screen, M_SWAP, g_opt.swap ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_menu_screen, M_GAP, g_opt.gap ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_menu_screen, M_INTEGER, g_opt.integer ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_menu_screen, M_FULL, g_opt.fullscreen ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_menu_game, M_PAUSE, g_paused ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_menu_game, M_PAUSEUNF, g_opt.pause_unfocused ? MF_CHECKED : MF_UNCHECKED);
    if (g_opt.fullscreen) { if (GetMenu(g_hwnd)) SetMenu(g_hwnd, NULL); }    /* (no menu bar in full screen) */
    else if (!GetMenu(g_hwnd)) { SetMenu(g_hwnd, g_menu); set_client_size(g_opt.win_w, g_opt.win_h); }
}
static void open_folder(void) { char d[MAX_PATH]; GetCurrentDirectoryA(MAX_PATH, d); ShellExecuteA(NULL, "open", d, NULL, NULL, SW_SHOWNORMAL); }
#else
static void menu_build(void) {}
static void menu_checks(void) {}
static void open_folder(void) {}
#endif

static void command(int id) {
    if (id >= M_LAY0 && id < M_LAY0 + LAY_COUNT) { set_layout(id - M_LAY0); return; }
    switch (id) {
    case M_SAVE: save_state(); break;
    case M_LOAD: load_state(); break;
    case M_PAUSE: g_paused = !g_paused; break;
    case M_PAUSEUNF: g_opt.pause_unfocused = !g_opt.pause_unfocused; break;
    case M_QUIT: g_quit = 1; break;
    case M_SWAP: g_opt.swap = !g_opt.swap; break;
    case M_GAP: g_opt.gap = !g_opt.gap; break;
    case M_INTEGER: g_opt.integer = !g_opt.integer; message(g_opt.integer ? "sharp scaling" : "scaling to fit"); break;
    case M_WINSIZE: if (!g_opt.fullscreen) window_size_step(); break;
    case M_FULL: set_fullscreen(!g_opt.fullscreen); break;
    case M_VOLUP: volume_step(10); break;
    case M_VOLDOWN: volume_step(-10); break;
    case M_MUTE: g_opt.volume = g_opt.volume ? 0 : 100; message(g_opt.volume ? "sound on" : "muted"); break;
    case M_SHOT: screenshot(); break;
    case M_HELP: show_help(); break;
    case M_REPORT: bug_report(); break;
    case M_ABOUT: about(); break;
    case M_FOLDER: open_folder(); break;
    }
}

/* ---------------------------------------------------------------- input */
static void key_command(SDL_Keysym k) {
    int ctrl = (k.mod & KMOD_CTRL) != 0, alt = (k.mod & KMOD_ALT) != 0;
    switch (k.scancode) {
    case SDL_SCANCODE_F1: command(M_HELP); break;
    case SDL_SCANCODE_F2: set_layout((g_opt.layout + 1) % LAY_COUNT); break;
    case SDL_SCANCODE_F3: command(M_WINSIZE); break;
    case SDL_SCANCODE_F5: if (ctrl) command(M_SAVE); break;
    case SDL_SCANCODE_F7: if (ctrl) command(M_LOAD); break;
    case SDL_SCANCODE_F9: command(M_SWAP); break;
    case SDL_SCANCODE_F10: command(M_REPORT); break;
    case SDL_SCANCODE_F11: command(M_FULL); break;
    case SDL_SCANCODE_F12: command(M_SHOT); break;
    case SDL_SCANCODE_RETURN: if (alt) command(M_FULL); break;
    case SDL_SCANCODE_P: case SDL_SCANCODE_PAUSE: command(M_PAUSE); break;
    case SDL_SCANCODE_MINUS: case SDL_SCANCODE_KP_MINUS: command(M_VOLDOWN); break;
    case SDL_SCANCODE_EQUALS: case SDL_SCANCODE_KP_PLUS: command(M_VOLUP); break;
    case SDL_SCANCODE_ESCAPE: if (g_opt.fullscreen) set_fullscreen(0); break;
    default: break;
    }
}

static int is_game_key(SDL_Scancode s) {
    for (int i = 0; i < B_COUNT; i++) if (g_key[i][0] == s || (g_key[i][1] && g_key[i][1] == s)) return 1;
    return 0;
}

/* window coordinates -> a point on the bottom screen (0: not on it) */
static int to_touch(int x, int y, int* tx, int* ty) {
    const SDL_Rect* r = &g_dst[1];
    if (r->w <= 0 || r->h <= 0) return 0;
    if (x < r->x || y < r->y || x >= r->x + r->w || y >= r->y + r->h) return 0;
    *tx = (x - r->x) * 256 / r->w; *ty = (y - r->y) * 192 / r->h;
    return 1;
}

static void touch_from_mouse(void) {
    int x, y; uint32_t b = SDL_GetMouseState(&x, &y);
    g_fe_touch = 0;
    if ((b & SDL_BUTTON_LMASK) && to_touch(x, y, &g_fe_tx, &g_fe_ty)) { g_fe_touch = 1; g_tap_frames = 0; return; }
    if (g_tap_frames > 0) { g_tap_frames--; g_fe_touch = 1; g_fe_tx = g_tap_x; g_fe_ty = g_tap_y; }   /* a quick click */
}

static void read_input(void) {
    const uint8_t* ks = SDL_GetKeyboardState(NULL);
    uint16_t keys = 0;
    for (int i = 0; i < B_COUNT; i++) {
        if ((g_key[i][0] && ks[g_key[i][0]]) || (g_key[i][1] && ks[g_key[i][1]])) keys |= (uint16_t)(1u << i);
        if (g_key_hold[i]) { keys |= (uint16_t)(1u << i); g_key_hold[i]--; }
    }
    g_fe_stick_keys = 0; g_fe_stick_x = g_fe_stick_y = 0;
    if (g_pad) {
        for (int i = 0; i < B_COUNT; i++) if (SDL_GameControllerGetButton(g_pad, k_pad[i])) keys |= (uint16_t)(1u << i);
        int x = SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_LEFTX), y = SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_LEFTY);
        g_fe_stick_x = x; g_fe_stick_y = y;
        const int dead = 14000;
        if (x > dead) g_fe_stick_keys |= 1u << B_RIGHT;
        if (x < -dead) g_fe_stick_keys |= 1u << B_LEFT;
        if (y > dead) g_fe_stick_keys |= 1u << B_DOWN;
        if (y < -dead) g_fe_stick_keys |= 1u << B_UP;
    }
    /* the D-pad can't press opposite directions at once */
    if ((keys & (1u << B_LEFT)) && (keys & (1u << B_RIGHT))) keys &= (uint16_t)~((1u << B_LEFT) | (1u << B_RIGHT));
    if ((keys & (1u << B_UP)) && (keys & (1u << B_DOWN))) keys &= (uint16_t)~((1u << B_UP) | (1u << B_DOWN));
    g_fe_keys = g_focused ? keys : 0;
    g_fast = g_focused && (ks[SDL_SCANCODE_TAB] || (g_pad && SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000));
    touch_from_mouse();
}

static void pump_events(void) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: g_quit = 1; break;
        case SDL_KEYDOWN:
            if (e.key.repeat) break;
            if (!is_game_key(e.key.keysym.scancode)) { key_command(e.key.keysym); break; }
            for (int i = 0; i < B_COUNT; i++)
                if (g_key[i][0] == e.key.keysym.scancode || (g_key[i][1] && g_key[i][1] == e.key.keysym.scancode)) g_key_hold[i] = MIN_PRESS;
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (e.button.button == SDL_BUTTON_LEFT && to_touch(e.button.x, e.button.y, &g_tap_x, &g_tap_y)) g_tap_frames = MIN_PRESS;
            break;
        case SDL_CONTROLLERDEVICEADDED: if (!g_pad) { g_pad = SDL_GameControllerOpen(e.cdevice.which); if (g_pad) message("controller: %s", SDL_GameControllerName(g_pad)); } break;
        case SDL_CONTROLLERDEVICEREMOVED:
            if (g_pad && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(g_pad)) == e.cdevice.which) { SDL_GameControllerClose(g_pad); g_pad = NULL; message("controller disconnected"); }
            break;
        case SDL_WINDOWEVENT:
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) g_focused = 1;
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) g_focused = 0;
            if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED && !g_opt.fullscreen) SDL_GetWindowSize(g_win, &g_opt.win_w, &g_opt.win_h);
            break;
#ifdef _WIN32
        case SDL_SYSWMEVENT:
            if (e.syswm.msg->msg.win.msg == WM_COMMAND) command(LOWORD(e.syswm.msg->msg.win.wParam));
            break;
#endif
        default: break;
        }
    }
}

/* ---------------------------------------------------------------- picture */
static void present(void) {
    int ww, wh; SDL_GetRendererOutputSize(g_ren, &ww, &wh);
    place(ww, wh);
    for (int i = 0; i < 2; i++) SDL_UpdateTexture(g_tex[i], NULL, g_screen[i], 256 * 4);
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    for (int i = 0; i < 2; i++) SDL_RenderCopy(g_ren, g_tex[i], NULL, &g_dst[i]);
    SDL_RenderPresent(g_ren);
    /* touch uses window coordinates; the renderer may be larger on high-DPI screens */
    int lw, lh; SDL_GetWindowSize(g_win, &lw, &lh);
    if (lw != ww && lw > 0 && lh > 0) for (int i = 0; i < 2; i++) {
        g_dst[i].x = g_dst[i].x * lw / ww; g_dst[i].w = g_dst[i].w * lw / ww;
        g_dst[i].y = g_dst[i].y * lh / wh; g_dst[i].h = g_dst[i].h * lh / wh;
    }
}

/* ---------------------------------------------------------------- sound and pacing */
#define RATE 32768
static double now_ms(void) { return (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency(); }

static void audio_out(void) {
    int16_t buf[2048 * 2];
    uint32_t n;
    while ((n = sound_read(buf, 2048)) > 0) {
        if (!g_audio || g_fast) continue;
        if (g_opt.volume != 100) for (uint32_t i = 0; i < n * 2; i++) buf[i] = (int16_t)(buf[i] * g_opt.volume / 100);
        if (SDL_GetQueuedAudioSize(g_audio) < RATE * 4 / 4)      /* (never more than a quarter second behind) */
            SDL_QueueAudio(g_audio, buf, n * 4);
    }
}

/* Keeps the game at the DS's speed. With sound, by the sound card's clock (the game makes
 * exactly 32768 samples a second): waits while more than ~4 frames are queued. Without, by time. */
static void pace(void) {
    if (g_fast) return;
    if (g_audio) {
        const uint32_t target = 4 * 548 * 4;
        double start = now_ms();
        while (SDL_GetQueuedAudioSize(g_audio) > target && now_ms() - start < 50) SDL_Delay(1);
        return;
    }
    static double next;
    double t = now_ms();
    if (next == 0 || t > next + 100) next = t;
    next += 1000.0 / 59.8261;
    while ((t = now_ms()) < next) { double left = next - t; if (left > 2) SDL_Delay((uint32_t)(left - 1)); }
}

/* ---------------------------------------------------------------- frontend API */
void frontend_init(int argc, char** argv) {
    (void)argc; (void)argv;
    load_settings();
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        exit(1);
    }
    g_win = SDL_CreateWindow("DQIV Enhanced", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, g_opt.win_w, g_opt.win_h,
                             SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!g_win) { fprintf(stderr, "SDL window: %s\n", SDL_GetError()); exit(1); }
    g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED);
    if (!g_ren) g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_SOFTWARE);
    for (int i = 0; i < 2; i++) {
        g_tex[i] = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 256, 192);
        SDL_SetTextureBlendMode(g_tex[i], SDL_BLENDMODE_NONE);
    }
    SDL_AudioSpec want = { 0 }, have;
    want.freq = RATE; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 512;
    g_audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_audio) SDL_PauseAudioDevice(g_audio, 0);
    else fprintf(stderr, "no sound: %s\n", SDL_GetError());
    for (int i = 0; i < SDL_NumJoysticks() && !g_pad; i++) if (SDL_IsGameController(i)) g_pad = SDL_GameControllerOpen(i);
    atexit(frontend_shutdown);                    /* (the save and settings.ini also on any other way out) */
    menu_build();
    snap_window();
    if (g_opt.fullscreen) set_fullscreen(1);
    update_title();
    SDL_RendererInfo ri; SDL_GetRendererInfo(g_ren, &ri);
    fprintf(stderr, "frontend: SDL %s, renderer %s, sound %s, controller %s\n", SDL_GetCurrentVideoDriver(), ri.name,
            g_audio ? "on" : "off", g_pad ? SDL_GameControllerName(g_pad) : "none");
}

void frontend_frame(void) {
    pump_events();
    read_input();
    {   /* a save state finished: say how it went */
        static unsigned seen; SnapResult r;
        unsigned n = snapshot_result(&r);
        if (n != seen) { seen = n; message("%s", r.msg[0] ? r.msg : (r.ok ? "done" : "failed")); }
    }
    if (g_opt.pause_unfocused && !g_focused && !g_paused) { g_paused = 2; }
    if (g_paused == 2 && g_focused) g_paused = 0;
    if (g_fast) { static unsigned skip; if (++skip % 4) { audio_out(); update_title(); if (g_quit) goto quit; return; } }
    present();
    audio_out();
    pace();
    while (g_paused && !g_quit) {                     /* paused: keep the window alive, the game waits here */
        update_title(); menu_checks();
        SDL_Delay(16);
        pump_events();
        if (g_opt.pause_unfocused && g_paused == 2 && g_focused) g_paused = 0;
        present();
        if (g_audio) SDL_ClearQueuedAudio(g_audio);
    }
    update_title();
    menu_checks();
    if (!g_quit) return;
quit:
    frontend_shutdown();
    rt_exit(0);
}

void frontend_shutdown(void) {
    static int done;
    if (done) return;
    done = 1;
    backup_flush();
    save_settings();
    if (g_audio) SDL_CloseAudioDevice(g_audio);
    if (g_pad) SDL_GameControllerClose(g_pad);
    SDL_Quit();
}

int mod_overlay_on(void) { return 0; }
int mod_hud_game_language(void) { return 0; }
