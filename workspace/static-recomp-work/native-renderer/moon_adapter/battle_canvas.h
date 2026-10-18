#pragma once
#include <math.h>
/* One native-canvas layout policy shared by projection and inverse touch.
 * Half-size 320x240 controls anchored in the 400x240 main-screen canvas.
 * No framebuffer crops or scene-specific coordinate corrections. */
typedef struct {float x,y,width,height;} BattleCanvas;
/* Real command IDs recovered from Moon's Btn_* Parts, not UI enum order. */
static inline BattleCanvas battle_command_rect(unsigned id){
    const unsigned row=id==0?0:id==1?1:id==2?2:3;
    BattleCanvas r={.745f,.48f+row*.12f,.225f,.105f};return r;
}
static inline int battle_command_hit(float x,float y){
    if(!isfinite(x)||!isfinite(y))return -1;
    for(unsigned id=0;id<4;id++){
        BattleCanvas r=battle_command_rect(id);
        if(x>=r.x&&x<r.x+r.width&&y>=r.y&&y<r.y+r.height)return (int)id;
    }return -1;
}
static inline BattleCanvas battle_canvas(void){
    const float scale=.5f,native_width=320.f,native_height=240.f;
    const float main_width=400.f,main_height=240.f;
    const float w=native_width*scale/main_width,h=native_height*scale/main_height;
    BattleCanvas out={1.f-w,1.f-h,w,h};return out;
}
static inline BattleCanvas battle_moves_canvas(void){BattleCanvas r={.49f,.28f,.48f,.68f};return r;}
static inline int battle_canvas_projection_rect(float p[16],BattleCanvas r){
    if(!p)return 0;
    for(unsigned i=0;i<16;++i)if(!isfinite(p[i]))return 0;
    const float e=1e-6f;
    if(fabsf(p[0])>e||fabsf(p[2])>e||fabsf(p[5])>e||fabsf(p[6])>e||
       fabsf(p[12])>e||fabsf(p[13])>e||fabsf(p[14])>e||fabsf(p[15]-1.f)>e||
       p[1]<=0||p[4]>=0)return 0;
    /* Pivot-90 projection: clip X is screen vertical, clip Y horizontal;
     * both positive clip axes point towards the top/left after scanout. */
    for(unsigned i=0;i<4;++i)p[i]*=r.height;
    for(unsigned i=4;i<8;++i)p[i]*=r.width;
    p[3]+=1.f-2.f*r.y-r.height;
    p[7]+=1.f-2.f*r.x-r.width;
    return 1;
}
static inline int battle_canvas_projection(float p[16]){return battle_canvas_projection_rect(p,battle_canvas());}
