#include "recomp.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "battle_ui.h"
extern void __wrap_f_002E6C68(Context*);
extern void __wrap_f_0030B5D0(Context*);
static uint8_t *pages[1<<20];
static unsigned originals,published,page_snapshot,touch_snapshot,touch_count;
static uint32_t policy=1;
static uint32_t policy_query(void){return policy;}
void __real_f_002E6C68(Context*c){(void)c;originals++;}
void __real_f_002E6D24(Context*c){(void)c;originals++;}
void __real_f_0030B5D0(Context*c){(void)c;originals++;}
static void observer(uint32_t active){published=active;}
static void page_observer(uint32_t state){page_snapshot=state;}
static void touch_observer(uint32_t state){touch_snapshot=state;touch_count++;}
static void put(uint32_t a,uint32_t v){
    if(!pages[a>>12])pages[a>>12]=calloc(1,4096);
    memcpy(pages[a>>12]+(a&4095),&v,4);
}
static void putfloat(uint32_t a,float value){uint32_t bits;memcpy(&bits,&value,4);put(a,bits);}
int main(void){
    Context c={0};c.read_pages=pages;c.write_pages=pages;
    moon_battle_observer(observer);moon_battle_module(0x700000,0x200000);
    moon_battle_page_observer(page_observer);
    moon_battle_touch_observer(touch_observer);
    put(0x100000,0x805318);put(0x100800+4,0x101000);put(0x102000,9);
    c.r[0]=0x100000;c.r[2]=0x100800;c.r[13]=0x102000;
    c.r[14]=0x701000;c.r[15]=0x2e6c68;
    Context saved=c;__wrap_f_002E6C68(&c);assert(!memcmp(&saved,&c,sizeof(c)));
    put(0x110000,0);put(0x110004,0x11d000);put(0x110008,0x111000);
    putfloat(0x11103c,100);putfloat(0x111040,40);
    for(unsigned k=0;k<12;++k)putfloat(0x111048+k*4,k==0||k==5||k==10?1.f:0.f);
    c.r[3]=0x110000;
    setenv("NEBBY_BATTLE_HUD","1",1);setenv("NEBBY_MOD_SINGLE_SCREEN","1",1);__wrap_f_002E6C68(&c);
    put(0x103000+0x14,0x104000);put(0x104000,0x100800);put(0x104004,0x101);
    c.r[0]=0x103000;c.r[1]=0x105000;c.r[2]=2;c.r[3]=0;c.r[15]=0x3113f4;
    saved=c;moon_battle_queue(&c);assert(!memcmp(&saved,&c,sizeof(c)));
    assert(page_snapshot==1);
    assert(touch_count==1);
    assert(touch_snapshot==(1u|(160u<<8)|(120u<<17)|(1u<<25)));
    put(0x673c28,0x106000);put(0x673c30,0x107000);
    put(0x108000+0x88,0x109000);put(0x109000,0x61a254);
    c.r[0]=0x105000;c.r[1]=0x108000;c.r[2]=0x107000;c.r[15]=0x30a210;
    saved=c;__wrap_f_0030B5D0(&c);assert(c.r[2]==0x106000);c.r[2]=saved.r[2];
    assert(!memcmp(&saved,&c,sizeof(c)));assert(published==1);
    // Consumed queues cannot accidentally redirect an unrelated later pass.
    __wrap_f_0030B5D0(&c);assert(c.r[2]==0x107000);
    c.tls=0x1ff82000;
    float projection[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    assert(moon_battle_projection(&c,0x101000,projection));
    assert(projection[1]>0&&projection[1]<2.f/240);
    put(0x11e00c,0x11d000);
    for(unsigned k=0;k<7;k++)put(0x11e080+k*4,0);
    for(unsigned k=0;k<12;k++)putfloat(0x11e048+k*4,k==0||k==5||k==10?1.f:0.f);
    uint32_t saved_matrix[12],value;
    saved=c;assert(moon_battle_pane_begin(&c,0x11e000,saved_matrix)==0);
    assert(!memcmp(&saved,&c,sizeof c));
    memcpy(&value,pages[0x11e048>>12]+(0x11e048&4095),4);assert(value==0x3f800000);
    put(0x112000,0x616108);putfloat(0x11203c,360);putfloat(0x112040,280);
    const char name[28]="BG_Patern_00";
    for(unsigned k=0;k<7;k++){uint32_t bits;memcpy(&bits,name+k*4,4);put(0x112080+k*4,bits);}
    put(0x113000,0x114000);put(0x114008,0x2a08a8);
    c.r[0]=0x112000;c.r[1]=0x113000;c.r[15]=0x2a79b8;c.r[14]=0x556a04;
    saved=c;assert(moon_battle_picture(&c));assert(c.r[15]==c.r[14]);
    c.r[15]=saved.r[15];assert(!memcmp(&saved,&c,sizeof c));
    assert(!moon_battle_projection(&c,0xdeadbeef,projection));
    assert(!moon_battle_picture(&c)); // unrelated layout preserved
    put(0x100060,0x115000);put(0x115014,0x116000);put(0x115018,2);
    put(0x116000,0x100800);put(0x116008,0x117000);put(0x117004,0x118000);
    float secondary[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    assert(moon_battle_projection(&c,0x118000,secondary));
    assert(moon_battle_picture(&c)); // verified secondary/background ownership
    // A separate bottom-screen weather UIView has no button manager.
    const char weather[28]="Battle_BG_01";
    for(unsigned k=0;k<7;k++){uint32_t bits;memcpy(&bits,weather+k*4,4);put(0x112080+k*4,bits);}
    float bottom[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    assert(!moon_battle_projection(&c,0xdeadbeef,bottom));
    c.r[15]=0x2a79b8;assert(moon_battle_picture(&c));
    float top[16]={0,2.f/240,0,0,-2.f/400,0,0,0,0,0,1,0,0,0,0,1};
    assert(!moon_battle_projection(&c,0xdeadbeef,top));
    c.r[15]=0x2a79b8;assert(!moon_battle_picture(&c));
    // Battle-owned move layout without a button-manager constructor.
    put(0x119014,0x11a000);put(0x11a000,0x11b000);put(0x11a004,0x101);put(0x11b004,0x11c000);
    c.r[0]=0x119000;c.r[2]=2;c.r[3]=0;c.r[14]=0x701000;c.r[15]=0x3113f4;
    moon_battle_queue(&c);
    float move[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    assert(moon_battle_projection(&c,0x11c000,move));
    c.r[2]=0;moon_battle_queue(&c);
    float shared[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    assert(!moon_battle_projection(&c,0x11c000,shared)); // shared top HUD retained
    c.r[2]=2;c.r[14]=0x7a13c0;moon_battle_queue(&c);
    assert((page_snapshot&255)==2);
    float cursor_projection[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    assert(!moon_battle_projection(&c,0xdeadbeef,cursor_projection));
    const char cursor_name[28]="Common_Cursor_L";
    for(unsigned k=0;k<7;k++){uint32_t bits;memcpy(&bits,cursor_name+k*4,4);put(0x11e080+k*4,bits);}
    assert(moon_battle_pane_begin(&c,0x11e000,saved_matrix)==1);
    moon_battle_pane_end(&c,0x11e000,saved_matrix);
    memcpy(&value,pages[0x11e048>>12]+(0x11e048&4095),4);assert(value==0x3f800000);
    c.r[2]=0;c.r[14]=0x798304;moon_battle_queue(&c);assert(page_snapshot==0);
    moon_battle_policy_query(policy_query);policy=0;
    moon_battle_module(0x700000,0x200000);assert(published==0&&page_snapshot==0);
    float fallback[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    assert(!moon_battle_projection(&c,0x101000,fallback));
    policy=1;assert(moon_battle_projection(&c,0x101000,fallback));
    setenv("NEBBY_BATTLE_HUD","0",1);
    float single_only[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    assert(moon_battle_projection(&c,0x101000,single_only));
    setenv("NEBBY_MOD_SINGLE_SCREEN","0",1);
    assert(moon_battle_pane_begin(&c,0x11e000,saved_matrix)==0);
    moon_battle_module(0,0);assert(published==0);assert(page_snapshot==0);
    assert(originals==4);puts("Battle native routing: guards, ABI, target, unload pass");
}
