/* SPDX-License-Identifier: GPL-3.0-only */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "z8_registry.h"
#include "z8_extensions.h"
#include "z8_crosshair.h"

enum { MENU = 1, ROWS, MARKS, PHOTO = 0x19, CHOICE = 0x88, EXT = 0x5d5 };

static unsigned calls;
static int pages(uint16_t page) {
    return page == PHOTO || page == CHOICE;
}
static int compose(const ZpView *v, ZpFrame *f, uint16_t pos) {
    (void)pos;
    zp_draw(f, ZP_FILL, (ZpRect){0,0,720,480}, 0xffffff, 0, 0, 0);
    zp_hit(f, v->focus, (ZpRect){0,0,720,480});
    return 1;
}
static ZpReply handle(const ZpView *v, ZpEvent e, uint16_t id) {
    (void)v;
    ++calls;
    if (e.kind == ZP_OK) return (ZpReply){ZP_ACTIVATE, id, 0};
    if (e.kind == ZP_DIAL) return (ZpReply){ZP_MOVE, id, e.steps};
    return (ZpReply){0};
}

static const ZpPlugin menu = {.abi=ZP_ABI, .compose=compose, .event=handle};
static const ZpRegistration plugins[] = {
    {.id=MENU, .scope=ZP_PAGE, .match=pages, .plugin=&menu},
    {.id=ROWS, .scope=ZP_ROW, .page=EXT, .plugin=&zp_extensions_row},
    {.id=MARKS, .scope=ZP_OVERLAY, .overlay=&zf_crosshair}
};
static const ZpItem item = {.id=67, .label=104};
static const ZpView photo = {.page=PHOTO, .width=720, .height=480, .generation=5,
                             .focus=67, .items=&item, .count=1};

static void combinations(void) {
    ZpRegistry r;
    assert(zp_registry_init(&r, plugins, 3));
    for (unsigned rear=0; rear<8; ++rear) {
        for (unsigned finder=0; finder<8; ++finder) {
            assert(zp_registry_set(&r, ZP_LCD, rear));
            assert(zp_registry_set(&r, ZP_EVF, finder));
            for (unsigned output=ZP_LCD; output<=ZP_EVF; ++output) {
                unsigned mask = output == ZP_LCD ? rear : finder;
                const ZpRegistration *p = (mask & ZP_BIT(MENU)) ? &plugins[0] : NULL;
                const ZpRegistration *row = (mask & ZP_BIT(ROWS)) ? &plugins[1] : NULL;
                const ZpRegistration *overlay = (mask & ZP_BIT(MARKS)) ? &plugins[2] : NULL;
                assert(zp_registry_match(&r, output, ZP_PAGE, PHOTO) == p);
                assert(zp_registry_match(&r, output, ZP_PAGE, CHOICE) == p);
                assert(zp_registry_match(&r, output, ZP_ROW, EXT) == row);
                assert(zp_registry_match(&r, output, ZP_OVERLAY, 0) == overlay);
                assert(!zp_registry_match(&r, output, ZP_PAGE, EXT));
                assert(!zp_registry_match(&r, output, ZP_PAGE, 0x297));
                assert(!zp_registry_match(&r, output, ZP_ROW, PHOTO));
                assert(!zp_registry_match(&r, output, ZP_OVERLAY, CHOICE));
            }
        }
    }
    assert(!zp_registry_set(&r, ZP_EVF, 8));
    assert(!zp_registry_set(&r, 2, 0));
    assert(!zp_registry_match(&r, 2, ZP_PAGE, PHOTO));
    assert(r.enabled[ZP_LCD] == 7 && r.enabled[ZP_EVF] == 7);
}

static void registration(void) {
    ZpRegistry r;
    assert(zp_registry_init(&r, NULL, 0) && zp_registry_set(&r, ZP_LCD, 0));
    assert(!zp_registry_init(&r, NULL, 1));
    assert(!zp_registry_init(&r, plugins, 33));
    ZpRegistration table[] = {plugins[0], plugins[1], plugins[2], plugins[0]};
    assert(!zp_registry_init(&r, table, 4)); /* duplicate ID */
    assert(!zp_registry_set(&r, ZP_LCD, 1));
    for (unsigned i=0; i<2; ++i) {
        table[0].id = i ? 33 : 0;
        assert(!zp_registry_init(&r, table, 3));
    }
    table[0] = plugins[0];
    table[0].page = PHOTO; /* exact and predicate */
    assert(!zp_registry_init(&r, table, 3));
    table[0] = plugins[0];
    table[0].plugin = &(const ZpPlugin){.abi=ZP_ABI+1};
    assert(!zp_registry_init(&r, table, 3));
    table[0] = plugins[0];
    table[1].plugin = &menu; /* a row cannot own events */
    assert(!zp_registry_init(&r, table, 3));
    table[1] = plugins[1];
    table[2].plugin = &menu;
    assert(!zp_registry_init(&r, table, 3));
    table[2] = plugins[2];

    /* A second overlay, even another instance of the same implementation,
     * must not suppress either menu or the other panel's active overlay. */
    table[3] = (ZpRegistration){.id=4, .scope=ZP_OVERLAY, .overlay=&zf_crosshair};
    assert(zp_registry_init(&r, table, 4));
    assert(zp_registry_set(&r, ZP_LCD, 15) && zp_registry_set(&r, ZP_EVF, 7));
    assert(!zp_registry_match(&r, ZP_LCD, ZP_OVERLAY, 0));
    assert(zp_registry_match(&r, ZP_EVF, ZP_OVERLAY, 0) == table+2);
    assert(zp_registry_match(&r, ZP_LCD, ZP_ROW, EXT) == table+1);
    assert(zp_registry_match(&r, ZP_LCD, ZP_PAGE, CHOICE) == table);
    assert(zp_registry_set(&r, ZP_LCD, 11));
    assert(zp_registry_match(&r, ZP_LCD, ZP_OVERLAY, 0) == table+3);

    /* Conflicts never depend on insertion order. Only the contested page
     * falls back, and it recovers as soon as its second owner is disabled. */
    for (unsigned i=0; i<2; ++i) {
        ZpRegistration clash = {.id=32, .page=EXT, .scope=ZP_PAGE, .plugin=&menu};
        table[1] = i ? clash : plugins[1];
        table[3] = i ? plugins[1] : clash;
        assert(zp_registry_init(&r, table, 4));
        assert(zp_registry_set(&r, ZP_EVF, 7 | ZP_BIT(32)));
        assert(!zp_registry_match(&r, ZP_EVF, ZP_PAGE, EXT));
        assert(!zp_registry_match(&r, ZP_EVF, ZP_ROW, EXT));
        assert(zp_registry_match(&r, ZP_EVF, ZP_PAGE, PHOTO) == table);
        assert(zp_registry_set(&r, ZP_EVF, 7));
        assert(zp_registry_match(&r, ZP_EVF, ZP_ROW, EXT)->id == ROWS);
    }
}

static void events(void) {
    ZpRegistry r;
    ZpSession s;
    ZpFrame f;
    ZpView v = photo;
    ZpOutput lcd, evf;
    assert(zp_output_menu(&lcd, 7, ZP_LCD));
    assert(zp_output_menu(&evf, 7, ZP_EVF));
    assert(zp_registry_init(&r, plugins, 3));
    const ZpEvent ok = {.kind=ZP_OK}, dial = {.kind=ZP_DIAL, .steps=-1};
    const ZpEvent down = {ZP_PRESS,512,100,0}, up = {ZP_RELEASE,512,100,0};
    ZpTicket off = zp_registry_ticket(&r, &lcd, ZP_PAGE, &v);
    assert(zp_registry_input(&r, &lcd, off, NULL, &v, NULL, ok).kind == ZP_DEFAULT);
    assert(zp_registry_set(&r, ZP_LCD, 7));
    assert(zp_registry_set(&r, ZP_EVF, 7));
    const ZpRegistration *entry = zp_registry_match(&r, ZP_LCD, ZP_PAGE, v.page);
    assert(entry && zp_open(&s, entry->plugin, &v) && zp_compose(&s, &v, &f, 0));
    assert(zp_registry_input(&r, &lcd, off, &s, &v, &f, ok).kind == ZP_CONSUMED);
    ZpTicket t = zp_registry_ticket(&r, &lcd, ZP_PAGE, &v);
    assert(zp_registry_input(&r, &evf, t, &s, &v, &f, ok).kind == ZP_CONSUMED);
    lcd.epoch++;
    assert(zp_registry_input(&r, &lcd, t, &s, &v, &f, ok).kind == ZP_CONSUMED);
    t = zp_registry_ticket(&r, &lcd, ZP_PAGE, &v);
    v.generation++;
    assert(zp_registry_input(&r, &lcd, t, &s, &v, &f, ok).kind == ZP_CONSUMED);
    v = photo;
    ZpTicket e = zp_registry_ticket(&r, &evf, ZP_PAGE, &v);
    assert(zp_registry_input(&r, &evf, e, &s, &v, &f, down).kind == ZP_CONSUMED);
    assert(!s.captured && !calls);
    ZpReply move = zp_registry_input(&r, &evf, e, &s, &v, &f, dial);
    assert(move.kind == ZP_MOVE && move.steps == -1 && calls == 1);
    assert(zp_registry_set(&r, ZP_EVF, 0) && zp_registry_set(&r, ZP_EVF, 7));
    assert(zp_registry_input(&r, &evf, e, &s, &v, &f, ok).kind == ZP_CONSUMED);
    assert(zp_registry_set(&r, ZP_LCD, 7)); /* no-op */
    ZpReply a = zp_registry_input(&r, &lcd, t, &s, &v, &f, ok);
    assert(a.kind == ZP_ACTIVATE && a.id == 67 && calls == 2);
    assert(zp_registry_input(&r, &lcd, t, &s, &v, &f, down).kind == ZP_CONSUMED);
    assert(zp_registry_set(&r, ZP_LCD, 3)); /* only overlay changed */
    assert(zp_registry_input(&r, &lcd, t, &s, &v, &f, up).kind == ZP_ACTIVATE);
    assert(!s.captured && calls == 4);

    assert(zp_registry_input(&r, &lcd, t, &s, &v, &f, down).kind == ZP_CONSUMED);
    zp_fallback(&s);
    assert(zp_registry_input(&r, &lcd, t, &s, &v, &f, up).kind == ZP_CONSUMED);
    assert(!s.captured && calls == 5);
    assert(zp_registry_input(&r, &lcd, t, &s, &v, &f, ok).kind == ZP_DEFAULT);
    assert(zp_open(&s, entry->plugin, &v));
    v.bypass = 1;
    t = zp_registry_ticket(&r, &lcd, ZP_PAGE, &v);
    assert(zp_registry_input(&r, &lcd, t, &s, &v, &f, ok).kind == ZP_DEFAULT);
    assert(calls == 5);

    v = (ZpView){.page=EXT, .generation=6, .width=632, .height=56,
                 .focus=67, .items=&item, .count=1};
    entry = zp_registry_match(&r, ZP_LCD, ZP_ROW, EXT);
    assert(entry && zp_open(&s, entry->plugin, &v) && zp_compose(&s, &v, &f, 0));
    assert(!f.targets && f.used == 2);
    assert(f.commands[0].kind == ZP_FILL && f.commands[0].rgb == 0xffd629);
    assert(f.commands[1].kind == ZP_TEXT && f.commands[1].key == item.label);
    t = zp_registry_ticket(&r, &lcd, ZP_ROW, &v);
    const ZpEvent native[] = {down, up, dial, ok};
    for (unsigned i=0; i<4; ++i)
        assert(zp_registry_input(&r, &lcd, t, &s, &v, &f, native[i]).kind == ZP_DEFAULT);
    assert(!s.captured);
}

static void overlay(void) {
    ZpRegistry r;
    ZpOutput o;
    ZpFrame f;
    ZfTarget person = {.id=6, .eye={340,200,12,12}, .face={310,176,96,120}};
    ZfView v = {.source_width=720, .source_height=480, .targets=&person, .count=1, .selected_id=6};
    ZfDamage d;
    ZfHistory h[2] = {0};
    assert(zp_registry_init(&r, plugins, 3));
    for (unsigned output=ZP_LCD; output<=ZP_EVF; ++output) {
        assert(zp_registry_set(&r, output, 7));
        assert(zp_output_live(&o, 8, output, ZP_PHOTO) && zp_output_focus(&o, &v));
        const ZpRegistration *p = zp_registry_match(&r, output, ZP_OVERLAY, 0);
        assert(p && zf_render(h+output, &v, p->overlay, &f, &d));
        assert(f.used == 6 && d.handled == 1 && !d.clear.w);
        assert(f.commands[0].rgb == 0xffff00 && f.commands[4].rgb == 0xffffff);
    }
    assert(zp_registry_set(&r, ZP_LCD, 3));
    assert(!zp_registry_match(&r, ZP_LCD, ZP_OVERLAY, 0));
    assert(!zf_render(h+ZP_LCD, NULL, NULL, &f, &d));
    assert(d.output == ZP_LCD && d.clear.w && !d.handled && !f.used);
    const ZpRegistration *p = zp_registry_match(&r, ZP_EVF, ZP_OVERLAY, 0);
    person.state = ZF_LOCKED;
    assert(p && zf_render(h+ZP_EVF, &v, p->overlay, &f, &d));
    assert(f.commands[0].rgb == 0x0000ff && f.commands[4].rgb == 0xffffff);
    assert(f.used == 6 && d.handled == 1 && d.clear.w && d.output == ZP_EVF);
    v.bypass = 1;
    assert(!zf_render(h+ZP_EVF, &v, p->overlay, &f, &d));
    assert(!d.handled && d.clear.w && d.output == ZP_EVF);
}

int main(void) {
    registration();
    combinations();
    events();
    overlay();
    puts("plugin registry: 64 dual-output masks, conflicts, input and fallback OK");
    return 0;
}
