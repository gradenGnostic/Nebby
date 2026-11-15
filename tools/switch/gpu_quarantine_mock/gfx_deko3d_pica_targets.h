#pragma once
#include "gfx_deko3d_pica_resources.h"
#include <utility>
namespace Fast::Deko3d {
struct PicaTargetKey {
    uint64_t Namespace=0;
    uint32_t ColorAddress=0,DepthAddress=0,Width=0,Height=0,DepthFormat=0;
};
struct PicaTarget {
    struct Extent { uint32_t Width=0,Height=0; } Alloc;
    DkImage DepthStencil;
    uint64_t Id=0,Version=0;
};
class PicaTargets {
public:
    std::vector<std::pair<PicaTargetKey,PicaTarget>> items;
    template<class F> void ForEach(F f) { for(auto& [key,target]:items) f(key,target); }
};
}
