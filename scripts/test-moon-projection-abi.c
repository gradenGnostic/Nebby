#include "recomp.h"
#include "scene_projection_policy.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

static uint32_t received[6];static unsigned calls;
void __real_f_00359BE0(Context *ctx){memcpy(received,ctx->vfp,sizeof(received));++calls;}
void __real_f_00359DB0(Context *ctx){memcpy(received,ctx->vfp,sizeof(received));++calls;}
void __real_f_004A3F38(Context *ctx){(void)ctx;}
void __wrap_f_00359BE0(Context*);
void __wrap_f_00359DB0(Context*);
static void inputs(Context *ctx,uint32_t *registers,float aspect){
    memset(ctx,0,sizeof(*ctx));memset(registers,0,64*sizeof(uint32_t));
    ctx->vfp=registers;ctx->r[15]=0x00359BE0;ctx->r[14]=0x004A3FD8;
    float args[6]={.610865f,aspect,30,30000,123,456};memcpy(registers,args,sizeof(args));
}
static float value(unsigned slot){float f;memcpy(&f,&received[slot],4);return f;}
int main(void){
    Context ctx;uint32_t registers[64],before[64];
    inputs(&ctx,registers,5.f/3.f);memcpy(before,registers,sizeof(before));
    moon_scene_projection_host_aspect(5.f/3.f);__wrap_f_00359BE0(&ctx);
    assert(!memcmp(before,registers,sizeof(before)));
    inputs(&ctx,registers,5.f/3.f);memcpy(before,registers,sizeof(before));
    moon_scene_projection_host_aspect(16.f/9.f);__wrap_f_00359BE0(&ctx);
    assert(fabsf(value(1)-16.f/9.f)<1e-6f);
    for(unsigned i=0;i<64;++i)if(i!=1)assert(before[i]==registers[i]);
    assert(value(0)==.610865f&&value(2)==30&&value(3)==30000);
    for(unsigned variant=0;variant<6;++variant){
        inputs(&ctx,registers,variant==0?1.f:5.f/3.f);
        if(variant==1)ctx.r[14]=0x004A3F70;
        if(variant==2)ctx.r[15]=0x00359C10;
        if(variant==3)ctx.thumb=1;
        if(variant==4){float invalid=0;memcpy(&registers[2],&invalid,4);}
        if(variant==5){float invalid=NAN;memcpy(&registers[0],&invalid,4);}
        memcpy(before,registers,sizeof(before));__wrap_f_00359BE0(&ctx);
        assert(!memcmp(before,registers,sizeof(before)));
    }
    inputs(&ctx,registers,5.f/3.f);ctx.r[15]=0x00359DB0;
    memcpy(before,registers,sizeof(before));__wrap_f_00359DB0(&ctx);
    assert(!memcmp(before,registers,sizeof(before))&&calls==9);
}
