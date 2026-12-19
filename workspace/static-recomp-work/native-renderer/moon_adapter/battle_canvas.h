#pragma once
#include <math.h>
/* Native artwork layout policy shared by projection and inverse touch.
 * Uniform scaling keeps the original texture/font proportions unchanged.
 * No framebuffer crops or scene-specific coordinate corrections. */
typedef struct {float x,y,width,height;} BattleCanvas;
static inline BattleCanvas battle_canvas(void){
    const float scale=.55f,native_width=320.f,native_height=240.f;
    const float main_width=400.f,main_height=240.f;
    const float w=native_width*scale/main_width,h=native_height*scale/main_height;
    BattleCanvas out={.50f,.35f,w,h};return out;
}
static inline BattleCanvas battle_moves_canvas(void){BattleCanvas r={.54f,.41f,.44f,.55f};return r;}
/* Same page policy for registered native layouts, queued layouts and inverse
 * touch. Role 2 is the verified MoveSelect page; other native layout roles
 * retain their existing command-canvas policy. */
static inline BattleCanvas battle_page_canvas(unsigned role){
    return role==2?battle_moves_canvas():battle_canvas();
}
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
