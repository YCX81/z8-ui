/* SPDX-License-Identifier: GPL-3.0-only
 * Deliberately links neither the camera adapter nor the crosshair. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "z8_focus.h"

enum { NORMAL, OUTSIDE, BAD_RGB, OVERFLOW, EMPTY };
static unsigned calls;

/* The view and source have the same scale in this example. */
static int mark(const ZfView *v, const ZfTarget *t, ZfCanvas *canvas, const void *context) {
    ++calls;
    assert(v->generation == 9 && v->output == ZP_EVF);
    if (t->id == 3) {
        assert(zf_fill(canvas, (ZpRect){100, 65, 5, 3}, 0xffffff));
        return 0; /* A declined target leaves neither commands nor damage. */
    }
    int test = *(const int *)context;
    if (t->id == v->selected_id) {
        if (test == OUTSIDE) return zf_fill(canvas, (ZpRect){50, 50, 2, 2}, 0);
        if (test == BAD_RGB) return zf_fill(canvas, t->head, 0x1000000);
        if (test == OVERFLOW) {
            for (int i = 0; i < ZP_COMMANDS; ++i) zf_fill(canvas, t->head, 0);
            return 1;
        }
        if (test == EMPTY) return 1;
    }
    ZpRect bar = {t->head.x, v->viewport.y + t->head.y, t->head.w, 2};
    return zf_fill(canvas, bar, t->id);
}

int main(void) {
    assert(!zf_fill(NULL, (ZpRect){0}, 0));
    ZpOutput o;
    assert(zp_output_live(&o, 9, ZP_EVF, ZP_PHOTO));
    const ZfTarget t[] = {
        {.id=1, .head={12, 100, 5, 6}},
        {.id=2, .head={30, 150, 6, 7}},
        {.id=3, .head={90, 150, 7, 8}}
    };
    ZfView v = {.selected_id=1, .source_width=1280, .source_height=852, .targets=t, .count=3};
    assert(zp_output_focus(&o, &v));
    int test = NORMAL;
    ZfPlugin plugin = {.mode=ZF_ALL, .draw=mark, .context=&test};
    ZfHistory history = {0};
    ZfDamage damage;
    ZpFrame frame;
    assert(zf_render(&history, &v, &plugin, &frame, &damage));
    assert(calls == 3 && frame.used == 2 && damage.handled == 3 && !damage.clear.w);
    assert(frame.commands[0].rgb == 2 && frame.commands[1].rgb == 1);
    assert(history.bounds.x == 12 && history.bounds.y == 154);
    assert(history.bounds.w == 24 && history.bounds.h == 52);
    ZfHistory saved = history;
    for (test = OUTSIDE; test <= OVERFLOW; ++test) {
        history = saved;
        assert(!zf_render(&history, &v, &plugin, &frame, &damage));
        assert(!history.bounds.w && !frame.used && frame.failed && !damage.handled);
        assert(damage.clear.w == 24 && damage.output == ZP_EVF && damage.generation == 9);
    }
    test = EMPTY;
    assert(zf_render(&history, &v, &plugin, &frame, &damage));
    assert(frame.used == 1 && damage.handled == 2 && history.bounds.x == 30);
    v.bypass = 1;
    calls = 0;
    assert(!zf_render(&history, &v, &plugin, &frame, &damage) && damage.clear.w == 6);
    assert(!calls && !damage.handled && !frame.used);
    v.bypass = 0;
    plugin.draw = NULL;
    assert(!zf_render(&history, &v, &plugin, &frame, &damage));
    assert(!damage.handled && !frame.used && !damage.clear.w);
    puts("custom overlay: per-subject fallback, bounds, overflow and bypass OK");
    return 0;
}
