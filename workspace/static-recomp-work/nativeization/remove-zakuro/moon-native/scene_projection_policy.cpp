#include "scene_projection_policy.h"
#include "fast/oot3d/scene_presentation_policy.h"
#include <cmath>

namespace {
constexpr float NativeAspect=5.f/3.f,WideAspect=16.f/9.f;
float wantedAspect=NativeAspect;
MoonSceneProjectionObserver observer=nullptr;
}
extern "C" void moon_scene_projection_host_aspect(float aspect) {
    wantedAspect=std::isfinite(aspect)&&std::fabs(aspect-WideAspect)<1e-5f?WideAspect:NativeAspect;
}
extern "C" void moon_scene_projection_observer(MoonSceneProjectionObserver value) {observer=value;}
extern "C" int moon_scene_projection_resolve(float nativeAspect,float *output) {
    if(!output||!std::isfinite(nativeAspect)||std::fabs(nativeAspect-NativeAspect)>1e-5f) return 0;
    const auto policy=Fast::Oot3d::ResolveScenePresentationPolicy(
        wantedAspect==WideAspect?16:5,wantedAspect==WideAspect?9:3,NativeAspect);
    if(!policy.Valid) return 0;
    *output=nativeAspect*policy.HorizontalFovExpansion;
    if(observer) observer(*output);
    return policy.HorizontalFovExpansion!=1.f;
}
