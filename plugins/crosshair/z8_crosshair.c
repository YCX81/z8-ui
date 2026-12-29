/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_crosshair.h"

const ZfCrosshair zf_crosshair_defaults = {
    .style = {.idle_rgb = 0xffff00u, .locked_rgb = 0x0000ffu,
              .border = 3, .stroke = 2, .animal_margin_pct = 0, .margin_16ths = 3,
              .cross_rgb = 0xffffffu}
};

_Static_assert(ZF_TARGETS * 6 <= ZP_COMMANDS, "focus frame budget");

static int min_i(int x, int y) { return x < y ? x : y; }
static int max_i(int x, int y) { return x > y ? x : y; }
static int present(ZpRect b) { return b.w > 0 && b.h > 0; }

/* Map edges independently, including partially off-screen subjects. The input
 * edges are sums of two int16_t values, output extents never exceed 4096. */
static int project(int p, int src, int extent, int origin) {
    int v = p * extent;
    return origin + (v < 0 ? v - src/2 : v + src/2) / src;
}

typedef struct { int start, end; } Axis;

static int axis(Axis *a, int pos, int length, int src, int origin, int extent,
                int padding, int vertical, int minimum) {
    if (pos >= src || pos + length <= 0 || extent < minimum) return 0;
    int lo = project(pos, src, extent, origin);
    int hi = project(pos + length, src, extent, origin);
    int pad = (int)(((int64_t)(hi-lo) * padding + 800) / 1600);
    int limit = origin + extent;
    lo = max_i(origin, lo - (vertical ? 2 : 1) * pad);
    hi = min_i(limit, hi + pad);
    if (hi - lo < minimum) {
        lo = min_i(limit - minimum, max_i(origin, (lo + hi - minimum)/2));
        hi = lo + minimum;
    }
    *a = (Axis){lo, hi};
    return 1;
}

static void strip(ZfCanvas *f, int x, int y, int w, int h, uint32_t rgb) {
    ZpRect box = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h};
    zf_fill(f, box, rgb);
}

static int draw_target(const ZfView *v, const ZfTarget *t, ZfCanvas *f,
                       const void *context) {
    const ZfCrosshair *p = context ? context : &zf_crosshair_defaults;
    if (t->species > ZF_ANIMAL || t->state > ZF_LOCKED) return 0;
    ZfStyle s = p->style;
    if (p->style_for && !p->style_for(v, t, &s, p->context)) return 0;
    if (!s.border || s.border > 32 || s.stroke > 32 || s.animal_margin_pct > 100 ||
        s.margin_16ths > 16 || s.idle_rgb > 0xffffffu || s.locked_rgb > 0xffffffu ||
        s.cross_rgb > 0xffffffu) return 0;
    int body = !present(t->face) && !present(t->head);
    ZpRect box = body ? t->body : present(t->face) ? t->face : t->head;
    if (!present(box)) return 0;
    ZpRect eye = t->eye;
    int paired = !body && t->id == v->selected_id && present(eye) &&
                 ((!t->eye_id && !t->eye_frame) ||
                  (t->eye_id == t->id && t->eye_frame == v->frame_id));
    int padding = body ? 0 : s.margin_16ths * (paired && t->species == ZF_ANIMAL && s.stroke
                                             ? s.animal_margin_pct : 100);
    int border = s.border, stroke = s.stroke;
    int minimum = max_i(12, 2*border + 2);
    ZpRect vp = v->viewport;
    Axis x, y;
    if (!axis(&x, box.x, box.w, v->source_width, vp.x, vp.w, padding, 0, minimum) ||
        !axis(&y, box.y, box.h, v->source_height, vp.y, vp.h, padding, 1, minimum)) return 0;

    int cx = 0, cy = 0;
    int cross = paired && stroke;
    if (cross) {
        /* A clipped eye is never moved to make the cross fit. */
        cx = (project(eye.x, v->source_width, vp.w, vp.x) +
              project(eye.x + eye.w, v->source_width, vp.w, vp.x))/2;
        cy = (project(eye.y, v->source_height, vp.h, vp.y) +
              project(eye.y + eye.h, v->source_height, vp.h, vp.y))/2;
        int before = border + stroke/2, after = border + stroke - stroke/2;
        cross = cx-before >= vp.x && cy-before >= vp.y &&
                cx+after <= vp.x+vp.w && cy+after <= vp.y+vp.h;
        if (cross) {
            x.start = min_i(x.start, cx-before);
            y.start = min_i(y.start, cy-before);
            x.end = max_i(x.end, cx+after);
            y.end = max_i(y.end, cy+after);
        }
    }
    uint32_t rgb = t->state == ZF_LOCKED ? s.locked_rgb : s.idle_rgb;
    int w = x.end-x.start, h = y.end-y.start;
    strip(f, x.start, y.start, w, border, rgb);
    strip(f, x.start, y.start, border, h, rgb);
    strip(f, x.end-border, y.start, border, h, rgb);
    strip(f, x.start, y.end-border, w, border, rgb);
    if (cross) {
        strip(f, x.start+border, cy-stroke/2, w-2*border, stroke, s.cross_rgb);
        strip(f, cx-stroke/2, y.start+border, stroke, h-2*border, s.cross_rgb);
    }
    return 1;
}

const ZfPlugin zf_crosshair = {
    .mode = ZF_ALL,
    .draw = draw_target
};
