/* The program's entry: the game itself is rt_main (main.c), so the same
 * code can also run as a library (hosting.c).
 *
 * Started with no arguments (dqix.exe double-clicked, or a shortcut to it), it
 * plays the game in its own folder like play.bat does. On Windows the console
 * window that would open with it is closed, and what the game prints goes to
 * last-run.log instead. */
#include <stdio.h>
#include <string.h>
#include "version.h"
void report_write(const char* reason);
void backup_flush(void);
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define chdir _chdir
#else
#include <unistd.h>
#endif

int rt_main(int argc, char** argv);

static void to_own_folder(const char* argv0) {
    char dir[1024];
#ifdef _WIN32
    DWORD n = GetModuleFileNameA(NULL, dir, sizeof dir);
    if (n == 0 || n >= sizeof dir) return;
    char* s = strrchr(dir, '\\');
#else
    snprintf(dir, sizeof dir, "%s", argv0);
    char* s = strrchr(dir, '/');
#endif
    if (s) { *s = 0; chdir(dir); }
}

#ifdef _WIN32
/* A crash: one line in last-run.log saying what and where (the module and offset), for bug reports. */
static LONG WINAPI crash_note(EXCEPTION_POINTERS* e) {
    void* at = e->ExceptionRecord->ExceptionAddress; HMODULE m = NULL; char name[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)at, &m) && m) {
        GetModuleFileNameA(m, name, sizeof name); char* b = strrchr(name, '\\'); if (b) memmove(name, b + 1, strlen(b));
    }
    fprintf(stderr, "\n*** crashed: exception %08lx at %s+0x%llx (%s)\n", (unsigned long)e->ExceptionRecord->ExceptionCode, name,
            (unsigned long long)((char*)at - (char*)m), DQIV_VERSION);
    fflush(stderr);
    /* a bug report too, if the program is still able to write one, and a word on screen */
    static int once; if (once++) return EXCEPTION_CONTINUE_SEARCH;
    char reason[300], text[900];
    snprintf(reason, sizeof reason, "crash: exception %08lx at %s+0x%llx", (unsigned long)e->ExceptionRecord->ExceptionCode, name,
             (unsigned long long)((char*)at - (char*)m));
    backup_flush();
    report_write(reason);
    { extern char g_report_last_dir[];
      snprintf(text, sizeof text, "DQIV Enhanced crashed (%s).\n\nA bug report was saved in the game folder:\n%s\n\nPlease send it, "
               "with last-run.log. Your save file is as it was at the last save.", reason, g_report_last_dir[0] ? g_report_last_dir : "(it couldn't be written)"); }
    MessageBoxA(NULL, text, "DQIV Enhanced - crash", MB_OK | MB_ICONERROR);
    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

int main(int argc, char** argv) {
    if (argc == 1) {
        to_own_folder(argv[0]);
        FILE* f = fopen("data/dqiv.nds", "rb");
        if (f) {
            fclose(f);
#ifdef _WIN32
            DWORD procs[2];
            if (GetConsoleProcessList(procs, 2) <= 1) {      /* a console of our own (not cmd's), or none */
                FreeConsole();
                remove("previous-run.log");                      /* (the run before: a crash's log survives one restart) */
                rename("last-run.log", "previous-run.log");
                freopen("last-run.log", "w", stdout);
                freopen("last-run.log", "a", stderr);
                setvbuf(stderr, NULL, _IONBF, 0);
                SetUnhandledExceptionFilter(crash_note);
            }
#endif
            static char* def[] = {NULL, "data/dqiv.nds", "data/code", "0", "1", "dqiv.sav", NULL};
            def[0] = argv[0];
            return rt_main(6, def);
        }
    }
    return rt_main(argc, argv);
}
