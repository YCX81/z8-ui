/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef Z8_CROSSHAIR_H
#define Z8_CROSSHAIR_H
#include "z8_focus.h"

typedef struct {
    uint32_t idle_rgb, locked_rgb;
    uint8_t border, stroke;         /* output pixels, stroke zero disables the cross */
    uint8_t animal_margin_pct;      /* percent of normal padding on paired animal eyes */
    uint8_t margin_16ths;           /* per side, double above the face, none for bodies */
    uint32_t cross_rgb;             /* independent of the outline focus state */
} ZfStyle;

typedef struct {
    ZfStyle style;
    /* Optional per-ID override. Return 0 to keep the native target. */
    int (*style_for)(const ZfView *, const ZfTarget *, ZfStyle *, const void *context);
    const void *context;
} ZfCrosshair;

/* For a custom style, copy both values and set the plugin's context to
 * point at the options copy. The options must outlive the draw call. */
extern const ZfCrosshair zf_crosshair_defaults;
extern const ZfPlugin zf_crosshair;
#endif
