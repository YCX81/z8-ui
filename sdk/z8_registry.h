/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef Z8_REGISTRY_H
#define Z8_REGISTRY_H
#include "z8_output.h"

enum { ZP_PAGE = 1, ZP_ROW, ZP_OVERLAY, ZP_MAX_PLUGINS = 32 };
/* Stable plugin IDs are in [1, 32]. */
#define ZP_BIT(id) (UINT32_C(1) << ((id) - 1u))

/* Immutable registrations for one mount. A page or row has one exact page number
 * or a pure page predicate (page must then be zero). An overlay supplies only
 * an opaque implementation owned by the overlay adapter. */
typedef struct {
    uint16_t id, scope, page;
    int (*match)(uint16_t page);
    const ZpPlugin *plugin;
    const void *overlay;
    /* Optional human-readable name for the native UI chooser. */
    const uint16_t *name;
} ZpRegistration;

/* One registry per host. Serialize updates and dispatch on the owner thread.
 * All state starts disabled. Treat fields as read-only after initialization. */
typedef struct {
    const ZpRegistration *table;
    unsigned count;
    uint32_t available, menus;
    uint32_t enabled[2], revision[2];
} ZpRegistry;

/* The opt-in native chooser reads the host registration table here. */
const ZpRegistry *zp_menu_registry(void);

int zp_registry_init(ZpRegistry *, const ZpRegistration *table, unsigned count);
/* Replace one output's entire mask. Unknown bits reject the update. */
int zp_registry_set(ZpRegistry *, unsigned target, uint32_t mask);
/* Query only after the host has ruled out safe bypass. Pass page zero for
 * an overlay. Ambiguous claims, including page vs row, return NULL.
 * A match is a candidate. Still check zp_open and presentation results. */
const ZpRegistration *zp_registry_match(const ZpRegistry *, unsigned target,
                                         unsigned scope, uint16_t page);

/* Stamp queued events at acquisition. Output epoch and view generation must
 * change on retarget and page replacement respectively. Close outgoing
 * sessions on owner changes, aborting any captured gesture before detach. */
typedef struct {
    const ZpRegistry *owner;
    uint32_t epoch, generation, revision;
    uint16_t target, scope, page;
    uint8_t bypass;
} ZpTicket;

ZpTicket zp_registry_ticket(const ZpRegistry *, const ZpOutput *, unsigned scope,
                            const ZpView *);
/* Only a page may consume input. A current row ticket always yields DEFAULT.
 * Dispatch each event once. The host executes the returned intent or calls
 * the original handler for DEFAULT, never both. */
ZpReply zp_registry_input(const ZpRegistry *, const ZpOutput *, ZpTicket,
                          ZpSession *, const ZpView *, const ZpFrame *, ZpEvent);
#endif
