/* SPDX-License-Identifier: GPL-3.0-only */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "z8_registry.h"
#include "z8_slate.h"

static unsigned max_bytes, max_commands, max_scene;
static void budget(const ZpFrame *f) {
    unsigned bytes = 0, scene = 1; /* initial clear */
    assert(!f->failed && f->used && f->used <= ZP_COMMANDS);
    for (unsigned i = 0; i < f->used; ++i) {
        const ZpCommand *c = &f->commands[i];
        assert(c->kind == ZP_FILL || c->kind == ZP_TEXT);
        assert(c->box.w == 720 || c->box.x + c->box.w <= 708);
        if (c->kind == ZP_TEXT) {
            assert(c->size && c->size <= 64);
            bytes += 24 + 4 * c->box.w * c->box.h; /* image header and RGBA */
            ++scene;
        } else {
            scene += 2 * c->size + 1; /* upper bound on rounded scanline runs */
        }
    }
    assert(bytes <= 800 * 1024 && scene <= 512);
    if (bytes > max_bytes) max_bytes = bytes;
    if (scene > max_scene) max_scene = scene;
    if (f->used > max_commands) max_commands = f->used;
}

static int page(uint16_t id) { return id == 0x19 || id == 0x88; }

static void events(ZpSession *s, const ZpView *v, ZpFrame *f) {
    const ZpRegistration slate = {.id=4, .scope=ZP_PAGE, .match=page, .plugin=&zp_slate};
    ZpRegistry r;
    assert(zp_registry_init(&r, &slate, 1));
    for (unsigned target = ZP_LCD; target <= ZP_EVF; ++target) {
        ZpOutput o;
        assert(zp_output_menu(&o, 1, target));
        assert(zp_registry_set(&r, target, ZP_BIT(4)));
        ZpTicket ticket = zp_registry_ticket(&r, &o, ZP_PAGE, v);
        ZpEvent ok = {.kind=ZP_OK};
        ZpReply reply = zp_registry_input(&r, &o, ticket, s, v, f, ok);
        assert(reply.kind == ZP_ACTIVATE && reply.id == v->focus);
        const ZpEvent native[] = {{.kind=ZP_DIAL,.steps=-1}, {.kind=ZP_CANCEL}, {.kind=ZP_DOWN}};
        for (unsigned i = 0; i < sizeof native / sizeof native[0]; ++i)
            assert(zp_registry_input(&r, &o, ticket, s, v, f, native[i]).kind == ZP_DEFAULT);
        assert(zp_registry_set(&r, target, 0));
        assert(zp_registry_input(&r, &o, ticket, s, v, f, ok).kind == ZP_CONSUMED);
    }
}

static void photo(void) {
    ZpItem items[129];
    for (unsigned i = 0; i < 129; ++i)
        items[i] = (ZpItem){.id=4000+i, .label=i+1, .flags=ZP_LINK};
    ZpView v = {.page=0x19, .width=720, .height=480, .generation=1,
                .count=129, .items=items};
    ZpSession s;
    ZpFrame f;
    for (unsigned focus = 0; focus < v.count; ++focus) {
        v.first = focus <= 3 ? 0 : focus < 125 ? focus - 3 : 122;
        v.focus = items[focus].id;
        if (focus == 50)
            for (unsigned i = 0; i < 129; ++i) items[i].value = 503;
        assert(zp_open(&s, &zp_slate, &v) && zp_compose(&s, &v, &f, 0));
        assert(f.targets == 7);
        unsigned labels = 0;
        for (unsigned j = 0; j < f.used; ++j)
            if (f.commands[j].kind == ZP_TEXT) {
                uint16_t k = f.commands[j].key;
                assert(k == 500 || k == 503 || (k > v.first && k <= v.first + 7));
                ++labels;
            }
        assert(labels == (focus < 50 ? 8 : 15));
        for (unsigned j = 0; j < 7; ++j)
            assert(zp_target(&f, 100, 101 + 56 * j) == items[v.first+j].id);
        budget(&f);
    }
    events(&s, &v, &f);
    v.first = 0; /* stale viewport cannot take over the page */
    assert(!zp_open(&s, &zp_slate, &v));
    v.focus = items[0].id;
    items[0].flags |= ZP_DISABLED;
    assert(zp_open(&s, &zp_slate, &v) && zp_compose(&s, &v, &f, 0));
    assert(!zp_target(&f, 80, 100) && f.targets == 6);
    assert(zp_input(&s, &v, &f, (ZpEvent){.kind=ZP_OK}).kind == ZP_CONSUMED);
    items[1].label = 0;
    assert(!zp_open(&s, &zp_slate, &v));
}

static void modes(void) {
    ZpItem items[] = {{.id=71,.flags=ZP_CHECKED,.label=1}, {.id=81,.label=2}, {.id=91,.label=3}};
    ZpView v = {.page=0x88, .width=720, .height=480, .generation=3, .count=3,
                .items=items, .focus=81};
    ZpSession s;
    ZpFrame f;
    assert(zp_open(&s, &zp_slate, &v));
    zp_transition(&s, ZP_ENTERING, 10);
    int prev = 130;
    for (unsigned ms = 0; ms <= 150; ++ms) {
        assert(zp_compose(&s, &v, &f, 10 + ms));
        budget(&f);
        int top = f.hits[0].box.y;
        assert(f.targets == 3 && top <= prev && top >= 88);
        if (!ms) assert(top == 130);
        if (ms == 75) assert(top > 88 && top < 109);
        prev = top;
        assert(zp_target(&f, 200, top + 50) == 71);
        assert(zp_target(&f, 200, top + 170) == 81);
        unsigned checked = 0, counter = 0;
        for (unsigned i = 0; i < f.used; ++i) {
            const ZpCommand *c = &f.commands[i];
            if (c->kind == ZP_FILL && c->box.w == 16 && c->box.h == 16) {
                ++checked;
                assert(c->box.y == top + 42); /* dot stays on the committed row */
            }
            if (c->kind == ZP_TEXT && c->key == 501) ++counter;
        }
        assert(checked == 1 && counter == 1);
    }
    assert(prev == 88 && s.position == ZP_ONE && !s.direction);
    events(&s, &v, &f);
    assert(zp_input(&s, &v, &f, (ZpEvent){ZP_PRESS,100,350,0}).kind == ZP_CONSUMED);
    ZpReply tap = zp_input(&s, &v, &f, (ZpEvent){ZP_RELEASE,100,350,0});
    assert(tap.kind == ZP_ACTIVATE && tap.id == 91);
    v.count = 2;
    assert(!zp_open(&s, &zp_slate, &v));
    v.count = 3;
    v.bypass = 1;
    assert(!zp_open(&s, &zp_slate, &v));
    v.bypass = 0;
    v.page = 0x5d5;
    assert(!zp_open(&s, &zp_slate, &v));
}

int main(void) {
    photo();
    modes();
    printf("Slate: both pages, 150 ms entry and input OK (%u commands, %u scene bound, %u bytes)\n",
           max_commands, max_scene, max_bytes);
    return 0;
}
