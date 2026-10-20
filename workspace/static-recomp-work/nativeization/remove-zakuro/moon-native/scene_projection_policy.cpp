#include "scene_projection_policy.h"
#include "fast/oot3d/scene_presentation_policy.h"
#include <cmath>

namespace {
constexpr float NativeAspect=5.f/3.f,WideAspect=16.f/9.f;
float wantedAspect=NativeAspect;
float frameSceneAspect=NativeAspect;
MoonSceneProjectionObserver observer=nullptr;
}
extern "C" void moon_scene_projection_host_aspect(float aspect) {
    wantedAspect=std::isfinite(aspect)&&std::fabs(aspect-WideAspect)<1e-5f?WideAspect:NativeAspect;
    frameSceneAspect=NativeAspect;
}
extern "C" void moon_scene_projection_observer(MoonSceneProjectionObserver value) {observer=value;}
extern "C" int moon_scene_projection_resolve(float nativeAspect,float *output) {
    if(!output||!std::isfinite(nativeAspect)||std::fabs(nativeAspect-NativeAspect)>1e-5f) return 0;
    const auto policy=Fast::Oot3d::ResolveScenePresentationPolicy(
        wantedAspect==WideAspect?16:5,wantedAspect==WideAspect?9:3,NativeAspect);
    if(!policy.Valid) return 0;
    *output=nativeAspect*policy.HorizontalFovExpansion;
    frameSceneAspect=*output;
    if(observer) observer(*output);
    return policy.HorizontalFovExpansion!=1.f;
}
extern "C" int moon_hud_projection_resolve(unsigned display,float p[16]) {
    // The title boundary supplies normalized display identity. Bottom layouts
    // and frames without a verified wide scene keep their exact retail bytes.
    if(display!=0||!p||frameSceneAspect==NativeAspect) return 0;
    for(unsigned i=0;i<16;++i)if(!std::isfinite(p[i]))return 0;
    // Moon's layout camera copies a row-major, pivot-90 orthographic matrix.
    // Check that contract, including affine W and the native canvas aspect;
    // never apply this policy to perspective/world or unknown projections.
    constexpr float epsilon=1e-6f;
    if(std::fabs(p[0])>epsilon||std::fabs(p[2])>epsilon||
       std::fabs(p[5])>epsilon||std::fabs(p[6])>epsilon||
       std::fabs(p[8])>epsilon||std::fabs(p[9])>epsilon||
       std::fabs(p[12])>epsilon||std::fabs(p[13])>epsilon||
       std::fabs(p[14])>epsilon||std::fabs(p[15]-1.f)>epsilon||
       !(p[1]>0.f)||!(p[4]<0.f)||
       std::fabs(std::fabs(p[1]/p[4])-NativeAspect)>1e-4f) return 0;
    // After the 3DS display rotation, clip Y is the visible horizontal axis.
    // Fit the original HUD canvas; scene FOV and guest hitboxes stay separate.
    const float scale=NativeAspect/frameSceneAspect;
    for(unsigned i=4;i<8;++i)p[i]*=scale;
    return 1;
}
