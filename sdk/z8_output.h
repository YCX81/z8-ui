/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef Z8_OUTPUT_H
#define Z8_OUTPUT_H
#include "z8_present.h"

enum { ZP_LCD, ZP_EVF };
enum { ZP_PHOTO, ZP_WIDE };

/* The host supplies a fresh, nonzero epoch when the owner, target, geometry
 * or mode changes. It is independent of the page and image frame counters. */
typedef struct {
    uint32_t epoch;
    uint16_t target, width, height;
    ZpRect viewport;
} ZpOutput;

int zp_output_valid(const ZpOutput *);
/* C3.11 landscape menu after composition. This is separate from the 720x480
 * backing plane and from the live image. Prefer owner geometry when known. */
int zp_output_menu(ZpOutput *, uint32_t epoch, unsigned target);
/* Fit the logical menu inside the owner's drawable region. Pass a complete
 * 720x480 region for the original 720x480 menu plane on either output. */
int zp_output_fit(const ZpOutput *, const ZpView *, ZpRect *);
/* Raw events are stamped at acquisition. Pointer coordinates are in output
 * pixels. Direct touch is available only on the rear panel. */
ZpReply zp_output_input(const ZpOutput *, uint32_t event_epoch, ZpSession *,
                        const ZpView *, const ZpFrame *, ZpEvent);

/* Known Layer 0 image areas only. A different crop/zoom path should supply
 * the observed viewport in ZpOutput. */
int zp_output_live(ZpOutput *, uint32_t epoch, unsigned target, unsigned aspect);
#endif
