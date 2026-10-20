/* Moon EUR1.0 adapter. Read original registers only at verified AOT entries;
 * let retail code perform level caps, stat recalculation and serialization. */
#include "recomp.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static unsigned setting(const char* key,unsigned fallback,unsigned maximum) {
    const char* value=getenv(key);char* end;
    if(!value||!*value)return fallback;
    unsigned long n=strtoul(value,&end,10);
    return *end||n>maximum?fallback:(unsigned)n;
}
unsigned nebby_trainer_enabled(void) { return setting("NEBBY_TRAINER_ENABLED",0,1); }
unsigned nebby_trainer_option(const char* key) { return nebby_trainer_enabled()&&setting(key,0,1); }
void nebby_trainer_before_exp(Context* ctx) {
    /* BUDGET at the retail prologue consumes five instructions. Don't scale
       again when execution retries the same entry after a budget yield. */
    if(ctx->r[15]==0x0031D6C4u && !ctx->thumb && ctx->budget>=5 && nebby_trainer_enabled()) {
        unsigned multiplier=setting("NEBBY_TRAINER_EXP_MULTIPLIER",1,100);
        if(multiplier<1)multiplier=1;
        uint64_t increased=(uint64_t)ctx->r[1]*multiplier;
        // Valid Gen7 experience totals are below this bound. Keep the retail
        // current+delta addition from overflowing before its level100 cap.
        if(multiplier>1)ctx->r[1]=(uint32_t)(increased>10000000u?10000000u:increased);
    }
}
/* Verified EUR1.0 field collision correction calls. Skip exactly those calls
 * to BaseModel::SetPosition, matching the retail no-collision behavior. */
unsigned nebby_trainer_skip_position(Context* ctx) {
    return nebby_trainer_option("NEBBY_TRAINER_WALK_THROUGH_WALLS") && !ctx->thumb &&
       ctx->r[15]==0x004170E4u && (ctx->r[14]==0x0039D144u || ctx->r[14]==0x0039D278u);
}
extern unsigned nebby_trainer_override_version(void) __attribute__((weak));
unsigned nebby_trainer_abi(void) { return nebby_trainer_override_version ? nebby_trainer_override_version() : 0; }
static float camera_motion[3];
void moon_trainer_camera_motion(float out[3]) { memcpy(out,camera_motion,sizeof(camera_motion)); }
static int read_bytes(uint8_t*const* pages,uint32_t address,void* out,unsigned size) {
    if(!pages || address>UINT32_MAX-(size-1))return 0;
    for(unsigned i=0;i<size;++i){const uint8_t* p=pages[(address+i)>>12];if(!p)return 0;((uint8_t*)out)[i]=p[(address+i)&4095];}return 1;
}
static int writable(uint8_t*const* pages,uint32_t address,unsigned size) {
    if(!pages || address>UINT32_MAX-(size-1))return 0;
    for(unsigned i=0;i<size;++i)if(!pages[(address+i)>>12])return 0;
    return 1;
}
static void write_hp(uint8_t*const* pages,uint32_t address,uint16_t hp) {
    for(unsigned i=0;i<2;++i)pages[(address+i)>>12][(address+i)&4095]=((uint8_t*)&hp)[i];
}
void moon_trainer_frame(uint8_t*const* reads,uint8_t*const* writes,uint32_t battle_base,
                        uint32_t* buttons,float* x,float* y,unsigned camera_active) {
    camera_motion[0]=*x;camera_motion[1]=*y;
    camera_motion[2]=((*buttons&512)!=0)-((*buttons&256)!=0);
    if(camera_active && nebby_trainer_option("NEBBY_TRAINER_FREE_CAMERA")) {
        *x=0;*y=0;*buttons&=~(16u|32u|64u|128u|256u|512u);
    }
    if(!battle_base || !nebby_trainer_option("NEBBY_TRAINER_INFINITE_HP"))return;
    uint32_t marker;if(!read_bytes(reads,0x30000158u,&marker,4)||marker!=0x40001u)return;
    /* Only the six friendly battle slots; enemy slots start at 3000BDA0.
       Fainted slots remain fainted. Retail SetHp clamps battle results on exit. */
    for(unsigned i=0;i<6;++i){
        uint32_t actual=0x30009760u+i*0x330u,display=0x30002778u+i*0x330u;
        uint16_t hp,max,shown;
        if(!read_bytes(reads,actual,&hp,2)||!read_bytes(reads,display-2,&max,2)||
           !read_bytes(reads,display,&shown,2)||!hp||!max||max>3000||shown>max||
           !writable(writes,actual,2)||!writable(writes,display,2))continue;
        write_hp(writes,actual,UINT16_MAX);write_hp(writes,display,max);
    }
}
