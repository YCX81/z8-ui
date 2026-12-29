/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_ui_pack.h"

/* ZUIP v1 and v2. Only read bytes, never import code or native object layouts. */
enum { HEADER = 80, LAYER = 32, PHOTO = 0x19, FOCUS = 0x88 };
enum { ONCE, ROWS, PARENTS, TAB0 };
enum { LABEL = 1, VALUE, ICON, TITLE, POSITION, TAB_NAME, TAB_ICON,
       BACK_ICON, ARROW, TICK, ITEM, RETURN, TAB };
enum { PASS, STOP, ACTIVATE, BACK, PREVIOUS, NEXT, MOVE, SCROLL, PREV_TAB, NEXT_TAB };

static unsigned u16(const uint8_t *b) { return b[0] | (unsigned)b[1] << 8; }
static int s16(const uint8_t *b) { return (int)u16(b) - (b[1] >= 128 ? 65536 : 0); }
static uint32_t u32(const uint8_t *b) { return u16(b) | (uint32_t)u16(b + 2) << 16; }

static int valid_layer(const uint8_t *b) {
    unsigned page = b[0], source = b[1], op = b[2], key = b[3];
    if (page > 1 || source > TAB0 + 6 || (b[4] | b[5]) > 63 || (b[4] & b[5]) ||
        b[6] > 96 || b[7] > 2 || b[27] || b[30] || b[31]) return 0;
    if ((b[28] || b[29]) && source != ONCE) return 0;
    if (key >= LABEL && key <= ICON && source != ROWS && source != PARENTS) return 0;
    switch (op) {
    case ZP_FILL: if (key) return 0; break;
    case ZP_TEXT:
        if (b[6] < 8 || b[6] > 64 || !(key == LABEL || key == VALUE ||
            key == TITLE || key == POSITION || key == TAB_NAME)) return 0;
        break;
    case ZP_ICON: if (key != ICON && (key < TAB_ICON || key > TICK)) return 0; break;
    case 4: /* hit region, never a native widget */
        if (!(key == RETURN || (key == ITEM && source == ROWS) ||
              (key == TAB && source >= TAB0))) return 0;
        break;
    default: return 0;
    }
    int last = source == ROWS ? (page ? 2 : 6) : source == PARENTS ? 6 : 0;
    for (int axis = 0; axis < 2; ++axis) {
        const uint8_t *p = b + 8 + axis * 2;
        int pos = s16(p), size = s16(p+4), from = s16(p+8), step = s16(p+12) * last;
        int end = axis ? 480 : 720 - b[28] - b[29];
        if (size <= 0 || pos + (from < 0 ? from : 0) + (step < 0 ? step : 0) < 0 ||
            pos + size + (from > 0 ? from : 0) + (step > 0 ? step : 0) > end) return 0;
    }
    return 1;
}

static int valid(ZuPack *p, unsigned id, unsigned n) {
    const uint8_t *b = p->data;
    if (n < HEADER || n > ZU_MAX_BYTES || n != HEADER + LAYER*u16(b+10) ||
        u32(b) != 0x5049555au || (b[4] != 1 && b[4] != 2) || b[5] != id || b[6] > 2 ||
        !b[7] || b[7] > 3 || u16(b+8) > 2000) return 0;
    uint32_t crc = UINT32_MAX;
    for (unsigned i = 0; i < n; ++i) {
        if (i < 12 || i >= 16) crc ^= b[i];
        for (unsigned j = 0; j < 8; ++j)
            crc = (crc >> 1) ^ ((0u - (crc & 1)) & 0xedb88320u);
    }
    if (~crc != u32(b+12)) return 0;
    unsigned len = 0;
    /* v2 dedicates the last name padding word to per-page front dial actions. */
    if (b[4] == 2 && (b[54] > NEXT_TAB || b[55] > NEXT_TAB)) return 0;
    p->name[19] = 0;
    for (unsigned i = 0; i < (b[4] == 2 ? 19u : 20u); ++i) {
        unsigned c = u16(b+16+i*2);
        if (c) {
            if (i != len || i >= 18 || !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == ' ' ||
                (c >= 0x3040 && c <= 0x30ff) || (c >= 0x4e00 && c <= 0x9fff))) return 0;
            ++len;
        }
        p->name[i] = c;
    }
    if (!len || p->name[0] == ' ' || p->name[len-1] == ' ') return 0;
    for (unsigned i = 56; i < HEADER; ++i) if (b[i] > NEXT_TAB) return 0;
    unsigned pages = 0;
    for (unsigned i = HEADER; i < n; i += LAYER) {
        if (!valid_layer(b+i) || !(b[7] & (1u << b[i]))) return 0;
        if (b[i+2] != 4) pages |= 1u << b[i];
    }
    return pages == b[7];
}

static uint16_t quad(uint16_t t) {
    unsigned u = ZP_ONE - t;
    return ZP_ONE - (u*u + ZP_ONE - 1) / ZP_ONE;
}
static uint16_t cubic(uint16_t t) {
    unsigned u = ZP_ONE - t;
    return ZP_ONE - u*u*u / (ZP_ONE*ZP_ONE);
}
static int both(uint16_t id) { return id == PHOTO || id == FOCUS; }

static int draw(const ZpView *v, ZpFrame *f, uint16_t progress) {
    const ZuModel *m = v->context;
    const uint8_t *data = m->pack->data;
    const uint8_t *start = data + HEADER, *end = start + LAYER*u16(data+10);
    unsigned index = (unsigned)(zp_item(v, v->focus) - v->items);
    /* Run adjacent layers together so each row keeps its own z order. */
    while (start < end) {
        const uint8_t *next = start + LAYER;
        unsigned src = start[1];
        while (next < end && next[0] == start[0] && next[1] == src) next += LAYER;
        if (start[0] == (v->page == FOCUS)) {
            unsigned count = src == ROWS ? m->count - v->first : src == PARENTS ? m->parent_count : 1;
            if (src == PARENTS && !count) return 0;
            for (unsigned i = 0; i < count && i < 7; ++i) {
                const ZpItem empty = {0};
                const ZpItem *r = src == ROWS ? v->items + v->first + i :
                                  src == PARENTS ? m->parents + i : &empty;
                unsigned tab = src >= TAB0 ? src - TAB0 : m->tab;
                unsigned on = src == ROWS ? v->focus == r->id :
                              src == PARENTS ? i == m->parent_selected : tab == m->tab;
                unsigned flags = on | ((r->flags & ZP_DISABLED) ? 2 : 0) |
                    ((r->flags & ZP_CHECKED) ? 4 : 0) | ((r->flags & ZP_LINK) ? 8 : 0) |
                    (r->value ? 16 : 0) | (r->icon ? 32 : 0);
                const uint16_t keys[] = {0, r->label, r->value, r->icon, 500, 501, 520+tab,
                                         540+tab, 509, 510, 511, r->id, ZU_BACK, ZU_TAB+tab};
                for (const uint8_t *b = start; b < next; b += LAYER) {
                    if ((flags & b[4]) != b[4] || (flags & b[5])) continue;
                    int remaining = ZP_ONE - progress;
                    int x = s16(b+8) + s16(b+16)*remaining/ZP_ONE + (int)i*s16(b+20);
                    int y = s16(b+10) + s16(b+18)*remaining/ZP_ONE + (int)i*s16(b+22);
                    int w = s16(b+12);
                    if (m->count > 1) {
                        x += index*b[28]/(m->count-1);
                        w += index*b[29]/(m->count-1);
                    }
                    ZpRect box = {x, y, w, s16(b+14)};
                    unsigned key = keys[b[3]];
                    if (b[3] && !key) return 0;
                    if (b[2] == 4) zp_hit(f, key, box);
                    else zp_draw(f, b[2], box, u32(b+24), key, b[6], b[7]);
                    if (f->failed) return 0;
                }
            }
        }
        start = next;
    }
    return 1;
}

static ZpReply event(const ZpView *v, ZpEvent e, uint16_t id) {
    const ZuModel *m = v->context;
    const uint8_t *b = m->pack->data;
    unsigned page = v->page == FOCUS;
    unsigned code;
    if (e.kind == ZP_FRONT_DIAL && b[4] == 2) code = b[54 + page];
    else if (e.kind && e.kind <= ZP_TAP) code = b[56 + 12*page + e.kind-1];
    else return (ZpReply){ZP_DEFAULT,0,0};
    if (id == ZU_BACK && e.kind == ZP_TAP) code = BACK;
    switch (code) {
    case STOP: return (ZpReply){ZP_CONSUMED,0,0};
    case ACTIVATE: return (ZpReply){ZP_ACTIVATE,id,0};
    case BACK: return (ZpReply){ZP_BACK,0,0};
    case PREVIOUS: return (ZpReply){ZP_MOVE,v->focus,-1};
    case NEXT: return (ZpReply){ZP_MOVE,v->focus,1};
    case MOVE: return (ZpReply){ZP_MOVE,v->focus,e.steps};
    case SCROLL: if (id) return (ZpReply){ZP_SCROLL,id,e.steps}; break;
    case PREV_TAB: case NEXT_TAB:
        return (ZpReply){ZP_ACTIVATE,ZU_TAB+(m->tab+(code==NEXT_TAB ? 1 : 6))%7,0};
    }
    return (ZpReply){ZP_DEFAULT,0,0};
}

unsigned zu_scan(ZuPack *bank, ZpRegistration *rows, unsigned capacity,
                 ZuRead load, void *ctx) {
    if (!bank || !rows || !load) return 0;
    unsigned n = 0;
    for (unsigned id = 1; id <= ZP_MAX_PLUGINS && n < capacity; ++id) {
        if (id == 2 || id == 3) continue;
        ZuPack *p = bank + n;
        if (!valid(p, id, load(ctx, id, p->data, sizeof p->data))) continue;
        p->plugin = (ZpPlugin){.abi=ZP_ABI, .compose=draw, .event=event,
            .duration_ms=u16(p->data+8), .ease=p->data[6]==2 ? cubic : p->data[6]==1 ? quad : NULL};
        unsigned pages = p->data[7];
        rows[n++] = (ZpRegistration){.id=id, .scope=ZP_PAGE, .plugin=&p->plugin, .name=p->name,
            .page=pages==1 ? PHOTO : pages==2 ? FOCUS : 0, .match=pages==3 ? both : NULL};
    }
    return n;
}

int zu_open(ZpSession *s, ZpView *v, ZuModel *m, ZpItem *items, unsigned cap,
            const ZpRegistration *entry) {
    zp_close(s);
    if (!s || !v || !m || !items || v->items != items || !entry || !entry->plugin ||
        entry->plugin->compose != draw || !both(v->page) || v->width != 720 || v->height != 480 ||
        !v->count || v->count > 248 || cap < v->count+8u || v->first >= v->count ||
        m->tab >= 7 || m->parent_count > 7 || (m->parent_count && m->parent_selected >= m->parent_count) ||
        (v->page == FOCUS && (v->count != 3 || v->first))) return 0;
    const ZuPack *p = (const ZuPack *)entry->plugin; /* plugin is the first member */
    if (!(p->data[7] & (1u << (v->page == FOCUS)))) return 0;
    const ZpItem *focused = zp_item(v, v->focus);
    if (!focused || focused < items+v->first || focused >= items+v->first+7) return 0;
    m->pack = p;
    m->count = v->count;
    items[v->count] = (ZpItem){.id=ZU_BACK};
    for (unsigned i = 0; i < 7; ++i) items[v->count+1+i] = (ZpItem){.id=ZU_TAB+i};
    ZpView copy = *v;
    copy.context = m;
    copy.count += 8;
    if (!zp_open(s, entry->plugin, &copy)) return 0;
    *v = copy;
    return 1;
}
