#ifndef BEST_MODS_ACCESS_CONTROLS_H
#define BEST_MODS_ACCESS_CONTROLS_H

#include <stdbool.h>
#include <stdint.h>
#include <windows.h>

void bm_access_initialize(uintptr_t image);
void bm_access_frame(HWND window, WNDPROC original, uintptr_t survivor, bool on_foot);
bool bm_access_message(HWND window, UINT message, WPARAM key, LPARAM details);
int bm_access_state(bool sprint);
void bm_access_toggle(bool sprint);

#endif
