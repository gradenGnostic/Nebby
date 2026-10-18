#include "recomp.h"
#include "scene_projection_policy.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
extern void __wrap_f_001091B0(Context*);
static Context returned;
static int force_exit;
void __real_f_003113F4(Context *ctx){(void)ctx;}
void __real_f_00350018(Context *ctx){(void)ctx;}
void __real_f_002A79B8(Context *ctx){(void)ctx;}
void __real_f_002A0850(Context *ctx){(void)ctx;}
void __real_f_002A0900(Context *ctx){(void)ctx;}
void __real_f_001091B0(Context *ctx){
    // Emulate only the observed copy ABI, not game/UI behavior.
    if(ctx->r[15]==0x001091B0&&!ctx->thumb){
        ctx->r[0]+=4;
        for(unsigned i=0;i<16;++i){
            ctx->vfp[i]=mem_read32(ctx,ctx->r[1]+i*4);
            mem_write32(ctx,ctx->r[0]+i*4,ctx->vfp[i]);
        }
        ctx->r[15]=ctx->r[14];
    }
    ctx->exit=force_exit;
    memcpy(&returned,ctx,sizeof(returned));
}
int main(void){
    Context *ctx=calloc(1,sizeof(*ctx));assert(ctx);
    uint8_t page1[4096]={0},page2[4096]={0};
    uint8_t *pages[3]={NULL,page1,page2};uint32_t registers[64]={0};
    const float native[16]={0,2.f/240,0,0,-2.f/400,0,0,0,0,0,.001001f,.001001f,0,0,0,1};
    memcpy(page2,native,sizeof(native));ctx->read_pages=pages;ctx->write_pages=pages;ctx->vfp=registers;
    for(unsigned test=0;test<10;++test){
        float aspect;
        moon_scene_projection_host_aspect(test==0?5.f/3:16.f/9);
        if(test!=1)moon_scene_projection_resolve(5.f/3,&aspect);
        ctx->r[15]=test==4?0x1091B4:0x1091B0;
        ctx->thumb=test==5;ctx->r[14]=test==6?0x123456:0x3534EC;
        ctx->r[0]=0x1100;ctx->r[1]=0x2000;
        ctx->r[4]=test==7?0x1200:0x1100-0x14;ctx->r[6]=test==3?1:0;
        force_exit=test==8;
        // Every call copies from the unmodified source; repeated draws cannot
        // compound the scale. Non-entry delegates preserve their own state.
        memcpy(page1+0x104,native,sizeof(native));
        __wrap_f_001091B0(ctx);
        assert(!memcmp(ctx,&returned,sizeof(*ctx)));
        assert(!memcmp(page2,native,sizeof(native)));
        float result[16];memcpy(result,page1+0x104,sizeof(result));
        for(unsigned i=0;i<16;++i){
            float expected=native[i];
            if((test==2||test==9)&&i>=4&&i<8)expected*=15.f/16;
            assert(fabsf(result[i]-expected)<1e-8f);
        }
    }
    free(ctx);return 0;
}
