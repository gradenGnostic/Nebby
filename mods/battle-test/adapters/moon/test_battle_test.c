#define _POSIX_C_SOURCE 200809L
#include "recomp.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

void moon_battle_test_frame(uint32_t,uint32_t,uint32_t,uint32_t);
void __wrap_m040_f_00021E80(Context*);
#ifdef NEBBY_BATTLE_TEST_NATIVE_FIXTURE
extern void m040_f_00021E80(Context*);
extern void f_0038A440(Context*);
extern uint32_t m040_base;
// The complete local AOT archive also links unused HID overrides. These must
// never be reached by this fixture; fail rather than simulate a game session.
uint32_t pc_input_buttons(uint32_t phase){(void)phase;abort();}
uint32_t pc_input_vector(uint32_t kind,uint32_t phase){(void)kind;(void)phase;abort();}
float pc_input_axis(uint32_t kind,uint32_t axis){(void)kind;(void)axis;abort();}
void pc_input_trace(uint32_t event,uint32_t value){(void)event;(void)value;abort();}
#else
uint32_t m040_base;
#endif
static uint8_t *pages[1<<20];
static unsigned originals;
void __real_m040_f_00021E80(Context* c){(void)c;++originals;}
static void put(uint32_t address,uint32_t value){
    if(!pages[address>>12])pages[address>>12]=calloc(1,4096);
    memcpy(pages[address>>12]+(address&4095),&value,4);
}
static uint32_t get(uint32_t address){uint32_t value;memcpy(&value,pages[address>>12]+(address&4095),4);return value;}
static Context candidate(void){
    Context c={0};c.read_pages=pages;c.write_pages=pages;c.budget=100;
    c.r[15]=m040_base+0x21e80;c.r[14]=m040_base+0x21c70;
    c.r[0]=0x100100;c.r[13]=0x200000;
    for(unsigned i=4;i<=12;i++)c.r[i]=0x55550000+i;
    c.n=1;c.z=1;c.c=1;c.v=1;return c;
}
static void frame(unsigned request,unsigned allowed,unsigned field,unsigned battle){moon_battle_test_frame(request,allowed,field,battle);}
static void arm(void){frame(1,1,0x8000000,0);}
static void unchanged(Context* c){
    Context before=*c;unsigned calls=originals;
    __wrap_m040_f_00021E80(c);
    assert(originals==calls+1&&!memcmp(c,&before,sizeof before));
}
static void battle_returned(void){frame(0,0,0x8000000,1);frame(0,1,0x8000000,0);}
int main(void){
    m040_base=0x08000000;
    put(m040_base+0x21e80,0xE92D41F0);put(m040_base+0x22598,0xE28DD030);
    put(m040_base+0x2259c,0xE3A00001);put(m040_base+0x225a0,0xE8BD81F0);
    put(0x0038a440,0xE92D41F0);put(0x001048b4,0xE59F0004);
    put(0x001048c0,0x300000);put(0x300000,0x400000);
    put(0x100104,0x400000);put(0x100114,0x500000);put(0x1000fc,0);
    put(0x5000d8,0);put(0x5000e0,0);
    for(unsigned i=0;i<72;i+=4)put(0x200000-72+i,0xdeadbeef);
    unsetenv("NEBBY_BATTLE_TEST");arm();Context c=candidate();unchanged(&c);
    setenv("NEBBY_BATTLE_TEST","true",1);arm();unchanged(&c);
    setenv("NEBBY_BATTLE_TEST","1",1);arm();
    c=candidate();c.r[14]+=4;unchanged(&c);
    c=candidate();c.r[15]=m040_base+0x22598;unchanged(&c); // continuation never reinjected.
    c=candidate();c.thumb=1;unchanged(&c);
    c=candidate();c.exit=EXIT_SVC;unchanged(&c);
    c=candidate();c.budget=0;unchanged(&c); // retain request on budget retry.
    c=candidate();c.r[13]--;unchanged(&c);
    c=candidate();c.write_pages=NULL;unchanged(&c);
    c=candidate();put(0x5000d8,1);unchanged(&c);put(0x5000d8,0);
    put(0x5000e0,1);unchanged(&c);put(0x5000e0,0);
    put(0x1000fc,1);unchanged(&c);put(0x1000fc,0);
    put(0x100104,0x410000);unchanged(&c);put(0x100104,0x400000);
    Context before=c;unsigned calls=originals;__wrap_m040_f_00021E80(&c);
    assert(originals==calls&&c.r[15]==0x38a440&&c.r[14]==m040_base+0x22598);
    assert(c.r[0]==0x400000&&c.r[1]==before.r[13]-72&&c.r[2]==0);
    assert(c.budget==before.budget-13&&c.r[13]==before.r[13]-72&&c.r[4]==before.r[0]);
    assert(c.n==before.n&&c.z==before.z&&c.c==before.c&&c.v==before.v);
    const uint32_t sp=c.r[13];
    for(unsigned i=0;i<0x30;i+=4)assert(get(sp+i)==(i==4?131u:0u));
    for(unsigned i=0;i<5;i++)assert(get(sp+0x30+i*4)==before.r[4+i]);
    assert(get(sp+0x44)==before.r[14]);
#ifdef NEBBY_BATTLE_TEST_NATIVE_FIXTURE
    // Run the actual compiled CallTrainer budget gate, then the actual native
    // field epilogue after simulating a callee return. No game process/assets.
    c.budget=0;f_0038A440(&c);assert(c.exit==EXIT_BUDGET&&c.r[15]==0x38a440&&c.r[13]==sp);
    assert(get(sp+4)==131);c.exit=EXIT_NONE;c.budget=100;
    c.r[15]=m040_base+0x22598;m040_f_00021E80(&c);
    assert(c.r[0]==1&&c.r[13]==before.r[13]&&c.r[15]==before.r[14]);
    for(unsigned i=4;i<=8;i++)assert(c.r[i]==before.r[i]);
    puts("Actual AOT CallTrainer budget gate and native field return epilogue: pass");
#endif
    c=candidate();unchanged(&c);arm();unchanged(&c); // no duplicate while native event starts.
    battle_returned();arm();frame(0,0,0x8000000,0);unchanged(&c);
    arm();frame(0,1,0x9000000,0);unchanged(&c);
    arm();frame(0,1,0,0);unchanged(&c);
    arm();for(unsigned i=0;i<300;i++)frame(0,1,0x8000000,0);unchanged(&c);
    arm();put(m040_base+0x22598,0);unchanged(&c);put(m040_base+0x22598,0xE28DD030);unchanged(&c);
    arm();c.read_pages=NULL;unchanged(&c);c=candidate();unchanged(&c);
    arm();unsetenv("NEBBY_BATTLE_TEST");unchanged(&c);
    for(unsigned i=0;i<(1u<<20);i++)free(pages[i]);
    puts("Trainer test: idle/native caller, signatures, stack ABI, one-shot/in-flight, expiry and budget guards pass");
}
