#pragma once
#include "gfx_deko3d_pica_targets.h"
#include "nebby_canonical_depth_policy.h"
#include <cstdlib>
namespace Fast::Deko3d {
inline bool NebbyCanonicalDepthEnabled() {
    const char* v=std::getenv("MOON_CANONICAL_DEPTH");
    return v && v[0]=='1' && v[1]=='\0';
}
inline Nebby::SwitchPica::DepthAliasView NebbyDepthView(const PicaTargetKey& key,const PicaTarget& target) {
    return {key.Namespace,key.ColorAddress,key.DepthAddress,key.Width,key.Height,key.DepthFormat,
            target.Alloc.Width,target.Alloc.Height};
}
inline void NebbyDepthWritten(PicaTargets& targets,PicaTarget& modified,const char* reason,uint64_t frame) {
    if (!NebbyCanonicalDepthEnabled()) return;
    unsigned aliases=0;
    const auto address=dkImageGetGpuAddr(&modified.DepthStencil);
    targets.ForEach([&](const PicaTargetKey&,PicaTarget& other) {
        if (&other!=&modified && dkImageGetGpuAddr(&other.DepthStencil)==address) {
            // Existing Version covers both color and sampled-depth aliases.
            // Conservative invalidation is preferable to a stale depth copy.
            ++other.Version; ++aliases;
        }
    });
    static unsigned logged=0;
    if (aliases && logged++<32)
        Log("MOON_SHARED_DEPTH_WRITE frame=%llu target_id=%llu gpu=%llx generation=%llu reason=%s other_views=%u",
            (unsigned long long)frame,(unsigned long long)modified.Id,(unsigned long long)address,
            (unsigned long long)modified.Version,reason,aliases);
}
}
