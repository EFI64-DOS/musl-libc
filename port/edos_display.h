// SPDX-License-Identifier: MIT
#pragma once
#include <os_api.h>

// One foreground surface per process. XRGB8888 storage must remain valid
// until the next present or close. Pitch is in bytes.
typedef struct {
    int active, windowed, width, height, x, y;
    unsigned buttons;
} EdosDisplay;
int edos_display_open(EdosDisplay *d,int width,int height);
int edos_display_present(EdosDisplay *d,const char *title,const void *pixels,int pitch);
int edos_display_poll(EdosDisplay *d,OsWindowEvent *event);
void edos_display_close(EdosDisplay *d);
