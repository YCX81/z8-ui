/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef Z8_SLATE_H
#define Z8_SLATE_H
#include "z8_present.h"

/* The host supplies a 720 x 480 logical canvas and the real menu entries
 * without synthetic controls. Resource 500 titles both pages. Resource 501
 * is the current position on the three-choice focus mode page only. */
extern const ZpPlugin zp_slate;

#endif
