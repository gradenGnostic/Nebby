/* Moon EUR v1.0 title-owned HUD projection and bounded provenance diagnostics.
 * No dispatch, retained guest pointers, or classification by pixels.
 * Verified boundaries: G2DUtil::AddDrawableLytWkForOneFrame 003113F4,
 * LayoutRenderPath::Execute 00350018 (+0C/+10 target overrides).
 * Only the per-draw projection copy can change under the native HUD policy.
 */
#include "recomp.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scene_projection_policy.h"

static int enabled(void) {
    const char *value=getenv("NEBBY_UI_PROJECTION_TRACE");
    return value && !strcmp(value,"1");
}
static int word(Context *ctx,uint32_t address,uint32_t *out) {
    if(address>UINT32_MAX-3) return 0;
    uint8_t bytes[4];
    for(unsigned i=0;i<4;++i) {
        const uint8_t *page=ctx->read_pages[(address+i)>>12];
        if(!page) return 0;
        bytes[i]=page[(address+i)&4095];
    }
    memcpy(out,bytes,4);return 1;
}
static int first(uint32_t kind,uint32_t owner,uint32_t caller,uint32_t display) {
    static struct {uint32_t kind,owner,caller,display;} seen[64];
    static unsigned count;
    for(unsigned i=0;i<count;++i)
        if(seen[i].kind==kind&&seen[i].owner==owner&&
           seen[i].caller==caller&&seen[i].display==display) return 0;
    if(count==64) return 0;
    seen[count].kind=kind;seen[count].owner=owner;
    seen[count].caller=caller;seen[count++].display=display;return 1;
}
extern void __real_f_003113F4(Context*);
extern void moon_battle_queue(Context*) __attribute__((weak));
void __wrap_f_003113F4(Context *ctx) {
    if(moon_battle_queue)moon_battle_queue(ctx);
    if(enabled()&&!ctx->thumb&&ctx->r[15]==0x003113F4&&
       first(0,ctx->r[0],ctx->r[14],ctx->r[2]))
        fprintf(stderr,"MOON_UI_QUEUE g2d=%08x manager=%08x caller=%08x display=%u index=%u\n",
                ctx->r[0],ctx->r[1],ctx->r[14],ctx->r[2],ctx->r[3]);
    __real_f_003113F4(ctx);
}
extern void __real_f_00350018(Context*);
void __wrap_f_00350018(Context *ctx) {
    if(enabled()&&!ctx->thumb&&ctx->r[15]==0x00350018) {
        const uint32_t path=ctx->r[0],draw=ctx->r[1];
        uint32_t tag=0,color=0,depth=0;
        if(path<=UINT32_MAX-0x10&&word(ctx,path,&tag)&&
           word(ctx,path+0x0c,&color)&&word(ctx,path+0x10,&depth)&&
           first(1,path,ctx->r[14],color))
            fprintf(stderr,"MOON_UI_LAYOUT path=%08x vtable=%08x caller=%08x draw_context=%08x color_override=%08x depth_override=%08x\n",
                    path,tag,ctx->r[14],draw,color,depth);
    }
    __real_f_00350018(ctx);
}

/* 003534E8 copies camera.projection (16 floats) into DrawInfo+4.
 * At this exact retail call, r4 is LytWkBase, r6 is normalized display
 * (0=top, 1=bottom), and r11 is the selected camera. No layout guesses. */
extern void __real_f_001091B0(Context*);
extern int moon_battle_projection(Context*,uint32_t,float*) __attribute__((weak));
void __wrap_f_001091B0(Context *ctx) {
    const uint32_t caller=ctx->r[14],info=ctx->r[0],core=ctx->r[4],display=ctx->r[6];
    const int layout=!ctx->thumb&&ctx->r[15]==0x001091B0&&caller==0x003534EC&&
        core<=UINT32_MAX-0x14&&info==core+0x14;
    __real_f_001091B0(ctx);
    if(layout&&info<=UINT32_MAX-68&&!ctx->exit&&ctx->r[15]==caller) {
        float matrix[16];
        for(unsigned i=0;i<16;++i) {
            uint32_t bits;if(!word(ctx,info+4+i*4,&bits))return;
            memcpy(&matrix[i],&bits,4);
        }
        if(enabled()&&first(2,core,caller,display)) {
            fprintf(stderr,"MOON_UI_PROJECTION core=%08x display=%u info=%08x rows=",core,display,info);
            for(unsigned i=0;i<16;++i)fprintf(stderr,"%s%g",i?",":"",matrix[i]);
            fputc('\n',stderr);
        }
        const int battle=moon_battle_projection&&moon_battle_projection(ctx,core,matrix);
        if(battle)moon_fit_battle_canvas(matrix);
        if(battle||moon_hud_projection_resolve(display,matrix)) {
            // Validate every destination before any write. Source camera,
            // pane coordinates, hitboxes, depth/W and guest CPU state remain
            // untouched. Retail refreshes this copy on each layout draw.
            for(unsigned i=battle?0:4;i<8;++i)for(unsigned b=0;b<4;++b)
                if(!ctx->write_pages[(info+4+i*4+b)>>12])return;
            for(unsigned i=battle?0:4;i<8;++i) {
                uint32_t bits;memcpy(&bits,&matrix[i],4);
                mem_write32(ctx,info+4+i*4,bits);
            }
            static unsigned applied;
            if(enabled()&&applied++<8)fprintf(stderr,"MOON_HUD_NATIVE_CANVAS core=%08x display=%u horizontal=%g vertical=%g\n",core,display,matrix[4],matrix[1]);
        }
    }
}

extern void __real_f_002A79B8(Context*);
extern int moon_battle_picture(Context*) __attribute__((weak));
extern int moon_battle_pane_begin(Context*,uint32_t,uint32_t*) __attribute__((weak));
extern void moon_battle_pane_end(Context*,uint32_t,const uint32_t*) __attribute__((weak));
void __wrap_f_002A79B8(Context *ctx) {
    if(ctx->thumb||ctx->r[15]!=0x002A79B8){__real_f_002A79B8(ctx);return;}
    if(moon_battle_picture&&moon_battle_picture(ctx))return;
    const uint32_t pane=ctx->r[0],visitor=ctx->r[1];
    uint32_t saved[12],table,draw;
    const int actual_draw=word(ctx,visitor,&table)&&table<=UINT32_MAX-8&&word(ctx,table+8,&draw)&&draw==0x002A08A8;
    const int relocated=actual_draw&&moon_battle_pane_begin?moon_battle_pane_begin(ctx,pane,saved):0;
    if(relocated<0){ctx->r[15]=ctx->r[14];return;}
    if(enabled()&&!ctx->thumb&&ctx->r[15]==0x002A79B8&&pane<=UINT32_MAX-0xbc) {
        uint32_t bits[2],material=0,texture=0,table=0,draw=0;
        if(word(ctx,pane+0x3c,&bits[0])&&word(ctx,pane+0x40,&bits[1])) {
            float size[2];memcpy(size,bits,8);
            if(size[0]>=380&&size[1]>=220&&first(3,pane,ctx->r[14],visitor)) {
                char name[28]={0};
                for(unsigned i=0;i<6;++i){uint32_t b;if(word(ctx,pane+0x80+i*4,&b))memcpy(name+i*4,&b,4);}
                (void)word(ctx,pane+0xa4,&material);
                if(material&&material<=UINT32_MAX-0x78)(void)word(ctx,material+0x74,&texture);
                if(word(ctx,visitor,&table)&&table<=UINT32_MAX-8)(void)word(ctx,table+8,&draw);
                uint32_t renderer=0,renderTable=0,renderDraw=0;
                if(draw==0x002A08A8&&visitor<=UINT32_MAX-0xc&&
                   word(ctx,visitor+0xc,&renderer)&&word(ctx,renderer,&renderTable)&&renderTable<=UINT32_MAX-0x2c)
                    (void)word(ctx,renderTable+0x2c,&renderDraw);
                fprintf(stderr,"MOON_UI_COVERAGE_CANDIDATE pane=%08x name=%s size=%g,%g material=%08x texture_bits=%08x visitor=%08x draw=%08x renderer=%08x render_draw=%08x\n",pane,name,size[0],size[1],material,texture,visitor,draw,renderer,renderDraw);
            }
        }
    }
    __real_f_002A79B8(ctx);
    if(relocated>0&&moon_battle_pane_end)moon_battle_pane_end(ctx,pane,saved);
}

/* Native text/window draw visitors: renderer vtable+30/+28, Picture +2c.
 * Relocate the same native text matrix as the containing button artwork. */
extern void __real_f_002A0900(Context*);
void __wrap_f_002A0900(Context *ctx){
    if(ctx->thumb||ctx->r[15]!=0x002A0900){__real_f_002A0900(ctx);return;}
    const uint32_t pane=ctx->r[1];uint32_t saved[12];
    const int relocated=moon_battle_pane_begin?moon_battle_pane_begin(ctx,pane,saved):0;
    if(relocated<0){ctx->r[0]=1;ctx->r[15]=ctx->r[14];return;}
    __real_f_002A0900(ctx);
    if(relocated>0&&moon_battle_pane_end)moon_battle_pane_end(ctx,pane,saved);
}
extern void __real_f_002A0850(Context*);
void __wrap_f_002A0850(Context *ctx){
    if(ctx->thumb||ctx->r[15]!=0x002A0850){__real_f_002A0850(ctx);return;}
    const uint32_t pane=ctx->r[1];uint32_t saved[12];
    const int relocated=moon_battle_pane_begin?moon_battle_pane_begin(ctx,pane,saved):0;
    if(relocated<0){ctx->r[0]=1;ctx->r[15]=ctx->r[14];return;}
    __real_f_002A0850(ctx);
    if(relocated>0&&moon_battle_pane_end)moon_battle_pane_end(ctx,pane,saved);
}
