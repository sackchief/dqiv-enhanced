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
#include "controls.h"
#include "winui.h"
#include "saveslots.h"
#include "gl_render.h"
#include "update.h"
#include "gpu3d.h"
#include <math.h>
extern int g_comp_gl;
extern void (*g_report_capture)(uint32_t out[2][256 * 192]);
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
    int layout, swap, gap, integer, fullscreen, win_w, win_h, volume, pause_unfocused, fast_hold, mute, check_updates, corner;
} g_opt = { LAY_STACKED, 0, 0, 1, 0, 512, 768, 100, 0, 0, 0, 1, 0 };
/* One screen large: where the small one sits, beside it (never over it) */
enum { CORNER_TL, CORNER_TR, CORNER_BL, CORNER_BR, CORNER_COUNT };
static const char* const k_corners[CORNER_COUNT] = { "top_left", "top_right", "bottom_left", "bottom_right" };
static const char* const k_corner_names[CORNER_COUNT] = { "top left", "top right", "bottom left", "bottom right" };

enum { B_A, B_B, B_SELECT, B_START, B_RIGHT, B_LEFT, B_UP, B_DOWN, B_R, B_L, B_X, B_Y, B_COUNT };   /* the DS's key bits */
/* Keys and controller buttons: controls.c (controls.ini; Game > Controls on Windows). */

static int g_classic = 1, g_res3d, g_smooth, g_lcd, g_fast_badge = 1;   /* graphics (settings.ini) */
/* The DS Lite screen (F6), from DQIX Enhanced: its colours, its pixel grid (the stripes of a real
 * DS Lite's panel, from macro photographs: from 3x), its motion blur and its backlight level. */
static int g_lcd_color = 1, g_lcd_grid = 1, g_lcd_ghost = 1, g_lcd_backlight = 3, g_lcd_test;
static const float k_backlight[5] = { 0, 0.36f, 0.56f, 0.78f, 1.0f };
static const char* const k_backlight_names[5] = { "", "low", "medium", "high", "max" };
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
        else if (!strcmp(key, "small_screen")) { for (int i = 0; i < CORNER_COUNT; i++) if (!strcmp(val, k_corners[i])) g_opt.corner = i; }
        else if (!strcmp(key, "window_width")) g_opt.win_w = atoi(val);
        else if (!strcmp(key, "window_height")) g_opt.win_h = atoi(val);
        else if (!strcmp(key, "volume")) g_opt.volume = atoi(val);
        else if (!strcmp(key, "pause_when_unfocused")) g_opt.pause_unfocused = atoi(val) != 0;
        else if (!strcmp(key, "mute")) g_opt.mute = atoi(val) != 0;
        else if (!strcmp(key, "check_updates")) g_opt.check_updates = atoi(val) != 0;
        else if (!strcmp(key, "graphics")) g_classic = strcmp(val, "enhanced") != 0;
        else if (!strcmp(key, "resolution_3d")) g_res3d = !strcmp(val, "auto") ? 0 : atoi(val);
        else if (!strcmp(key, "smooth_textures")) g_smooth = atoi(val) != 0;
        else if (!strcmp(key, "dslite_screen")) g_lcd = atoi(val) != 0;
        else if (!strcmp(key, "dslite_colours")) g_lcd_color = atoi(val) != 0;
        else if (!strcmp(key, "dslite_pixel_grid")) g_lcd_grid = atoi(val) != 0;
        else if (!strcmp(key, "dslite_motion_blur")) g_lcd_ghost = atoi(val) != 0;
        else if (!strcmp(key, "dslite_backlight")) { int b = atoi(val); if (b >= 1 && b <= 4) g_lcd_backlight = b; }
        else if (!strcmp(key, "fast_forward_sign")) g_fast_badge = atoi(val) != 0;
        else if (!strcmp(key, "fast_forward")) g_opt.fast_hold = !strcmp(val, "hold");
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
    fprintf(f, "# one screen large: where the small one sits (top_left, top_right, bottom_left, bottom_right)\nsmall_screen = %s\n", k_corners[g_opt.corner]);
    fprintf(f, "layout = %s\nswap_screens = %d\nscreen_gap = %d\ninteger_scaling = %d\nfullscreen = %d\nwindow_width = %d\nwindow_height = %d\n",
            k_layouts[g_opt.layout], g_opt.swap, g_opt.gap, g_opt.integer, g_opt.fullscreen, g_opt.win_w, g_opt.win_h);
    fprintf(f, "\n[graphics]\n# classic: as the DS draws it; enhanced: the 3D on the graphics card, sharper (F5)\ngraphics = %s\n", g_classic ? "classic" : "enhanced");
    if (g_res3d) fprintf(f, "resolution_3d = %d\n", g_res3d); else fprintf(f, "resolution_3d = auto\n");
    fprintf(f, "smooth_textures = %d\ndslite_screen = %d\nfast_forward_sign = %d\n", g_smooth, g_lcd, g_fast_badge);
    fprintf(f, "# the DS Lite screen's parts: colours, pixel grid (from 3x), motion blur; backlight 1 low .. 4 max\n");
    fprintf(f, "dslite_colours = %d\ndslite_pixel_grid = %d\ndslite_motion_blur = %d\ndslite_backlight = %d\n", g_lcd_color, g_lcd_grid, g_lcd_ghost, g_lcd_backlight);
    fprintf(f, "\n[sound]\nvolume = %d\n\n[game]\npause_when_unfocused = %d\n", g_opt.volume, g_opt.pause_unfocused);
    fprintf(f, "mute = %d\n", g_opt.mute);
    fprintf(f, "# look for a newer version on GitHub when the game starts (Windows)\ncheck_updates = %d\n", g_opt.check_updates);
    fprintf(f, "# fast forward: toggle (Tab turns it on and off) or hold (only while Tab is held)\nfast_forward = %s\n", g_opt.fast_hold ? "hold" : "toggle");
    fprintf(f, "# keys and controller buttons: controls.ini (Game > Controls)\n");
    fclose(f);
}

/* ---------------------------------------------------------------- state */
static SDL_Window* g_win;
static SDL_GLContext g_glctx;
static int g_shot_window;
static int g_gl;                        /* OpenGL 3.3 and the renderer started: Enhanced and the DS Lite screen exist */
#ifdef _WIN32
static HMENU g_gfx_res_menu;
#endif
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
        int left = g_opt.corner == CORNER_TL || g_opt.corner == CORNER_BL, top = g_opt.corner == CORNER_TL || g_opt.corner == CORNER_TR;
        *cw = 256 + sw; *ch = 192;
        r[big] = (SDL_Rect){ left ? sw : 0, 0, 256, 192 }; r[1 - big] = (SDL_Rect){ left ? 0 : 256, top ? 0 : 192 - sh, sw, sh }; break; }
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
            int left = g_opt.corner == CORNER_TL || g_opt.corner == CORNER_BL, top = g_opt.corner == CORNER_TL || g_opt.corner == CORNER_TR;
            g_dst[bi] = (SDL_Rect){ left ? ox + sw : ox, oy, bw, th };
            g_dst[1 - bi] = (SDL_Rect){ left ? ox : ox + bw, top ? oy : oy + th - sh, sw, sh };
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

/* ---------------------------------------------------------------- updates (from DQIX Enhanced: update.c) */
/* Help > Check for updates: the newest stable and nightly on GitHub; the update downloads the
 * project and builds the game again from your ROM (BUILD.bat), keeping saves and settings. */
static void show_update(const UpdateInfo* u, int asked) {
    char t[700];
    if (!u->ok) { if (asked) { snprintf(t, sizeof t, "Couldn't look for updates: %s", u->error); SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Updates", t, g_win); } return; }
    int nightly_here = strstr(DQIV_VERSION, "nightly") != NULL;
    int new_stable = update_newer(u->stable, DQIV_VERSION), new_nightly = update_newer(u->nightly, DQIV_VERSION);
    if (!asked && !(nightly_here ? new_nightly : new_stable)) return;   /* (at start: only news on your channel) */
    snprintf(t, sizeof t, "You have %s.\n\nStable (tested): %s%s\nNightly (the newest work): %s%s\n\n"
             "Updating downloads the new version and builds the game again from your ROM (a few minutes). "
             "Your saves, settings and party chat stay; the old version is kept in update\\previous.",
             DQIV_VERSION, u->stable[0] ? u->stable : "none yet", new_stable ? "  (newer)" : "", u->nightly, new_nightly ? "  (newer)" : "");
    SDL_MessageBoxButtonData b[3]; int n = 0;
    if (u->stable[0] && strcmp(u->stable, DQIV_VERSION)) b[n++] = (SDL_MessageBoxButtonData){ 0, 1, "Update to stable" };
    if (strcmp(u->nightly, DQIV_VERSION)) b[n++] = (SDL_MessageBoxButtonData){ 0, 2, "Update to nightly" };
    b[n++] = (SDL_MessageBoxButtonData){ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 0, "Close" };
    const SDL_MessageBoxData box = { SDL_MESSAGEBOX_INFORMATION, g_win, "Updates", t, n, b, NULL };
    int which = 0;
    if (SDL_ShowMessageBox(&box, &which) != 0 || !which) return;
    char err[300];
    backup_flush(); save_settings(); controls_save();
    if (update_install(which == 1 ? "stable" : "main", which == 1 ? u->stable : u->nightly, err, sizeof err)) { g_quit = 1; return; }
    snprintf(t, sizeof t, "The update couldn't start: %s", err);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Updates", t, g_win);
}
static void check_updates(void) { UpdateInfo u; update_check_now(&u); show_update(&u, 1); }

/* ---------------------------------------------------------------- actions */
static void screenshot(void) {
    MKDIR("screenshots");
    time_t t = time(NULL); struct tm* tm = localtime(&t);
    if (g_gl && !g_classic) {                    /* Enhanced: the picture at the 3D's resolution, as a PNG */
        char path[128]; strftime(path, sizeof path, "screenshots/dqiv-%Y%m%d-%H%M%S.png", tm);
        if (getenv("DQIV_SHOT_AT")) snprintf(path, sizeof path, "screenshots/f%06llu.png", (unsigned long long)g_frame);
        int w, h; uint8_t* rgb = gl_read_full(&w, &h);
        int stbi_write_png(char const* filename, int w, int h, int comp, const void* data, int stride_in_bytes);
        if (rgb && stbi_write_png(path, w, h, 3, rgb, w * 3)) message("screenshot: %s", path); else message("screenshot failed");
        free(rgb);
        return;
    }
    char path[128]; strftime(path, sizeof path, "screenshots/dqiv-%Y%m%d-%H%M%S.bmp", tm);
    if (getenv("DQIV_SHOT_AT")) snprintf(path, sizeof path, "screenshots/f%06llu.bmp", (unsigned long long)g_frame);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 256, 384, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return;
    memcpy(s->pixels, g_screen[0], sizeof g_screen[0]);
    memcpy((uint8_t*)s->pixels + sizeof g_screen[0], g_screen[1], sizeof g_screen[1]);
    for (int i = 0; i < 256 * 384; i++) ((uint32_t*)s->pixels)[i] |= 0xFF000000u;
    if (SDL_SaveBMP(s, path) == 0) message("screenshot: %s", path); else message("screenshot failed");
    SDL_FreeSurface(s);
}

/* F10: a report folder (and one zip of it to send), and a word saying where it is. */
extern char g_report_last_dir[];
static void show_reports(const char* path) {
#ifdef _WIN32
    char d[MAX_PATH * 2]; GetCurrentDirectoryA(MAX_PATH, d);
    char sel[MAX_PATH * 3]; snprintf(sel, sizeof sel, "/select,\"%s\\%s\"", d, path);
    for (char* q = sel; *q; q++) if (*q == '/' && q > sel + 7) *q = '\\';
    ShellExecuteA(NULL, "open", "explorer.exe", sel, NULL, SW_SHOWNORMAL);
#else
    (void)path;
#endif
}
static void bug_report(void) {
    report_write("F10 in the game");
    char out[512], text[1024];
    int zipped = report_zip(g_report_last_dir, 1, out, sizeof out);
    snprintf(text, sizeof text, "A bug report was saved:\n%s\n\nSend that file with a few words on what went wrong. It holds a screenshot, "
             "your button presses since the game started and your save file, so the moment can be replayed exactly.\n\nShow it in its folder?",
             zipped ? out : g_report_last_dir);
    const SDL_MessageBoxButtonData buttons[] = { { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Show it" }, { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Close" } };
    const SDL_MessageBoxData box = { SDL_MESSAGEBOX_INFORMATION, g_win, "DQIV Enhanced - bug report", text, 2, buttons, NULL };
    int which = 0;
    if (SDL_ShowMessageBox(&box, &which) == 0 && which == 1) show_reports(zipped ? out : g_report_last_dir);
    message("bug report: %s", zipped ? out : g_report_last_dir);
}

/* The game stopped (rt_fatal): say so, and where the report is, before the window closes. */
static void fatal_notice(const char* msg, const char* dir) {
    char out[512], text[1400];
    int zipped = dir[0] && report_zip(dir, 1, out, sizeof out);
    snprintf(text, sizeof text, "The game ran into something it can't handle and has to stop:\n\n%s\n"
             "A bug report was saved:\n%s\n\nPlease send that file. Your save file is as it was at the last save.",
             msg, zipped ? out : (dir[0] ? dir : "(none)"));
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "DQIV Enhanced - the game stopped", text, g_win);
    if (dir[0]) show_reports(zipped ? out : dir);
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

/* ---------------------------------------------------------------- graphics: Classic / Enhanced (gfx_*)
 * As in DQIX Enhanced: Classic is every frame as a DS draws it (the software renderer);
 * Enhanced draws the 3D on the graphics card (gl_render.c) at a higher resolution. Both show
 * the screens through OpenGL, which also gives the DS Lite screen (F6). Without OpenGL 3.3
 * only Classic exists (shown with SDL's renderer). The screens' layout is the same in both:
 * nothing is merged, widened or zoomed; only the 3D gets sharper.
 *
 * DQ IV never shows its 3D directly: each frame engine A draws one screen's 3D and 2D, display
 * capture copies the picture into VRAM bank C or D, and the screens show those copies (30 times
 * a second each). Enhanced draws each copy again at the 3D's resolution and shows it wherever a
 * screen shows that copy (gpu2d.c g_cap_hi, gl_render.c cap_find / cap_redo, v0.2). The 2D
 * (sprites, windows, text) stays the DS's pixels. */
static const int k_enhanced_ready = 1;
static const int k_res_steps[] = { 0, 2, 3, 4, 6, 8, 12 };              /* 0: automatic (as sharp as the window shows it) */
static void apply_mode(void) {
    if (!g_gl || !k_enhanced_ready) g_classic = 1;
    if (g_classic) { g_renderer3d = NULL; g_comp_gl = 0; g_report_capture = NULL; }
    else { g_renderer3d = gl_renderer3d(); g_comp_gl = 1; g_report_capture = gl_read_screens; }
    g_renderer3d_verify = getenv("DQIV_GL_VERIFY") != NULL;   /* (tests: the software renderer runs too) */
}
static void gfx_action(int a) {
    switch (a) {
    case CA_MODE:
        if (!k_enhanced_ready) { message("Enhanced isn't ready for DQ IV yet: Classic only for now"); break; }
        if (!g_gl) { message("Enhanced needs OpenGL 3.3, which this PC's graphics don't offer"); break; }
        g_classic = !g_classic; apply_mode(); message(g_classic ? "Classic: as the DS draws it" : "Enhanced: sharper 3D"); break;
    case CA_RES3D: {
        if (!g_gl || !k_enhanced_ready) break;
        int i = 0, n = (int)(sizeof k_res_steps / sizeof k_res_steps[0]);
        while (i < n && k_res_steps[i] != g_res3d) i++;
        g_res3d = k_res_steps[(i + 1) % n];
        if (g_res3d > gl_render_max_scale()) g_res3d = 0;
        if (g_res3d) { gl_render_set_scale(g_res3d); message("3D resolution %dx%s", g_res3d, g_classic ? " (Enhanced only: F5)" : ""); }
        else message("3D resolution: automatic%s", g_classic ? " (Enhanced only: F5)" : "");
        break; }
    case CA_LCD:
        if (!g_gl) { message("the DS Lite screen needs OpenGL 3.3"); break; }
        g_lcd = !g_lcd; message(g_lcd ? "DS Lite screen" : "plain screen"); break;
    }
}
/* Automatic resolution: enough for the window (as DQIX does it: 1.5 times what's shown, up to 6x). */
static void auto_scale(float sc) {
    if (!g_gl || g_classic || g_res3d) return;
    int want = (int)ceilf(sc * 1.5f - 0.05f), sharp = (int)ceilf(sc - 0.05f), top = gl_render_max_scale();
    if (want > 6 && want > sharp) want = sharp > 6 ? sharp : 6;
    if (want < 2) want = 2;
    if (want > top) want = top;
    static int pending, frames;
    if (want == gl_render_scale()) { pending = frames = 0; return; }
    if (want != pending) { pending = want; frames = 0; return; }
    if (++frames >= 30) { gl_render_set_scale(want); pending = frames = 0; }
}
/* The screens in the window, for gl_present: the same places as the software path (place()). */
static void gl_layout(GlPresent* v, int ww, int wh) {
    memset(v, 0, sizeof *v);
    place(ww, wh);
    v->win_w = ww; v->win_h = wh;
    v->cw = (float)ww; v->ch = (float)wh; v->sc = 1; v->ox = v->oy = 0;          /* (the canvas is the window: g_dst is in its pixels) */
    float* r[2] = { v->top, v->bot };
    for (int i = 0; i < 2; i++) { r[i][0] = (float)g_dst[i].x; r[i][1] = (float)g_dst[i].y; r[i][2] = (float)g_dst[i].w; r[i][3] = (float)g_dst[i].h; }
    v->topx[0] = v->botx[0] = 0; v->topx[1] = v->botx[1] = 256;
    v->lcd = g_lcd; v->lcd_color = g_lcd_color; v->grid = g_lcd_grid; v->ghost = g_lcd_ghost; v->backlight = k_backlight[g_lcd_backlight];
    v->lcd_test = g_lcd ? g_lcd_test : 0;
    if (g_fast && g_fast_badge) {                                       /* fast forward: three arrows in the bottom left */
        const SDL_Rect* s = &g_dst[g_dst[1].y >= g_dst[0].y ? 1 : 0];
        float bh = fmaxf(16.0f, (float)s->h * 0.06f), m = fmaxf(8.0f, (float)s->h * 0.03f);
        v->badge[0] = (float)s->x + m; v->badge[1] = (float)(s->y + s->h) - m - bh; v->badge[2] = bh * 1.8f; v->badge[3] = bh;
    }
}
#ifdef _WIN32
enum { M_CLASSIC = 190, M_ENHANCED, M_RES0, M_SMOOTH = M_RES0 + 10, M_LCD, M_LCDCOL, M_GRID, M_GHOST, M_BL1, M_BL2, M_BL3, M_BL4, M_LCDTEST,
       M_CORNER0 = 230 };   /* + 0..3 */
static HMENU g_lcd_menu, g_corner_menu;
static void gfx_menu_items(HMENU m) {
    AppendMenuA(m, MF_STRING, M_CLASSIC, "Classic (as the DS draws it)");
    AppendMenuA(m, MF_STRING, M_ENHANCED, k_enhanced_ready ? "Enhanced (sharper 3D)\tF5" : "Enhanced (sharper 3D): not ready for DQ IV yet");
    HMENU res = CreatePopupMenu();
    for (int i = 0; i < (int)(sizeof k_res_steps / sizeof k_res_steps[0]); i++) {
        char t[48]; if (k_res_steps[i]) snprintf(t, sizeof t, "%dx", k_res_steps[i]); else snprintf(t, sizeof t, "Automatic");
        AppendMenuA(res, MF_STRING, M_RES0 + i, t);
    }
    if (k_enhanced_ready) {
        AppendMenuA(m, MF_POPUP, (UINT_PTR)res, "Enhanced: 3D resolution\tF4");
        AppendMenuA(m, MF_STRING, M_SMOOTH, "Enhanced: smooth textures");
    }
    HMENU lcd = CreatePopupMenu();
    AppendMenuA(lcd, MF_STRING, M_LCD, "On\tF6");
    AppendMenuA(lcd, MF_SEPARATOR, 0, NULL);
    AppendMenuA(lcd, MF_STRING, M_LCDCOL, "Its colours");
    AppendMenuA(lcd, MF_STRING, M_GRID, "Pixel grid (a DS Lite's stripes from 3x, rounded from 6x)");
    AppendMenuA(lcd, MF_STRING, M_GHOST, "Motion blur");
    AppendMenuA(lcd, MF_SEPARATOR, 0, NULL);
    for (int i = 1; i <= 4; i++) { char t[48]; snprintf(t, sizeof t, "Backlight: %s", k_backlight_names[i]); AppendMenuA(lcd, MF_STRING, M_BL1 + i - 1, t); }
    AppendMenuA(lcd, MF_SEPARATOR, 0, NULL);
    AppendMenuA(lcd, MF_STRING, M_LCDTEST, "Test pattern for photos (again: the next one)");
    AppendMenuA(m, MF_POPUP, (UINT_PTR)lcd, "DS Lite screen");
    AppendMenuA(m, MF_SEPARATOR, 0, NULL);
    g_gfx_res_menu = res; g_lcd_menu = lcd;
}
static void gfx_menu_checks(HMENU m) {
    CheckMenuItem(m, M_CLASSIC, g_classic ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(m, M_ENHANCED, !g_classic ? MF_CHECKED : MF_UNCHECKED);
    EnableMenuItem(m, M_ENHANCED, g_gl && k_enhanced_ready ? MF_ENABLED : MF_GRAYED);
    CheckMenuItem(m, M_SMOOTH, g_smooth ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_lcd_menu, M_LCD, g_lcd ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_lcd_menu, M_LCDCOL, g_lcd_color ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_lcd_menu, M_GRID, g_lcd_grid ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_lcd_menu, M_GHOST, g_lcd_ghost ? MF_CHECKED : MF_UNCHECKED);
    for (int i = 1; i <= 4; i++) CheckMenuItem(g_lcd_menu, M_BL1 + i - 1, g_lcd_backlight == i ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_lcd_menu, M_LCDTEST, g_lcd_test ? MF_CHECKED : MF_UNCHECKED);
    for (int id = M_LCD; id <= M_LCDTEST; id++) EnableMenuItem(g_lcd_menu, id, g_gl && (id == M_LCD || g_lcd) ? MF_ENABLED : MF_GRAYED);
    for (int i = 0; i < CORNER_COUNT; i++) CheckMenuItem(g_corner_menu, M_CORNER0 + i, g_opt.corner == i ? MF_CHECKED : MF_UNCHECKED);
    for (int i = 0; i < (int)(sizeof k_res_steps / sizeof k_res_steps[0]); i++)
        CheckMenuItem(g_gfx_res_menu, M_RES0 + i, k_res_steps[i] == g_res3d ? MF_CHECKED : MF_UNCHECKED);
}
#endif
static int gfx_command(int id) {
#ifdef _WIN32
    if (id == M_CLASSIC) { if (!g_classic) gfx_action(CA_MODE); return 1; }
    if (id == M_ENHANCED) { if (g_classic) gfx_action(CA_MODE); return 1; }
    if (id == M_SMOOTH) { g_smooth = !g_smooth; if (g_gl) gl_set_smooth(g_smooth); return 1; }
    if (id == M_LCD) { gfx_action(CA_LCD); return 1; }
    if (id == M_LCDCOL) { g_lcd_color = !g_lcd_color; return 1; }
    if (id == M_GRID) { g_lcd_grid = !g_lcd_grid; message(g_lcd_grid ? "pixel grid (shows from 3x)" : "no pixel grid"); return 1; }
    if (id == M_GHOST) { g_lcd_ghost = !g_lcd_ghost; return 1; }
    if (id >= M_BL1 && id <= M_BL4) { g_lcd_backlight = id - M_BL1 + 1; message("backlight: %s", k_backlight_names[g_lcd_backlight]); return 1; }
    if (id == M_LCDTEST) {
        static const char* const NAMES[] = { "off", "white", "red", "green", "blue", "single white pixels" };
        g_lcd_test = (g_lcd_test + 1) % 6; message("test pattern: %s", NAMES[g_lcd_test]); return 1;
    }
    if (id >= M_CORNER0 && id < M_CORNER0 + CORNER_COUNT) { g_opt.corner = id - M_CORNER0; message("small screen: %s", k_corner_names[g_opt.corner]); return 1; }
    if (id >= M_RES0 && id < M_RES0 + (int)(sizeof k_res_steps / sizeof k_res_steps[0])) {
        g_res3d = k_res_steps[id - M_RES0];
        if (g_gl && g_res3d) gl_render_set_scale(g_res3d > gl_render_max_scale() ? gl_render_max_scale() : g_res3d);
        return 1;
    }
#endif
    (void)id;
    return 0;
}
/* The window with an OpenGL 3.3 context and the renderer, or 0 (then SDL's renderer, Classic only). */
static int gl_start(int x, int y) {
    if (getenv("DQIV_NO_GL")) return 0;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#ifdef __APPLE__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    g_win = SDL_CreateWindow("DQIV Enhanced", x, y, g_opt.win_w, g_opt.win_h, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!g_win) return 0;
    g_glctx = SDL_GL_CreateContext(g_win);
    if (!g_glctx) { fprintf(stderr, "OpenGL 3.3 not available (%s): Classic only\n", SDL_GetError()); SDL_DestroyWindow(g_win); g_win = NULL; return 0; }
    SDL_GL_SetSwapInterval(0);                                          /* (pacing follows the sound card) */
    gl_set_smooth(g_smooth);
    if (!gl_render_init(g_res3d ? g_res3d : 2)) {
        fprintf(stderr, "OpenGL renderer failed to start: Classic only\n");
        SDL_GL_DeleteContext(g_glctx); g_glctx = NULL; SDL_DestroyWindow(g_win); g_win = NULL; return 0;
    }
    return 1;
}
static void present_gl(void) {
    uint16_t pow; memcpy(&pow, &g_io[0x304], 2);
    gl_compose((pow >> 15) & 1, pow & 1);
    int w, h; SDL_GL_GetDrawableSize(g_win, &w, &h);
    GlPresent v; gl_layout(&v, w, h);
    {   float shown = 0; for (int i = 0; i < 2; i++) if (g_dst[i].w / 256.0f > shown) shown = g_dst[i].w / 256.0f; auto_scale(shown); }
    gl_present(&v);
    if (g_shot_window) {                                                /* (tests: DQIV_SHOT_AT) */
        g_shot_window = 0;
        uint8_t* px = gl_read_window(w, h);
        int stbi_write_png(char const* filename, int w, int h, int comp, const void* data, int stride_in_bytes);
        if (px) { MKDIR("screenshots"); stbi_write_png("screenshots/window.png", w, h, 3, px, w * 3); free(px); }
    }
    SDL_GL_SwapWindow(g_win);
    int lw, lh; SDL_GetWindowSize(g_win, &lw, &lh);                    /* touch uses window coordinates */
    if (lw != w && lw > 0 && lh > 0) for (int i = 0; i < 2; i++) {
        g_dst[i].x = g_dst[i].x * lw / w; g_dst[i].w = g_dst[i].w * lw / w;
        g_dst[i].y = g_dst[i].y * lh / h; g_dst[i].h = g_dst[i].h * lh / h;
    }
}

/* ---------------------------------------------------------------- reset, save files */
/* Reset: start this program again (the save is written first; the window comes back where it was). */
#ifndef _WIN32
#include <unistd.h>
extern char** g_argv;
#endif
static void restart_self(void) {
    backup_flush();
    save_settings();
    char pos[48] = "";
    if (!g_opt.fullscreen) { int x, y; SDL_GetWindowPosition(g_win, &x, &y); snprintf(pos, sizeof pos, "%d,%d", x, y); }
#ifdef _WIN32
    SetEnvironmentVariableA("DQIV_WINPOS", pos[0] ? pos : NULL);
    STARTUPINFOW si; memset(&si, 0, sizeof si); si.cb = sizeof si;
    PROCESS_INFORMATION pi;
    wchar_t* cmd = _wcsdup(GetCommandLineW());
    DWORD flags = GetConsoleWindow() ? 0 : CREATE_NO_WINDOW;
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, flags, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        exit(0);
    }
#else
    if (pos[0]) setenv("DQIV_WINPOS", pos, 1); else unsetenv("DQIV_WINPOS");
    char self[1024]; ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n > 0) { self[n] = 0; execv(self, g_argv); }
#endif
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "DQIV Enhanced", "The game couldn't start again by itself. Close it and start it again.", g_win);
}

static int ask(const char* title, const char* text, const char* yes) {
    const SDL_MessageBoxButtonData b[] = { { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, yes }, { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel" } };
    const SDL_MessageBoxData box = { SDL_MESSAGEBOX_INFORMATION, g_win, title, text, 2, b, NULL };
    int which = 0;
    return SDL_ShowMessageBox(&box, &which) == 0 && which == 1;
}

static void reset_game(void) {
    if (ask("Reset", "Start the game again from the beginning, like switching the DS off and on?\n\nAnything since you last saved in the game is lost.", "Reset"))
        restart_self();
}

static int copy_file(const char* from, const char* to) {
    FILE* a = fopen(from, "rb"); if (!a) return 0;
    FILE* b = fopen(to, "wb"); if (!b) { fclose(a); return 0; }
    char buf[65536]; size_t n; int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, a)) > 0) if (fwrite(buf, 1, n, b) != n) ok = 0;
    fclose(a); if (fclose(b)) ok = 0;
    return ok;
}

/* Use another save file (from an emulator, a DS, or a friend): it goes into a save slot of its own
 * (the first empty one), and the game starts again with it. The save in use is never overwritten. */
static void import_save(void) {
    char from[1024];
    if (!file_dialog(g_win, 0, "Use a save file", "DS saves (*.sav;*.dsv)|*.sav;*.dsv|All files|*.*", NULL, from, sizeof from)) return;
    int slot = 0;
    for (int i = 1; i <= SLOTS_MAX && !slot; i++) { SlotInfo si; slot_info(i, &si); if (!si.exists) slot = i; }
    if (!slot) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Use a save file", "All ten save slots are in use: empty one first (Game > Save file).", g_win); return; }
    char to[1100]; slot_path(slot, to, sizeof to);
    if (!copy_file(from, to)) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Use a save file", "That file couldn't be copied.", g_win); return; }
    const char* base = strrchr(from, '\\'); if (!base) base = strrchr(from, '/'); slot_set_name(slot, base ? base + 1 : from);
    char t[400]; snprintf(t, sizeof t, "It's in save slot %d now. Start the game again with it?\n\n(The save you were using stays in slot %d.)", slot, slots_active());
    if (ask("Use a save file", t, "Start again")) { slots_set_active(slot); restart_self(); }
}

static void export_save(void) {
    char to[1024];
    backup_flush();
    if (!file_dialog(g_win, 1, "Copy the save file", "DS saves (*.sav)|*.sav", "dqiv.sav", to, sizeof to)) return;
    if (copy_file(slots_boot_path(), to)) message("save copied to %s", to);
    else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Copy the save file", "The save couldn't be copied there.", g_win);
}

static void choose_slot(int n) {
    if (n == slots_active()) return;
    SlotInfo si; slot_info(n, &si);
    char t[300];
    snprintf(t, sizeof t, si.exists ? "Start the game again with save slot %d?" : "Save slot %d is empty: start the game again with a new adventure in it?", n);
    if (ask("Save slots", t, "Start again")) { backup_flush(); slots_set_active(n); restart_self(); }
}

/* ---------------------------------------------------------------- actions */
static void set_layout(int l) { g_opt.layout = l; message("%s", k_layout_names[l]); }
static void volume_step(int d) { g_opt.volume += d; if (g_opt.volume < 0) g_opt.volume = 0; if (g_opt.volume > 100) g_opt.volume = 100; if (d > 0) g_opt.mute = 0; message("volume %d%%", g_opt.volume); volume_window_refresh(); }
static int g_fast_on;                   /* fast forward turned on (toggle) */

enum { M_SAVE = 100, M_LOAD, M_PAUSE, M_RESET, M_QUIT, M_CONTROLS, M_IMPORT, M_EXPORT, M_SAVEFOLDER,
       M_SLOT0 = 110,                                                   /* + 1..10 */
       M_LAY0 = 130, M_SWAP = 140, M_GAP, M_INTEGER, M_WINSIZE, M_FULL,
       M_VOLUP = 150, M_VOLDOWN, M_MUTE, M_VOLUME, M_PAUSEUNF = 160, M_FASTHOLD, M_SHOT = 170,
       M_HELP = 180, M_REPORT, M_ABOUT, M_FOLDER, M_REPORTS, M_UPDATE, M_UPDATE_AUTO };

static void do_action(int a) {
    switch (a) {
    case CA_FAST: if (!g_opt.fast_hold) { g_fast_on = !g_fast_on; message(g_fast_on ? "fast forward" : "normal speed"); } break;
    case CA_PAUSE: g_paused = !g_paused; break;
    case CA_FULL: set_fullscreen(!g_opt.fullscreen); break;
    case CA_LAYOUT: set_layout((g_opt.layout + 1) % LAY_COUNT); break;
    case CA_SWAP: g_opt.swap = !g_opt.swap; break;
    case CA_CORNER: g_opt.corner = (g_opt.corner + 1) % CORNER_COUNT; message("small screen: %s%s", k_corner_names[g_opt.corner],
                                     g_opt.layout == LAY_BIG_TOP || g_opt.layout == LAY_BIG_BOTTOM ? "" : " (in the one-screen-large layouts: F2)"); break;
    case CA_WINSIZE: if (!g_opt.fullscreen) window_size_step(); break;
    case CA_VOLDOWN: volume_step(-10); break;
    case CA_VOLUP: volume_step(10); break;
    case CA_RESET: reset_game(); break;
    case CA_SHOT: screenshot(); break;
    case CA_REPORT: bug_report(); break;
    case CA_HELP: show_help(); break;
    case CA_SNAP_TAKE: save_state(); break;
    case CA_SNAP_LOAD: load_state(); break;
    default: gfx_action(a); break;
    }
}

/* ---------------------------------------------------------------- the Windows menu bar */
#ifdef _WIN32
static HMENU g_menu_screen, g_menu_game, g_menu_slots, g_menu_snd, g_menu_help;
static void menu_build(void) {
    SDL_SysWMinfo wi; SDL_VERSION(&wi.version);
    if (!SDL_GetWindowWMInfo(g_win, &wi)) return;
    g_hwnd = wi.info.win.window;
    g_menu = CreateMenu();
    g_menu_game = CreatePopupMenu();
    AppendMenuA(g_menu_game, MF_STRING, M_SAVE, "Save state\tCtrl+F5");
    AppendMenuA(g_menu_game, MF_STRING, M_LOAD, "Load state\tCtrl+F7");
    AppendMenuA(g_menu_game, MF_SEPARATOR, 0, NULL);
    g_menu_slots = CreatePopupMenu();
    for (int i = 1; i <= SLOTS_MAX; i++) { char t[32]; snprintf(t, sizeof t, "Slot %d", i); AppendMenuA(g_menu_slots, MF_STRING, M_SLOT0 + i, t); }
    AppendMenuA(g_menu_slots, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_menu_slots, MF_STRING, M_IMPORT, "Use a save file (from an emulator, a DS...)...");
    AppendMenuA(g_menu_slots, MF_STRING, M_EXPORT, "Copy this save file to...");
    AppendMenuA(g_menu_slots, MF_STRING, M_SAVEFOLDER, "Show the save files");
    AppendMenuA(g_menu_game, MF_POPUP, (UINT_PTR)g_menu_slots, "Save file");
    AppendMenuA(g_menu_game, MF_STRING, M_RESET, "Reset\tCtrl+R");
    AppendMenuA(g_menu_game, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_menu_game, MF_STRING, M_PAUSE, "Pause\tP");
    AppendMenuA(g_menu_game, MF_STRING, M_PAUSEUNF, "Pause when the window isn't active");
    AppendMenuA(g_menu_game, MF_STRING, M_FASTHOLD, "Fast forward only while held");
    AppendMenuA(g_menu_game, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_menu_game, MF_STRING, M_CONTROLS, "Controls...");
    AppendMenuA(g_menu_game, MF_STRING, M_SHOT, "Screenshot\tF12");
    AppendMenuA(g_menu_game, MF_STRING, M_FOLDER, "Open the game folder");
    AppendMenuA(g_menu_game, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_menu_game, MF_STRING, M_QUIT, "Quit");
    g_menu_screen = CreatePopupMenu();
    gfx_menu_items(g_menu_screen);
    for (int i = 0; i < LAY_COUNT; i++) AppendMenuA(g_menu_screen, MF_STRING, M_LAY0 + i, k_layout_names[i]);
    g_corner_menu = CreatePopupMenu();
    for (int i = 0; i < CORNER_COUNT; i++) { char t[48]; snprintf(t, sizeof t, "%c%s", k_corner_names[i][0] - 32, k_corner_names[i] + 1); AppendMenuA(g_corner_menu, MF_STRING, M_CORNER0 + i, t); }
    AppendMenuA(g_menu_screen, MF_POPUP, (UINT_PTR)g_corner_menu, "One screen large: the small one\tK");
    AppendMenuA(g_menu_screen, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_menu_screen, MF_STRING, M_SWAP, "Swap the screens\tF9");
    AppendMenuA(g_menu_screen, MF_STRING, M_GAP, "Gap between the screens");
    AppendMenuA(g_menu_screen, MF_STRING, M_INTEGER, "Sharp scaling (whole pixels)");
    AppendMenuA(g_menu_screen, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_menu_screen, MF_STRING, M_WINSIZE, "Window size\tF3");
    AppendMenuA(g_menu_screen, MF_STRING, M_FULL, "Full screen\tF11");
    g_menu_snd = CreatePopupMenu();
    AppendMenuA(g_menu_snd, MF_STRING, M_VOLUME, "Volume...");
    AppendMenuA(g_menu_snd, MF_STRING, M_VOLUP, "Louder\t=");
    AppendMenuA(g_menu_snd, MF_STRING, M_VOLDOWN, "Quieter\t-");
    AppendMenuA(g_menu_snd, MF_STRING, M_MUTE, "Mute");
    HMENU help = CreatePopupMenu();
    AppendMenuA(help, MF_STRING, M_HELP, "Controls list\tF1");
    AppendMenuA(help, MF_STRING, M_REPORT, "Make a bug report\tF10");
    AppendMenuA(help, MF_STRING, M_REPORTS, "Show the bug reports");
    AppendMenuA(help, MF_SEPARATOR, 0, NULL);
    AppendMenuA(help, MF_STRING, M_UPDATE, "Check for updates...");
    AppendMenuA(help, MF_STRING, M_UPDATE_AUTO, "Look for updates when the game starts");
    g_menu_help = help;
    AppendMenuA(help, MF_SEPARATOR, 0, NULL);
    AppendMenuA(help, MF_STRING, M_ABOUT, "About");
    AppendMenuA(g_menu, MF_POPUP, (UINT_PTR)g_menu_game, "Game");
    AppendMenuA(g_menu, MF_POPUP, (UINT_PTR)g_menu_screen, "Screen");
    AppendMenuA(g_menu, MF_POPUP, (UINT_PTR)g_menu_snd, "Sound");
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
    gfx_menu_checks(g_menu_screen);
    CheckMenuItem(g_menu_game, M_PAUSE, g_paused ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_menu_game, M_PAUSEUNF, g_opt.pause_unfocused ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_menu_game, M_FASTHOLD, g_opt.fast_hold ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_menu_snd, M_MUTE, g_opt.mute ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g_menu_help, M_UPDATE_AUTO, g_opt.check_updates ? MF_CHECKED : MF_UNCHECKED);
    for (int i = 1; i <= SLOTS_MAX; i++) {
        SlotInfo si; slot_info(i, &si);
        char t[160]; const char* nm = slot_name(i);
        if (si.exists) { char d[32]; strftime(d, sizeof d, "%Y-%m-%d %H:%M", localtime(&si.saved)); snprintf(t, sizeof t, "Slot %d: %s%s%s", i, nm[0] ? nm : "saved ", nm[0] ? "" : d, nm[0] ? "" : ""); }
        else snprintf(t, sizeof t, "Slot %d: empty", i);
        ModifyMenuA(g_menu_slots, M_SLOT0 + i, MF_BYCOMMAND | MF_STRING | (slots_active() == i ? MF_CHECKED : MF_UNCHECKED), M_SLOT0 + i, t);
    }
    if (g_opt.fullscreen) { if (GetMenu(g_hwnd)) SetMenu(g_hwnd, NULL); }    /* (no menu bar in full screen) */
    else if (!GetMenu(g_hwnd)) { SetMenu(g_hwnd, g_menu); set_client_size(g_opt.win_w, g_opt.win_h); }
}
static void open_folder(void) { char d[MAX_PATH]; GetCurrentDirectoryA(MAX_PATH, d); ShellExecuteA(NULL, "open", d, NULL, NULL, SW_SHOWNORMAL); }
#else
static void menu_build(void) {}
static void menu_checks(void) {}
static void open_folder(void) {}
#endif

__attribute__((unused)) static void command(int id) {
    if (id >= M_LAY0 && id < M_LAY0 + LAY_COUNT) { set_layout(id - M_LAY0); return; }
    if (id > M_SLOT0 && id <= M_SLOT0 + SLOTS_MAX) { choose_slot(id - M_SLOT0); return; }
    if (gfx_command(id)) return;
    switch (id) {
    case M_SAVE: do_action(CA_SNAP_TAKE); break;
    case M_LOAD: do_action(CA_SNAP_LOAD); break;
    case M_PAUSE: do_action(CA_PAUSE); break;
    case M_RESET: do_action(CA_RESET); break;
    case M_PAUSEUNF: g_opt.pause_unfocused = !g_opt.pause_unfocused; break;
    case M_FASTHOLD: g_opt.fast_hold = !g_opt.fast_hold; g_fast_on = 0; break;
    case M_QUIT: g_quit = 1; break;
    case M_CONTROLS: controls_window_open(g_win); break;
    case M_IMPORT: import_save(); break;
    case M_EXPORT: export_save(); break;
    case M_SAVEFOLDER: { char p[1100]; slot_path(slots_active(), p, sizeof p); show_reports(p); break; }
    case M_SWAP: do_action(CA_SWAP); break;
    case M_GAP: g_opt.gap = !g_opt.gap; break;
    case M_INTEGER: g_opt.integer = !g_opt.integer; message(g_opt.integer ? "sharp scaling" : "scaling to fit"); break;
    case M_WINSIZE: do_action(CA_WINSIZE); break;
    case M_FULL: do_action(CA_FULL); break;
    case M_VOLUP: do_action(CA_VOLUP); break;
    case M_VOLDOWN: do_action(CA_VOLDOWN); break;
    case M_MUTE: g_opt.mute = !g_opt.mute; message(g_opt.mute ? "muted" : "sound on"); volume_window_refresh(); break;
    case M_VOLUME: volume_window_open(g_win, &g_opt.volume, &g_opt.mute); break;
    case M_SHOT: do_action(CA_SHOT); break;
    case M_HELP: do_action(CA_HELP); break;
    case M_REPORT: do_action(CA_REPORT); break;
    case M_REPORTS: MKDIR("reports"); show_reports(g_report_last_dir[0] ? g_report_last_dir : "reports"); break;
    case M_ABOUT: about(); break;
    case M_UPDATE: check_updates(); break;
    case M_UPDATE_AUTO: g_opt.check_updates = !g_opt.check_updates; break;
    case M_FOLDER: open_folder(); break;
    }
}

/* ---------------------------------------------------------------- input */
/* A new key or button for the Controls window: the next one pressed. */
static int g_capture = -1, g_capture_what;     /* the action, and 0/1 its key, 2 its controller button */
static void capture_start(int a, int what) {
    g_capture = a; g_capture_what = what;
    char t[200]; snprintf(t, sizeof t, "Press the new %s for \"%s\" (Esc: keep it as it is)", what == 2 ? "controller button" : "key", g_ctl[a].name);
    controls_window_capture(1, t);
}
static void capture_end(void) { g_capture = -1; controls_save(); controls_window_capture(0, NULL); controls_window_refresh(); }

static void key_down(SDL_Keysym k) {
    if (g_capture >= 0) {
        if (k.scancode == SDL_SCANCODE_ESCAPE) { capture_end(); return; }
        if (g_capture_what == 2) return;
        if (k.scancode == SDL_SCANCODE_LCTRL || k.scancode == SDL_SCANCODE_RCTRL || k.scancode == SDL_SCANCODE_LALT || k.scancode == SDL_SCANCODE_RALT
            || k.scancode == SDL_SCANCODE_LSHIFT || (k.scancode == SDL_SCANCODE_RSHIFT && (k.mod & (KMOD_CTRL | KMOD_ALT)))) return;   /* (wait for the key with them) */
        int mods = (k.mod & KMOD_CTRL ? CTL_MOD_CTRL : 0) | (k.mod & KMOD_ALT ? CTL_MOD_ALT : 0) | (k.mod & KMOD_SHIFT && g_capture >= CA_N_DS ? CTL_MOD_SHIFT : 0);
        controls_set_key(g_capture, g_capture_what, (int)k.scancode | mods);
        capture_end();
        return;
    }
    if (k.scancode == SDL_SCANCODE_RETURN && (k.mod & KMOD_ALT)) { do_action(CA_FULL); return; }
    if (k.scancode == SDL_SCANCODE_ESCAPE && g_opt.fullscreen) { set_fullscreen(0); return; }
    int a = controls_key_action(k.scancode, k.mod);
    if (a >= 0) { do_action(a); return; }
    for (int d = 0; d < CA_N_DS; d++)                 /* a quick tap of a DS button still counts (MIN_PRESS) */
        for (int s = 0; s < 2; s++) if (g_ctl_key[d][s] && (g_ctl_key[d][s] & 0xFFFF) == (int)k.scancode) g_key_hold[g_ctl[d].ds_bit] = MIN_PRESS;
}

static void pad_down(int button) {
    if (g_capture >= 0) { if (g_capture_what == 2) { controls_set_pad(g_capture, button); capture_end(); } return; }
    for (int a = CA_N_DS; a < CA_N; a++) if (g_ctl_pad[a] == button) do_action(a);
    for (int d = 0; d < CA_N_DS; d++) if (g_ctl_pad[d] == button) g_key_hold[g_ctl[d].ds_bit] = MIN_PRESS;
}

/* window coordinates -> a point on the bottom screen (0: not on it) */
static int to_touch(int x, int y, int* tx, int* ty) {
    const SDL_Rect* r = &g_dst[1];
    if (r->w <= 0 || r->h <= 0) return 0;
    if (x < r->x || y < r->y || x >= r->x + r->w || y >= r->y + r->h) return 0;
    *tx = (x - r->x) * 256 / r->w; *ty = (y - r->y) * 192 / r->h;
    return 1;
}

/* A touchscreen (a touch laptop, a tablet, a Steam Deck): a finger on the bottom screen is the
 * stylus, as the mouse is. SDL also turns touches into mouse clicks; those are left out here, so
 * one touch isn't two. */
static int g_finger_down, g_finger_x, g_finger_y;    /* window coordinates */
static SDL_FingerID g_finger_id;
static void finger_event(const SDL_TouchFingerEvent* f) {
    int w, h; SDL_GetWindowSize(g_win, &w, &h);
    int x = (int)(f->x * (float)w), y = (int)(f->y * (float)h);
    if (f->type == SDL_FINGERDOWN && !g_finger_down) {
        g_finger_down = 1; g_finger_id = f->fingerId; g_finger_x = x; g_finger_y = y;
        if (to_touch(x, y, &g_tap_x, &g_tap_y)) g_tap_frames = MIN_PRESS;   /* (a quick tap still counts) */
    } else if (f->fingerId == g_finger_id && g_finger_down) {
        if (f->type == SDL_FINGERMOTION) { g_finger_x = x; g_finger_y = y; }
        else if (f->type == SDL_FINGERUP) g_finger_down = 0;
    }
}

static void touch_from_mouse(void) {
    g_fe_touch = 0;
    if (g_finger_down) {
        if (to_touch(g_finger_x, g_finger_y, &g_fe_tx, &g_fe_ty)) { g_fe_touch = 1; g_tap_frames = 0; return; }
    }
    int x, y; uint32_t b = SDL_GetMouseState(&x, &y);
    if (g_finger_down) b = 0;                         /* (the mouse SDL makes from the finger) */
    if ((b & SDL_BUTTON_LMASK) && to_touch(x, y, &g_fe_tx, &g_fe_ty)) { g_fe_touch = 1; g_tap_frames = 0; return; }
    if (g_tap_frames > 0) { g_tap_frames--; g_fe_touch = 1; g_fe_tx = g_tap_x; g_fe_ty = g_tap_y; }   /* a quick click */
}

static void read_input(void) {
    const uint8_t* ks = SDL_GetKeyboardState(NULL);
    uint16_t keys = g_capture >= 0 ? 0 : (uint16_t)(controls_ds_keys(ks) | controls_ds_pad(g_pad));
    for (int i = 0; i < B_COUNT; i++) if (g_key_hold[i]) { keys |= (uint16_t)(1u << i); g_key_hold[i]--; }
    g_fe_stick_keys = 0; g_fe_stick_x = g_fe_stick_y = 0;
    if (g_pad) {
        int x = SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_LEFTX), y = SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_LEFTY);
        g_fe_stick_x = x; g_fe_stick_y = y;
        const int dead = 14000;
        if (x > dead) g_fe_stick_keys |= 1u << B_RIGHT;
        if (x < -dead) g_fe_stick_keys |= 1u << B_LEFT;
        if (y > dead) g_fe_stick_keys |= 1u << B_DOWN;
        if (y < -dead) g_fe_stick_keys |= 1u << B_UP;
        /* the triggers aren't buttons to SDL: their presses, for the actions that have them */
        static int was[2];
        for (int t = 0; t < 2; t++) { int on = controls_pad_down(g_pad, t ? CTL_PAD_RT : CTL_PAD_LT); if (on && !was[t]) pad_down(t ? CTL_PAD_RT : CTL_PAD_LT); was[t] = on; }
    }
    /* the D-pad can't press opposite directions at once */
    if ((keys & (1u << B_LEFT)) && (keys & (1u << B_RIGHT))) keys &= (uint16_t)~((1u << B_LEFT) | (1u << B_RIGHT));
    if ((keys & (1u << B_UP)) && (keys & (1u << B_DOWN))) keys &= (uint16_t)~((1u << B_UP) | (1u << B_DOWN));
    g_fe_keys = g_focused ? keys : 0;
    int held = g_focused && (controls_key_held(CA_FAST, ks) || controls_pad_held(CA_FAST, g_pad));
    g_fast = g_opt.fast_hold ? held : g_fast_on;
    touch_from_mouse();
}

static void pump_events(void) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: g_quit = 1; break;
        case SDL_KEYDOWN: if (!e.key.repeat) key_down(e.key.keysym); break;
        case SDL_CONTROLLERBUTTONDOWN: pad_down(e.cbutton.button); break;
        case SDL_MOUSEBUTTONDOWN:
            if (e.button.which == SDL_TOUCH_MOUSEID) break;    /* (a finger: finger_event has it) */
            if (e.button.button == SDL_BUTTON_LEFT && to_touch(e.button.x, e.button.y, &g_tap_x, &g_tap_y)) g_tap_frames = MIN_PRESS;
            break;
        case SDL_FINGERDOWN: case SDL_FINGERMOTION: case SDL_FINGERUP: finger_event(&e.tfinger); break;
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
    {   int ca, cw; if (controls_window_request(&ca, &cw) && ca >= 0 && ca < CA_N) capture_start(ca, cw); }
}

/* ---------------------------------------------------------------- picture */
static void present(void) {
    if (g_gl) { present_gl(); return; }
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
        int vol = g_opt.mute ? 0 : g_opt.volume;
        if (vol != 100) for (uint32_t i = 0; i < n * 2; i++) buf[i] = (int16_t)(buf[i] * vol / 100);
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
    { extern void (*g_fatal_notice)(const char*, const char*); g_fatal_notice = fatal_notice; }
    (void)argc; (void)argv;
    load_settings();
    controls_load();
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        exit(1);
    }
    int wx = SDL_WINDOWPOS_CENTERED, wy = SDL_WINDOWPOS_CENTERED;
    {   const char* p = getenv("DQIV_WINPOS"); int x, y; if (p && sscanf(p, "%d,%d", &x, &y) == 2) { wx = x; wy = y; } }   /* (after a reset: where it was) */
    g_gl = gl_start(wx, wy);
    if (!g_gl) {
        g_win = SDL_CreateWindow("DQIV Enhanced", wx, wy, g_opt.win_w, g_opt.win_h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
        if (!g_win) { fprintf(stderr, "SDL window: %s\n", SDL_GetError()); exit(1); }
        g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED);
        if (!g_ren) g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_SOFTWARE);
        for (int i = 0; i < 2; i++) {
            g_tex[i] = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 256, 192);
            SDL_SetTextureBlendMode(g_tex[i], SDL_BLENDMODE_NONE);
        }
    }
    apply_mode();
    SDL_AudioSpec want = { 0 }, have;
    want.freq = RATE; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 512;
    g_audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_audio) SDL_PauseAudioDevice(g_audio, 0);
    else fprintf(stderr, "no sound: %s\n", SDL_GetError());
    for (int i = 0; i < SDL_NumJoysticks() && !g_pad; i++) if (SDL_IsGameController(i)) g_pad = SDL_GameControllerOpen(i);
    atexit(frontend_shutdown);                    /* (the save and settings.ini also on any other way out) */
    menu_build();
    snap_window();
    if (g_opt.check_updates && !getenv("DQIV_INPUT") && !getenv("DQIV_INPUT_FILE")) update_check_async();   /* (not in tests) */
    if (g_opt.fullscreen) set_fullscreen(1);
    update_title();
    SDL_RendererInfo ri = { 0 }; if (g_ren) SDL_GetRendererInfo(g_ren, &ri);
    fprintf(stderr, "frontend: SDL %s, %s, %s, sound %s, controller %s\n", SDL_GetCurrentVideoDriver(), g_gl ? gl_renderer_name() : ri.name,
            g_classic ? "Classic" : "Enhanced",
            g_audio ? "on" : "off", g_pad ? SDL_GameControllerName(g_pad) : "none");
}

void frontend_frame(void) {
    {   /* tests: DQIV_SHOT_AT=frame[,frame...] takes screenshots then (Enhanced: at the 3D's resolution),
         * named screenshots/fNNNNNN.png (.bmp in Classic) */
        const char* e = getenv("DQIV_SHOT_AT");
        char key[32], buf[4096];
        snprintf(key, sizeof key, ",%llu,", (unsigned long long)g_frame);
        if (e && (snprintf(buf, sizeof buf, ",%s,", e), strstr(buf, key))) {
            screenshot();
            g_shot_window = g_gl;                         /* ...and the window as shown (window.png, at the next picture) */
        }
    }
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
    {   UpdateInfo u; if (update_poll(&u)) show_update(&u, 0); }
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
    controls_save();
    if (g_audio) SDL_CloseAudioDevice(g_audio);
    if (g_pad) SDL_GameControllerClose(g_pad);
    SDL_Quit();
}

int mod_overlay_on(void) { return 0; }
int mod_hud_game_language(void) { return 0; }
