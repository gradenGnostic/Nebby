#include "recomp.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "battle_ui.h"
#include "battle_presentation.h"
extern void __wrap_f_002E6C68(Context*);
extern void __wrap_f_0030B5D0(Context*);
static uint8_t *pages[1<<20];
static unsigned originals,published,page_snapshot,z_snapshot,touch_snapshot,touch_count;
static uint32_t policy=1;
static uint32_t policy_query(void){return policy;}
void __real_f_002E6C68(Context*c){(void)c;originals++;}
void __real_f_002E6D24(Context*c){(void)c;originals++;}
void __real_f_0030B5D0(Context*c){(void)c;originals++;}
static void observer(uint32_t active){published=active;}
static void page_observer(uint32_t state){page_snapshot=state;}
static void z_observer(uint32_t state){z_snapshot=state;}
static void touch_observer(uint32_t state){touch_snapshot=state;touch_count++;}
static void put(uint32_t a,uint32_t v){
    if(!pages[a>>12])pages[a>>12]=calloc(1,4096);
    memcpy(pages[a>>12]+(a&4095),&v,4);
}
static void putfloat(uint32_t a,float value){uint32_t bits;memcpy(&bits,&value,4);put(a,bits);}
static void putname(uint32_t a,const char*name){
    char text[28]={0};strncpy(text,name,sizeof text-1);
    for(unsigned k=0;k<7;k++){uint32_t bits;memcpy(&bits,text+4*k,4);put(a+0x80+4*k,bits);}
}
int main(void){
    Context c={0};c.read_pages=pages;c.write_pages=pages;
    moon_battle_observer(observer);moon_battle_module(0x700000,0x200000);
    moon_battle_page_observer(page_observer);
    moon_battle_z_observer(z_observer);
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
    assert(touch_count==0); // Hidden bounding panes do not own valid world transforms.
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
    put(0x11f000,0x616108);put(0x11f00c,0x11d000);
    putfloat(0x11f03c,84);putfloat(0x11f040,80);
    for(unsigned k=0;k<12;k++)putfloat(0x11f048+k*4,k==0||k==5||k==10?1.f:0.f);
    putfloat(0x11f054,30);putfloat(0x11f064,20);
    const char thick[28]="BG_Thick";
    for(unsigned k=0;k<7;k++){uint32_t bits;memcpy(&bits,thick+k*4,4);put(0x11f080+k*4,bits);}
    assert(moon_battle_pane_begin(&c,0x11f000,saved_matrix)==0);
    assert(touch_count==1);
    assert(touch_snapshot==(1u|(190u<<8)|(100u<<17)|(1u<<25)));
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
    put(0x11e000,0x616108); // Real Picture pane, not an internal glyph continuation.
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
    put(0x357644,0x672044);put(0x672044,0x130000);put(0x130000,0x131000);
    put(0x131000,0x804ff8);put(0x131060,0x132000);
    put(0x132014,0x133000);put(0x132018,1);put(0x133000,0x134000);put(0x134004,0x135000);
    float message[16]={0,2.f/240,0,0,-2.f/400,0,0,0,0,0,1,0,0,0,0,1};
    float hp[16];memcpy(hp,message,sizeof hp);policy=5;
    assert(!moon_battle_projection(&c,0x135000,message)); // Shared HP camera is never resized.
    assert(message[1]==2.f/240&&message[4]==-2.f/400);
    put(0x136000,0x615fc8);putname(0x136000,"Plt_Msg");
    put(0x137000,0x6160ac);put(0x13700c,0x136000);putname(0x137000,"Window_00");
    for(unsigned k=0;k<12;k++)putfloat(0x137048+4*k,k==0||k==5||k==10?1.f:0.f);
    saved=c;assert(moon_battle_pane_begin(&c,0x137000,saved_matrix)==1);
    assert(!memcmp(&saved,&c,sizeof c));
    float moved;memcpy(&moved,pages[0x137048>>12]+(0x137048&4095),4);assert(fabsf(moved-.78f)<1e-6f);
    memcpy(&moved,pages[0x137054>>12]+(0x137054&4095),4);assert(fabsf(moved+44.f)<1e-4f);
    moon_battle_pane_end(&c,0x137000,saved_matrix);
    memcpy(&value,pages[0x137048>>12]+(0x137048&4095),4);assert(value==0x3f800000);
    put(0x13700c,0);assert(!moon_battle_pane_begin(&c,0x137000,saved_matrix)); // Same window name, HP subtree.
    put(0x13700c,0x136000);put(0x136000,0x615f5c);
    assert(!moon_battle_pane_begin(&c,0x137000,saved_matrix)); // Must be the verified Parts class.
    put(0x136000,0x615fc8);
    assert(!moon_battle_projection(&c,0xdeadbeef,hp));assert(hp[4]==-2.f/400);
    assert(!moon_battle_pane_begin(&c,0x137000,saved_matrix)); // Wrong owner/core.
    policy=1;assert(!moon_battle_projection(&c,0x135000,hp));
    assert(!moon_battle_pane_begin(&c,0x137000,saved_matrix)); // Original-art fallback.
    setenv("NEBBY_BATTLE_HUD","0",1);
    float single_only[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    assert(moon_battle_projection(&c,0x101000,single_only));
    // A MoveSelect layout discovered through CreateButtonManager must use the
    // same moves recipe as a queue-only layout, its cursor and inverse touch.
    // Previously this path always used the command canvas.
    put(0x140000,0x80548c);put(0x141004,0x142000);
    c.r[0]=0x140000;c.r[2]=0x141000;c.r[3]=0;
    c.r[13]=0x102000;c.r[14]=0x701000;c.r[15]=0x2e6c68;
    const unsigned before_move_constructor=originals;
    __wrap_f_002E6C68(&c);
    assert(originals==before_move_constructor+1);
    float registered_move[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    assert(moon_battle_projection(&c,0x142000,registered_move));
    assert(fabsf(registered_move[1]-(2.f/240)*.55f)<1e-6f);
    assert(fabsf(registered_move[4]-(-2.f/320)*.44f)<1e-6f);
    assert(fabsf(registered_move[3]-(1.f-2.f*.41f-.55f))<1e-6f);
    assert(fabsf(registered_move[7]-(1.f-2.f*.54f-.44f))<1e-6f);
    // Modern moves reflow only real named Parts; game matrices are restored.
    policy=5;
    float modern[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    assert(moon_battle_projection(&c,0x142000,modern));
    assert(modern[1]==2.f/240&&modern[4]==-2.f/320);
    put(0x150000,0x615fc8);putname(0x150000,"PartsSkill_00");
    put(0x151000,0x616168);putname(0x151000,"TextBox_00");put(0x15100c,0x150000);
    for(unsigned k=0;k<12;k++)putfloat(0x151048+k*4,k==0||k==5||k==10?1.f:0.f);
    putfloat(0x151054,75);putfloat(0x151064,72);
    saved=c;assert(moon_battle_pane_begin(&c,0x151000,saved_matrix)==1);
    assert(!memcmp(&saved,&c,sizeof c));
    memcpy(&moved,pages[0x151048>>12]+(0x151048&4095),4);assert(moved>0&&moved<1);
    moon_battle_pane_end(&c,0x151000,saved_matrix);
    memcpy(&moved,pages[0x151054>>12]+(0x151054&4095),4);assert(moved==75);
    // Nested glyph/renderer owner dispatch is not a pane, even inside moves.
    put(0x151000,0xdeadbeef);assert(!moon_battle_pane_begin(&c,0x151000,saved_matrix));
    // Native Z entries keep their card and replace the matching base-move cell.
    put(0x152000,0x615fc8);putname(0x152000,"PartsZenryoku_01");
    put(0x153000,0x616168);putname(0x153000,"TextBox_00");put(0x15300c,0x152000);
    for(unsigned k=0;k<12;k++)putfloat(0x153048+k*4,k==0||k==5||k==10?1.f:0.f);
    saved=c;assert(moon_battle_pane_begin(&c,0x153000,saved_matrix)==1);
    assert(z_snapshot==(1u|(2u<<1)));
    float z_expected[12]={1,0,0,0,0,1,0,0,0,0,1,0};
    battle_piece_matrix(z_expected,battle_z_card_piece(1));
    memcpy(&moved,pages[0x153054>>12]+(0x153054&4095),4);assert(fabsf(moved-z_expected[3])<1e-4f);
    memcpy(&moved,pages[0x153064>>12]+(0x153064&4095),4);assert(fabsf(moved-z_expected[7])<1e-4f);
    assert(!memcmp(&saved,&c,sizeof c));
    moon_battle_pane_end(&c,0x153000,saved_matrix);
    // Only the old L+A hint at its verified position is removed.
    put(0x154000,0x616168);putname(0x154000,"TextBox_00");
    putfloat(0x154054,156);putfloat(0x154064,110);
    assert(moon_battle_pane_begin(&c,0x154000,saved_matrix)==-1);
    c.r[15]=0x3113f4;c.r[2]=0;c.r[14]=0x798304;
    moon_battle_queue(&c);assert(z_snapshot==(1u|(2u<<1)));
    moon_battle_queue(&c);assert(z_snapshot==0);
    setenv("NEBBY_MOD_SINGLE_SCREEN","0",1);
    assert(moon_battle_pane_begin(&c,0x11e000,saved_matrix)==0);
    moon_battle_module(0,0);assert(published==0);assert(page_snapshot==0);
    assert(originals==5);
    for(unsigned i=0;i<(1u<<20);i++)free(pages[i]);
    puts("Battle native routing: guards, ABI, target, unload and registered move recipe pass");
}
