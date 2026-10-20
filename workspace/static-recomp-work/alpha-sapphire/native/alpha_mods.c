/* Alpha Sapphire EUR Rev2 native adaptation. No Moon addresses/layouts.
 * Entry points verified against the owner's decoded b7f9ce60... executable.
 * Sango Plugin's renderer address documentation was a research lead only;
 * its v1.4 addresses are NOT the Rev2 addresses used here. */
#include "recomp.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "alpha_projection_policy.h"
static float wanted_aspect=5.f/3;
static void (*aspect_observer)(float);
void alpha_mod_host_frame(float aspect){wanted_aspect=aspect;}
void alpha_mod_observer(void(*observer)(float)){aspect_observer=observer;}
extern void alpha_camera_module(uint32_t,uint32_t) __attribute__((weak));
void alpha_mod_field_module(uint32_t base,uint32_t size){if(alpha_camera_module)alpha_camera_module(base,size);}
static int write_span(Context *ctx,uint32_t address,const void *in,unsigned size){
    if(!ctx->write_pages||address>UINT32_MAX-size)return 0;
    for(unsigned i=0;i<size;i++)if(!ctx->write_pages[(address+i)>>12])return 0;
    for(unsigned i=0;i<size;i++)ctx->write_pages[(address+i)>>12][(address+i)&4095]=((const uint8_t*)in)[i];
    return 1;
}

static int read_span(Context *ctx,uint32_t address,void *out,unsigned size){
    if(!ctx->read_pages||address>UINT32_MAX-size)return 0;
    for(unsigned i=0;i<size;i++){
        const uint8_t *page=ctx->read_pages[(address+i)>>12];
        if(!page)return 0;
        ((uint8_t*)out)[i]=page[(address+i)&4095];
    }
    return 1;
}
static int tracing(void){const char*v=getenv("NEBBY_ALPHA_MOD_TRACE");return v&&!strcmp(v,"1");}
static int first_pair(uint32_t caller,uint32_t owner,uint32_t seen[48][2],unsigned *count){
    for(unsigned i=0;i<*count;i++)if(seen[i][0]==caller&&seen[i][1]==owner)return 0;
    if(*count==48)return 0;
    seen[*count][0]=caller;seen[(*count)++][1]=owner;return 1;
}
extern void __real_f_00393740(Context*);
void __wrap_f_00393740(Context *ctx){
    static unsigned samples;static uint32_t seen[48][2];
    if(aspect_observer&&ctx->r[15]==0x393740&&!ctx->thumb&&
       (ctx->r[14]==0x377ad8||ctx->r[14]==0x377af8)){
        float p[16];
        if(read_span(ctx,ctx->r[1],p,sizeof(p))&&p[0]==0&&p[5]==0&&p[1]>0&&p[4]<0&&p[14]==-1&&p[15]==0){
            const float aspect=-p[1]/p[4];
            if(fabsf(aspect-16.f/9)<.006f&&fabsf(wanted_aspect-16.f/9)<1e-5f)aspect_observer(16.f/9);
            else if(fabsf(aspect-5.f/3)<.006f)aspect_observer(5.f/3);
        }
    }
    if(tracing()&&ctx->r[15]==0x393740&&!ctx->thumb&&first_pair(ctx->r[14],ctx->r[0],seen,&samples)){
        float matrix[16];
        if(read_span(ctx,ctx->r[1],matrix,sizeof(matrix))){
            fprintf(stderr,"ALPHA_PROJECTION caller=%08x camera=%08x matrix=",ctx->r[14],ctx->r[0]);
            for(unsigned i=0;i<16;i++)fprintf(stderr,"%s%g",i?",":"",matrix[i]);
            fputc('\n',stderr);
        }
    }
    __real_f_00393740(ctx);
}
extern void __real_f_001483A4(Context*);
extern int alpha_camera_apply(Context*) __attribute__((weak));
void __wrap_f_001483A4(Context *ctx){
    if(alpha_camera_apply&&alpha_camera_apply(ctx))return;
    static unsigned samples;static uint32_t seen[48][2];
    if(tracing()&&ctx->r[15]==0x1483a4&&!ctx->thumb&&first_pair(ctx->r[14],ctx->r[1],seen,&samples)){
        float eye[3],up[3],target[3];
        if(read_span(ctx,ctx->r[1],eye,sizeof(eye))&&read_span(ctx,ctx->r[2],up,sizeof(up))&&read_span(ctx,ctx->r[3],target,sizeof(target)))
            fprintf(stderr,"ALPHA_LOOKAT caller=%08x eye=%g,%g,%g up=%g,%g,%g target=%g,%g,%g\n",ctx->r[14],eye[0],eye[1],eye[2],up[0],up[1],up[2],target[0],target[1],target[2]);
    }
    __real_f_001483A4(ctx);
}
extern void __real_f_00315DD4(Context*);
void __wrap_f_00315DD4(Context *ctx){
    static uint32_t seen[48][2];static unsigned count;
    float matrix[16];uint32_t resource,vtable,method,parameters[20];
    const uint32_t object=ctx->r[0];
    if(tracing()&&ctx->r[15]==0x315dd4&&!ctx->thumb&&object<=UINT32_MAX-0x264&&
       read_span(ctx,object+0x1a8,matrix,sizeof(matrix))&&matrix[14]==-1&&matrix[15]==0&&
       read_span(ctx,object+0x260,&resource,4)&&read_span(ctx,resource,&vtable,4)&&
       vtable<=UINT32_MAX-0x10&&read_span(ctx,vtable+12,&method,4)&&
       read_span(ctx,resource,parameters,sizeof(parameters))&&first_pair(method,resource,seen,&count)){
        fprintf(stderr,"ALPHA_CAMERA_RESOURCE object=%08x resource=%08x method=%08x words=",object,resource,method);
        for(unsigned i=0;i<20;i++)fprintf(stderr,"%s%08x",i?",":"",parameters[i]);
        fputc('\n',stderr);
    }
    __real_f_00315DD4(ctx);
}
extern void __real_f_0030A700(Context*);
void __wrap_f_0030A700(Context *ctx){
    static struct{uint32_t address;AlphaAspect aspect;} entries[96];static unsigned count,replacement;
    uint32_t parameters;float values[4];
    if(ctx->r[15]==0x30a700&&!ctx->thumb&&ctx->r[0]<=UINT32_MAX-0x20&&
       read_span(ctx,ctx->r[0]+0x1c,&parameters,4)&&parameters<=UINT32_MAX-0x14&&
       read_span(ctx,parameters+4,values,sizeof(values))&&
       isfinite(values[0])&&isfinite(values[1])&&isfinite(values[3])&&
       values[0]>0&&values[1]>values[0]&&values[3]>0&&values[3]<3.141593f){
        unsigned i=0;for(;i<count;i++)if(entries[i].address==parameters)break;
        if(i==count&&fabsf(values[2]-5.f/3)<.005f){
            if(count<96)++count;else i=replacement++%96;
            entries[i].address=parameters;entries[i].aspect=(AlphaAspect){0};
        }
        if(i<count){
            float aspect;
            if(alpha_aspect_resolve(&entries[i].aspect,values[2],wanted_aspect,&aspect)&&aspect!=values[2]&&
               write_span(ctx,parameters+12,&aspect,sizeof(aspect))){
                static unsigned reports;
                if(reports++<8)fprintf(stderr,"ALPHA_WIDESCREEN_PROJECTION resource=%08x native=%g aspect=%g near=%g far=%g fov=%g\n",parameters,entries[i].aspect.native,aspect,values[0],values[1],values[3]);
            }
        }
    }
    __real_f_0030A700(ctx);
}
