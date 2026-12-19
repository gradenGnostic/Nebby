/* Moon EUR base v1.0: projection ownership diagnostics, not a UI heuristic.
 * Evidence: retail BaseCamera.GetProjectionMatrix 0x004A3F38 selects mode
 * at camera+0x68; mode 0 calls 0x00359BE0 with s0=fovy, s1=aspect,
 * s2=near, s3=far. Only the verified perspective aspect is opt-in modified;
 * orthographic/UI paths remain unchanged. */
#include "recomp.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "scene_projection_policy.h"

static int trace_enabled(void) {
    const char *value=getenv("NEBBY_SCENE_PROJECTION_TRACE");
    return value && !strcmp(value,"1");
}
static int read_guest(Context *ctx,uint32_t address,void *output,unsigned size) {
    if(address>UINT32_MAX-size) return 0;
    for(unsigned i=0;i<size;++i) {
        const uint8_t *page=ctx->read_pages[(address+i)>>12];
        if(!page) return 0;
        ((uint8_t*)output)[i]=page[(address+i)&4095];
    }
    return 1;
}
extern void __real_f_004A3F38(Context*);
void __wrap_f_004A3F38(Context *ctx) {
    const uint32_t entry=ctx->r[15],destination=ctx->r[0],camera=ctx->r[1],caller=ctx->r[14];
    const int tracing=trace_enabled() && entry==0x004A3F38 && !ctx->thumb;
    uint8_t mode=255;float parameters[4]={0};
    const int battle=entry==0x004A3F38&&!ctx->thumb&&caller==0x0082DD20;
    if((tracing||battle) && camera<=UINT32_MAX-0xB4) {
        (void)read_guest(ctx,camera+0x68,&mode,1);
        (void)read_guest(ctx,camera+0xA4,parameters,sizeof(parameters));
    }
    __real_f_004A3F38(ctx);
    // EUR battle mode 2 copies a precomputed perspective (rounded aspect
    // 1.67). Modify only the returned focal X, never the cached camera.
    if(battle&&mode==2&&ctx->r[15]==caller&&destination&&!(destination&3)&&
       (destination&0xffc)<=0xffc&&ctx->write_pages[destination>>12]&&
       fabsf(parameters[3]-1.67f)<1e-4f){
        float m[16],wide;
        if(read_guest(ctx,destination,m,sizeof(m))&&isfinite(m[0])&&m[0]>0&&
           fabsf(m[5]/m[0]-1.67f)<1e-4f&&m[14]==-1.f&&m[15]==0.f&&
           moon_scene_projection_resolve(5.f/3.f,&wide)){
            float focal=m[5]/wide;
            memcpy(ctx->write_pages[destination>>12]+(destination&4095),&focal,4);
        }
    }
    static struct {uint32_t camera,caller;unsigned samples;} seen[48];
    static unsigned count;
    if(!tracing || ctx->r[15]!=caller) return;
    unsigned slot=0;
    while(slot<count && (seen[slot].camera!=camera || seen[slot].caller!=caller)) ++slot;
    if(slot==count) {
        if(count==48) return;
        seen[count].camera=camera;seen[count++].caller=caller;
    }
    if(seen[slot].samples++>=2) return;
    float matrix[16];if(!read_guest(ctx,destination,matrix,sizeof(matrix))) return;
    fprintf(stderr,"MOON_PROJECTION camera=%08x caller=%08x mode=%u matrix=%08x near=%g far=%g fovy=%g aspect=%g rows=",camera,caller,mode,destination,parameters[0],parameters[1],parameters[2],parameters[3]);
    for(unsigned i=0;i<16;++i) fprintf(stderr,"%s%g",i?",":"",matrix[i]);
    fputc('\n',stderr);
}
extern void __real_f_00359BE0(Context*);
void __wrap_f_00359BE0(Context *ctx) {
    if(ctx->r[15]==0x00359BE0 && !ctx->thumb && ctx->r[14]==0x004A3FD8) {
        float values[4],aspect;memcpy(values,ctx->vfp,sizeof(values));
        if(isfinite(values[0])&&values[0]>0&&values[0]<3.141593f &&
            isfinite(values[2])&&isfinite(values[3])&&values[2]>0&&values[3]>values[2]&&
            moon_scene_projection_resolve(values[1],&aspect)) {
            memcpy(&ctx->vfp[1],&aspect,sizeof(aspect));
            static int reported;
            if(!reported++){fprintf(stderr,"MOON_WIDESCREEN_PROJECTION native_aspect=%g scene_aspect=%g fovy=%g near=%g far=%g\n",values[1],aspect,values[0],values[2],values[3]);}
        }
    }
    static unsigned samples;
    if(trace_enabled() && ctx->r[15]==0x00359BE0 && !ctx->thumb && samples++<16) {
        float values[4];memcpy(values,ctx->vfp,sizeof(values));
        fprintf(stderr,"MOON_PERSPECTIVE caller=%08x matrix=%08x fovy=%g aspect=%g near=%g far=%g pivot=%u\n",ctx->r[14],ctx->r[0],values[0],values[1],values[2],values[3],ctx->r[1]);
    }
    __real_f_00359BE0(ctx);
}
extern void __real_f_00359DB0(Context*);
void __wrap_f_00359DB0(Context *ctx) {
    static unsigned samples;
    if(trace_enabled() && ctx->r[15]==0x00359DB0 && !ctx->thumb && samples++<20) {
        float values[6];memcpy(values,ctx->vfp,sizeof(values));
        fprintf(stderr,"MOON_ORTHOGRAPHIC caller=%08x matrix=%08x bounds=%g,%g,%g,%g near=%g far=%g pivot=%u\n",ctx->r[14],ctx->r[0],values[0],values[1],values[2],values[3],values[4],values[5],ctx->r[1]);
    }
    __real_f_00359DB0(ctx);
}
