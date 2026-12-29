/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_output.h"
#include <assert.h>
#include <stdio.h>

static int compose(const ZpView *v, ZpFrame *f, uint16_t position) {
    (void)v; (void)position;
    zp_draw(f, ZP_FILL, (ZpRect){0,0,720,480}, 0, 0, 0, 0);
    zp_hit(f, 1, (ZpRect){0,0,103,480});
    zp_hit(f, 2, (ZpRect){103,0,617,480});
    return 1;
}
static ZpReply input(const ZpView *v, ZpEvent e, uint16_t id) {
    (void)v;
    if (e.kind == ZP_DIAL) return (ZpReply){ZP_MOVE, id, e.steps};
    return (ZpReply){0};
}
static void menu(void) {
    ZpItem items[] = {{.id=1}, {.id=2}};
    ZpView v = {.generation=8, .page=25, .width=720, .height=480,
                .focus=1, .items=items, .count=2};
    ZpPlugin p = {.abi=ZP_ABI, .compose=compose, .event=input};
    ZpSession s;
    ZpFrame f;
    ZpRect r;
    ZpOutput o;
    assert(zp_output_menu(&o, 1, ZP_LCD));
    assert(zp_open(&s, &p, &v) && zp_compose(&s, &v, &f, 0));
    assert(zp_output_fit(&o, &v, &r) && r.w == 1024 && r.h == 682);
    for (int x=0; x<r.w; ++x) {
        ZpEvent e = {ZP_PRESS,x,681,0};
        (void)zp_output_input(&o, 1, &s, &v, &f, e);
        e.kind = ZP_RELEASE;
        ZpReply a = zp_output_input(&o, 1, &s, &v, &f, e);
        assert(a.kind == ZP_ACTIVATE && a.id == (x < 103*r.w/720 ? 1 : 2));
    }
    ZpEvent e = {ZP_PRESS,200,90,0};
    (void)zp_output_input(&o, 1, &s, &v, &f, e);
    assert(s.captured);
    assert(zp_output_input(&o, 1, &s, &v, &f, (ZpEvent){ZP_DRAG,1024,90,0}).kind == ZP_CONSUMED);
    assert(!s.captured);
    o = (ZpOutput){2, ZP_EVF, 1280, 960, {0,0,1280,960}};
    assert(zp_output_fit(&o, &v, &r) && r.w == 1280 && r.h == 853 && r.y == 53);
    assert(zp_output_menu(&o, 2, ZP_EVF));
    assert(zp_output_fit(&o, &v, &r) && r.x == 160 && r.y == 160 && r.w == 960 && r.h == 640);
    assert(zp_output_input(&o, 2, &s, &v, &f, e).kind == ZP_CONSUMED && !s.captured);
    e = (ZpEvent){ZP_DIAL,0,0,1};
    assert(zp_output_input(&o, 1, &s, &v, &f, e).kind == ZP_CONSUMED);
    assert(zp_output_input(&o, 2, &s, &v, &f, e).kind == ZP_MOVE);
    o.viewport.y = -1;
    assert(!zp_output_fit(&o, &v, &r));
}
int main(void) {
    menu();
    puts("LCD/EVF output and input (no overlay linked) OK");
    return 0;
}
