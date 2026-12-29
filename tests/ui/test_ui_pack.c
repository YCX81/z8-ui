/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_ui_pack.h"
#include "z8_slate.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned char blob[ZU_MAX_BYTES + 1];
static unsigned length, slot, comparisons, h22_frames;
static ZuPack bank[2];
static ZpRegistration entries[2];

static unsigned read_blob(void *ctx, unsigned id, uint8_t *dst, unsigned cap) {
    (void)ctx;
    assert(cap == sizeof blob);
    if (id != slot) return 0;
    memcpy(dst, blob, length);
    return length;
}
static void fix_crc(void) {
    memset(blob+12, 0, 4);
    unsigned crc = ~0u;
    for (unsigned j = 0; j < length; ++j) {
        crc ^= blob[j];
        for (int i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ ((0u - (crc & 1)) & 0xedb88320u);
    }
    for (unsigned j = 0; j < 4; ++j) blob[12+j] = ~crc >> (8*j);
}
static void load(const char *path, unsigned id) {
    FILE *f = fopen(path, "rb");
    assert(f);
    length = fread(blob, 1, sizeof blob, f);
    assert(length > 80 && length < sizeof blob && feof(f));
    fclose(f);
    slot = id;
}
static unsigned scan(void) { return zu_scan(bank, entries, 2, read_blob, NULL); }

static void negative(void) {
    unsigned n = length;
    for (length = 0; length < n; ++length) assert(!scan());
    length = n + 1;
    assert(!scan());
    length = n;
    ++slot;
    assert(!scan());
    --slot;
    for (unsigned i = 0; i < n; ++i) {
        blob[i] ^= 128;
        assert(!scan());
        blob[i] ^= 128;
    }
    const unsigned fields[] = {0,4,6,7,9,10,17,56,80,81,82,83,84,86,87,89,93,97,107,110};
    for (unsigned i = 0; i < sizeof fields / sizeof *fields; ++i) {
        unsigned at = fields[i];
        uint8_t old = blob[at];
        blob[at] = 0xff;
        fix_crc();
        assert(!scan());
        blob[at] = old;
    }
    /* The same bytes are mandatory zero padding in v1, bounded actions in v2. */
    assert(blob[4] == 1 && !blob[54] && !blob[55]);
    for (unsigned at = 54; at <= 55; ++at) {
        blob[at] = 1;
        fix_crc();
        assert(!scan());
        blob[4] = 2;
        fix_crc();
        assert(scan() == 1 && !bank[0].name[19]);
        blob[at] = 10;
        fix_crc();
        assert(!scan());
        blob[at] = 0;
        blob[4] = 1;
    }
    fix_crc();
    assert(scan() == 1);
}

/* H22 is distributed as a data-only package. Check its public layout and
 * animation landmarks without linking a second C implementation. */
static void check_h22(ZpSession *s, const ZpView *v, const ZuModel *m) {
    ZpFrame f = {0};
    int child = v->page == 0x88;
    assert(s->plugin->duration_ms == 160);
    zp_transition(s, ZP_ENTERING, 100);
    int previous_x = 0;
    for (unsigned tick = 100; tick <= 280; tick += 10) {
        assert(zp_compose(s, v, &f, tick));
        ++h22_frames;
        assert(f.commands[0].kind == ZP_FILL && f.commands[0].rgb == 0xecefe0);
        if (child) {
            assert(f.targets == 5 && zp_target(&f, 30, 300) == ZU_BACK);
            int x = f.hits[2].box.x;
            assert(x >= previous_x && x >= 258 && x <= 282);
            if (tick == 100) assert(x == 258);
            if (tick == 180) assert(x == 279); /* cubic easing at half time */
            if (tick >= 260) assert(x == 282);
            previous_x = x;
            for (unsigned i = 0; i < 3; ++i)
                assert(zp_target(&f, x+32, 100+56*i) == v->items[i].id);
        } else {
            assert(f.targets == 14);
            for (unsigned i = 0; i < 7; ++i) {
                assert(zp_target(&f, (2*i+1)*720/14, 40) == ZU_TAB+i);
                assert(zp_target(&f, 400, 108+56*i) == v->items[v->first+i].id);
            }
        }
    }
    assert(s->position == ZP_ONE && !s->direction);
    ZpReply left = zp_input(s, v, &f, (ZpEvent){.kind=ZP_LEFT});
    if (child) assert(left.kind == ZP_BACK);
    else assert(left.kind == ZP_ACTIVATE && left.id == ZU_TAB+(m->tab+6)%7);
    for (unsigned i = 0; i < f.targets; ++i) {
        ZpHit hit = f.hits[i];
        ZpEvent e = {.kind=ZP_PRESS, .x=hit.box.x+hit.box.w/2, .y=hit.box.y+hit.box.h/2};
        assert(zp_input(s, v, &f, e).kind == ZP_CONSUMED);
        e.kind = ZP_RELEASE;
        ZpReply reply = zp_input(s, v, &f, e);
        if (hit.id == ZU_BACK) assert(reply.kind == ZP_BACK);
        else if (zp_item(v, hit.id)->flags & ZP_DISABLED) assert(reply.kind == ZP_CONSUMED);
        else assert(reply.kind == ZP_ACTIVATE && reply.id == hit.id);
    }
}

static void compare(unsigned page, unsigned focus, unsigned flags) {
    ZpItem items[64] = {0}, reference[64];
    int child = page == 0x88;
    unsigned n = child ? 3 : 47;
    for (unsigned i = 0; i < n; ++i) {
        unsigned f = child ? (i == 0 ? ZP_CHECKED : 0) | (flags & ZP_DISABLED) :
                             (i%2 ? flags : 0);
        items[i] = (ZpItem){.id=100+i, .label=i+1, .flags=f,
            .icon=child ? 0 : (i%4 ? 62 : 0), .value=!child && i%3 ? 503 : 0};
    }
    memcpy(reference, items, sizeof items);
    unsigned first = child || focus < 4 ? 0 : focus > 43 ? 40 : focus-3;
    ZpView v = {.page=page, .width=720, .height=480, .items=items, .kind=child+1,
                .focus=100+focus, .first=first, .count=n, .generation=1};
    ZpView ref = v;
    ref.items = reference;
    ZuModel model = {.parent_count=7, .parent_selected=3, .tab=focus%7};
    for (unsigned i = 0; i < 7; ++i) model.parents[i]=(ZpItem){.id=200+i,.label=260+i,.icon=86};
    ZpSession s, other;
    assert(zu_open(&s, &v, &model, items, 64, entries));
    if (slot == 1) {
        check_h22(&s, &v, &model);
        return;
    }
    assert(zp_open(&other, &zp_slate, &ref));
    zp_transition(&s, ZP_ENTERING, 100);
    zp_transition(&other, ZP_ENTERING, 100);
    ZpFrame a = {0}, b = {0};
    for (unsigned tick = 100; tick <= 280; tick += 10) {
        assert(zp_compose(&s,&v,&a,tick));
        assert(zp_compose(&other,&ref,&b,tick));
        assert(a.used == b.used && a.targets == b.targets && s.position == other.position);
        for (unsigned i = 0; i < a.used; ++i) {
            ZpCommand *x = a.commands+i, *y = b.commands+i;
            assert(!memcmp(&x->box,&y->box,sizeof x->box) && x->kind==y->kind && x->key==y->key &&
                   x->rgb==y->rgb && x->size==y->size && x->align==y->align);
        }
        assert(!memcmp(a.hits,b.hits,a.targets*sizeof(ZpHit)));
        ++comparisons;
    }
    for (unsigned kind=ZP_UP; kind<=ZP_DIAL; ++kind) {
        ZpEvent e = {.kind=kind,.steps=-2};
        ZpReply x=zp_input(&s,&v,&a,e), y=zp_input(&other,&ref,&b,e);
        assert(x.kind==y.kind && x.steps==y.steps && x.id==y.id);
    }
    for (unsigned i=0; i<a.targets; ++i) {
        ZpRect r = a.hits[i].box;
        for (unsigned k=ZP_PRESS; k<=ZP_RELEASE; k+=2) {
            ZpEvent e = {.kind=k,.x=r.x+r.w/2,.y=r.y+r.h/2};
            ZpReply x=zp_input(&s,&v,&a,e), y=zp_input(&other,&ref,&b,e);
            assert(x.kind==y.kind && x.steps==y.steps && x.id==y.id);
        }
    }
}
static void exercise(const char *path, unsigned id) {
    load(path,id);
    negative();
    for (unsigned mask=0; mask<=9; ++mask) {
        for (unsigned i=0; i<47; ++i) compare(0x19,i,mask);
        for (unsigned i=0; i<3; ++i) compare(0x88,i,mask);
    }
}
int main(int argc, char **argv) {
    assert(argc == 3);
    exercise(argv[1],4);
    exercise(argv[2],1);
    printf("Card UI: %u Slate reference frames, %u H22 layout frames, inputs and invalid files OK\n",
           comparisons, h22_frames);
}
