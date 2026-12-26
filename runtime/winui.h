/* Windows dialogs (winui.c): Controls, Volume, Open / Save As. No-ops elsewhere. */
#pragma once
#include "SDL.h"
#include <stddef.h>
int file_dialog(SDL_Window* win, int save, const char* title, const char* filter, const char* default_name, char* out, size_t n);
void volume_window_open(SDL_Window* win, int* volume, int* mute);
void volume_window_refresh(void);
void controls_window_open(SDL_Window* win);
int controls_window_request(int* action, int* what);   /* the window asked for a new key (what 0/1) or button (2) */
void controls_window_capture(int on, const char* prompt);
void controls_window_refresh(void);
