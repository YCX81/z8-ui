/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_focus.h"

_Static_assert(ZF_TARGETS <= 32, "target mask");

struct ZfCanvas {
    ZpFrame *frame;
    ZpRect viewport, bounds;
};

int zp_output_focus(const ZpOutput *o, ZfView *v) {
    if (!v) return 0;
    v->generation = 0;
    if (!zp_output_valid(o)) return 0;
    v->generation = o->epoch;
    v->output = o->target;
    v->width = o->width;
    v->height = o->height;
    v->viewport = o->viewport;
    return 1;
}

static int min_i(int x, int y) { return x < y ? x : y; }
static int max_i(int x, int y) { return x > y ? x : y; }
static int present(ZpRect b) { return b.w > 0 && b.h > 0; }

static void cover(ZpRect *bounds, ZpRect b) {
    if (!present(*bounds)) {
        *bounds = b;
        return;
    }
    int right = max_i(bounds->x + bounds->w, b.x + b.w);
    int bottom = max_i(bounds->y + bounds->h, b.y + b.h);
    int left = min_i(bounds->x, b.x);
    int top = min_i(bounds->y, b.y);
    *bounds = (ZpRect){(int16_t)left, (int16_t)top, (int16_t)(right-left), (int16_t)(bottom-top)};
}

int zf_fill(ZfCanvas *canvas, ZpRect r, uint32_t rgb) {
    if (!canvas) return 0;
    ZpRect vp = canvas->viewport;
    ZpFrame *f = canvas->frame;
    if (rgb > 0xffffffu || r.x < vp.x || r.y < vp.y ||
        r.x + r.w > vp.x + vp.w || r.y + r.h > vp.y + vp.h) {
        f->failed = 1;
        return 0;
    }
    if (f->failed) return 0;
    zp_draw(f, ZP_FILL, r, rgb, 0, 0, 0);
    if (f->failed) return 0;
    cover(&canvas->bounds, r);
    return 1;
}

int zf_render(ZfHistory *history, const ZfView *v, const ZfPlugin *p,
              ZpFrame *out, ZfDamage *damage) {
    if (!history || !out || !damage) return 0;
    *damage = (ZfDamage){.clear=history->bounds, .generation=history->generation,
                         .output=history->output, .width=history->width, .height=history->height};
    *history = (ZfHistory){0};
    out->used = out->targets = out->failed = 0;
    out->generation = out->revision = 0;
    out->width = out->height = 0;
    if (!v || v->bypass || !p || !p->draw || p->mode == ZF_NATIVE || p->mode > ZF_ALL ||
        !v->source_width || !v->source_height || !v->targets || !v->count ||
        v->count > ZF_TARGETS) return 0;
    ZpOutput output = {v->generation, v->output, v->width, v->height, v->viewport};
    if (!zp_output_valid(&output)) return 0;
    for (unsigned i = 0; i < v->count; ++i) {
        if (!v->targets[i].id) return 0;
        for (unsigned j = 0; j < i; ++j)
            if (v->targets[i].id == v->targets[j].id) return 0;
    }
    out->generation = v->generation;
    out->revision = v->frame_id;
    out->width = v->width;
    out->height = v->height;
    ZpRect bounds = {0};
    /* Paint the selected subject last so overlapping boxes keep its color. */
    for (int selected = p->mode == ZF_SELECTED; selected <= 1; ++selected) {
        for (unsigned i = 0; i < v->count; ++i) {
            const ZfTarget *t = v->targets+i;
            if ((t->id == v->selected_id) != selected) continue;
            ZfCanvas canvas = {.frame=out, .viewport=v->viewport};
            uint16_t start = out->used;
            int accept = p->draw(v, t, &canvas, p->context);
            if (out->failed) {
                out->used = 0;
                damage->handled = 0;
                return 0;
            }
            if (!accept || out->used == start) {
                out->used = start;
                continue;
            }
            cover(&bounds, canvas.bounds);
            damage->handled |= UINT32_C(1) << i;
        }
    }
    if (!out->used) return 0;
    *history = (ZfHistory){bounds, v->output, v->width, v->height, v->generation};
    return 1;
}
