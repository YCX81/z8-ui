/* SPDX-License-Identifier: GPL-3.0-only */
#include "z8_plugin_settings.h"

int zp_settings_set(ZpSettings *s, unsigned target, uint32_t mask, uint32_t available) {
    if (!s || target >= 2 || (mask & ~available)) return 0;
    s->enabled[target] = mask;
    return 1;
}

int zp_settings_bypass(ZpSettings *s, unsigned value) {
    if (!s || value > 1) return 0;
    s->bypass = value;
    return 1;
}

uint32_t zp_settings_effective(const ZpSettings *s, unsigned target) {
    return s && target < 2 && !s->bypass ? s->enabled[target] : 0;
}

/* Little-endian wire format, independent of struct layout and alignment.
 * The second word contains a 16-bit version and a 16-bit record length. */
#define SETTINGS_MAGIC UINT32_C(0x3149555a) /* ZUI1 */
#define SETTINGS_HEADER (((uint32_t)ZP_SETTINGS_BYTES << 16) | 1u)

static void put(uint8_t *p, uint32_t word) {
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(word >> (8 * i));
}

static uint32_t get(const uint8_t *p) {
    uint32_t word = 0;
    for (unsigned i = 0; i < 4; ++i) word |= (uint32_t)p[i] << (8 * i);
    return word;
}

static uint32_t crc32_ieee(const uint8_t *data) {
    uint32_t crc = UINT32_MAX;
    for (unsigned i = 0; i < ZP_SETTINGS_BYTES - 4; ++i) {
        crc ^= data[i];
        for (unsigned j = 0; j < 8; ++j)
            crc = (crc >> 1) ^ ((0u - (crc & 1u)) & UINT32_C(0xedb88320));
    }
    return ~crc;
}

static int valid(const ZpSettings *s, uint32_t available) {
    return s->bypass <= 1 && !((s->enabled[0] | s->enabled[1]) & ~available);
}

int zp_settings_encode(uint8_t *out, const ZpSettings *s, uint32_t available) {
    if (!out || !s || !valid(s, available)) return 0;
    put(out, SETTINGS_MAGIC);
    put(out + 4, SETTINGS_HEADER);
    put(out + 8, s->generation);
    put(out + 12, s->enabled[0]);
    put(out + 16, s->enabled[1]);
    put(out + 20, s->bypass);
    put(out + 24, 0); /* reserved */
    put(out + 28, crc32_ieee(out));
    return 1;
}

int zp_settings_decode(ZpSettings *s, const uint8_t *data, unsigned bytes, uint32_t available) {
    if (!s) return 0;
    *s = (ZpSettings){0};
    if (!data || bytes != ZP_SETTINGS_BYTES || get(data) != SETTINGS_MAGIC ||
        get(data + 4) != SETTINGS_HEADER || get(data + 24) ||
        get(data + 28) != crc32_ieee(data)) return 0;
    ZpSettings decoded = {
        .enabled = {get(data + 12), get(data + 16)},
        .bypass = get(data + 20),
        .generation = get(data + 8)
    };
    if (!valid(&decoded, available)) return 0;
    *s = decoded;
    return 1;
}

int zp_settings_select(ZpSettings *s, const uint8_t *a, unsigned na,
                       const uint8_t *b, unsigned nb, uint32_t available) {
    if (!s) return -1;
    ZpSettings other;
    int first = zp_settings_decode(s, a, na, available);
    if (!zp_settings_decode(&other, b, nb, available)) return first ? 0 : -1;
    if (first) {
        uint32_t delta = other.generation - s->generation;
        /* Equal or half-range generations have no defined newer slot.
         * Prefer a saved bypass in that case, then prefer slot zero. */
        if (delta == 0 || delta == UINT32_C(0x80000000)) {
            if (other.bypass <= s->bypass) return 0;
        } else if (delta > UINT32_C(0x80000000)) return 0;
    }
    *s = other;
    return 1;
}
