/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef Z8_PLUGIN_STORE_H
#define Z8_PLUGIN_STORE_H
#include "z8_plugin_settings.h"

/* The page selector accepts native (0), ID 1 and IDs 4..32. IDs 2 and 3
 * are independent row and overlay switches. Startup is native. */
enum {
    ZP_MENU_BYPASS = 1u << 16,
    ZP_READY = 1u << 17, ZP_PENDING = 1u << 18, ZP_ERROR = 1u << 19,
    ZP_DIRTY = 1u << 20, ZP_SAVED = 1u << 21,
    ZP_RESTORE = 0, ZP_TOGGLE_BYPASS = 4, ZP_SAVE = 5
};

typedef struct {
    uint32_t state; /* atomic between GUI and worker */
    uint32_t generation, slot; /* worker only, slot + 1, zero when new */
    uint32_t saved; /* last verified choices, published to the GUI */
    uint32_t writes, failures; /* worker only */
    uint32_t page_offset[2]; /* chooser pagination, GUI only */
} ZpStore;
typedef struct {
    void *ctx;
    /* Return byte count, zero for a missing slot. Cap is 33 bytes. */
    unsigned (*read)(void *, unsigned slot, uint8_t *, unsigned cap);
    int (*write)(void *, unsigned slot, const uint8_t *, unsigned length);
} ZpStorage;

/* Single card worker. Detach on removal and before reprobe. */
void zp_store_detach(ZpStore *);
void zp_store_load(ZpStore *, const ZpStorage *);
int zp_store_flush(ZpStore *, const ZpStorage *);
/* GUI never performs file I/O. Actions 2 and 3 toggle a plugin by ID.
 * Save persists both screens. Restore clears only target. */
uint32_t zp_store_get(const ZpStore *);
uint32_t zp_store_effective(const ZpStore *);
/* Both returned words use a packed byte per screen, low byte for LCD.
 * Decode get() for user choices, effective() for registry updates.
 * The host still checks availability before enabling a plugin. */
uint32_t zp_store_id(uint32_t word, unsigned target);
uint32_t zp_store_mask(uint32_t word, unsigned target);
int zp_store_choose(ZpStore *, unsigned target, unsigned id);
int zp_store_action(ZpStore *, unsigned target, unsigned action);
/* An opt-in native menu host supplies this accessor. */
ZpStore *zp_menu_store(void);
#endif
