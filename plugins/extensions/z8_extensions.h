/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef Z8_EXTENSIONS_PRESENTER_H
#define Z8_EXTENSIONS_PRESENTER_H
#include "z8_present.h"

/* One row of the native Extensions list per draw. The owner retains input,
 * scrolling, hit regions and the localized text (including dynamic values).
 * Supply the actual row ID as focus when selected, otherwise zero.
 * This is a draw-only session for one 632 x 56 widget, not a page.
 * Never pass it to zp_input or zp_output_input. A composed custom frame
 * captures touches even when it has no hit regions. */
extern const ZpPlugin zp_extensions_row;
#endif
