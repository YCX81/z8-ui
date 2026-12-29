/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef Z8_BACKEND_H
#define Z8_BACKEND_H
#include "z8_output.h"
#include "z8_result.h"

/* Synchronous drawing only. No native object, lock, or compositor access.
 * Matrix and color arrays carry IEEE 754 binary32 values. The path helper
 * supplies scale=1 and bias=0 with the target's floating-point calling ABI. */
typedef struct {
    uint32_t (*vgGetError)(void);
    uint32_t (*vgGeti)(uint32_t);
    void (*vgSeti)(uint32_t, int32_t);
    void (*vgGetfv)(uint32_t, int32_t, void *);
    void (*vgSetfv)(uint32_t, int32_t, const void *);
    void (*vgGetMatrix)(void *);
    void (*vgLoadMatrix)(const void *);
    void (*vgClear)(int32_t, int32_t, int32_t, int32_t);
    uint32_t (*vgCreatePaint)(void);
    void (*vgDestroyPaint)(uint32_t);
    uint32_t (*vgGetPaint)(uint32_t);
    void (*vgSetPaint)(uint32_t, uint32_t);
    void (*vgSetParameterfv)(uint32_t, uint32_t, int32_t, const void *);
    void (*vgSetParameteri)(uint32_t, uint32_t, int32_t);
    uint32_t (*create_path)(void);
    void (*vgDestroyPath)(uint32_t);
    void (*vgClearPath)(uint32_t, uint32_t);
    void (*vgAppendPathData)(uint32_t, int32_t, const uint8_t *, const void *);
    void (*vgDrawPath)(uint32_t, uint32_t);
    uint32_t (*vgCreateImage)(uint32_t, int32_t, int32_t, uint32_t);
    void (*vgDestroyImage)(uint32_t);
    void (*vgImageSubData)(uint32_t, const void *, int32_t, uint32_t,
                           int32_t, int32_t, int32_t, int32_t);
    void (*vgDrawImage)(uint32_t);
    void (*vgGetPixels)(uint32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
    void (*vgSetPixels)(int32_t, int32_t, uint32_t, int32_t, int32_t, int32_t, int32_t);
    /* Vector lengths count signed 32-bit values, not rectangles or bytes. */
    void (*vgSetiv)(uint32_t, int32_t, const int32_t *);
    void (*vgGetiv)(uint32_t, int32_t, int32_t *);
    int32_t (*vgGetVectorSize)(uint32_t);
    uint32_t (*vgChildImage)(uint32_t, int32_t, int32_t, int32_t, int32_t);
} ZpVg;

/* Borrowed for paint() only. Coordinates refer to the attached GUI plane. */
typedef struct {
    const ZpVg *vg;
    ZpOutput output;
    ZpRect viewport;
    uint32_t generation, now_ms;
} ZpPaintTarget;

typedef struct {
    /* Optional. Runs before the GUI lock. Delay is relative to now_ms.
     * Zero requests the next millisecond, UINT32_MAX waits for invalidation. */
    FxResult (*update)(void *, const ZpView *, uint32_t now_ms, uint32_t *next_ms);
    /* Required. Draw synchronously without blocking or recursive entry. */
    FxResult (*paint)(void *, const ZpPaintTarget *);
} ZpBackend;

uint32_t zp_clock_from_ticks(uint64_t ticks, uint32_t hz);
/* POSIX implementation for development. Freestanding hosts supply this. */
uint32_t zp_clock_ms(void);
/* Pending work wins. Otherwise limit the host timeout to the next deadline. */
uint32_t zp_refresh_wait(uint32_t now, uint32_t start, uint32_t delay,
                         uint32_t stock_ms, int pending);
#endif
