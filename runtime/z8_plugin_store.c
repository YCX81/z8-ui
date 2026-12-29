/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_plugin_store.h"

/* One published word, including the edit and its save status. A pending
 * save pins that snapshot until the only card worker acknowledges it. */
#define DISPLAYS UINT32_C(0xffff)
#define ADDONS UINT32_C(0x06)
#define PAGE_CODE (UINT32_C(0xff) & ~ADDONS)
#define CHOICES (DISPLAYS | ZP_MENU_BYPASS)

uint32_t zp_store_get(const ZpStore *s) {
    return s ? __atomic_load_n(&s->state, __ATOMIC_ACQUIRE) : 0;
}

uint32_t zp_store_effective(const ZpStore *s) {
    unsigned v = zp_store_get(s);
    return (v & (ZP_READY | ZP_MENU_BYPASS)) == ZP_READY ? v & DISPLAYS : 0;
}

/* Preserve the original encoding for native and ID 1. Higher IDs occupy
 * bits 3..7. Files always contain actual registry masks, never these codes. */
static uint32_t page_code(unsigned id) {
    return id <= 1 ? id : (id - 3u) << 3;
}

uint32_t zp_store_id(uint32_t word, unsigned target) {
    if (target > 1) return 0;
    unsigned code = (word >> (8 * target)) & PAGE_CODE;
    if (code <= 1) return code;
    return (code & 1) || code > page_code(32) ? 0 : (code >> 3) + 3;
}

uint32_t zp_store_mask(uint32_t word, unsigned target) {
    if (target > 1) return 0;
    unsigned id = zp_store_id(word, target);
    return ((word >> (8 * target)) & ADDONS) | (id ? UINT32_C(1) << (id - 1) : 0);
}

void zp_store_detach(ZpStore *s) {
    if (!s) return;
    __atomic_store_n(&s->state, 0, __ATOMIC_RELEASE);
    s->generation = s->slot = 0;
    __atomic_store_n(&s->saved, 0, __ATOMIC_RELEASE);
}

static uint32_t pack_screen(uint32_t mask) {
    unsigned addons = mask & ADDONS;
    uint32_t page = mask & ~ADDONS;
    /* Ambiguous page claims fall back to native. Keep other scopes intact. */
    if (!page || (page & (page - 1))) return addons;
    unsigned id = 1;
    while (page >>= 1) ++id;
    return addons | page_code(id);
}

static int read_slots(const ZpStorage *io, ZpSettings *cfg) {
    uint8_t a[ZP_SETTINGS_BYTES + 1], b[ZP_SETTINGS_BYTES + 1];
    unsigned na = io->read(io->ctx, 0, a, sizeof a);
    unsigned nb = io->read(io->ctx, 1, b, sizeof b);
    return zp_settings_select(cfg, a, na, b, nb, UINT32_MAX);
}

void zp_store_load(ZpStore *s, const ZpStorage *io) {
    if (!s) return;
    zp_store_detach(s);
    if (!io || !io->read) return;
    ZpSettings cfg;
    int slot = read_slots(io, &cfg);
    s->generation = cfg.generation;
    s->slot = (uint32_t)(slot + 1);
    unsigned word = pack_screen(cfg.enabled[0]) | (pack_screen(cfg.enabled[1]) << 8) |
                    (cfg.bypass ? ZP_MENU_BYPASS : 0);
    __atomic_store_n(&s->saved, word, __ATOMIC_RELEASE);
    __atomic_store_n(&s->state, word | ZP_READY | (slot >= 0 ? ZP_SAVED : 0), __ATOMIC_RELEASE);
}

static int edit(ZpStore *s, unsigned old, unsigned word) {
    if ((old & CHOICES) == word) return 1;
    /* A failed readback may have left a valid newer record on card.
     * Even undoing every edit must allow an explicit retry. */
    if ((old & ZP_ERROR) || word != __atomic_load_n(&s->saved, __ATOMIC_ACQUIRE)) word |= ZP_DIRTY;
    word |= ZP_READY | (old & (ZP_SAVED | ZP_ERROR));
    return __atomic_compare_exchange_n(&s->state, &old, word, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

int zp_store_choose(ZpStore *s, unsigned target, unsigned id) {
    unsigned old = zp_store_get(s);
    if (target > 1 || id == 2 || id == 3 || id > 32 ||
        (old & (ZP_READY | ZP_PENDING)) != ZP_READY) return 0;
    unsigned shift = 8 * target;
    unsigned word = old & CHOICES & ~(PAGE_CODE << shift);
    return edit(s, old, word | (page_code(id) << shift));
}

int zp_store_action(ZpStore *s, unsigned target, unsigned action) {
    unsigned old = zp_store_get(s);
    if (target > 1 || (old & (ZP_READY | ZP_PENDING)) != ZP_READY) return 0;
    unsigned word = old & CHOICES;
    if (action == ZP_SAVE) {
        if ((old & (ZP_SAVED | ZP_DIRTY | ZP_ERROR)) == ZP_SAVED) return 1;
        word = (old & ~ZP_ERROR) | ZP_PENDING;
        return __atomic_compare_exchange_n(&s->state, &old, word, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
    }
    if (action == ZP_RESTORE) word &= ~(0xffu << (target * 8));
    else if (action == ZP_TOGGLE_BYPASS) word ^= ZP_MENU_BYPASS;
    else if (action == 2 || action == 3) word ^= 1u << (target * 8 + action - 1);
    else return 0;
    return edit(s, old, word);
}

int zp_store_flush(ZpStore *s, const ZpStorage *io) {
    unsigned v = zp_store_get(s);
    if (!(v & ZP_PENDING)) return 0;
    /* A transient read at startup or a failed verification can leave RAM
     * behind the card. Re-elect the protected slot before every write. */
    ZpSettings disk = {0};
    int slot = io && io->read ? read_slots(io, &disk) : -1;
    int next = slot == 0 ? 1 : 0;
    ZpSettings cfg = {{zp_store_mask(v, 0), zp_store_mask(v, 1)},
                      !!(v & ZP_MENU_BYPASS), disk.generation + 1};
    uint8_t out[ZP_SETTINGS_BYTES];
    int current = !s->slot || (slot >= 0 && disk.generation - s->generation < UINT32_C(0x80000000));
    int ok = current && io && io->read && io->write && zp_settings_encode(out, &cfg, UINT32_MAX) &&
             io->write(io->ctx, (unsigned)next, out, sizeof out) &&
             read_slots(io, &disk) == next && disk.generation == cfg.generation &&
             disk.enabled[0] == cfg.enabled[0] && disk.enabled[1] == cfg.enabled[1] &&
             disk.bypass == cfg.bypass;
    if (!ok) {
        ++s->failures;
        __atomic_store_n(&s->state, (v & ~ZP_PENDING) | ZP_ERROR, __ATOMIC_RELEASE);
        return 0;
    }
    ++s->writes;
    s->generation = cfg.generation;
    s->slot = (unsigned)next + 1;
    __atomic_store_n(&s->saved, v & CHOICES, __ATOMIC_RELEASE);
    __atomic_store_n(&s->state, (v & CHOICES) | ZP_READY | ZP_SAVED, __ATOMIC_RELEASE);
    return 1;
}
