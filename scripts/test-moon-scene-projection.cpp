#include "scene_projection_policy.h"
#include <cassert>
#include <cmath>
#include <limits>
#include <initializer_list>
#include <cstring>
static float observed=0;
static void observe(float aspect){observed=aspect;}
int main(){
    float result=-1;
    moon_scene_projection_observer(observe);
    moon_scene_projection_host_aspect(5.f/3);
    assert(!moon_scene_projection_resolve(5.f/3,&result));
    assert(result==5.f/3&&observed==result);
    moon_scene_projection_host_aspect(16.f/9);
    assert(moon_scene_projection_resolve(5.f/3,&result));
    assert(std::fabs(result-16.f/9)<1e-6f);
    const float verticalFov=.610865f,nearPlane=30,farPlane=30000;
    const float focalY=1/std::tan(verticalFov/2);
    const float originalX=focalY/(5.f/3),wideX=focalY/result;
    assert(std::fabs(originalX/wideX-16.f/15)<1e-6f);
    assert(nearPlane==30&&farPlane==30000); // No depth-plane input is rewritten.
    result=-1;assert(!moon_scene_projection_resolve(1,&result)&&result==-1);
    assert(!moon_scene_projection_resolve(4.f/3,&result)&&result==-1);
    assert(!moon_scene_projection_resolve(std::numeric_limits<float>::quiet_NaN(),&result));
    assert(!moon_scene_projection_resolve(5.f/3,nullptr));
    moon_scene_projection_host_aspect(std::numeric_limits<float>::infinity());
    assert(!moon_scene_projection_resolve(5.f/3,&result)&&result==5.f/3);

    const float hud[16]={0,2.f/240,0,0,-2.f/400,0,0,0,0,0,.001001f,.001001f,0,0,0,1};
    float p[16];
    auto reset=[&]{std::memcpy(p,hud,sizeof(p));};
    // Wide requested alone is not enough: a verified scene must own the frame.
    moon_scene_projection_host_aspect(16.f/9);
    reset();assert(!moon_hud_projection_resolve(0,p));assert(!std::memcmp(p,hud,sizeof(p)));
    assert(moon_scene_projection_resolve(5.f/3,&result));
    reset();assert(moon_hud_projection_resolve(0,p));
    assert(std::fabs(p[4]-hud[4]*15.f/16)<1e-8f);
    // Composed horizontal size matches 5:3, while world gets extra width.
    assert(std::fabs(p[4]*(16.f/9)-hud[4]*(5.f/3))<1e-8f);
    for(unsigned i=0;i<16;++i)if(i<4||i>7)assert(p[i]==hud[i]);
    for(unsigned display=1;display<4;++display) {
        reset();assert(!moon_hud_projection_resolve(display,p));assert(!std::memcmp(p,hud,sizeof(p)));
    }
    reset();p[15]=0;assert(!moon_hud_projection_resolve(0,p)); // perspective W
    reset();p[4]=-2.f/320;assert(!moon_hud_projection_resolve(0,p)); // bottom canvas
    reset();p[0]=1;assert(!moon_hud_projection_resolve(0,p)); // unknown pivot
    reset();p[10]=NAN;assert(!moon_hud_projection_resolve(0,p));
    assert(!moon_hud_projection_resolve(0,nullptr));
    for(float aspect : {1024.f/599,3440.f/1440,32.f/9}) {
        moon_scene_projection_host_aspect(aspect);
        assert(moon_scene_projection_resolve(5.f/3,&result)&&observed==aspect);
        reset();p[7]=.4f;moon_fit_battle_canvas(p);
        assert(std::fabs(p[7]*result-.4f*(5.f/3))<1e-6f);
        assert(std::fabs(p[4]*result-hud[4]*(5.f/3))<1e-8f);
        assert(p[1]==hud[1]);
    }
    // The next frame and original/F9 fallback must clear the scene contract.
    moon_scene_projection_host_aspect(16.f/9);
    reset();assert(!moon_hud_projection_resolve(0,p));
    moon_scene_projection_host_aspect(5.f/3);
    assert(!moon_scene_projection_resolve(5.f/3,&result));
    reset();assert(!moon_hud_projection_resolve(0,p));assert(!std::memcmp(p,hud,sizeof(p)));
}
