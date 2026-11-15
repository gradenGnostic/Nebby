/* Real Moon adapter with mocked original guest function bodies, never a game
 * launch. Exercises checked ownership, guest vector writes and Joy-Con axes. */
#include "camera_input.h"
#include "../../mods/modern-camera/adapters/moon/camera_probe.c"
#include <assert.h>
uint32_t m040_base=0x08000000;
static unsigned lookats,raycasts;
static McVec3 submitted;
void __real_f_0040D03C(Context*c){(void)c;}
void __real_f_004A3CF4(Context*c){(void)c;}
void __real_f_004A5674(Context*c){(void)c;}
void __real_f_0036C140(Context*c){(void)c;}
void __real_m040_f_0006FC94(Context*c){++raycasts;c->r[0]=0;c->r[15]=c->r[14];}
void m040_f_0006FC94(Context*c){__wrap_m040_f_0006FC94(c);}
void __real_m040_f_0005BCD0(Context*c){(void)c;}
void __real_m040_f_00035DEC(Context*c){c->r[0]=99;}
void __real_m040_f_000338B0(Context*c){(void)c;}
void __real_f_0040D2F8(Context*c){++lookats;assert(vector(c,c->r[1],(float*)&submitted));}
static void put(Context*c,uint32_t a,uint32_t w){memcpy(c->write_pages[a>>12]+(a&4095),&w,4);}
static void pose(Context*c) {
    float eye[3]={0,130,600},focus[3]={0,0,0};
    memcpy(c->write_pages[12],eye,12);memcpy(c->write_pages[12]+16,focus,12);
    c->r[0]=0x4000;c->r[1]=0xc000;c->r[2]=0xc010;c->r[4]=0x5000;
    c->r[14]=m040_base+0x33AFC;c->r[15]=0x40D2F8;c->r[13]=0x18000;
}
int main(void) {
    setenv("NEBBY_MODERN_CAMERA_FOLLOW_PROBE","1",1);
    setenv("NEBBY_MODERN_CAMERA_COLLISION","1",1);
    setenv("NEBBY_MODERN_CAMERA_SMOOTHING","0",1);
    static uint8_t memory[32][4096];static uint8_t* pages[32];
    for(unsigned i=0;i<32;++i)pages[i]=memory[i];
    uint32_t vfp[32]={0},fpscr=0;
    Context c={.read_pages=pages,.write_pages=pages,.vfp=vfp,.fpscr=&fpscr};
    // Manager -> camera unit -> camera/controller -> verified player target.
    put(&c,0x1004,0);put(&c,0x1008,UINT32_MAX);put(&c,0x100c,0x2000);
    put(&c,0x2004,1);put(&c,0x2008,0x4000);put(&c,0x200c,0x5000);
    put(&c,0x50f4,0x6000);put(&c,0x6000,0x7000);put(&c,0x7030,m040_base+0x87550);
    put(&c,0x6150,0x8000);put(&c,0x80d8,0);put(&c,0x80e0,0);put(&c,0x4068,0);
    put(&c,0x83a0,0);put(&c,0x839c,0x9000); // one collision scene
    put(&c,0x80f8,0xa000);put(&c,0xa004,0xb000);float one=1;uint32_t bits;memcpy(&bits,&one,4);put(&c,0xb044,bits);
    c.r[15]=m040_base+0x338B0;c.r[14]=m040_base+0x36604;c.r[5]=0x1000;
    __wrap_m040_f_000338B0(&c);assert(field_manager==0x1000);
    assert(moon_camera_axis(0)==0 && moon_camera_axis(INT32_MAX)==1 && moon_camera_axis(INT32_MIN)==-1);
    assert(moon_camera_axis(32767)>.999f && moon_camera_axis(-32768)==-1);
    pose(&c);modern_camera_host_stick(0,0,0,1);__wrap_f_0040D2F8(&c);
    assert(lookats==1 && camera_active && raycasts>0 && fabsf(submitted.x)>1);
    McVec3 first=submitted;
    // Right Joy-Con stick orbit changes live game LookAt, not a renderer matrix.
    pose(&c);modern_camera_host_stick(moon_camera_axis(32767),0,0,1.05);__wrap_f_0040D2F8(&c);
    assert(fabsf(first.x-submitted.x)>1);first=submitted;
    pose(&c);modern_camera_host_stick(0,moon_camera_axis(32767),0,1.10);__wrap_f_0040D2F8(&c);
    assert(fabsf(first.y-submitted.y)>1);
    // R3 uses authoritative player quaternion to return behind the player.
    pose(&c);modern_camera_host_stick(0,0,1,1.15);__wrap_f_0040D2F8(&c);
    assert(fabsf(submitted.x)<.01f && submitted.z<0);
    // Short R3 press caught by HID history also recenters next update.
    pose(&c);modern_camera_host_stick(1,0,0,1.2);__wrap_f_0040D2F8(&c);assert(fabsf(submitted.x)>1);
    modern_camera_host_recenter(1);modern_camera_host_recenter(0);
    pose(&c);modern_camera_host_stick(0,0,0,1.25);__wrap_f_0040D2F8(&c);assert(fabsf(submitted.x)<.01f);
    // Collision helper preserves guest register context, VFP and scratch stack.
    pose(&c);Context before=c;uint8_t saved[4096];memcpy(saved,memory[23],4096);
    float fraction=0;assert(moon_collision(&c,(McVec3){0,40,0},(McVec3){0,50,600},8,&fraction)==0);
    assert(!memcmp(&before,&c,sizeof(c)) && !memcmp(saved,memory[23],4096));
    // Scripted event / action / animation or unknown target fails to retail.
    const uint32_t blocked[]={0x80d8,0x80e0,0x4068,0x1004};
    for(unsigned i=0;i<4;++i){
        put(&c,blocked[i],1);pose(&c);modern_camera_host_stick(1,1,0,2+i*.05);__wrap_f_0040D2F8(&c);
        assert(submitted.x==0 && submitted.y==130 && submitted.z==600 && !camera_active);
        put(&c,blocked[i],0);
    }
    put(&c,0x7030,0);pose(&c);__wrap_f_0040D2F8(&c);assert(submitted.x==0 && !camera_active);
    put(&c,0x7030,m040_base+0x87550);
    // A continuation enters the original body without camera side effects.
    pose(&c);c.r[15]=0x40D3F0;__wrap_f_0040D2F8(&c);assert(submitted.x==0 && submitted.z==600);
    // Unmapped vector destinations retain retail rather than writing.
    pose(&c);pages[12]=NULL;modern_camera_host_stick(0,0,0,3);
    follow_probe(&c);pages[12]=memory[12];assert(memory[12][0]==0);
    puts("Moon camera: real adapter, Joy-Con normalization/orbit/pitch/R3/history, collision isolation, ownership and continuations passed");
}
