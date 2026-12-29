/* SPDX-License-Identifier: GPL-3.0-only */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "z8_plugin_settings.h"

enum { N = ZP_SETTINGS_BYTES };

static void equal(ZpSettings a, ZpSettings b) {
    assert(a.enabled[0] == b.enabled[0] && a.enabled[1] == b.enabled[1]);
    assert(a.bypass == b.bypass && a.generation == b.generation);
}

static void controls(void) {
    ZpSettings s = {0};
    uint8_t out[N + 2] = {0};
    assert(!zp_settings_set(NULL, 0, 1, 7));
    assert(!zp_settings_bypass(NULL, 1));
    assert(!zp_settings_effective(NULL, 0));
    assert(!zp_settings_encode(NULL, &s, 7));
    assert(!zp_settings_encode(out, NULL, 7));
    assert(!zp_settings_decode(NULL, out, N, 7));
    assert(zp_settings_select(NULL, out, N, out, N, 7) == -1);
    for (unsigned lcd = 0; lcd < 8; ++lcd) {
        for (unsigned evf = 0; evf < 8; ++evf) {
            assert(zp_settings_set(&s, 0, lcd, 7));
            assert(zp_settings_set(&s, 1, evf, 7));
            for (unsigned bypass = 0; bypass < 2; ++bypass) {
                assert(zp_settings_bypass(&s, bypass));
                assert(zp_settings_encode(out + 1, &s, 7));
                assert(!out[0] && !out[N + 1]);
                ZpSettings boot;
                assert(zp_settings_decode(&boot, out + 1, N, 7));
                equal(s, boot);
                assert(zp_settings_effective(&boot, 0) == (bypass ? 0 : lcd));
                assert(zp_settings_effective(&boot, 1) == (bypass ? 0 : evf));
                assert(zp_settings_bypass(&boot, 0));
                for (unsigned t = 0; t < 2; ++t) {
                    ZpSettings edited = boot;
                    assert(zp_settings_set(&edited, t, 0, 7));
                    assert(!zp_settings_effective(&edited, t));
                    assert(zp_settings_effective(&edited, 1 - t) == (t ? lcd : evf));
                    assert(edited.generation == 0 && !edited.bypass);
                }
            }
        }
    }
    ZpSettings before = s;
    assert(!zp_settings_set(&s, 0, 8, 7));
    assert(!zp_settings_set(&s, 2, 1, 7));
    assert(!zp_settings_bypass(&s, 2));
    assert(!zp_settings_effective(&s, 2));
    equal(s, before);
    assert(!zp_settings_encode(out, &s, 3));
    s.bypass = 2;
    assert(!zp_settings_encode(out, &s, 7));
}

static void wire_format(void) {
    /* Fixed little-endian record and CRCs computed independently with zlib. */
    const uint8_t expected[N] = {
        'Z','U','I','1', 1,0,32,0, 0x40,0x30,0x20,0x10, 1,0,0,0,
        0,0,0,0x80, 1,0,0,0, 0,0,0,0, 0xba,0x3c,0xd6,0x77
    };
    const ZpSettings settings = {{1, UINT32_C(0x80000000)}, 1, 0x10203040};
    uint8_t record[N];
    assert(zp_settings_encode(record, &settings, UINT32_MAX));
    assert(!memcmp(record, expected, N));
    ZpSettings decoded;
    assert(zp_settings_decode(&decoded, record, N, UINT32_MAX));
    equal(decoded, settings);
    assert(!zp_settings_decode(&decoded, record, N, 7));
    equal(decoded, (ZpSettings){0});
    assert(!zp_settings_decode(&decoded, record, N + 1, UINT32_MAX));
    /* Valid checksums do not excuse malformed headers, flags or reserved bytes. */
    const struct { unsigned offset, value; uint32_t crc; } invalid[] = {
        {0,0,0x0f32b8f8}, {4,2,0x2fc89592}, {6,33,0x60fe587a},
        {20,2,0xf9593b59}, {24,1,0xcf6a5bdf}
    };
    for (unsigned i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        memcpy(record, expected, N);
        record[invalid[i].offset] = (uint8_t)invalid[i].value;
        for (unsigned j = 0; j < 4; ++j)
            record[28 + j] = (uint8_t)(invalid[i].crc >> (8 * j));
        assert(!zp_settings_decode(&decoded, record, N, UINT32_MAX));
        equal(decoded, (ZpSettings){0});
    }
}

static void recover(void) {
    const ZpSettings old = {{6,3}, 1, UINT32_MAX};
    const ZpSettings next = {{1,4}, 0, 0};
    ZpSettings got = old;
    uint8_t a[N], b[N], torn[N];
    assert(zp_settings_encode(a, &old, 7) && zp_settings_encode(b, &next, 7));
    assert(zp_settings_select(&got, NULL, 0, NULL, 0, 7) == -1);
    equal(got, (ZpSettings){0});
    assert(zp_settings_select(&got, a, N, b, N, 7) == 1);
    equal(got, next);
    assert(zp_settings_select(&got, b, N, a, N, 7) == 0);
    equal(got, next);
    for (unsigned k = 0; k < N; ++k) {
        assert(zp_settings_select(&got, a, N, b, k, 7) == 0);
        equal(got, old);
        /* An interrupted overwrite can leave a full-length stale suffix. */
        memcpy(torn, a, N);
        memcpy(torn, b, k);
        assert(zp_settings_select(&got, torn, N, a, N, 7) >= 0);
        equal(got, old);
        for (unsigned bit = 1; bit < 256; bit <<= 1) {
            memcpy(torn, b, N);
            torn[k] ^= bit;
            assert(zp_settings_select(&got, torn, N, a, N, 7) == 1);
            equal(got, old);
            assert(zp_settings_select(&got, torn, N, NULL, 0, 7) == -1);
            equal(got, (ZpSettings){0});
        }
    }
    /* The newer slot needs an unavailable plugin, so use the valid slot. */
    ZpSettings newer = {{8,1}, 0, 1};
    assert(zp_settings_encode(a, &newer, 15));
    assert(zp_settings_select(&got, a, N, b, N, 7) == 1);
    equal(got, next);
    for (unsigned i = 0; i < 2; ++i) {
        ZpSettings tied = {{2,5}, 0, (uint32_t)i << 31};
        assert(zp_settings_encode(a, &tied, 7));
        assert(zp_settings_select(&got, a, N, b, N, 7) == 0);
        equal(got, tied);
        tied.bypass = 1;
        assert(zp_settings_encode(a, &tied, 7));
        assert(zp_settings_select(&got, b, N, a, N, 7) == 1);
        equal(got, tied);
    }
}

int main(void) {
    controls();
    wire_format();
    recover();
    puts("plugin settings: 128 policies, native reset, bypass, CRC and two-slot recovery OK");
    return 0;
}
