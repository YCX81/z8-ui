/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_output.h"

int zp_output_valid(const ZpOutput *o) {
    if (!o || !o->epoch || o->target > ZP_EVF || o->width > 4096 || o->height > 4096) return 0;
    ZpRect r = o->viewport;
    return r.x >= 0 && r.y >= 0 && r.w > 0 && r.h > 0 &&
           r.x + r.w <= o->width && r.y + r.h <= o->height;
}

int zp_output_menu(ZpOutput *o, uint32_t epoch, unsigned target) {
    if (!o) return 0;
    *o = (ZpOutput){0};
    if (!epoch || target > ZP_EVF) return 0;
    *o = target == ZP_LCD
        ? (ZpOutput){epoch, target, 1024, 682, {0,0,1024,682}}
        : (ZpOutput){epoch, target, 1280, 960, {160,160,960,640}};
    return 1;
}

int zp_output_fit(const ZpOutput *o, const ZpView *v, ZpRect *out) {
    if (!out || !zp_output_valid(o) || !v || !v->width || !v->height ||
        v->width > 4096 || v->height > 4096) return 0;
    ZpRect r = o->viewport;
    int w = r.w, h = r.h;
    /* Native 3:2 panels round a boundary to an even pixel. Keep the last
     * column touchable when the discrepancy is at most one pixel. */
    int delta = w * v->height - h * v->width;
    if (delta >= -(int)v->width && delta <= v->height) {
        *out = r;
        return 1;
    }
    if (w * v->height > h * v->width)
        w = (h * v->width + v->height / 2) / v->height;
    else
        h = (w * v->height + v->width / 2) / v->width;
    if (!w || !h) return 0;
    *out = (ZpRect){r.x + (r.w - w) / 2, r.y + (r.h - h) / 2, w, h};
    return 1;
}

ZpReply zp_output_input(const ZpOutput *o, uint32_t epoch, ZpSession *s,
                        const ZpView *v, const ZpFrame *f, ZpEvent e) {
    ZpReply stop = {ZP_CONSUMED, 0, 0};
    if (!zp_output_valid(o) || epoch != o->epoch || !zp_external_event(e.kind))
        return stop;
    if (e.kind >= ZP_PRESS && e.kind <= ZP_RELEASE) {
        ZpRect r;
        if (o->target != ZP_LCD || !zp_output_fit(o, v, &r)) return stop;
        int x = e.x - r.x, y = e.y - r.y;
        if (x < 0 || x >= r.w || y < 0 || y >= r.h) {
            if (s && s->captured) (void)zp_input(s, v, f, (ZpEvent){.kind=ZP_ABORT});
            return stop;
        }
        /* VG maps each edge with floor(logical * extent / logical_size).
         * Invert these half-open spans exactly, including fractional scales. */
        e.x = ((x + 1) * v->width - 1) / r.w;
        e.y = ((y + 1) * v->height - 1) / r.h;
    }
    return zp_input(s, v, f, e);
}

int zp_output_live(ZpOutput *o, uint32_t epoch, unsigned target, unsigned aspect) {
    if (!o) return 0;
    *o = (ZpOutput){0};
    if (!epoch || target > ZP_EVF || aspect > ZP_WIDE) return 0;
    int evf = target == ZP_EVF;
    int w = evf ? 1280 : 1024;
    int y = aspect == ZP_WIDE ? (evf ? 120 : 54) : (evf ? 54 : 0);
    int h = aspect == ZP_WIDE ? (evf ? 720 : 576) : (evf ? 852 : 682);
    *o = (ZpOutput){epoch, target, w, evf ? 960 : 682, {0, y, w, h}};
    return 1;
}
