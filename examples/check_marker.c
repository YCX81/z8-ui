/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_backend.h"
#include <assert.h>
#include <stdio.h>

extern const ZpBackend zp_marker;
static unsigned calls;

static void color(uint32_t key, int32_t size, const void *pixels) {
    const uint32_t *c = pixels;
    assert(key == 0x1121u && size == 4 && !c[0] && c[1] == 0x3f800000u);
    assert(c[2] == c[1] && c[3] == c[1] && calls == 0);
    ++calls;
}

static void clear(int32_t x, int32_t y, int32_t w, int32_t h) {
    assert(calls == 1 && x == 10 && y == 460 && w == 8 && h == 8);
    ++calls;
}

int main(void) {
    ZpVg vg = {.vgSetfv = color, .vgClear = clear};
    ZpPaintTarget target = {.vg = &vg, .output = {1, ZP_LCD, 720, 480, {0,0,720,480}},
                            .viewport = {10,12,632,56}, .generation = 1};
    assert(zp_marker.paint(NULL, &target) == FX_OK && calls == 2);
    target.viewport.w = 7;
    assert(zp_marker.paint(NULL, &target) == FX_BOUNDS && calls == 2);
    vg.vgClear = NULL;
    assert(zp_marker.paint(NULL, &target) == FX_CAPABILITY && calls == 2);
    assert(zp_clock_from_ticks(24000, 24000000) == 1);
    assert(zp_refresh_wait(7, UINT32_MAX - 7, 16, 40, 0) == 1);
    assert(zp_refresh_wait(8, UINT32_MAX - 7, 16, 40, 0) == 0);
    assert(zp_refresh_wait(1, 1, 0, 40, 0) == 1);
    assert(zp_refresh_wait(1, 1, UINT32_MAX, 40, 0) == 40);
    assert(zp_refresh_wait(1, 1, UINT32_MAX, 40, 1) == 0);
    uint32_t start = zp_clock_ms();
    assert((int32_t)(zp_clock_ms() - start) >= 0);
    puts("OpenVG marker and refresh timing OK");
}
