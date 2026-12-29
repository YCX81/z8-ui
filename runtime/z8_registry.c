/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_registry.h"

int zp_registry_init(ZpRegistry *r, const ZpRegistration *table, unsigned count) {
    if (!r) return 0;
    *r = (ZpRegistry){0};
    if (count > ZP_MAX_PLUGINS || (count && !table)) return 0;
    uint32_t available = 0, menus = 0;
    for (unsigned i = 0; i < count; ++i) {
        const ZpRegistration *p = table + i;
        if (!p->id || p->id > ZP_MAX_PLUGINS || (available & ZP_BIT(p->id))) return 0;
        if (p->scope == ZP_OVERLAY) {
            if (!p->overlay || p->plugin || p->page || p->match) return 0;
        } else {
            if ((p->scope != ZP_PAGE && p->scope != ZP_ROW) || (p->page && p->match) ||
                p->overlay || !p->plugin || p->plugin->abi != ZP_ABI) return 0;
            if (p->scope == ZP_ROW && (!p->plugin->compose || p->plugin->event)) return 0;
            menus |= ZP_BIT(p->id);
        }
        available |= ZP_BIT(p->id);
    }
    r->table = table;
    r->count = count;
    r->available = available;
    r->menus = menus;
    r->revision[ZP_LCD] = r->revision[ZP_EVF] = 1;
    return 1;
}

int zp_registry_set(ZpRegistry *r, unsigned target, uint32_t mask) {
    if (!r || target > ZP_EVF || !r->revision[target] || (mask & ~r->available)) return 0;
    /* Changing the preview overlay cannot invalidate a menu gesture. */
    if ((r->enabled[target] ^ mask) & r->menus) {
        if (!++r->revision[target]) ++r->revision[target];
    }
    r->enabled[target] = mask;
    return 1;
}

const ZpRegistration *zp_registry_match(const ZpRegistry *r, unsigned target,
                                         unsigned scope, uint16_t page) {
    if (!r || target > ZP_EVF || scope < ZP_PAGE || scope > ZP_OVERLAY ||
        (scope == ZP_OVERLAY && page)) return NULL;
    const ZpRegistration *found = NULL;
    for (unsigned i = 0; i < r->count; ++i) {
        const ZpRegistration *p = r->table + i;
        if (!(r->enabled[target] & ZP_BIT(p->id))) continue;
        if ((p->scope == ZP_OVERLAY) != (scope == ZP_OVERLAY)) continue;
        if (p->match ? !p->match(page) : p->page != page) continue;
        /* A rebuilt page and a replacement row must never both draw the
         * same list, regardless of registration or callback order. */
        if (found) return NULL;
        found = p;
    }
    return found && found->scope == scope ? found : NULL;
}

ZpTicket zp_registry_ticket(const ZpRegistry *r, const ZpOutput *o, unsigned scope,
                            const ZpView *v) {
    if (!r || !zp_output_valid(o) || !v || !v->generation ||
        (scope != ZP_PAGE && scope != ZP_ROW)) return (ZpTicket){0};
    return (ZpTicket){.owner=r, .epoch=o->epoch, .generation=v->generation,
                      .revision=r->revision[o->target], .target=o->target,
                      .scope=(uint16_t)scope, .page=v->page, .bypass=v->bypass};
}

ZpReply zp_registry_input(const ZpRegistry *r, const ZpOutput *o, ZpTicket t,
                          ZpSession *s, const ZpView *v, const ZpFrame *f, ZpEvent e) {
    const ZpReply stop = {ZP_CONSUMED, 0, 0}, pass = {ZP_DEFAULT, 0, 0};
    if (!r || t.owner != r || !zp_output_valid(o) || !v || t.target != o->target ||
        t.epoch != o->epoch || t.revision != r->revision[t.target] ||
        t.page != v->page || t.generation != v->generation || t.bypass != v->bypass ||
        !zp_external_event(e.kind)) return stop;
    if (t.scope == ZP_ROW) return pass;
    if (t.scope != ZP_PAGE) return stop;
    const ZpRegistration *p = v->bypass ? NULL : zp_registry_match(r, t.target, ZP_PAGE, t.page);
    if (!p || !s || s->plugin != p->plugin || !s->active || s->failed ||
        s->generation != t.generation || s->page != t.page) {
        /* Native input never received a press captured by a former owner. */
        if (s && s->captured && e.kind >= ZP_DRAG && e.kind <= ZP_ABORT) {
            if (e.kind != ZP_DRAG) s->captured = 0;
            return stop;
        }
        return pass;
    }
    return zp_output_input(o, t.epoch, s, v, f, e);
}
