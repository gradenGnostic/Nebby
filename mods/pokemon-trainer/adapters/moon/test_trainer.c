#define _POSIX_C_SOURCE 200809L
#include "recomp.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
void nebby_trainer_before_exp(Context*);
unsigned nebby_trainer_skip_position(Context*);
void moon_trainer_frame(uint8_t*const*,uint8_t*const*,uint32_t,uint32_t*,float*,float*,unsigned);
static uint8_t** pages;
static void put16(uint32_t a,uint16_t v){memcpy(pages[a>>12]+(a&4095),&v,2);}
static uint16_t get16(uint32_t a){uint16_t v;memcpy(&v,pages[a>>12]+(a&4095),2);return v;}
int main(void){
    setenv("NEBBY_TRAINER_ENABLED","1",1);setenv("NEBBY_TRAINER_EXP_MULTIPLIER","10",1);
    Context c={0};c.r[15]=0x31d6c4;c.r[1]=25;c.budget=4;
    nebby_trainer_before_exp(&c);assert(c.r[1]==25);
    c.budget=5;nebby_trainer_before_exp(&c);assert(c.r[1]==250);
    c.r[1]=UINT32_MAX;nebby_trainer_before_exp(&c);assert(c.r[1]==10000000);
    setenv("NEBBY_TRAINER_EXP_MULTIPLIER","1",1);c.r[1]=UINT32_MAX;nebby_trainer_before_exp(&c);assert(c.r[1]==UINT32_MAX);
    setenv("NEBBY_TRAINER_WALK_THROUGH_WALLS","1",1);
    c.r[15]=0x4170e4;c.r[14]=0x39d144;assert(nebby_trainer_skip_position(&c));
    c.r[14]=0x39d278;assert(nebby_trainer_skip_position(&c));
    c.r[14]=0x39d280;assert(!nebby_trainer_skip_position(&c));
    pages=calloc(1u<<20,sizeof(*pages));assert(pages);
    for(unsigned p=0x30000;p<0x30010;++p){pages[p]=calloc(4096,1);assert(pages[p]);}
    uint32_t marker=0x40001;memcpy(pages[0x30000]+0x158,&marker,4);
    put16(0x30002776,100);put16(0x30002778,20);put16(0x30009760,20);
    put16(0x3000bda0,30); // Enemy HP must never change.
    put16(0x30002776+0x330,120);put16(0x30002778+0x330,0);put16(0x30009760+0x330,0);
    setenv("NEBBY_TRAINER_INFINITE_HP","1",1);
    uint32_t buttons=0;float x=0,y=0;
    moon_trainer_frame(pages,pages,0,&buttons,&x,&y,0);assert(get16(0x30009760)==20);
    moon_trainer_frame(pages,pages,1,&buttons,&x,&y,0);
    assert(get16(0x30009760)==65535&&get16(0x30002778)==100);
    assert(get16(0x3000bda0)==30&&get16(0x30009760+0x330)==0);
    setenv("NEBBY_TRAINER_FREE_CAMERA","1",1);buttons=512|1;x=.8f;y=.5f;
    moon_trainer_frame(pages,pages,0,&buttons,&x,&y,1);assert(x==0&&y==0&&buttons==1);
    setenv("NEBBY_TRAINER_ENABLED","0",1);x=.8f;y=.5f;buttons=512;
    moon_trainer_frame(pages,pages,0,&buttons,&x,&y,1);assert(x==.8f&&y==.5f&&buttons==512);
    // Missing guest mappings are a no-op, not a host memory dereference.
    free(pages[0x30000]);pages[0x30000]=NULL;
    setenv("NEBBY_TRAINER_ENABLED","1",1);moon_trainer_frame(pages,pages,1,&buttons,&x,&y,0);
    for(unsigned p=0x30000;p<0x30010;++p)free(pages[p]);free(pages);
}
