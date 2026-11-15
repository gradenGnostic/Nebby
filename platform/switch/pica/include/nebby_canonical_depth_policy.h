#pragma once
#include <cstdint>
namespace Nebby::SwitchPica {
struct DepthAliasView {
    uint64_t nameSpace;
    uint32_t color,address,width,height,format,hostWidth,hostHeight;
};
inline uint64_t DepthAliasBytes(const DepthAliasView& v) {
    if (!v.width || !v.height || v.width>4096 || v.height>4096) return 0;
    const unsigned bpp=v.format==0?2:(v.format==2?3:(v.format==3?4:0));
    return uint64_t(v.width)*v.height*bpp;
}
inline bool DepthAliasOverlap(const DepthAliasView& a,const DepthAliasView& b) {
    const auto as=DepthAliasBytes(a),bs=DepthAliasBytes(b);
    return a.nameSpace==b.nameSpace && as && bs && uint64_t(a.address)<uint64_t(b.address)+bs &&
           uint64_t(b.address)<uint64_t(a.address)+as;
}
inline bool CanShareMoonDepth(const DepthAliasView& owner,const DepthAliasView& view) {
    return owner.color==0x18000000 && owner.address==0x18300000 && view.address==owner.address &&
        owner.nameSpace==view.nameSpace && owner.format==3 && view.format==3 &&
        owner.width==256 && owner.height==512 && view.width==owner.width && view.height==owner.height &&
        owner.hostWidth && owner.hostHeight && owner.hostWidth==view.hostWidth && owner.hostHeight==view.hostHeight;
}
}
