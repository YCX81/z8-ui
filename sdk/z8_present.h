/* SPDX-License-Identifier: GPL-3.0-only
 * Optional presentation plug-ins. The controller owns the model, the clock
 * and action dispatch. No widget pointers, allocation, ROM calls or globals. */
#ifndef Z8_PRESENT_H
#define Z8_PRESENT_H

#include <stdint.h>
#include <stddef.h>

enum { ZP_ABI = 1, ZP_ONE = 1024, ZP_COMMANDS = 160, ZP_HITS = 24 };
enum { ZP_DISABLED = 1, ZP_CHECKED = 2, ZP_SWITCH = 4, ZP_LINK = 8 };
enum { ZP_FILL = 1, ZP_TEXT, ZP_ICON, ZP_WIDGET };
enum { ZP_INK = 1, ZP_PAPER, ZP_HIGHLIGHT, ZP_VALUE };
enum { ZP_LEFT_ALIGN, ZP_CENTER, ZP_RIGHT_ALIGN };
enum { ZP_UP = 1, ZP_DOWN, ZP_LEFT, ZP_RIGHT, ZP_OK, ZP_CANCEL, ZP_DIAL,
       ZP_PRESS, ZP_DRAG, ZP_RELEASE, ZP_ABORT, ZP_TAP, ZP_FRONT_DIAL };
/* DIAL is the original main (rear) command dial. */
#define ZP_REAR_DIAL ZP_DIAL
static inline int zp_external_event(unsigned kind) {
    return (kind >= ZP_UP && kind <= ZP_ABORT) || kind == ZP_FRONT_DIAL;
}
enum { ZP_DEFAULT, ZP_CONSUMED, ZP_ACTIVATE, ZP_MOVE, ZP_BACK, ZP_ADJUST, ZP_SCROLL };
enum { ZP_IDLE, ZP_ENTERING, ZP_LEAVING };

/* IDs are stable within a page, not display indices. Zero means no target.
 * Resource numbers are opaque keys resolved by the host, never addresses. */
typedef struct { uint16_t id, flags, label, value, icon; } ZpItem;
typedef struct { int16_t x, y, w, h; } ZpRect;
typedef struct {
    uint32_t generation; /* change on page/structure/mode changes */
    uint16_t page, kind, width, height, focus, first, count;
    uint8_t language, bypass;
    const ZpItem *items; /* visible items, including non-list controls */
    const void *context; /* optional immutable presentation data, callback lifetime */
    void *local; /* host-owned per-instance interaction state, optional */
} ZpView;

typedef struct {
    ZpRect box;
    uint32_t rgb;
    uint16_t key;
    uint8_t kind, size, align;
} ZpCommand;
typedef struct { ZpRect box; uint16_t id; } ZpHit;
typedef struct {
    uint32_t generation, revision;
    ZpCommand commands[ZP_COMMANDS];
    ZpHit hits[ZP_HITS];
    uint16_t used, targets, width, height;
    uint8_t failed;
} ZpFrame;

/* DRAG steps is incremental vertical travel (positive up). Successful
 * releases arrive as TAP, all other endings as RELEASE or ABORT. */
typedef struct { uint16_t kind; int16_t x, y, steps; } ZpEvent;
typedef struct { uint16_t kind, id; int16_t steps; } ZpReply;
typedef struct {
    uint16_t abi;
    int (*accept)(const ZpView *);
    /* Return zero to decline the whole layout. Emit ZP_WIDGET to delegate
     * individual controls. A custom layout also owns its hit regions. */
    int (*compose)(const ZpView *, ZpFrame *, uint16_t progress);
    ZpReply (*event)(const ZpView *, ZpEvent, uint16_t target);
    uint16_t (*ease)(uint16_t linear);
    uint16_t duration_ms;
    /* Optional per-control color override, evaluated during native drawing.
     * Decline unknown roles to preserve the original resource. */
    int (*color)(const ZpView *, const ZpItem *, unsigned role, uint32_t *rgb);
} ZpPlugin;

typedef struct {
    const ZpPlugin *plugin;
    uint32_t generation, start_ms, revision;
    uint16_t page, position, origin, capture;
    int16_t down_x, down_y, last_y;
    uint8_t direction, active, dragging, captured, custom, failed;
} ZpSession;

const ZpItem *zp_item(const ZpView *, uint16_t id);
uint32_t zp_color(const ZpSession *, const ZpView *, uint16_t id, unsigned role, uint32_t original);
int zp_open(ZpSession *, const ZpPlugin *, const ZpView *);
void zp_close(ZpSession *);
void zp_fallback(ZpSession *); /* disable until next open, drain any pending release */
uint16_t zp_progress(ZpSession *, const ZpView *, uint32_t now_ms);
void zp_transition(ZpSession *, int direction, uint32_t now_ms);
int zp_compose(ZpSession *, const ZpView *, ZpFrame *, uint32_t now_ms);
ZpReply zp_input(ZpSession *, const ZpView *, const ZpFrame *, ZpEvent);
void zp_draw(ZpFrame *, int kind, ZpRect, uint32_t rgb, uint16_t key, int size, int align);
void zp_hit(ZpFrame *, uint16_t id, ZpRect);
uint16_t zp_target(const ZpFrame *, int x, int y);

/* Native adapters must preflight the whole list before changing the surface.
 * Repaint the native page on a failed submission. */
typedef struct {
    void *host;
    int (*supports)(void *, const ZpCommand *);
    int (*emit)(void *, const ZpCommand *);
} ZpPainter;
int zp_paint(ZpSession *, const ZpView *, const ZpFrame *, const ZpPainter *);
#endif
