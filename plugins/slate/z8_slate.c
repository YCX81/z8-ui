/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_slate.h"

enum { PHOTO = 0x19, FOCUS_MODE = 0x88, TITLE = 500, POSITION = 501, VISIBLE = 7 };
enum {
    NIGHT = 0x0b121c, PANEL = 0x182839, LINE = 0x2b4054, SELECTED = 0x134455,
    SNOW = 0xf1f7fc, CLOUD = 0xd6e2ee, MUTED = 0x8699ac, AQUA = 0x45e8d1,
    BLUE = 0x54aaff
};

static int accepts(const ZpView *v) {
    if (!v || v->bypass || v->width != 720 || v->height != 480 ||
        !v->items || !v->count || !v->focus || v->first >= v->count) return 0;
    if (v->page == FOCUS_MODE) {
        if (v->count != 3 || v->first) return 0;
    } else if (v->page != PHOTO) return 0;
    const ZpItem *focus = zp_item(v, v->focus);
    if (!focus) return 0;
    unsigned index = (unsigned)(focus - v->items);
    if (index < v->first || index - v->first >= VISIBLE) return 0;
    for (unsigned i = 0; i < v->count; ++i)
        if (!v->items[i].label) return 0;
    return 1;
}

static void fill(ZpFrame *f, int x, int y, int w, int h, int radius, uint32_t rgb) {
    zp_draw(f, ZP_FILL, (ZpRect){x, y, w, h}, rgb, 0, radius, 0);
}

static void text(ZpFrame *f, int x, int mid, int w, int size, uint16_t key,
                 uint32_t ink, int align) {
    zp_draw(f, ZP_TEXT, (ZpRect){x, mid - size / 2 - 4, w, size + 8}, ink, key, size, align);
}

/* Draw a small viewfinder mark from rectangles. No icon atlas is required. */
static void header(const ZpView *v, ZpFrame *f) {
    fill(f, 0, 0, 720, 480, 0, NIGHT);
    fill(f, 0, 0, 720, 64, 0, PANEL);
    for (unsigned i = 0; i < 4; ++i) {
        int x = i & 1 ? 63 : 31, y = i & 2 ? 45 : 16;
        uint32_t c = i & 1 ? AQUA : BLUE;
        fill(f, x - (i & 1 ? 8 : 0), y, 11, 3, 0, c);
        fill(f, x, y - (i & 2 ? 8 : 0), 3, 11, 0, c);
    }
    fill(f, 44, 28, 9, 9, 4, SNOW);
    text(f, 88, 32, 420, 32, TITLE, SNOW, ZP_LEFT_ALIGN);
    if (v->page == FOCUS_MODE) {
        text(f, 526, 32, 152, 26, POSITION, AQUA, ZP_RIGHT_ALIGN);
    } else {
        unsigned index = (unsigned)(zp_item(v, v->focus) - v->items);
        int offset = v->count > 1 ? (int)(index * 124 / (v->count - 1)) : 0;
        fill(f, 546, 30, 136, 4, 2, LINE);
        fill(f, 546, 30, offset + 6, 4, 2, BLUE);
        fill(f, 546 + offset, 26, 12, 12, 6, AQUA);
    }
}

static void photo(const ZpView *v, ZpFrame *f) {
    for (unsigned i = 0; i < VISIBLE && v->first + i < v->count; ++i) {
        const ZpItem *it = &v->items[v->first + i];
        int y = 74 + (int)i * 56;
        int selected = it->id == v->focus;
        uint32_t ink = it->flags & ZP_DISABLED ? MUTED : selected ? SNOW : CLOUD;
        uint32_t accent = it->flags & ZP_DISABLED ? MUTED : AQUA;
        if (selected) {
            fill(f, 18, y, 674, 54, 8, SELECTED);
            fill(f, 18, y + 7, 5, 40, 2, accent);
        } else {
            fill(f, 42, y + 54, 632, 1, 0, LINE);
        }
        text(f, 42, y + 27, it->value ? 470 : 586, 30, it->label, ink, ZP_LEFT_ALIGN);
        if (it->value)
            text(f, 520, y + 27, 112, 26, it->value, accent, ZP_RIGHT_ALIGN);
        if (it->flags & ZP_LINK) {
            for (int j = -3; j <= 3; ++j)
                fill(f, 665 - (j < 0 ? -j : j) * 2, y + 26 + j * 2,
                     5, 3, 0, selected ? accent : MUTED);
        }
        if (!(it->flags & ZP_DISABLED)) zp_hit(f, it->id, (ZpRect){18, y, 674, 54});
    }
}

/* The moving highlight follows the cursor. The radio dot stays with the
 * committed setting until the camera confirms a change. */
static void choices(const ZpView *v, ZpFrame *f, uint16_t progress) {
    int rise = 42 * (ZP_ONE - progress) / ZP_ONE;
    for (int i = 0; i < 3; ++i) {
        const ZpItem *it = &v->items[i];
        int y = 88 + i * 120 + rise;
        int active = it->id == v->focus, disabled = it->flags & ZP_DISABLED;
        int checked = it->flags & ZP_CHECKED;
        uint32_t bg = active ? (disabled ? MUTED : AQUA) : PANEL;
        uint32_t fg = active ? NIGHT : disabled ? MUTED : SNOW;
        uint32_t dot = active ? NIGHT : checked ? AQUA : MUTED;
        fill(f, 26, y, 656, 100, 14, bg);
        fill(f, 56, y + 34, 32, 32, 16, dot);
        fill(f, 59, y + 37, 26, 26, 13, bg);
        if (checked) fill(f, 64, y + 42, 16, 16, 8, dot);
        text(f, 116, y + 50, 526, 36, it->label, fg, ZP_LEFT_ALIGN);
        if (!disabled) zp_hit(f, it->id, (ZpRect){26, y, 656, 100});
    }
}

static int compose(const ZpView *v, ZpFrame *f, uint16_t progress) {
    if (!accepts(v)) return 0;
    header(v, f);
    if (v->page == PHOTO) photo(v, f);
    else choices(v, f, progress);
    return !f->failed;
}

static uint16_t ease(uint16_t t) {
    /* Fixed-point quadratic ease-out. */
    uint32_t left = ZP_ONE - t;
    return ZP_ONE - (left * left + ZP_ONE - 1) / ZP_ONE;
}

static ZpReply event(const ZpView *v, ZpEvent e, uint16_t id) {
    if (e.kind == ZP_OK || e.kind == ZP_TAP) {
        const ZpItem *it = zp_item(v, id);
        if (it && !(it->flags & ZP_DISABLED)) return (ZpReply){ZP_ACTIVATE, id, 0};
        return (ZpReply){ZP_CONSUMED, 0, 0};
    }
    return (ZpReply){ZP_DEFAULT, 0, 0};
}

const ZpPlugin zp_slate = {
    .abi = ZP_ABI, .accept = accepts, .compose = compose, .event = event,
    .ease = ease, .duration_ms = 150
};
