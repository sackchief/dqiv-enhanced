/* Windows dialogs of the window frontend, from DQIX Enhanced (menu_win32.c): the Controls
 * window (Game > Controls), the Volume window and Open / Save As. Elsewhere they do nothing
 * (controls.ini and settings.ini can be edited by hand). */
#include "winui.h"
#include "controls.h"
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include "SDL_syswm.h"
#include <string.h>
#include <wchar.h>
#include <stdio.h>
#include <stdlib.h>

int file_dialog(SDL_Window* win, int save, const char* title, const char* filter, const char* default_name, char* out, size_t n) {
    SDL_SysWMinfo info; SDL_VERSION(&info.version);
    HWND owner = win && SDL_GetWindowWMInfo(win, &info) && info.subsystem == SDL_SYSWM_WINDOWS ? info.info.win.window : NULL;
    wchar_t wtitle[200], wfilter[400], file[MAX_PATH] = L"";
    MultiByteToWideChar(CP_UTF8, 0, title, -1, wtitle, 200);
    int fl = MultiByteToWideChar(CP_UTF8, 0, filter, -1, wfilter, 398);
    if (fl <= 0) return 0;
    for (int i = 0; i < fl; i++) if (wfilter[i] == L'|') wfilter[i] = 0;           /* "a|b|c|d" -> "a\0b\0c\0d\0\0" */
    wfilter[fl] = 0;
    if (default_name) MultiByteToWideChar(CP_UTF8, 0, default_name, -1, file, MAX_PATH);
    OPENFILENAMEW o; memset(&o, 0, sizeof o);
    o.lStructSize = sizeof o; o.hwndOwner = owner; o.lpstrFilter = wfilter; o.lpstrFile = file; o.nMaxFile = MAX_PATH;
    o.lpstrTitle = wtitle; o.lpstrDefExt = L"sav";
    o.Flags = OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST);
    if (!(save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o))) return 0;
    return WideCharToMultiByte(CP_UTF8, 0, file, -1, out, (int)n, NULL, NULL) > 0;
}


static WORD* align4(WORD* p) { return (WORD*)(((ULONG_PTR)p + 3) & ~(ULONG_PTR)3); }
static WORD* put_str(WORD* p, const wchar_t* s) { do { *p++ = (WORD)*s; } while (*s++); return p; }
static WORD* put_item(WORD* p, DWORD style, short x, short y, short cx, short cy, WORD id, WORD cls, const wchar_t* text) {
    p = align4(p);
    DLGITEMTEMPLATE* it = (DLGITEMTEMPLATE*)p;
    it->style = style | WS_CHILD | WS_VISIBLE; it->dwExtendedStyle = 0;
    it->x = x; it->y = y; it->cx = cx; it->cy = cy; it->id = id;
    p = (WORD*)(it + 1);
    *p++ = 0xFFFF; *p++ = cls;                                   /* 0x80 button, 0x81 edit, 0x82 static */
    p = put_str(p, text);
    *p++ = 0;                                                    /* no creation data */
    return p;
}


#define ID_VOL_BAR 4000
#define ID_VOL_TEXT 4001
#define ID_VOL_MUTE 4002
static HWND g_vol;
static int* g_vol_val; static int* g_vol_mute;
static void vol_show(HWND h) {
    wchar_t t[32]; swprintf(t, 32, L"%d%%", *g_vol_val); SetDlgItemTextW(h, ID_VOL_TEXT, t);
    CheckDlgButton(h, ID_VOL_MUTE, *g_vol_mute ? BST_CHECKED : BST_UNCHECKED);
}
static INT_PTR CALLBACK vol_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_INITDIALOG: {
        SCROLLINFO si = { sizeof si, SIF_RANGE | SIF_POS | SIF_PAGE, 0, 100 + 9, 10, *g_vol_val, 0 };
        SetScrollInfo(GetDlgItem(h, ID_VOL_BAR), SB_CTL, &si, TRUE);
        vol_show(h);
        return TRUE;
    }
    case WM_HSCROLL: {
        HWND bar = GetDlgItem(h, ID_VOL_BAR);
        int v = *g_vol_val;
        switch (LOWORD(wp)) {
        case SB_LINELEFT: v -= 1; break; case SB_LINERIGHT: v += 1; break;
        case SB_PAGELEFT: v -= 10; break; case SB_PAGERIGHT: v += 10; break;
        case SB_LEFT: v = 0; break; case SB_RIGHT: v = 100; break;
        case SB_THUMBTRACK: case SB_THUMBPOSITION: v = HIWORD(wp); break;
        default: return TRUE;
        }
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        *g_vol_val = v; if (v > 0) *g_vol_mute = 0;
        SetScrollPos(bar, SB_CTL, v, TRUE);
        vol_show(h);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == ID_VOL_MUTE) { *g_vol_mute = IsDlgButtonChecked(h, ID_VOL_MUTE) == BST_CHECKED; return TRUE; }
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) { DestroyWindow(h); g_vol = NULL; return TRUE; }
        break;
    case WM_CLOSE: DestroyWindow(h); g_vol = NULL; return TRUE;
    }
    (void)lp;
    return FALSE;
}
void volume_window_open(SDL_Window* win, int* volume, int* mute) {
    g_vol_val = volume; g_vol_mute = mute;
    if (g_vol) { vol_show(g_vol); SetForegroundWindow(g_vol); return; }
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(win, &info) || info.subsystem != SDL_SYSWM_WINDOWS) return;
    static WORD buf[1024];
    memset(buf, 0, sizeof buf);
    DLGTEMPLATE* d = (DLGTEMPLATE*)align4(buf);
    d->style = DS_MODALFRAME | DS_CENTER | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE;
    d->cdit = 4; d->cx = 220; d->cy = 70;
    WORD* p = (WORD*)(d + 1);
    *p++ = 0; *p++ = 0;
    p = put_str(p, L"Volume");
    *p++ = 10; p = put_str(p, L"Segoe UI");
    p = put_item(p, WS_TABSTOP | SBS_HORZ, 8, 10, 168, 12, ID_VOL_BAR, 0x84, L"");
    p = put_item(p, 0, 182, 11, 32, 10, ID_VOL_TEXT, 0x82, L"");
    p = put_item(p, WS_TABSTOP | BS_AUTOCHECKBOX, 8, 30, 120, 12, ID_VOL_MUTE, 0x80, L"Mute");
    p = put_item(p, WS_TABSTOP | BS_DEFPUSHBUTTON, 160, 48, 54, 15, IDOK, 0x80, L"Close");
    g_vol = CreateDialogIndirectParamW(GetModuleHandleW(NULL), d, info.info.win.window, vol_proc, 0);
}
void volume_window_refresh(void) { if (g_vol) { SetScrollPos(GetDlgItem(g_vol, ID_VOL_BAR), SB_CTL, *g_vol_val, TRUE); vol_show(g_vol); } }

/* ---------------------------------------------------------------- controls (Game > Controls...) */
#define ID_CTL_LIST 4100
#define ID_CTL_K1 4101
#define ID_CTL_K2 4102
#define ID_CTL_PAD 4103
#define ID_CTL_CLEAR 4104
#define ID_CTL_DEFAULTS 4105
#define ID_CTL_STATUS 4106
static HWND g_ctlw, g_ctl_owner;          /* the dialog, and the game's window */
static int g_ctl_req = -1, g_ctl_req_what;
static void ctl_fill(HWND h) {
    HWND l = GetDlgItem(h, ID_CTL_LIST);
    int sel = (int)SendMessageW(l, LB_GETCURSEL, 0, 0), top = (int)SendMessageW(l, LB_GETTOPINDEX, 0, 0);
    SendMessageW(l, LB_RESETCONTENT, 0, 0);
    for (int a = 0; a < CA_N; a++) {
        char k0[64], k1[64], pd[64], row[300];
        controls_key_name(g_ctl_key[a][0], k0, sizeof k0); controls_key_name(g_ctl_key[a][1], k1, sizeof k1);
        controls_pad_name(g_ctl_pad[a], pd, sizeof pd);
        snprintf(row, sizeof row, "%s\t%s\t%s\t%s", g_ctl[a].name, k0, k1, pd);
        wchar_t w[300]; MultiByteToWideChar(CP_UTF8, 0, row, -1, w, 300); w[299] = 0;
        SendMessageW(l, LB_ADDSTRING, 0, (LPARAM)w);
    }
    SendMessageW(l, LB_SETTOPINDEX, (WPARAM)top, 0);
    if (sel >= 0) SendMessageW(l, LB_SETCURSEL, (WPARAM)sel, 0);
}
static INT_PTR CALLBACK ctl_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG: {
        int tabs[3] = { 172, 228, 284 };                          /* dialog units: action | key | key | controller */
        SendDlgItemMessageW(h, ID_CTL_LIST, LB_SETTABSTOPS, 3, (LPARAM)tabs);
        ctl_fill(h);
        SendDlgItemMessageW(h, ID_CTL_LIST, LB_SETCURSEL, 0, 0);
        return TRUE;
    }
    case WM_COMMAND: {
        int sel = (int)SendDlgItemMessageW(h, ID_CTL_LIST, LB_GETCURSEL, 0, 0);
        switch (LOWORD(wp)) {
        case ID_CTL_LIST: if (HIWORD(wp) == LBN_DBLCLK && sel >= 0) { g_ctl_req = sel; g_ctl_req_what = 0; } return TRUE;
        case ID_CTL_K1: if (sel >= 0) { g_ctl_req = sel; g_ctl_req_what = 0; } return TRUE;
        case ID_CTL_K2: if (sel >= 0) { g_ctl_req = sel; g_ctl_req_what = 1; } return TRUE;
        case ID_CTL_PAD: if (sel >= 0) { g_ctl_req = sel; g_ctl_req_what = 2; } return TRUE;
        case ID_CTL_CLEAR:
            if (sel >= 0) {
                if (g_ctl_key[sel][1]) g_ctl_key[sel][1] = 0;
                else if (g_ctl_key[sel][0]) g_ctl_key[sel][0] = 0;
                else g_ctl_pad[sel] = CTL_NONE;
                controls_save(); ctl_fill(h);
            }
            return TRUE;
        case ID_CTL_DEFAULTS:
            if (MessageBoxW(h, L"Put every key and button back to how the game came?", L"Controls", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                controls_defaults(); controls_save(); ctl_fill(h);
            }
            return TRUE;
        case IDOK: case IDCANCEL: DestroyWindow(h); g_ctlw = NULL; return TRUE;
        }
        break;
    }
    case WM_CLOSE: DestroyWindow(h); g_ctlw = NULL; return TRUE;
    }
    return FALSE;
}
void controls_window_open(SDL_Window* win) {
    if (g_ctlw) { SetForegroundWindow(g_ctlw); return; }
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(win, &info) || info.subsystem != SDL_SYSWM_WINDOWS) return;
    static WORD buf[4096];
    memset(buf, 0, sizeof buf);
    DLGTEMPLATE* d = (DLGTEMPLATE*)align4(buf);
    d->style = DS_MODALFRAME | DS_CENTER | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE;
    d->cdit = 11; d->cx = 400; d->cy = 290;
    WORD* p = (WORD*)(d + 1);
    *p++ = 0; *p++ = 0;
    p = put_str(p, L"Controls");
    *p++ = 9; p = put_str(p, L"Segoe UI");
    p = put_item(p, 0, 8, 6, 384, 18, 0xFFFF, 0x82, L"Pick an action, then change one of its keys or its controller button. A key or button that "
                 "another action has moves over to it (they swap). Alt+Enter and the left stick stay as they are.");
    p = put_item(p, 0, 8, 28, 170, 9, 0xFFFF, 0x82, L"Action");
    p = put_item(p, 0, 180, 28, 210, 9, 0xFFFF, 0x82, L"Key          Second key    Controller");
    p = put_item(p, WS_BORDER | WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY | LBS_USETABSTOPS | LBS_NOINTEGRALHEIGHT, 8, 39, 384, 196, ID_CTL_LIST, 0x83, L"");
    p = put_item(p, WS_TABSTOP | BS_PUSHBUTTON, 8, 241, 72, 15, ID_CTL_K1, 0x80, L"Change key...");
    p = put_item(p, WS_TABSTOP | BS_PUSHBUTTON, 84, 241, 82, 15, ID_CTL_K2, 0x80, L"Second key...");
    p = put_item(p, WS_TABSTOP | BS_PUSHBUTTON, 170, 241, 92, 15, ID_CTL_PAD, 0x80, L"Controller button...");
    p = put_item(p, WS_TABSTOP | BS_PUSHBUTTON, 266, 241, 54, 15, ID_CTL_CLEAR, 0x80, L"Clear");
    p = put_item(p, WS_TABSTOP | BS_PUSHBUTTON, 8, 266, 100, 15, ID_CTL_DEFAULTS, 0x80, L"Restore defaults");
    p = put_item(p, SS_LEFT, 112, 269, 222, 10, ID_CTL_STATUS, 0x82, L"");
    p = put_item(p, WS_TABSTOP | BS_DEFPUSHBUTTON, 338, 266, 54, 15, IDOK, 0x80, L"Close");
    g_ctl_owner = info.info.win.window;
    g_ctlw = CreateDialogIndirectParamW(GetModuleHandleW(NULL), d, info.info.win.window, ctl_proc, 0);
}
int controls_window_request(int* action, int* what) {
    if (g_ctl_req < 0) return 0;
    *action = g_ctl_req; *what = g_ctl_req_what; g_ctl_req = -1;
    return 1;
}
/* While the game waits for the new key, the keyboard has to be the game
 * window's: Windows doesn't always let SDL_RaiseWindow take it from this
 * dialog (the key then went to the dialog's list and the game waited for
 * ever). SetFocus on a window of this thread always works. The dialog is
 * disabled meanwhile (no stray clicks) and says what to press. */
void controls_window_capture(int on, const char* prompt) {
    if (!g_ctlw) return;
    if (on) {
        wchar_t w[200]; MultiByteToWideChar(CP_UTF8, 0, prompt ? prompt : "", -1, w, 200); w[199] = 0;
        SetDlgItemTextW(g_ctlw, ID_CTL_STATUS, w);
        EnableWindow(g_ctlw, FALSE);
        if (g_ctl_owner) { SetForegroundWindow(g_ctl_owner); SetActiveWindow(g_ctl_owner); SetFocus(g_ctl_owner); }
    } else {
        SetDlgItemTextW(g_ctlw, ID_CTL_STATUS, L"");
        EnableWindow(g_ctlw, TRUE);
    }
}
void controls_window_refresh(void) {
    if (!g_ctlw) return;
    ctl_fill(g_ctlw);
    if (IsWindowEnabled(g_ctlw)) { SetForegroundWindow(g_ctlw); SetFocus(GetDlgItem(g_ctlw, ID_CTL_LIST)); }
}
#else
int file_dialog(SDL_Window* win, int save, const char* title, const char* filter, const char* default_name, char* out, size_t n) {
    (void)win; (void)save; (void)title; (void)filter; (void)default_name; (void)out; (void)n; return 0; }
void volume_window_open(SDL_Window* win, int* volume, int* mute) { (void)win; (void)volume; (void)mute; }
void volume_window_refresh(void) {}
void controls_window_open(SDL_Window* win) { (void)win; }
int controls_window_request(int* action, int* what) { (void)action; (void)what; return 0; }
void controls_window_capture(int on, const char* prompt) { (void)on; (void)prompt; }
void controls_window_refresh(void) {}
#endif
