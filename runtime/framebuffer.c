// SPDX-License-Identifier: GPL-2.0-only
#include "efi64dos.h"
#include "os_api.h"

static OsFramebuffer screen;

void efi64dos_screen_init(OsFramebuffer info) {
    screen = info;
}

uint32_t fb_width(void) { return screen.width; }
uint32_t fb_height(void) { return screen.height; }

static uint32_t native_color(uint32_t rgb) {
    if (!screen.redFirst) return rgb & 0xffffff;
    return ((rgb & 0xff) << 16) | (rgb & 0xff00) | ((rgb >> 16) & 0xff);
}

void fb_pixel(int x, int y, uint32_t rgb) {
    if ((uint32_t)x < screen.width && (uint32_t)y < screen.height)
        screen.pixels[(size_t)y * screen.stride + x] = native_color(rgb);
}

// Clip before forming pointers. Use wide signed endpoints so negative
// origins and large unsigned dimensions cannot wrap around the screen.
static void draw(int x, int y, uint32_t w, uint32_t h,
                 uint32_t color, const uint32_t *source) {
    int64_t left = x < 0 ? 0 : x, top = y < 0 ? 0 : y;
    int64_t right = (int64_t)x + w, bottom = (int64_t)y + h;
    if (right > screen.width) right = screen.width;
    if (bottom > screen.height) bottom = screen.height;
    if (left >= right || top >= bottom) return;

    for (int64_t row = top; row < bottom; ++row) {
        volatile uint32_t *dst = screen.pixels + row * screen.stride + left;
        if (source) {
            const uint32_t *src = source + (size_t)(row - y) * w + (left - x);
            for (int64_t i = left; i < right; ++i) *dst++ = native_color(*src++);
        } else {
            for (int64_t i = left; i < right; ++i) *dst++ = color;
        }
    }
}

void fb_fill_rect(int x, int y, uint32_t w, uint32_t h, uint32_t rgb) {
    draw(x, y, w, h, native_color(rgb), NULL);
}

void fb_clear(uint32_t rgb) {
    fb_fill_rect(0, 0, screen.width, screen.height, rgb);
}

void fb_blit(int x, int y, uint32_t w, uint32_t h, const uint32_t *pixels) {
    if (pixels && (uint64_t)w * h <= SIZE_MAX / sizeof(*pixels))
        draw(x, y, w, h, 0, pixels);
}
