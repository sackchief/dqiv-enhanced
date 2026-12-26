/* The process around the game: settings from the environment, exiting. DQIX
 * Enhanced can also run as one of several consoles inside another program
 * (playing together); this port is always a single console, so these are
 * plain getenv / exit. Kept as functions so the core's callers don't change. */
#include <stdlib.h>
#include "nds.h"
#undef getenv

int rt_hosted(void) { return 0; }
char* rt_getenv(const char* name) { return getenv(name); }
_Noreturn void rt_exit(int code) { exit(code); }
int rt_yield(void) { return 0; }
int rt_host_rom(const uint8_t** rom, size_t* size) { (void)rom; (void)size; return 0; }
