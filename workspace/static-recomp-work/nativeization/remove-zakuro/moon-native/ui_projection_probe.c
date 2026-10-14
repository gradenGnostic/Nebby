/* Moon EUR v1.0 title-owned UI provenance. Diagnostic only: no mutation,
 * dispatch, retained guest pointers, or renderer classification by pixels.
 * Verified boundaries: G2DUtil::AddDrawableLytWkForOneFrame 003113F4,
 * LayoutRenderPath::Execute 00350018 (+0C/+10 target overrides).
 */
#include "recomp.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
void __wrap_f_003113F4(Context *ctx) {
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
