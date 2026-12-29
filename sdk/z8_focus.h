/* SPDX-License-Identifier: GPL-3.0-only
 * Read-only subject overlays. The host owns tracking, focus and display lifetime. */
#ifndef Z8_FOCUS_H
#define Z8_FOCUS_H
#include "z8_output.h"

enum { ZF_LCD = ZP_LCD, ZF_EVF = ZP_EVF };
enum { ZF_HUMAN, ZF_ANIMAL };
enum { ZF_IDLE, ZF_LOCKED };
enum { ZF_NATIVE, ZF_SELECTED, ZF_ALL };
enum { ZF_TARGETS = 26 };

typedef struct {
    uint32_t id;                    /* stable, nonzero within the snapshot */
    uint8_t species, state;
    ZpRect eye, face, head, body;   /* source pixels, empty when unavailable */
    /* An embedded eye is the host's same-sample selected eye for this ID.
     * If supplied separately, set both tags. Mismatch means outline only. */
    uint32_t eye_id, eye_frame;
} ZfTarget;

typedef struct {
    uint32_t generation, frame_id, selected_id;
    uint16_t output, width, height;
    ZpRect viewport;                /* image area in physical output pixels */
    uint16_t source_width, source_height;
    const ZfTarget *targets;
    uint16_t count;
    uint8_t bypass;
} ZfView;

/* Optional subject overlay. The regular output and menu code do not use
 * this interface. Attach the current output before each render. */
int zp_output_focus(const ZpOutput *, ZfView *);

/* The canvas is valid only in the draw callback. Coordinates are physical
 * output pixels. Invalid fills or command overflow reject the entire batch. */
typedef struct ZfCanvas ZfCanvas;
int zf_fill(ZfCanvas *, ZpRect, uint32_t rgb);

typedef struct {
    uint8_t mode;
    /* Draw one subject. Return zero to discard this subject's commands and
     * leave its original presentation enabled. Empty output also declines. */
    int (*draw)(const ZfView *, const ZfTarget *, ZfCanvas *, const void *context);
    const void *context;
} ZfPlugin;

typedef struct {
    ZpRect bounds;
    uint16_t output, width, height;
    uint32_t generation;
} ZfHistory;

typedef struct {
    /* Clear this rectangle on the PREVIOUS transparent overlay before drawing.
     * Width zero means nothing to clear. Never clear the underlying live image. */
    ZpRect clear;
    uint16_t output, width, height;
    uint32_t generation;
    uint32_t handled;              /* bit i replaces targets[i] for this frame only */
} ZfDamage;

/* Start with zeroed history. Stage a copy and commit only after display success.
 * Returns 1 for custom lines. Even on 0, process damage.clear and use native
 * drawing for all unhandled targets. No input handling or AF side effects.
 * The result contains only ZP_FILL strips. Do not submit it as a menu scene
 * with a full-screen clear. Keep the overlay transparent between strips. */
int zf_render(ZfHistory *history, const ZfView *view, const ZfPlugin *plugin,
              ZpFrame *out, ZfDamage *damage);
#endif
