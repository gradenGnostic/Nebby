#include "scene_projection_policy.h"
#include <cassert>
#include <cmath>
#include <limits>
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
}
