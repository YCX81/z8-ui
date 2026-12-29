/* SPDX-License-Identifier: GPL-3.0-only */
/* Start a fresh process for every simulated card mount. Link no designs. */
#include "z8_ui_pack.h"
#include "z8_controls.h"
#include "z8_plugin_store.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned read_file(const char *path, uint8_t *out, unsigned cap) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    unsigned n = fread(out, 1, cap, f);
    assert(!ferror(f) && !fclose(f));
    return n;
}
static unsigned package(void *dir, unsigned id, uint8_t *out, unsigned cap) {
    char path[1024];
    assert(snprintf(path,sizeof path,"%s/UI%02u.ZUI",(char *)dir,id) < (int)sizeof path);
    return read_file(path,out,cap);
}
static const char *config[2] = {"UISET0.CFG","UISET1.CFG"};
static unsigned read_cfg(void *ctx, unsigned slot, uint8_t *out, unsigned cap) {
    (void)ctx;
    return read_file(config[slot],out,cap);
}
static int write_cfg(void *ctx, unsigned slot, const uint8_t *data, unsigned n) {
    (void)ctx;
    FILE *f = fopen(config[slot],"wb");
    assert(f && fwrite(data,1,n,f)==n && !fclose(f));
    return 1;
}
static ZuPack storage[30];
static void controls(ZpRegistry *registry, ZpOutput *out, ZpSession *s, ZpView *v,
                     ZpFrame *frame, unsigned id) {
    ZpTicket t = zp_registry_ticket(registry,out,ZP_PAGE,v);
    ZpTouch finger = {0};
    int child = v->page == 0x88;
    int y = child ? (id == 1 ? 220 : 360) : 215;
#define KEY(code) zp_menu_control(registry,out,t,s,v,frame,(code))
#define TOUCH(kind_, y_) zp_menu_touch(&finger,registry,out,t,s,v,frame, \
                                        (ZpEvent){.kind=(kind_),.x=610,.y=(y_)})
    assert(KEY(0x279).kind == ZP_DEFAULT);
    if (id == 32) {
        assert(KEY(0x283).steps == -1 && KEY(0x284).steps == 1);
        assert(KEY(0x285).kind == ZP_BACK && KEY(0x286).id == 1);
        assert(KEY(0x28b).kind == ZP_BACK);
        assert(KEY(0x29d).steps == -1 && KEY(0x29e).steps == 1);
        if (child) assert(KEY(0x29f).steps == -1 && KEY(0x2a0).steps == 1);
        else assert(KEY(0x29f).kind == ZP_CONSUMED && KEY(0x2a0).kind == ZP_CONSUMED);
    } else {
        assert(KEY(0x29f).kind == ZP_DEFAULT && KEY(0x2a0).kind == ZP_DEFAULT);
        if (id == 4) {
            assert(KEY(0x29d).kind == ZP_DEFAULT);
        } else {
            assert(id == 1);
            assert(KEY(0x283).steps == -1 && KEY(0x284).steps == 1);
            assert(KEY(0x29d).steps == -1 && KEY(0x29e).steps == 1);
            if (child) assert(KEY(0x285).kind == ZP_BACK && KEY(0x286).id == 1);
            else assert(KEY(0x285).id == ZU_TAB+6 && KEY(0x286).id == ZU_TAB+1);
        }
    }
    assert(TOUCH(ZP_TAP,y).kind == ZP_CONSUMED);
    assert(TOUCH(ZP_RELEASE,y).kind == ZP_CONSUMED);
    assert(TOUCH(ZP_PRESS,y).kind == ZP_CONSUMED);
    if (out->target == ZP_EVF) {
        assert(!s->captured && TOUCH(ZP_RELEASE,y).kind == ZP_CONSUMED);
    } else {
        ZpReply a = TOUCH(ZP_RELEASE,y);
        assert(a.kind == ZP_ACTIVATE && a.id == 2);
        assert(TOUCH(ZP_PRESS,y).kind == ZP_CONSUMED);
        a = TOUCH(ZP_DRAG,y-40);
        if (id != 4) assert(a.kind == ZP_SCROLL && a.steps > 0);
        assert(TOUCH(ZP_RELEASE,y).kind == ZP_CONSUMED && !s->captured);
        assert(TOUCH(ZP_PRESS,y).kind == ZP_CONSUMED);
        assert(TOUCH(ZP_ABORT,y).kind == ZP_CONSUMED && !s->captured);
        assert(TOUCH(ZP_PRESS,y).kind == ZP_CONSUMED);
        ++out->epoch;
        assert(KEY(0x286).kind == ZP_CONSUMED);
        t = zp_registry_ticket(registry,out,ZP_PAGE,v);
        assert(TOUCH(ZP_RELEASE,y).kind == ZP_CONSUMED);
    }
#undef TOUCH
#undef KEY
}

int main(int argc, char **argv) {
    assert(argc == 7);
    ZpRegistration plugins[30];
    ZpRegistry registry;
    unsigned count = zu_scan(storage,plugins,30,package,argv[1]);
    assert(zp_registry_init(&registry,plugins,count));
    ZpStorage io = {NULL,read_cfg,write_cfg};
    ZpStore st = {0};
    zp_store_load(&st,&io);
    int save = strcmp(argv[2],"save")==0;
    for (unsigned side=0; side<2; ++side) {
        unsigned id = atoi(argv[3+side]);
        if (save) assert(zp_store_choose(&st,side,id));
        assert(zp_store_id(zp_store_get(&st),side)==id);
    }
    if (save) {
        assert(zp_store_action(&st,0,ZP_SAVE));
        if (zp_store_get(&st) & ZP_PENDING) assert(zp_store_flush(&st,&io));
    }
    for (unsigned side=0; side<2; ++side) {
        unsigned mask = zp_store_mask(zp_store_effective(&st),side);
        assert(zp_registry_set(&registry,side,mask & registry.available));
        unsigned expected = atoi(argv[5+side]);
        assert(!zp_registry_match(&registry,side,ZP_PAGE,0x5d5));
        for (unsigned child=0; child<2; ++child) {
            unsigned page = child ? 0x88 : 0x19;
            const ZpRegistration *p=zp_registry_match(&registry,side,ZP_PAGE,page);
            assert((p ? p->id : 0)==expected);
            if (!p) continue;
            ZpItem items[11]={{.id=1,.label=1},{.id=2,.label=2},{.id=3,.label=3}};
            ZuModel m={.parent_count=1,.parents={{.id=101,.label=260}}};
            ZpView v={.width=720,.height=480,.generation=1,.page=page,.items=items,.count=3,.focus=1};
            ZpSession s;
            ZpFrame frame;
            assert(zu_open(&s,&v,&m,items,11,p));
            zp_transition(&s,ZP_ENTERING,0);
            assert(zp_compose(&s,&v,&frame,0));
            assert(zp_compose(&s,&v,&frame,2000));
            ZpOutput out;
            assert(zp_output_menu(&out,1,side));
            ZpTicket t=zp_registry_ticket(&registry,&out,ZP_PAGE,&v);
            ZpReply reply=zp_registry_input(&registry,&out,t,&s,&v,&frame,(ZpEvent){.kind=ZP_OK});
            if (expected==32) {
                assert(reply.kind==ZP_BACK && frame.commands[0].rgb==0x112233);
                assert(p->plugin->duration_ms==350);
            } else {
                assert(reply.kind==ZP_ACTIVATE && reply.id==1);
                assert(frame.commands[0].rgb==(expected==1 ? 0xecefe0 : 0x0b121c));
                assert(p->plugin->duration_ms==(expected==1 ? 160 : 150));
            }
            controls(&registry,&out,&s,&v,&frame,expected);
            zp_close(&s);
        }
    }
    printf("loaded %u files, saved %s/%s, active %s/%s\n",count,argv[3],argv[4],argv[5],argv[6]);
}
