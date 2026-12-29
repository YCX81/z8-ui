/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_backend.h"

/* An 8x8 cyan marker. The controller owns input, focus and scrolling. */
static FxResult paint(void *context, const ZpPaintTarget *target) {
    (void)context;
    const ZpVg *vg = target->vg;
    if (!vg || !vg->vgSetfv || !vg->vgClear) return FX_CAPABILITY;
    ZpRect r = target->viewport;
    if (r.w < 8 || r.h < 8) return FX_BOUNDS;
    const uint32_t cyan[4] = {0, 0x3f800000u, 0x3f800000u, 0x3f800000u};
    vg->vgSetfv(0x1121u, 4, cyan); /* VG_CLEAR_COLOR */
    vg->vgClear(r.x, target->output.height - r.y - 8, 8, 8);
    return FX_OK;
}

const ZpBackend zp_marker = {.paint = paint};
