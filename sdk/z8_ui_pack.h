/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef Z8_UI_PACK_H
#define Z8_UI_PACK_H
#include "z8_registry.h"

enum { ZU_MAX_BYTES = 80 + 128 * 32, ZU_BACK = 0xf001, ZU_TAB = 0xf010 };
typedef struct {
    ZpPlugin plugin;
    uint16_t name[20];
    uint8_t data[ZU_MAX_BYTES + 1];
} ZuPack;

/* load() reads UI01.ZUI ... UI32.ZUI from the extension directory.
 * Return the byte count or zero on error. Read up to cap, including the
 * extra byte used to detect truncation. Use a fresh immutable bank per boot.
 * The bank and registrations must not move until all sessions have closed. */
typedef unsigned (*ZuRead)(void *ctx, unsigned id, uint8_t *dst, unsigned cap);
unsigned zu_scan(ZuPack *bank, ZpRegistration *rows, unsigned capacity,
                 ZuRead load, void *ctx);

/* Host supplies the current tab, plus the optional visible parent rows.
 * Reserve eight slots after the real items for tab and back targets. */
typedef struct {
    const ZuPack *pack;
    uint16_t tab, parent_count, parent_selected, count;
    ZpItem parents[7];
} ZuModel;
int zu_open(ZpSession *, ZpView *, ZuModel *, ZpItem *items, unsigned capacity,
            const ZpRegistration *);
#endif
