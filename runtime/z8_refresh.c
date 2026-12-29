/* SPDX-License-Identifier: GPL-3.0-only */
#if __STDC_HOSTED__
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <time.h>
#endif
#include "z8_backend.h"

uint32_t zp_clock_from_ticks(uint64_t ticks, uint32_t hz) {
    if (!hz) return 0;
    /* Split before scaling. Only the low 32 bits of milliseconds matter. */
    return (uint32_t)(ticks / hz) * 1000u + (uint32_t)((ticks % hz) * 1000u / hz);
}

#if __STDC_HOSTED__
uint32_t zp_clock_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return 0;
    return (uint32_t)ts.tv_sec * 1000u + (uint32_t)ts.tv_nsec / 1000000u;
}
#endif

uint32_t zp_refresh_wait(uint32_t now, uint32_t start, uint32_t delay,
                         uint32_t stock_ms, int pending) {
    if (pending) return 0;
    if (delay == UINT32_MAX) return stock_ms;
    if (!delay) delay = 1;
    uint32_t elapsed = now - start;
    if (elapsed >= delay) return 0;
    uint32_t left = delay - elapsed;
    return left < stock_ms ? left : stock_ms;
}
