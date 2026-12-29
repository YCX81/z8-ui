/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef Z8_CONTROLS_H
#define Z8_CONTROLS_H
#include "z8_registry.h"

/* C3.11 menu controller, after MCU decoding. One call per native event.
 * Unknown IDs stay native. Pass the ticket captured with the event. */
ZpReply zp_menu_control(const ZpRegistry *, const ZpOutput *, ZpTicket,
                        ZpSession *, const ZpView *, const ZpFrame *, unsigned code);

/* Zero-init once per physical touchscreen. Keep across page and output
 * changes. Pass physical LCD pixels. Only PRESS starts a gesture. */
typedef struct {
    ZpTicket start;
    uint8_t down;
} ZpTouch;

ZpReply zp_menu_touch(ZpTouch *, const ZpRegistry *, const ZpOutput *, ZpTicket,
                      ZpSession *, const ZpView *, const ZpFrame *, ZpEvent);
#endif
