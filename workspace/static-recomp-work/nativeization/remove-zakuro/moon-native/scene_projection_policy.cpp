#include "scene_projection_policy.h"
#include "fast/oot3d/scene_presentation_policy.h"
#include <cmath>

namespace {
constexpr float NativeAspect=Fast::Oot3d::kNativeTopScreenAspect;
float wantedAspect=NativeAspect;
float frameSceneAspect=NativeAspect;
MoonSceneProjectionObserver observer=nullptr;
}
extern "C" void moon_scene_projection_host_aspect(float aspect) {
    wantedAspect=std::isfinite(aspect)&&aspect>NativeAspect&&aspect<=32.f/9.f?aspect:NativeAspect;
    frameSceneAspect=NativeAspect;
}
extern "C" void moon_scene_projection_observer(MoonSceneProjectionObserver value) {observer=value;}
extern "C" int moon_scene_projection_resolve(float nativeAspect,float *output) {
    if(!output||!std::isfinite(nativeAspect)||std::fabs(nativeAspect-NativeAspect)>1e-5f) return 0;
    // The frontend already supplies width / height. Preserve vertical FOV and
    // the exact retail matrix when the window cannot expand horizontally.
    *output=wantedAspect==NativeAspect?nativeAspect:wantedAspect;
    frameSceneAspect=wantedAspect;
    if(observer) observer(*output);
    return wantedAspect!=NativeAspect;
}
extern "C" void moon_fit_battle_canvas(float p[16]) {
    // Relocated battle panes already have a verified pivot. Scale their
    // translation too, so the centered 400x240 input canvas remains exact.
    if(frameSceneAspect==NativeAspect)return;
    for(unsigned i=4;i<8;++i)p[i]*=NativeAspect/frameSceneAspect;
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
