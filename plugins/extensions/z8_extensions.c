/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_extensions.h"

static int accepts(const ZpView *v) {
    return v && !v->bypass && v->page == 0x05d5 && v->count == 1 &&
           v->items && v->items[0].id && v->items[0].label &&
           (!v->focus || v->focus == v->items[0].id) &&
           v->width == 632 && v->height == 56;
}

static int compose(const ZpView *v, ZpFrame *frame, uint16_t progress) {
    (void)progress;
    if (!accepts(v)) return 0;
    int selected = v->focus != 0;
    int disabled = v->items[0].flags & ZP_DISABLED;
    uint32_t paper = selected ? 0xffd629 : 0x212225;
    uint32_t ink = selected ? (disabled ? 0x666348 : 0x101113)
                            : (disabled ? 0x929397 : 0xffffff);
    zp_draw(frame, ZP_FILL, (ZpRect){0, 0, 632, 56}, paper, 0, 0, 0);
    zp_draw(frame, ZP_TEXT, (ZpRect){9, 7, 614, 42}, ink,
            v->items[0].label, 32, ZP_LEFT_ALIGN);
    return 1;
}

const ZpPlugin zp_extensions_row = {
    .abi = ZP_ABI, .accept = accepts, .compose = compose
};
