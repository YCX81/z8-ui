/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef Z8_PLUGIN_SETTINGS_H
#define Z8_PLUGIN_SETTINGS_H
#include <stdint.h>

enum { ZP_SETTINGS_BYTES = 32 };

/* Zero initialization selects native drawing on both displays. The two
 * masks store user choices even while global UI bypass is active. */
typedef struct {
    uint32_t enabled[2]; /* LCD, EVF */
    uint32_t bypass;
    uint32_t generation;
} ZpSettings;

/* Pass the registry's available bits. Set a mask to zero to restore just
 * that display. Editing does not advance the last saved generation. */
int zp_settings_set(ZpSettings *, unsigned target, uint32_t mask, uint32_t available);
int zp_settings_bypass(ZpSettings *, unsigned value);
uint32_t zp_settings_effective(const ZpSettings *, unsigned target);

/* The caller supplies a ZP_SETTINGS_BYTES buffer for encoding. Decode
 * requires the exact file length and resets the result on failure. */
int zp_settings_encode(uint8_t *out, const ZpSettings *, uint32_t available);
int zp_settings_decode(ZpSettings *, const uint8_t *data, unsigned bytes, uint32_t available);

/* Read UISET0.CFG and UISET1.CFG. A missing file is NULL with size zero.
 * Returns the selected slot (0 or 1), or -1 and native defaults if neither
 * is valid. Increment the generation modulo 2^32 in a copy, write the
 * opposite slot, then verify by readback before updating the saved state. */
int zp_settings_select(ZpSettings *, const uint8_t *a, unsigned na,
                       const uint8_t *b, unsigned nb, uint32_t available);
#endif
