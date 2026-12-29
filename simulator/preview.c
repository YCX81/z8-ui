/* SPDX-License-Identifier: GPL-3.0-only */
/* Generate numeric snapshots for the offline viewer. All geometry, timing,
 * command order and hit regions come from the public card runtime. */
#include "z8_ui_pack.h"
#include <stdio.h>
#include <string.h>

enum { PHOTO = 0x19, FOCUS = 0x88, STEPS = 20 };
static uint8_t bytes[ZU_MAX_BYTES + 1];
static unsigned length;

static unsigned read_pack(void *ctx, unsigned id, uint8_t *out, unsigned cap) {
    (void)ctx;
    if (id != bytes[5] || length > cap) return 0;
    memcpy(out, bytes, length);
    return length;
}

static void export_frame(const ZpFrame *frame) {
    printf("{\"commands\":[");
    for (unsigned i = 0; i < frame->used; ++i) {
        const ZpCommand *c = &frame->commands[i];
        ZpRect r = c->box;
        printf("%s[%d,%d,%d,%d,%d,%u,%d,%d,%d]", i ? "," : "",
               c->kind, r.x, r.y, r.w, r.h, (unsigned)c->rgb, c->key, c->size, c->align);
    }
    printf("],\"hits\":[");
    for (unsigned i = 0; i < frame->targets; ++i) {
        ZpHit h = frame->hits[i];
        printf("%s[%d,%d,%d,%d,%d]", i ? "," : "",
               h.id, h.box.x, h.box.y, h.box.w, h.box.h);
    }
    printf("]}");
}

static int export_page(const ZpRegistration *entry, unsigned page, unsigned checked) {
    unsigned count = page == PHOTO ? 7 : 3;
    unsigned duration = entry->plugin->duration_ms;
    printf("[");
    for (unsigned selected = 0; selected < count; ++selected) {
        ZuModel model = {.tab=1, .parent_count=7, .parent_selected=3};
        ZpItem rows[7+8] = {0};
        for (int i = 0; i < 7; ++i) {
            model.parents[i] = (ZpItem){.id=i+1, .label=100+i, .value=200+i,
                                        .icon=300+i, .flags=i == 3 ? ZP_LINK : 0};
            rows[i] = page == PHOTO ? model.parents[i] :
                (ZpItem){.id=i+1, .label=110+i, .flags=(unsigned)i == checked ? ZP_CHECKED : 0};
        }
        ZpView view = {.generation=1, .page=page, .kind=page == PHOTO ? 1 : 2,
                       .width=720, .height=480, .focus=selected+1, .items=rows, .count=count};
        ZpSession session;
        if (!zu_open(&session, &view, &model, rows, 15, entry)) return 0;
        zp_transition(&session, ZP_ENTERING, 0);
        printf("%s[", selected ? "," : "");
        unsigned steps = duration < STEPS ? duration : STEPS;
        ZpFrame frame = {0};
        for (unsigned i = 0; i <= steps; ++i) {
            if (i) putchar(',');
            if (!zp_compose(&session, &view, &frame, steps ? duration*i/steps : 0)) {
                fprintf(stderr, "Layout rejected at page %u, row %u, sample %u\n", page, selected+1, i);
                return 0;
            }
            export_frame(&frame);
        }
        putchar(']');
        zp_close(&session);
    }
    putchar(']');
    return 1;
}

int main(int argc, char **argv) {
    int demo = argc == 3 && !strcmp(argv[2], "--demo");
    if (argc != 2 && !demo) return 2;
    FILE *file = fopen(argv[1], "rb");
    if (!file) { perror(argv[1]); return 1; }
    length = (unsigned)fread(bytes, 1, sizeof bytes, file);
    int complete = feof(file) && !ferror(file);
    fclose(file);
    ZuPack pack;
    ZpRegistration entry;
    if (!complete || !zu_scan(&pack, &entry, 1, read_pack, NULL)) {
        fprintf(stderr, "Card runtime rejected package\n");
        return 1;
    }
    /* Emit the validated display name as UTF-16 code units, never markup. */
    printf("{\"id\":%d,\"duration\":%d,\"name\":[", entry.id, entry.plugin->duration_ms);
    for (unsigned i = 0; pack.name[i]; ++i) printf("%s%d", i ? "," : "", pack.name[i]);
    putchar(']');
    if (!entry.page || entry.page == PHOTO) {
        printf(",\"photo\":");
        if (!export_page(&entry, PHOTO, 0)) return 1;
    }
    if (!entry.page || entry.page == FOCUS) {
        printf(",\"focus\":");
        if (!export_page(&entry, FOCUS, 0)) return 1;
    }
    /* Keep the cursor and the confirmed setting independent in the demo. */
    if (demo) {
        if (entry.page) return 1;
        for (unsigned checked = 1; checked < 3; ++checked) {
            printf(",\"focus%u\":", checked);
            if (!export_page(&entry, FOCUS, checked)) return 1;
        }
    }
    puts("}");
    return ferror(stdout) ? 1 : 0;
}
