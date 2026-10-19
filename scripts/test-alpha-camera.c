/* Focused ABI/ownership tests; real-game verification is a separate gate. */
#include "../mods/modern-camera/adapters/alpha-sapphire/camera_adapter.c"
#include <assert.h>
uint32_t m029_base;
static unsigned calls;
static McVec3 submitted_eye;
void __real_f_00377984(Context*c){(void)c;}
void __real_m029_f_000D8E0C(Context*c){(void)c;}
void __real_f_0037797C(Context*c){(void)c;}
void __real_f_001483A4(Context*c){
    assert(read_span(c,c->r[1],&submitted_eye,12));
    c->budget-=61;c->r[15]=c->r[14];calls++;
}
static void put(Context*c,uint32_t address,uint32_t value){write_span(c,address,&value,4);}
static void fixture(Context*c){
    renderer=0x8000;manager=0x2000;stereo=0x9000;view=0xa000;
    field_base=0x100000;field_size=0x10000;
    put(c,renderer+0x14,manager);put(c,renderer+0xaa4,stereo);
    put(c,manager+0x48,0x6000);put(c,0x6100,renderer);put(c,0x6060,manager);
    put(c,manager+0x14,0x3000);put(c,0x3010,0x4000);
    put(c,0x4000,2);put(c,0x4008,0);put(c,0x400c,0x5000);put(c,0x5000,0x100100);
    put(c,manager+0x18,0x7000);put(c,0x7000,0);put(c,0x7004,manager);put(c,0x7008,0);
    put(c,0x60f8,0xffff);
}
static void entry(Context*c){c->r[0]=view+0x148;c->r[1]=0xb000;c->r[2]=0xb010;c->r[3]=0xb020;c->r[14]=0x1234;c->r[15]=0x1483a4;c->budget=1000;}
int main(void){
    setenv("NEBBY_MODERN_CAMERA_FOLLOW_PROBE","1",1);
    setenv("NEBBY_MODERN_CAMERA_SMOOTHING","0",1);
    uint8_t memory[20][4096]={0};uint8_t*pages[20];for(unsigned i=0;i<20;i++)pages[i]=memory[i];
    Context c={0};c.read_pages=pages;c.write_pages=pages;fixture(&c);entry(&c);
    const McVec3 eye={0,90,180},up={0,1,0},target={0,0,0};
    write_span(&c,0xb000,&eye,12);write_span(&c,0xb010,&up,12);write_span(&c,0xb020,&target,12);
    modern_camera_host_stick(0,0,0,1);assert(free_field(&c));assert(alpha_camera_apply(&c));
    assert(calls==1&&c.r[15]==0x1234&&modern_camera_capture_requested());
    assert(!memcmp(memory[11],&eye,12)); // Retail input vectors never persist altered.
    modern_camera_host_stick(0,0,0,1.033);modern_camera_host_mouse(100,0,1);entry(&c);
    assert(alpha_camera_apply(&c)&&fabsf(submitted_eye.x)>1);
    assert(!memcmp(memory[11],&eye,12));assert(!memcmp(memory[11]+16,&up,12));assert(!memcmp(memory[11]+32,&target,12));
    assert(calls==2);
    /* Camera-relative axes preserve magnitude; no diagonal clamping. */
    movement_yaw=1.57079632679f;
    float x=0,y=1;alpha_camera_movement(pages,&x,&y);
    assert(fabsf(x+1)<1e-6f&&fabsf(y)<1e-6f);
    x=.3f;y=.4f;alpha_camera_movement(pages,&x,&y);
    assert(fabsf(hypotf(x,y)-.5f)<1e-6f);
    setenv("NEBBY_MODERN_CAMERA_RELATIVE","0",1);
    x=0;y=1;alpha_camera_movement(pages,&x,&y);assert(x==0&&y==1);
    setenv("NEBBY_MODERN_CAMERA_RELATIVE","1",1);
    put(&c,0x4008,0x1234);x=0;y=1;
    alpha_camera_movement(pages,&x,&y);assert(x==0&&y==1);fixture(&c);
    for(unsigned test=0;test<6;test++){
        fixture(&c);entry(&c);
        switch(test){
            case 0:put(&c,0x4008,0x1234);break; // Modal menu.
            case 1:put(&c,0x7000,0x1234);break; // Script/dialogue event.
            case 2:put(&c,0x7008,0x1234);break; // Pending event.
            case 3:put(&c,0x5000,0x200100);break; // Battle/unknown process.
            case 4:put(&c,0x60f8,10);break; // Map transition.
            case 5:put(&c,0x4000,0);break; // Loading.
        }
        assert(!alpha_camera_apply(&c)&&calls==2);
    }
    fixture(&c);entry(&c);c.budget=60;assert(!alpha_camera_apply(&c)&&calls==2);
    fixture(&c);entry(&c);c.r[0]++;assert(!alpha_camera_apply(&c)&&calls==2);
    fixture(&c);entry(&c);pages[11]=0;assert(!alpha_camera_apply(&c)&&calls==2);
    pages[11]=memory[11];fixture(&c);entry(&c);
    put(&c,manager+0x1c,0xc000);put(&c,0xc020,0xd000);put(&c,0xd004,0xc000);
    put(&c,0x1069c,0x11000);put(&c,0x106a0,1);put(&c,0x11004,1);put(&c,0x1100c,255);
    const McVec3 heading={0,0,1};write_span(&c,0x1101c,&heading,12);
    const float matrix[12]={1,0,0,0,0,1,0,-90,0,0,1,-180};write_span(&c,view+0x148,matrix,48);
    uint32_t vfp[32]={0},fpscr=0;c.vfp=vfp;c.fpscr=&fpscr;
    c.r[0]=view+0x178;c.r[1]=view+0x148;c.r[13]=0xf000;c.r[14]=0x315e6c;c.r[15]=0x195dd0;
    Context before=c;uint8_t stack[48];read_span(&c,c.r[13]-48,stack,48);
    before_inverse(&c);assert(calls==3);assert(!memcmp(&c,&before,sizeof(c)));
    assert(!memcmp(memory[14]+4096-48,stack,48)); // Borrowed scratch restored.
    put(&c,0x7000,0x12000);put(&c,0x12010,2);assert(free_field(&c)); // Stopped event does not own input.
    put(&c,0x12010,1);assert(!free_field(&c));
    fixture(&c);entry(&c);mc_follow_reset(&follow);previous=0;
    setenv("NEBBY_MODERN_CAMERA_INVERT_X","1",1);setenv("NEBBY_MODERN_CAMERA_INVERT_Y","1",1);
    modern_camera_host_stick(0,0,0,3);assert(alpha_camera_apply(&c));
    const float pitch=config.pitch;
    modern_camera_host_stick(0,0,0,3.033);modern_camera_host_mouse(100,40,1);entry(&c);
    assert(alpha_camera_apply(&c)&&config.yaw>.2f&&config.pitch>pitch+.05f);
    modern_camera_host_stick(0,0,0,3.066);modern_camera_host_recenter(1);entry(&c);
    assert(alpha_camera_apply(&c)&&fabsf(config.yaw)<1e-6f);
    modern_camera_host_stick(0,0,0,4);assert(!modern_camera_capture_requested());
    x=0;y=1;alpha_camera_movement(pages,&x,&y);assert(x==0&&y==1);
    fixture(&c);entry(&c);config.pitch=-1.2f;
    setenv("NEBBY_MODERN_CAMERA_COLLISION","1",1);
    assert(alpha_camera_apply(&c));assert(submitted_eye.y>=32);
    unsetenv("NEBBY_MODERN_CAMERA_COLLISION");
    puts("Alpha camera ownership, orbit, ABI and input restoration: PASS");
}
