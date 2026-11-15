"""Known-range compatible-depth experiment; no waits or donor edits."""
from gpu_quarantine_adapt import replace_once


def apply_canonical_depth(out):
    p=out/'gfx_deko3d_pica_targets.cpp'
    text=p.read_text()
    text=replace_once(text,'#include "gfx_deko3d_pica_targets.h"',
                      '#include "gfx_deko3d_pica_targets.h"\n#include "nebby_canonical_depth_impl.h"')
    text=replace_once(text,'    dkImageViewDefaults(&stored.DepthView, &stored.DepthStencil);', '''    bool sharedDepth=false;
    if (NebbyCanonicalDepthEnabled() && key.DepthAddress==0x18300000) {
        for (auto& [ownerKey,owner] : mTargets) {
            if (&owner==&stored || ownerKey.ColorAddress!=0x18000000) continue;
            const auto a=NebbyDepthView(ownerKey,owner),b=NebbyDepthView(key,stored);
            if (!Nebby::SwitchPica::DepthAliasOverlap(a,b)) continue;
            sharedDepth=Nebby::SwitchPica::CanShareMoonDepth(a,b);
            if (sharedDepth) stored.DepthStencil=owner.DepthStencil;
            Log("MOON_CANONICAL_DEPTH action=%s frame=%llu ns=%llu color=%08x depth=%08x bytes=%llu native=%ux%u host=%ux%u guest_format=%u owner_id=%llu target_id=%llu owner_gpu=%llx target_gpu=%llx",
                sharedDepth?"share-compatible":"keep-incompatible",(unsigned long long)mDevice->Frame(),
                (unsigned long long)key.Namespace,key.ColorAddress,key.DepthAddress,
                (unsigned long long)Nebby::SwitchPica::DepthAliasBytes(b),key.Width,key.Height,
                stored.Alloc.Width,stored.Alloc.Height,key.DepthFormat,(unsigned long long)owner.Id,
                (unsigned long long)stored.Id,(unsigned long long)dkImageGetGpuAddr(&owner.DepthStencil),
                (unsigned long long)dkImageGetGpuAddr(&stored.DepthStencil));
            break;
        }
    }
    // Each view points to its own stable map metadata; compatible copies name
    // the SAME backing allocation. Targets all live until the existing idle reset.
    dkImageViewDefaults(&stored.DepthView, &stored.DepthStencil);''')
    text=replace_once(text,'    dkCmdBufClearDepthStencil(cmd, true, 1.0F, 0xFF, 0);', '''    // Creation of an alias is NOT a guest clear of the shared depth contents.
    if (!sharedDepth) dkCmdBufClearDepthStencil(cmd, true, 1.0F, 0xFF, 0);''')
    p.write_text(text)
    p=out/'gfx_deko3d_pica_draw.cpp';text=p.read_text()
    text=replace_once(text,'#include "nebby_gpu_quarantine.h"',
                      '#include "nebby_gpu_quarantine.h"\n#include "nebby_canonical_depth_impl.h"')
    text=replace_once(text,'    ++target.Version;\n    mDevice.Checkpoint("draw.target");', '''    ++target.Version;
    if (draw.DepthWriteEnabled || stencilWrites)
        Deko3d::NebbyDepthWritten(mTargets,target,"draw",mDevice.Frame());
    mDevice.Checkpoint("draw.target");''')
    text=replace_once(text,'        ++target.Version; // A depth-only fill also invalidates a texture alias.', '''        ++target.Version; // A depth-only fill also invalidates a texture alias.
        Deko3d::NebbyDepthWritten(mTargets,target,"guest-fill",mDevice.Frame());''')
    text=replace_once(text,'        ++target.Version;\n        ++mCounters.PicaClears;', '''        ++target.Version;
        Deko3d::NebbyDepthWritten(mTargets,target,"explicit-clear",mDevice.Frame());
        ++mCounters.PicaClears;''')
    p.write_text(text)
