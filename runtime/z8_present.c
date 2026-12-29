/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_present.h"

const ZpItem *zp_item(const ZpView *v, uint16_t id) {
    if (v && id && v->items)
        for (unsigned i = 0; i < v->count; ++i)
            if (v->items[i].id == id) return v->items + i;
    return NULL;
}

static int current(const ZpSession *s, const ZpView *v) {
    return s && s->active && !s->failed && v && !v->bypass &&
           s->generation == v->generation && s->page == v->page;
}

uint32_t zp_color(const ZpSession *s, const ZpView *v, uint16_t id, unsigned role, uint32_t original) {
    if (!current(s, v) || !s->plugin->color) return original;
    const ZpItem *item = zp_item(v, id);
    uint32_t rgb = original;
    if (item && s->plugin->color(v, item, role, &rgb) && rgb <= 0xffffffu) return rgb;
    return original;
}

void zp_close(ZpSession *s) {
    if (s) *s = (ZpSession){0};
}

int zp_open(ZpSession *s, const ZpPlugin *p, const ZpView *v) {
    if (!s) return 0;
    zp_close(s);
    if (!v || v->bypass || !p || p->abi != ZP_ABI || !v->generation ||
        !v->width || !v->height || v->width > 4096 || v->height > 4096 ||
        v->count > 256 || (v->count && !v->items)) return 0;
    for (unsigned i = 0; i < v->count; ++i)
        if (zp_item(v, v->items[i].id) != &v->items[i]) return 0;
    if (v->focus && !zp_item(v, v->focus)) return 0;
    if (p->accept && !p->accept(v)) return 0;
    s->plugin = p;
    s->active = 1;
    s->page = v->page;
    s->generation = v->generation;
    s->position = ZP_ONE;
    return 1;
}

static void advance(ZpSession *s, uint32_t now) {
    if (!s->direction) return;
    uint32_t ms = now - s->start_ms; /* unsigned tick wrap */
    uint32_t duration = s->plugin->duration_ms;
    uint32_t distance = ms >= duration ? ZP_ONE : (ms * ZP_ONE) / duration;
    if (s->direction == ZP_ENTERING) {
        s->position = s->origin + distance;
        if (s->position < ZP_ONE) return;
        s->position = ZP_ONE;
    } else {
        s->position = distance >= s->origin ? 0 : s->origin - distance;
        if (s->position) return;
    }
    s->direction = ZP_IDLE;
}

void zp_transition(ZpSession *s, int direction, uint32_t now) {
    if (!s || !s->active || s->failed ||
        (direction != ZP_ENTERING && direction != ZP_LEAVING)) return;
    int moving = s->direction != ZP_IDLE;
    advance(s, now);
    if (!moving && direction == ZP_ENTERING) s->position = 0;
    s->origin = s->position;
    s->start_ms = now;
    s->direction = (uint8_t)direction;
    advance(s, now);
}

static int fits(const ZpFrame *f, ZpRect r) {
    return r.w > 0 && r.h > 0 && r.x >= 0 && r.y >= 0 &&
           r.x + r.w <= f->width && r.y + r.h <= f->height;
}

void zp_draw(ZpFrame *f, int kind, ZpRect r, uint32_t rgb, uint16_t key, int size, int align) {
    if (f->used >= ZP_COMMANDS || kind < ZP_FILL || kind > ZP_WIDGET ||
        align < 0 || align > ZP_RIGHT_ALIGN || size < 0 || size > 255 ||
        (kind != ZP_FILL && !key) || !fits(f, r)) {
        f->failed = 1;
        return;
    }
    f->commands[f->used++] = (ZpCommand){r, rgb, key, (uint8_t)kind, (uint8_t)size, (uint8_t)align};
}

void zp_hit(ZpFrame *f, uint16_t id, ZpRect r) {
    if (f->targets >= ZP_HITS || !id || !fits(f, r)) {
        f->failed = 1;
        return;
    }
    f->hits[f->targets++] = (ZpHit){r, id};
}

uint16_t zp_target(const ZpFrame *f, int x, int y) {
    if (!f || f->failed || f->targets > ZP_HITS) return 0;
    for (unsigned i = f->targets; i; --i) {
        ZpHit hit = f->hits[i - 1];
        ZpRect r = hit.box;
        if (x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) return hit.id;
    }
    return 0;
}

void zp_fallback(ZpSession *s) {
    if (!s) return;
    s->failed = 1;
    s->custom = s->direction = 0; /* drain captured pointer until release */
}

static int fail(ZpSession *s) {
    zp_fallback(s);
    return 0;
}

uint16_t zp_progress(ZpSession *s, const ZpView *v, uint32_t now) {
    if (!current(s, v)) return ZP_ONE;
    advance(s, now);
    uint16_t t = s->plugin->ease ? s->plugin->ease(s->position) : s->position;
    if (t <= ZP_ONE) return t;
    zp_fallback(s);
    return ZP_ONE;
}

int zp_compose(ZpSession *s, const ZpView *v, ZpFrame *f, uint32_t now) {
    if (!f) return 0;
    f->used = f->targets = f->failed = 0;
    f->generation = 0;
    if (!current(s, v)) return 0;
    if (!++s->revision) ++s->revision;
    f->revision = s->revision;
    f->width = v->width;
    f->height = v->height;
    f->generation = v->generation;
    uint16_t progress = zp_progress(s, v, now);
    if (s->failed || !s->plugin->compose) return 0;
    int ok = s->plugin->compose(v, f, progress);
    if (f->used > ZP_COMMANDS || f->targets > ZP_HITS || f->width != v->width ||
        f->height != v->height || f->generation != s->generation || f->revision != s->revision) ok = 0;
    for (unsigned i = 0; ok && i < f->targets; ++i)
        ok = fits(f, f->hits[i].box) && zp_item(v, f->hits[i].id);
    for (unsigned i = 0; ok && i < f->used; ++i) {
        const ZpCommand *c = &f->commands[i];
        ok = fits(f, c->box) && c->rgb <= 0xffffffu && c->kind >= ZP_FILL &&
             c->kind <= ZP_WIDGET && c->align <= ZP_RIGHT_ALIGN &&
             (c->kind == ZP_FILL || c->key) && (c->kind != ZP_WIDGET || zp_item(v, c->key));
    }
    if (!ok || f->failed || !f->used) {
        f->used = f->targets = 0;
        return fail(s);
    }
    s->custom = 1;
    return 1;
}

int zp_paint(ZpSession *s, const ZpView *v, const ZpFrame *f, const ZpPainter *p) {
    if (!current(s, v) || !s->custom || !f || f->generation != s->generation || f->revision != s->revision) return 0;
    if (!p || !p->supports || !p->emit || f->failed || !f->used || f->used > ZP_COMMANDS)
        return fail(s);
    for (unsigned i = 0; i < f->used; ++i)
        if (!p->supports(p->host, &f->commands[i])) return fail(s);
    for (unsigned i = 0; i < f->used; ++i)
        if (!p->emit(p->host, &f->commands[i])) return fail(s);
    return 1;
}

ZpReply zp_input(ZpSession *s, const ZpView *v, const ZpFrame *f, ZpEvent e) {
    const ZpReply pass = {ZP_DEFAULT, 0, 0}, stop = {ZP_CONSUMED, 0, 0};
    if (!current(s, v)) {
        if (s && s->captured && e.kind >= ZP_DRAG && e.kind <= ZP_ABORT) {
            if (e.kind != ZP_DRAG) s->captured = 0;
            return stop;
        }
        return pass;
    }
    uint16_t id = v->focus;
    int pointer = e.kind >= ZP_PRESS && e.kind <= ZP_RELEASE;
    if (e.kind == ZP_ABORT && !s->captured) return s->custom ? stop : pass;
    if (e.kind == ZP_ABORT && s->captured) {
        s->captured = 0;
        if (s->plugin->event) (void)s->plugin->event(v, e, s->capture);
        return stop;
    }
    /* With native geometry, a plugin may claim the entire raw gesture at
     * PRESS. Leave subsequent events alone if native code owns the press. */
    if (!s->custom && pointer && e.kind != ZP_PRESS && !s->captured) return pass;
    if (pointer && s->custom) {
        if (!f || f->generation != s->generation || f->revision != s->revision) {
            s->captured = 0;
            return stop;
        }
        id = zp_target(f, e.x, e.y);
        if (e.kind == ZP_PRESS) {
            s->down_x = e.x; s->last_y = s->down_y = e.y;
            s->capture = id; s->captured = 1; s->dragging = 0;
        } else {
            if (!s->captured) return stop;
            int dx = e.x - s->down_x, dy = e.y - s->down_y;
            if (dx > 8 || dx < -8 || dy > 8 || dy < -8) s->dragging = 1;
            if (e.kind == ZP_DRAG) {
                if (!s->dragging) return stop;
                int delta = s->last_y - e.y;
                e.steps = delta > INT16_MAX ? INT16_MAX : delta < INT16_MIN ? INT16_MIN : delta;
                s->last_y = e.y;
            } else {
                s->captured = 0;
                if (!s->dragging && id && id == s->capture) e.kind = ZP_TAP;
            }
            id = s->capture;
        }
    }
    if (pointer && !s->custom && e.kind != ZP_PRESS) id = s->capture;
    const ZpItem *item = zp_item(v, id);
    if (e.kind == ZP_TAP && (!item || (item->flags & ZP_DISABLED))) return stop;
    ZpReply r = s->plugin->event ? s->plugin->event(v, e, id) : pass;
    if (!s->custom && pointer) {
        if (e.kind == ZP_PRESS) {
            s->captured = r.kind != ZP_DEFAULT;
            s->capture = id;
        } else {
            if (e.kind == ZP_RELEASE) s->captured = 0;
            if (r.kind == ZP_DEFAULT) return stop;
        }
    }
    if (s->custom && pointer && r.kind == ZP_DEFAULT)
        r = e.kind == ZP_TAP ? (ZpReply){ZP_ACTIVATE, id, 0} : stop;
    if (r.kind > ZP_SCROLL) return stop;
    if (r.kind == ZP_ACTIVATE || r.kind == ZP_ADJUST) {
        item = zp_item(v, r.id);
        if (!item || (item->flags & ZP_DISABLED)) return stop;
    }
    return r;
}
