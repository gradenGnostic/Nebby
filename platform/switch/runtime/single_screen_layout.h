#pragma once
/* Native single-screen presentation and inverse touch share this geometry.
 * All positions are 1280x720 host pixels; no renderer/game-state heuristics. */
#include <stdint.h>
#include <math.h>
typedef struct {float x,y,width,height;} MoonScreenRect;
static inline MoonScreenRect moon_screen_fit(float x,float y,float w,float h,float aspect) {
    if(w/h>aspect){float fit=h*aspect;x+=(w-fit)*.5f;w=fit;}
    else {float fit=w/aspect;y+=(h-fit)*.5f;h=fit;}
    return (MoonScreenRect){x,y,w,h};
}
static inline MoonScreenRect moon_screen_top(int dual) {
    return moon_screen_fit(0,0,1280,dual?360:720,400.f/240.f);
}
static inline MoonScreenRect moon_screen_bottom(int dual) {
    return dual?moon_screen_fit(0,360,1280,360,320.f/240.f):
        moon_screen_fit(256,72,768,576,320.f/240.f);
}
static inline int moon_screen_touch(MoonScreenRect r,float x,float y,uint16_t* out_x,uint16_t* out_y) {
    if(!isfinite(x)||!isfinite(y)||x<r.x||y<r.y||x>=r.x+r.width||y>=r.y+r.height)return 0;
    *out_x=(uint16_t)((x-r.x)*320.f/r.width);
    *out_y=(uint16_t)((y-r.y)*240.f/r.height);
    return 1;
}
