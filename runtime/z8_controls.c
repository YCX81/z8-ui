/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_controls.h"

ZpReply zp_menu_control(const ZpRegistry *r, const ZpOutput *o, ZpTicket t,
                        ZpSession *s, const ZpView *v, const ZpFrame *f, unsigned code) {
    ZpEvent e = {0};
    switch (code) {
    case 0x283: e.kind = ZP_UP; break;
    case 0x284: e.kind = ZP_DOWN; break;
    case 0x285: e.kind = ZP_LEFT; break;
    case 0x286: e.kind = ZP_RIGHT; break;
    case 0x28b: e.kind = ZP_OK; break;
    case 0x29d: case 0x29e:
        e.kind = ZP_REAR_DIAL;
        e.steps = code == 0x29d ? -1 : 1;
        break;
    case 0x29f: case 0x2a0:
        e.kind = ZP_FRONT_DIAL;
        e.steps = code == 0x29f ? -1 : 1;
        break;
    default: return (ZpReply){ZP_DEFAULT,0,0};
    }
    return zp_registry_input(r, o, t, s, v, f, e);
}

static int same(ZpTicket a, ZpTicket b) {
    return a.owner && a.owner == b.owner && a.epoch == b.epoch && a.target == b.target &&
           a.scope == b.scope && a.generation == b.generation && a.revision == b.revision &&
           a.page == b.page && a.bypass == b.bypass;
}

ZpReply zp_menu_touch(ZpTouch *touch, const ZpRegistry *r, const ZpOutput *o, ZpTicket t,
                      ZpSession *s, const ZpView *v, const ZpFrame *f, ZpEvent e) {
    const ZpReply stop = {ZP_CONSUMED,0,0};
    if (!touch || e.kind < ZP_PRESS || e.kind > ZP_ABORT || t.target != ZP_LCD)
        return stop;
    if (!same(t, zp_registry_ticket(r, o, t.scope, v))) return stop;
    if (e.kind == ZP_PRESS) {
        if (touch->down && same(t, touch->start)) return stop;
        touch->start = t;
        touch->down = 1;
    } else {
        /* A freshly stamped release must never activate a replacement page. */
        if (!touch->down || !same(t, touch->start)) return stop;
        if (e.kind != ZP_DRAG) touch->down = 0;
    }
    return zp_registry_input(r, o, t, s, v, f, e);
}
