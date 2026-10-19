/* Native Alpha Sapphire EUR Rev2 camera bridge (Nebby MIT).
 * Ownership offsets are checked through reciprocal runtime links; they are
 * not Moon offsets. See Alpha MOD_PORT_STATE.md for disassembly evidence.
 * LookAt1483A4 is one atomic61-instruction AOT block: original input vectors
 * are restored after its real execution, including budget-yield retries. */
#include "recomp.h"
#include "../../core/modern_camera.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t field_base,field_size,renderer,manager,stereo,view;
static double seconds,last_scan=-100,last_apply=-100,previous;
static float stick_x,stick_y,mouse_x,mouse_y;
static int active,recenter;
static McFollow follow;
static McFollowConfig config;
static float native_yaw,mouse_speed,stick_speed;
static float movement_yaw;
static int player_focus(Context*,McVec3*,McVec3*);
static int invert_x,invert_y;
int alpha_camera_apply(Context*);
static void before_inverse(Context*);
static int read_span(Context*c,uint32_t a,void*out,unsigned n){
    if(!c->read_pages||a>UINT32_MAX-n)return 0;
    for(unsigned i=0;i<n;i++){const uint8_t*p=c->read_pages[(a+i)>>12];if(!p)return 0;((uint8_t*)out)[i]=p[(a+i)&4095];}return 1;
}
static int writable(Context*c,uint32_t a,unsigned n){
    if(!c->write_pages||a>UINT32_MAX-n)return 0;
    for(unsigned i=0;i<n;i++)if(!c->write_pages[(a+i)>>12])return 0;return 1;
}
static void write_span(Context*c,uint32_t a,const void*in,unsigned n){for(unsigned i=0;i<n;i++)c->write_pages[(a+i)>>12][(a+i)&4095]=((const uint8_t*)in)[i];}
static int word(Context*c,uint32_t a,uint32_t off,uint32_t*out){return a&&a<=UINT32_MAX-off-4&&read_span(c,a+off,out,4);}
static int option(const char*key){const char*v=getenv(key);return v&&!strcmp(v,"1");}
static const char* event_name(Context*c,uint32_t event,char name[96]){
    uint32_t tag,type,text;name[0]=0;
    if(word(c,event,0,&tag)&&tag>=4&&read_span(c,tag-4,&type,4)&&word(c,type,4,&text)){
        for(unsigned i=0;i<95;i++){if(!read_span(c,text+i,name+i,1)){name[i]=0;break;}if(!name[i])break;name[i+1]=0;}
    }return name;
}
uint32_t modern_camera_enabled(void){return option("NEBBY_MODERN_CAMERA_FOLLOW_PROBE");}
static float setting(const char*key,float fallback,float lo,float hi){
    const char*v=getenv(key);if(!v)return fallback;char*end;float n=strtof(v,&end);
    return end!=v&&!*end&&isfinite(n)&&n>=lo&&n<=hi?n:fallback;
}
void modern_camera_host_stick(float x,float y,uint32_t center,double time){stick_x=x;stick_y=y;seconds=time;static uint32_t prev;if(center&&!prev)recenter=1;prev=center;}
void modern_camera_host_mouse(float x,float y,uint32_t captured){if(captured){mouse_x+=x;mouse_y+=y;}else{mouse_x=mouse_y=0;}}
void modern_camera_host_recenter(uint32_t held){static uint32_t prev;if(held&&!prev)recenter=1;prev=held;}
uint32_t modern_camera_capture_requested(void){return active&&seconds>=last_apply&&seconds-last_apply<.15;}
void alpha_camera_module(uint32_t base,uint32_t size){if(base!=field_base||size!=field_size){field_base=base;field_size=size;renderer=manager=stereo=view=0;active=0;mc_follow_reset(&follow);}}
static int ownership(Context*c,uint32_t candidate,uint32_t wanted){
    uint32_t gm,map,back,camera,events,event_owner;
    return word(c,candidate,0x14,&gm)&&word(c,gm,0x48,&map)&&
        word(c,map,0x100,&back)&&back==candidate&&word(c,map,0x60,&back)&&back==gm&&
        word(c,candidate,0xaa4,&camera)&&camera==wanted&&
        word(c,gm,0x18,&events)&&word(c,events,4,&event_owner)&&event_owner==gm&&
        (manager=gm,1);
}
static int free_field(Context*c){
    uint32_t pm,handle,state,child,process,tag,events,current,event_state,pending,map,next;
    return field_base&&renderer&&ownership(c,renderer,stereo)&&
        word(c,manager,0x14,&pm)&&word(c,pm,0x10,&handle)&&
        word(c,handle,0,&state)&&state==2&&word(c,handle,8,&child)&&!child&&
        word(c,handle,12,&process)&&word(c,process,0,&tag)&&
        tag>=field_base&&(uint64_t)tag<(uint64_t)field_base+field_size&&
        word(c,manager,0x18,&events)&&word(c,events,0,&current)&&
        (!current||(word(c,current,0x10,&event_state)&&event_state==2))&&
        word(c,events,8,&pending)&&!pending&&word(c,manager,0x48,&map)&&
        word(c,map,0xf8,&next)&&next==0xffff;
}
/* Translate host Circle Pad into the retail camera's basis, only while the
 * checked field owner accepts movement. Menus/scripts keep unmodified input.
 * Borrow page tables for this call only; never retain host/guest pointers. */
void alpha_camera_movement(uint8_t **pages,float *x,float *y){
    const char *relative=getenv("NEBBY_MODERN_CAMERA_RELATIVE");
    Context c={0};c.read_pages=pages;
    if(!modern_camera_enabled()||(relative&&!strcmp(relative,"0"))||
       !modern_camera_capture_requested()||!free_field(&c)||
       !isfinite(*x)||!isfinite(*y))return;
    const float cs=cosf(movement_yaw),sn=sinf(movement_yaw),old_x=*x,old_y=*y;
    *x=cs*old_x-sn*old_y;*y=sn*old_x+cs*old_y;
    if(option("NEBBY_ALPHA_CAMERA_DIAGNOSTIC")){
        static double last=-1;
        if(seconds-last>=.25){
            McVec3 position,facing;
            if(player_focus(&c,&position,&facing)){
                fprintf(stderr,"ALPHA_CAMERA_MOVEMENT input=%g,%g retail=%g,%g delta=%g native=%g position=%g,%g,%g\n",old_x,old_y,*x,*y,movement_yaw,native_yaw,position.x,position.y,position.z);
                last=seconds;
            }
        }
    }
}
static int player_focus(Context*c,McVec3*position,McVec3*facing){
    uint32_t data,models,back,slots,count;
    if(!word(c,manager,0x1c,&data)||!word(c,data,0x20,&models)||
       !word(c,models,4,&back)||back!=data||!word(c,models,0x369c,&slots)||
       !word(c,models,0x36a0,&count)||count>32||!slots)return 0;
    for(unsigned i=0;i<32;i++){
        if(slots>UINT32_MAX-i*0xab0-0x120)return 0;
        uint32_t p=slots+i*0xab0,flags;uint16_t id;
        if(!word(c,p,4,&flags)||!(flags&1)||!read_span(c,p+12,&id,2)||id!=255)continue;
        McVec3 world;
        if(!read_span(c,p+0x114,position,12)||!read_span(c,p+0x1c,facing,12)||!read_span(c,p+0xec,&world,12))return 0;
        if(!isfinite(position->x)||!isfinite(position->y)||!isfinite(position->z)||
           !isfinite(facing->x)||!isfinite(facing->y)||!isfinite(facing->z)||
           !isfinite(world.x)||!isfinite(world.y)||!isfinite(world.z))return 0;
        float norm=facing->x*facing->x+facing->y*facing->y+facing->z*facing->z;
        if(fabsf(norm-1)>.05f||hypotf(hypotf(world.x-position->x,world.y-position->y),world.z-position->z)>64)return 0;
        static int reported;if(!reported){reported=1;fprintf(stderr,"ALPHA_CAMERA_PLAYER object=%08x position=%g,%g,%g facing=%g,%g,%g\n",p,position->x,position->y,position->z,facing->x,facing->y,facing->z);}
        return 1;
    }return 0;
}
static void before_inverse(Context*c){
    if(modern_camera_enabled()&&view&&c->r[15]==0x195dd0&&!c->thumb&&
       c->r[14]==0x315e6c&&c->r[0]==view+0x178&&c->r[1]==view+0x148&&c->budget>=70){
        static int report;uint32_t em=0,event=0,state=0,seq=0;char name[96];
        if(!report){report=1;word(c,manager,0x18,&em);word(c,em,0,&event);word(c,event,0x10,&state);word(c,event,8,&seq);
            fprintf(stderr,"ALPHA_CAMERA_MATRIX_BOUNDARY owner=%08x event=%s state=%u sequence=%u free=%d\n",view,event_name(c,event,name),state,seq,free_field(c));}
        McVec3 focus,facing;float matrix[12];
        if(free_field(c)&&player_focus(c,&focus,&facing)&&read_span(c,c->r[1],matrix,48)&&writable(c,c->r[1],48)){
            int valid=1;for(unsigned i=0;i<12;i++)if(!isfinite(matrix[i]))valid=0;
            for(unsigned row=0;row<3;row++){float norm=0;for(unsigned j=0;j<3;j++)norm+=matrix[4*row+j]*matrix[4*row+j];if(fabsf(norm-1)>.01f)valid=0;}
            for(unsigned a=0;a<3;a++)for(unsigned b=a+1;b<3;b++){float dot=0;for(unsigned j=0;j<3;j++)dot+=matrix[4*a+j]*matrix[4*b+j];if(fabsf(dot)>.01f)valid=0;}
            if(valid){
                McVec3 eye={-matrix[0]*matrix[3]-matrix[4]*matrix[7]-matrix[8]*matrix[11],-matrix[1]*matrix[3]-matrix[5]*matrix[7]-matrix[9]*matrix[11],-matrix[2]*matrix[3]-matrix[6]*matrix[7]-matrix[10]*matrix[11]};
                focus.y+=20;
                const uint32_t ep=c->r[13]-48,upp=ep+16,tp=ep+32;
                if(c->r[13]>=48&&writable(c,ep,48)){
                    uint8_t saved[48];read_span(c,ep,saved,48);
                    const uint32_t saved_r0=c->r[0],saved_r1=c->r[1],saved_r2=c->r[2],saved_r3=c->r[3],saved_pc=c->r[15];
                    /* Reuse the checked orbit/core path; calculate a native
                     * LookAt with the real61-instruction retail leaf. Isolated
                     * registers prevent modifying the inverse call's ABI. */
                    uint32_t vfp[32],fpscr=*c->fpscr;memcpy(vfp,c->vfp,sizeof(vfp));Context call=*c;call.vfp=vfp;call.fpscr=&fpscr;
                    write_span(c,ep,&eye,12);const McVec3 up={0,1,0};write_span(c,upp,&up,12);write_span(c,tp,&focus,12);
                    call.r[0]=saved_r1;call.r[1]=ep;call.r[2]=upp;call.r[3]=tp;call.r[15]=0x1483a4;call.r[14]=0xfffffff0;call.budget=61;call.depth=0;call.exit=0;
                    alpha_camera_apply(&call);
                    write_span(c,ep,saved,48);
                    c->r[0]=saved_r0;c->r[1]=saved_r1;c->r[2]=saved_r2;c->r[3]=saved_r3;c->r[15]=saved_pc;
                }
            }
        }else{active=0;previous=0;mc_follow_reset(&follow);}
    }
}
extern void __real_f_0037797C(Context*);
void __wrap_f_0037797C(Context*c){before_inverse(c);__real_f_0037797C(c);}
static void discover(Context*c,uint32_t camera){
    if(renderer&&ownership(c,renderer,stereo))return;
    if(seconds-last_scan<1)return;last_scan=seconds;
    const uint32_t ranges[][2]={{0x08000000,0x0c000000},{0x14000000,0x1c000000}};
    for(unsigned r=0;r<2;r++)for(uint32_t a=ranges[r][0];a<ranges[r][1];a+=4096){
        const uint8_t*p=c->read_pages[a>>12];if(!p)continue;
        for(unsigned i=0;i<4096;i+=4){uint32_t value;memcpy(&value,p+i,4);
            if(value==camera&&a+i>=0xaa4&&ownership(c,a+i-0xaa4,camera)){
                renderer=a+i-0xaa4;stereo=camera;
                uint32_t pm=0,h=0,state=0,child=0,proc=0,tag=0,em=0,event=0,pending=0,map=0,next=0;
                word(c,manager,0x14,&pm);word(c,pm,0x10,&h);word(c,h,0,&state);word(c,h,8,&child);word(c,h,12,&proc);word(c,proc,0,&tag);
                word(c,manager,0x18,&em);word(c,em,0,&event);word(c,em,8,&pending);word(c,manager,0x48,&map);word(c,map,0xf8,&next);
                fprintf(stderr,"ALPHA_CAMERA_OWNER renderer=%08x manager=%08x stereo=%08x field=%08x+%x state=%u child=%08x tag=%08x event=%08x pending=%08x next=%08x\n",renderer,manager,stereo,field_base,field_size,state,child,tag,event,pending,next);return;
            }
        }
    }
}
extern uint32_t m029_base;
extern void __real_m029_f_000D8E0C(Context*);
void __wrap_m029_f_000D8E0C(Context*c){
    const uint32_t camera=c->r[0],caller=c->r[14];
    const int observe=modern_camera_enabled()&&field_base&&camera==stereo&&c->r[15]==m029_base+0xd8e0c&&!c->thumb;
    __real_m029_f_000D8E0C(c);
    if(observe&&c->r[15]==caller){
        uint32_t node;
        if(word(c,c->r[0],0x258,&node)&&node){
            view=c->r[0];static int reported;
            if(!reported){uint32_t em=0,event=0;char name[96];word(c,manager,0x18,&em);word(c,em,0,&event);
                reported=1;fprintf(stderr,"ALPHA_CAMERA_VIEW_RESOLVED owner=%08x node=%08x event_name=%s free=%d\n",view,node,event_name(c,event,name),free_field(c));}
        }
    }
}
static uint32_t data_owner(Context*c,uint32_t camera){
    uint32_t table,method,op[2],result;
    if(!word(c,camera,0,&table)||!word(c,table,0x54,&method)||!read_span(c,method,op,8))return 0;
    static int reported;
    if(!reported){reported=1;fprintf(stderr,"ALPHA_CAMERA_GETTER method=%08x code=%08x,%08x\n",method,op[0],op[1]);}
    if(op[1]!=0xe12fff1e)return 0;
    if((op[0]&0xfffff000)==0xe5900000)return word(c,camera,op[0]&4095,&result)?result:0;
    if((op[0]&0xfffff000)==0xe2800000){unsigned imm=op[0]&255,rotate=((op[0]>>8)&15)*2;unsigned offset=rotate?(imm>>rotate)|(imm<<(32-rotate)):imm;return camera<=UINT32_MAX-offset?camera+offset:0;}
    return 0;
}
extern void __real_f_00377984(Context*);
void __wrap_f_00377984(Context*c){
    before_inverse(c);
    if(modern_camera_enabled()&&field_base&&c->r[15]==0x377984&&!c->thumb){
        discover(c,c->r[0]);
        if(renderer&&c->r[0]==stereo){
            uint32_t camera=stereo,primary;
            if(word(c,stereo,0x94,&primary)&&primary)camera=primary;
            view=data_owner(c,camera);
            static int reported;
            if(view&&!reported){reported=1;fprintf(stderr,"ALPHA_CAMERA_VIEW owner=%08x free=%d\n",view,free_field(c));}
        }
    }
    __real_f_00377984(c);
}
extern void __real_f_001483A4(Context*);
int alpha_camera_apply(Context*c){
    if(!modern_camera_enabled()||c->r[15]!=0x1483a4||c->thumb||c->budget<61||!view||c->r[0]!=view+0x148)return 0;
    static int identified;
    if(!identified){identified=1;fprintf(stderr,"ALPHA_CAMERA_LOOKAT_BOUNDARY output=%08x caller=%08x free=%d\n",c->r[0],c->r[14],free_field(c));}
    if(!free_field(c)){active=0;previous=0;mc_follow_reset(&follow);return 0;}
    float eye[3],target[3],up[3];
    if(!read_span(c,c->r[1],eye,12)||!read_span(c,c->r[2],up,12)||!read_span(c,c->r[3],target,12)||
       !writable(c,c->r[1],12)||!writable(c,c->r[2],12)||!writable(c,c->r[3],12))return 0;
    for(unsigned i=1;i<=3;i++)if((uint64_t)c->r[i]<((uint64_t)c->r[0]+48)&&((uint64_t)c->r[i]+12)>c->r[0])return 0;
    for(unsigned i=0;i<3;i++)if(!isfinite(eye[i])||!isfinite(target[i])||!isfinite(up[i]))return 0;
    float dx=eye[0]-target[0],dy=eye[1]-target[1],dz=eye[2]-target[2],distance=hypotf(hypotf(dx,dy),dz);
    if(distance<10||distance>10000)return 0;
    native_yaw=atan2f(dx,dz);
    if(!follow.initialized){
        config=(McFollowConfig){setting("NEBBY_MODERN_CAMERA_DISTANCE",180,80,1200),setting("NEBBY_MODERN_CAMERA_HEIGHT",0,-100,300),asinf(dy/distance),native_yaw,setting("NEBBY_MODERN_CAMERA_SMOOTHING",.08,0,.5),0};
        mouse_speed=.0025f*setting("NEBBY_MODERN_CAMERA_MOUSE",1,.05,5);
        stick_speed=2*setting("NEBBY_MODERN_CAMERA_STICK",1,.05,5);
        invert_x=option("NEBBY_MODERN_CAMERA_INVERT_X");invert_y=option("NEBBY_MODERN_CAMERA_INVERT_Y");
        follow.pose=(McPose){{eye[0],eye[1],eye[2]},{target[0],target[1],target[2]},{up[0],up[1],up[2]},0};follow.initialized=1;
    }
    float dt=previous&&seconds>=previous?(float)(seconds-previous):0;previous=seconds;if(dt>.1f)dt=.1f;
    if(recenter){config.yaw=native_yaw;recenter=0;}
    float old_yaw=config.yaw;
    mc_orbit_input(&config,invert_x?-stick_x:stick_x,stick_y,invert_x?-mouse_x:mouse_x,mouse_y,dt,stick_speed,mouse_speed,.15f,invert_y);
    static unsigned input_reports;
    if((mouse_x||mouse_y||fabsf(stick_x)>.15f||fabsf(stick_y)>.15f)&&input_reports++<8)
        fprintf(stderr,"ALPHA_MODERN_CAMERA_INPUT mouse=%g,%g stick=%g,%g yaw=%g->%g pitch=%g\n",mouse_x,mouse_y,stick_x,stick_y,old_yaw,config.yaw,config.pitch);
    mouse_x=mouse_y=0;
    const int ground_guard=option("NEBBY_MODERN_CAMERA_COLLISION");
    /* Use the verified player model, not a guessed offset from camera focus.
     * This is deliberately a local player-height plane, NOT fabricated wall
     * collision. Alpha's real scene-mesh ray query is not mapped yet. */
    McVec3 player,facing;float ground_y=0;
    if(ground_guard){
        if(!player_focus(c,&player,&facing)){active=0;mc_follow_reset(&follow);return 0;}
        ground_y=player.y;
    }
    const int limited=ground_guard?mc_limit_ground_pitch(&config,(McVec3){target[0],target[1],target[2]},ground_y,32):0;
    if(limited<0){
        active=0;mc_follow_reset(&follow);return 0;
    }
    McPose pose;if(!mc_follow_step(&follow,&config,(McVec3){target[0],target[1],target[2]},dt,&pose))return 0;
    if(ground_guard){
        pose.position.y=fmaxf(pose.position.y,ground_y+32);
        follow.pose=pose;
        static unsigned reports;
        if(limited&&reports++<4)fprintf(stderr,"ALPHA_GROUND_GUARD eye_y=%g reference_y=%g clearance=32 wall_queries=0\n",pose.position.y,ground_y);
    }
    /* Use the rendered (smoothed) pose, not the requested orbit angle. */
    movement_yaw=atan2f(pose.position.x-pose.target.x,pose.position.z-pose.target.z)-native_yaw;
    const uint32_t ep=c->r[1],upp=c->r[2],tp=c->r[3];
    write_span(c,ep,&pose.position,12);write_span(c,upp,&pose.up,12);write_span(c,tp,&pose.target,12);
    __real_f_001483A4(c);
    write_span(c,ep,eye,12);write_span(c,upp,up,12);write_span(c,tp,target,12);
    active=1;last_apply=seconds;
    static unsigned reports;if(reports++==0)fprintf(stderr,"ALPHA_MODERN_CAMERA_ACTIVE eye=%g,%g,%g target=%g,%g,%g\n",eye[0],eye[1],eye[2],target[0],target[1],target[2]);
    return 1;
}
