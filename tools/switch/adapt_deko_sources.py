#!/usr/bin/env python3
"""Generate Switch adaptations of the pinned deko3d donor sources.

The donor stays untouched. Adaptations are documented and hash-asserted:
- 720p window regardless of docked mode (Ryubing accepts the handheld size)
- Preserve the donor clip-space convention required by its compiled shaders.
"""
import hashlib
import sys
from pathlib import Path
from pica_bind_cache_adapt import apply_bind_cache
from gpu_capture_adapt import apply_gpu_capture
from gpu_quarantine_adapt import apply_quarantine
from canonical_depth_adapt import apply_canonical_depth

BACKENDS = "runtime/three_ds_recomp/src/fast/backends"


def main():
    donor = Path(sys.argv[1])
    out = Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    backend = donor / BACKENDS
    init = (backend / "gfx_deko3d.cpp").read_text()
    docked = "const bool docked = appletGetOperationMode() == AppletOperationMode_Console;"
    assert init.count(docked) == 1, "donor Init docked selection changed"
    init = init.replace(docked, "const bool docked = false; // Nebby Switch: 720p window")
    init = init.replace('namespace Fast {', '''namespace Fast::Deko3d { void NebbyGpuAliasesShutdown(PicaResources&); }
namespace Fast {''', 1)
    assert init.count('        mTargets.Shutdown();') == 1
    init = init.replace('        mTargets.Shutdown();',
                        '        Deko3d::NebbyGpuAliasesShutdown(mResources);\n        mTargets.Shutdown();')
    (out / "gfx_deko3d.cpp").write_text(
        "// Generated Switch adaptation of the pinned donor; donor untouched.\n" + init)
    device = (backend / "gfx_deko3d_device.cpp").read_text()
    flags = "deviceMaker.flags = DkDeviceFlags_DepthMinusOneToOne | DkDeviceFlags_OriginUpperLeft;"
    assert device.count(flags) == 1, "donor device flags changed"
    callback = 'void DebugCallback(void*, const char* context, DkResult result, const char* message) {'
    assert device.count(callback) == 1
    device = device.replace(callback, callback + '''
    // Validation can repeat per command; retain first failures without an
    // unbounded logging queue. The release library does not call this hook.
    static std::atomic<unsigned> messages{0};
    const unsigned n = messages.fetch_add(1, std::memory_order_relaxed);
    if (n >= 256U) {
        if (n == 256U) Log("deko3d debug: validation message cap reached (256)");
        return;
    }
''')
    # Prior flag removal was not isolated from consoleInit's window conflict.
    # The shader pack explicitly emits [-w,w] Z; keep its matching device mode.
    (out / "gfx_deko3d_device.cpp").write_text(
        "// Generated Switch adaptation of the pinned donor; donor untouched.\n" + device)
    targets = (backend / "gfx_deko3d_pica_targets.cpp").read_text()
    # Preserve the normal donor clear. A prior synthetic whole-target yellow
    # test exercised scanout, but could not validate source offsets or draws.
    anchor = "    return {bestKey, best};\n}"
    assert targets.count(anchor) == 1, "donor FindColor changed"
    fallback = """    if (best == nullptr) {
        // Only whole tiled-row aliases are image-blit candidates. The caller
        // also validates format, pitch and the full copied rectangle.
        for (auto& [key, target] : mTargets) {
            if (key.Namespace != targetNamespace) continue;
            const uint64_t rowBytes = uint64_t(key.Width) * 8U * PicaColorBytesPerPixel(key.ColorFormat);
            const uint64_t bytes = static_cast<uint64_t>(key.Width) * key.Height * PicaColorBytesPerPixel(key.ColorFormat);
            if (colorAddress >= key.ColorAddress &&
                colorAddress < static_cast<uint64_t>(key.ColorAddress) + bytes && rowBytes &&
                (colorAddress - key.ColorAddress) % rowBytes == 0U) {
                bestKey = &key;
                best = &target;
                break;
            }
        }
    }
    return {bestKey, best};\n}"""
    targets = targets.replace(anchor, fallback)
    (out / "gfx_deko3d_pica_targets.cpp").write_text(
        "// Generated Switch adaptation of the pinned donor; donor untouched.\n" + targets)
    draw = (backend / "gfx_deko3d_pica_draw.cpp").read_text()
    draw = draw.replace('#include <switch.h>', """#include <switch.h>
#include <chrono>
#include <cstdlib>
#include "nebby_pica_bind_cache.h"
#include "nebby_pica_profile.h"
#include "nebby_depth_alias_impl.h"
#include "nebby_moon_outlines_impl.h"
""", 1)
    anchor = """    rasterizer.cullMode = !cull.Enabled ? DkFace_None : (cull.CullFront ? DkFace_Front : DkFace_Back);
    rasterizer.frontFace = cull.FrontCcw ? DkFrontFace_CCW : DkFrontFace_CW;
"""
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, anchor + """    // Reversible diagnostic: render both faces to distinguish a subset of
    // culled background geometry from missing/black geometry.
    const char* disableCulling = std::getenv("MOON_DISABLE_CULLING");
    if (disableCulling && disableCulling[0]=='1' && disableCulling[1]=='\\0') {
        rasterizer.cullMode = DkFace_None;
    }
    static unsigned loggedCullModes = 0;
    const unsigned cullBit = 1U << ((unsigned(draw.CullMode)&3U) + (draw.FramebufferFlipped ? 4U : 0U));
    if (!(loggedCullModes & cullBit)) {
        loggedCullModes |= cullBit;
        Deko3d::Log("MOON_CULL_APPLIED env=%s guest=%u flipped=%d effective=%u front=%u",
            disableCulling?disableCulling:"unset",unsigned(draw.CullMode),int(draw.FramebufferFlipped),
            unsigned(rasterizer.cullMode),unsigned(rasterizer.frontFace));
    }
""")

    # v33 visibility candidate: ordinary image/descriptor/shader invalidations
    # did not include L2, whereas the physically good readback path did. Keep
    # the dependency on-GPU: no image allocation, SD output or queue-idle wait.
    visibility_anchor = '''    if (flags != 0U || mode != DkBarrier_None) {
        mDevice.Checkpoint("barrier.before", static_cast<uint64_t>(mode), flags);'''
    assert draw.count(visibility_anchor) == 1
    draw = draw.replace(visibility_anchor, '''    if (flags != 0U) {
        flags |= DkInvalidateFlags_L2Cache;
        mode = DkBarrier_Full;
        static unsigned visibilityLogs = 0;
        if (visibilityLogs++ < 4U)
            Deko3d::Log("MOON_GPU_VISIBILITY full_dependency=1 l2=1 cpu_wait=0 flags=%x",flags);
    }
''' + visibility_anchor)

    anchor = '    ++mCounters.PicaScanouts;'
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, '''    if (!overlay) {
        Deko3d::NebbyDrawStagePreviews(mDevice,mShaders);
        // The next scene draw/scanout rebinds viewport, shaders and uniforms.
    }
''' + anchor)
    anchor = '''    if (coverage.Depth) {
        const auto [depth, stencil]'''
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, '''    if (coverage.Depth) {
        ++target.Version; // A depth-only fill also invalidates a texture alias.
        const auto [depth, stencil]''')
    anchor = '''    std::string why;
    if (!mResources.Prepare(draw, mDrawResources, &why)) {'''
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, '''    std::string why;
    const bool skipMoonOutline=Deko3d::NebbyTraceMoonOutline(draw);
    // Do not prepare textures, aliases, uniforms or streams for a pass that is
    // omitted entirely. Must stay before any resource work.
    if(skipMoonOutline) {
        ++mCounters.PicaDrawsSkipped;
        return true;
    }
    std::array<DkResHandle,3> gpuAliases{};
    std::array<Renderer3ds::PicaTextureView,3> cpuTextures{};
    size_t cpuTextureCount=0;
    for (const auto& texture:draw.Textures) {
        const PicaTargetKey* sourceKey=nullptr;
        PicaTarget* source=nullptr;
        bool depthAlias=false;
        unsigned candidates=0;
        // Current attachment takes priority over older targets sharing a depth
        // address. Only exact full-size native aliases are implemented here.
        const auto choose=[&](const PicaTargetKey& candidate,PicaTarget& image) {
            if (candidate.Namespace!=key.Namespace || texture.NativeType!=0) return;
            const bool depth=&image==target && Nebby::SwitchPica::ExactAlias(texture.PhysicalAddress,candidate.DepthAddress,
                texture.Width,texture.Height,candidate.Width,candidate.Height,texture.NativeFormat,
                candidate.DepthFormat,texture.MaxMipLevel,true);
            const bool color=Nebby::SwitchPica::ExactAlias(texture.PhysicalAddress,candidate.ColorAddress,
                texture.Width,texture.Height,candidate.Width,candidate.Height,texture.NativeFormat,
                candidate.ColorFormat,texture.MaxMipLevel,false);
            if (depth || color) { ++candidates;sourceKey=&candidate;source=&image;depthAlias=depth; }
        };
        mTargets.ForEach([&](const auto& candidate,auto& image) {
            choose(candidate,image);
        });
        const unsigned beforeCurrent=candidates;
        choose(key,*target);
        if(candidates==beforeCurrent && candidates>1)
            return reject("ambiguous GPU color texture alias ownership");
        if (source) {
            ApplyPendingPicaFills(*sourceKey,*source);
            if(texture.Slot>=gpuAliases.size() || !Deko3d::NebbyAliasTexture(
                mDevice,mResources,mShaders,*source,depthAlias,texture,gpuAliases[texture.Slot],&why))
                return reject(why.empty()?"GPU texture alias failed":why.c_str());
            mBoundTarget=nullptr; // Conversion bound a different render target.
        } else {
            if(cpuTextureCount>=cpuTextures.size()) return reject("too many CPU textures");
            cpuTextures[cpuTextureCount++]=texture;
        }
    }
    auto preparationDraw=draw;
    preparationDraw.Textures={cpuTextures.data(),cpuTextureCount};
    if (!mResources.Prepare(preparationDraw, mDrawResources, &why)) {''')
    anchor = '''    ++mCounters.PicaDrawsPrepared;'''
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, '''    for(size_t slot=0;slot<gpuAliases.size();++slot)
        if(gpuAliases[slot])mDrawResources.Textures[slot]=gpuAliases[slot];
''' + anchor)
    assert draw.count('    mTargets.Reset();') == 1
    draw = draw.replace('    mTargets.Reset();',
                        '    Deko3d::NebbyGpuAliasesShutdown(mResources);\n    mTargets.Reset();')
    # Opt-in bounded readbacks inspect real GPU images, not guest VRAM.
    diagnostic = r'''
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "nebby_pica_transfer_alias.h"
namespace {
void NebbyReadback(Fast::Deko3d::Device& device, const DkImageView& view,
                   uint32_t width, uint32_t height, const char* stage, uint64_t call) {
    const uint32_t bytes = width * height * 4U;
    if (!bytes || bytes > 16U * 1024U * 1024U) return;
    DkMemBlock block = device.MakeBlock((bytes + 4095U) & ~4095U,
        DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached, "diagnostic readback");
    if (!block) return;
    auto* cpu = static_cast<unsigned char*>(dkMemBlockGetCpuAddr(block));
    std::memset(cpu, 0xCD, bytes);
    const DkImageRect rect = {0, 0, 0, width, height, 1};
    // deko3d rowLength is a byte pitch, not a pixel count.
    const DkCopyBuf buffer = {dkMemBlockGetGpuAddr(block), width * 4U, height};
    dkCmdBufBarrier(device.Cmd(), DkBarrier_Full, 0);
    dkCmdBufCopyImageToBuffer(device.Cmd(), &view, &rect, &buffer, 0);
    dkCmdBufBarrier(device.Cmd(), DkBarrier_Full, DkInvalidateFlags_L2Cache);
    device.Submit();
    device.WaitIdle();
    uint64_t hash = 14695981039346656037ULL, rgb = 0, changed = 0;
    for (uint32_t i = 0; i < bytes; ++i) {
        hash = (hash ^ cpu[i]) * 1099511628211ULL;
        changed += cpu[i] != 0xCD;
    }
    for (uint32_t i = 0; i < bytes; i += 4)
        rgb += (cpu[i] | cpu[i+1] | cpu[i+2]) != 0;
    Fast::Deko3d::Log("NEBBY_READBACK stage=%s call=%llu size=%ux%u stride=%u format=RGBA8 linear=1 bytes=%u rgb_nonblack=%llu changed=%llu fnv=%016llx",
        stage, (unsigned long long)call, width, height, width*4, bytes,
        (unsigned long long)rgb, (unsigned long long)changed, (unsigned long long)hash);
    char path[256];
    const char* directory = std::getenv("NEBBY_MOON_READBACK_DIR");
    if (!directory) directory = "sdmc:/switch/oot3dre/logs";
    std::snprintf(path, sizeof(path), "%s/readback-%04llu-%s.rgba",
        directory, (unsigned long long)call, stage);
    if (FILE* file = std::fopen(path, "wb")) {
        std::fwrite(cpu, 1, bytes, file);
        std::fclose(file);
    }
    dkMemBlockDestroy(block);
}
}
'''
    namespace = "namespace Fast {"
    assert draw.count(namespace) == 1, "donor draw namespace changed"
    draw = draw.replace(namespace, diagnostic + "\n" + namespace)
    probe_anchor = "    const PicaDisplayCopy copy{"
    assert draw.count(probe_anchor) == 1
    draw = draw.replace(probe_anchor, '''    static const bool readbacks = [] {
        if (std::getenv("NEBBY_MOON_PERFORMANCE")) return false;
        if (std::getenv("NEBBY_MOON_READBACK_DIR")) return true;
        FILE* f = std::fopen("sdmc:/switch/oot3dre/config/nebby_readback", "rb");
        if (!f) return false;
        std::fclose(f); return true;
    }();
    // Consecutive calls sample both top and bottom, rather than always one
    // screen when transfers alternate in pairs.
    static uint32_t initialProbes = 0;
    static uint32_t totalProbes = 0;
    const bool scheduled = transferCall == 120U || transferCall == 121U ||
        transferCall == 480U || transferCall == 481U ||
        transferCall == 840U || transferCall == 841U ||
        transferCall == 1200U || transferCall == 1201U;
    const bool probe = readbacks && totalProbes < 12U && (initialProbes++ < 4U || scheduled);
    if (probe) {
        ++totalProbes;
        LogPicaProgramCounters("nebby-readback");
        Deko3d::Log("NEBBY_TRANSFER src=%08x target=%08x offset=%u guest=%ux%u host=%ux%u dst=%08x out=%ux%u flags=%08x source_tiling=deko_block_linear",
            transfer.InputPhysicalAddress, key->ColorAddress,
            transfer.InputPhysicalAddress-key->ColorAddress, key->Width, key->Height,
            source->Extent.Width, source->Extent.Height, transfer.OutputPhysicalAddress,
            plan.OutputWidth, plan.OutputHeight, transfer.Flags);
        NebbyReadback(mDevice, source->ColorView, source->Extent.Width, source->Extent.Height, "target", transferCall);
    }
''' + probe_anchor)
    output_anchor = "    display->ContentWidth = plan.ContentWidth;"
    assert draw.count(output_anchor) == 1
    draw = draw.replace(output_anchor, '''    if (probe) NebbyReadback(mDevice, display->View, plan.ContentWidth, plan.ContentHeight, "output", transferCall);
''' + output_anchor)
    # A missing source must return false so NativeGpu executes its genuine
    # memory-to-memory transfer fallback. Never report a no-copy success.
    plan_anchor = "    PicaDisplay* display = mTargets.GetDisplay("
    assert draw.count(plan_anchor) == 1
    draw = draw.replace(plan_anchor, '''    uint32_t sourceRow = 0;
    if (transfer.InputPhysicalAddress != key->ColorAddress) {
        // A whole-tile-row rebase preserves Morton layout. Other offsets
        // require guest-memory reconciliation, not an origin-zero blit.
        const auto row = Nebby::SwitchPica::TiledTransferRow(key->ColorAddress,
            transfer.InputPhysicalAddress, key->Width, key->Height,
            Deko3d::PicaColorBytesPerPixel(key->ColorFormat), key->ColorFormat,
            transfer.InputWidth, transfer.OutputHeight, transfer.Flags);
        if (!row)
            return reject("PICA transfer alias is not an aligned in-bounds tiled rectangle");
        sourceRow = static_cast<uint32_t>(uint64_t(*row) * source->Extent.Height / key->Height);
        if (uint64_t(sourceRow) + plan.SourceHeight > source->Extent.Height)
            return reject("PICA transfer alias exceeds host target");
    }
''' + plan_anchor)
    host_anchor = "    const PicaDisplayCopy copy{"
    assert draw.count(host_anchor) == 1
    draw = draw.replace(host_anchor, '''    const auto hostY = Nebby::SwitchPica::TransferHostY(source->Extent.Height, sourceRow, plan.SourceHeight);
    if (!hostY) return reject("PICA transfer host rectangle out of bounds");
    if (probe) Deko3d::Log("NEBBY_TRANSFER_RECT guest_row_host_scaled=%u host_y=%u width=%u height=%u",
        sourceRow, *hostY, plan.SourceWidth, plan.SourceHeight);
''' + host_anchor)
    rect = "const DkImageRect sourceRect = {0, 0, 0, plan.SourceWidth, plan.SourceHeight, 1};"
    assert draw.count(rect) == 1
    draw = draw.replace(rect, "const DkImageRect sourceRect = {0, *hostY, 0, plan.SourceWidth, plan.SourceHeight, 1};")
    repeated = "if (mPicaLean && display->LastCopy.Valid() && display->LastCopy == copy)"
    assert draw.count(repeated) == 1
    draw = draw.replace(repeated, "if (transfer.InputPhysicalAddress == key->ColorAddress && mPicaLean && display->LastCopy.Valid() && display->LastCopy == copy)")
    # Profiling only: accumulate prepare vs command-recording nanoseconds.
    needle = '    std::array<DkResHandle,3> gpuAliases{};\n'
    assert draw.count(needle) == 1
    draw = draw.replace(needle, '    const auto nebbyPrepareStart = std::chrono::steady_clock::now();\n' + needle)
    needle = '    ++mCounters.PicaDrawsPrepared;\n'
    assert draw.count(needle) == 1
    draw = draw.replace(needle, '    Deko3d::NebbyPrepareNs += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - nebbyPrepareStart).count());\n' + needle)
    needle = '    if (RecordPicaDraw(draw, program, key, *target)) {\n'
    assert draw.count(needle) == 1
    draw = draw.replace(needle, '    const auto nebbyRecordStart = std::chrono::steady_clock::now();\n    if (RecordPicaDraw(draw, program, key, *target)) {\n')
    needle = '    mDevice.Checkpoint("draw", mCalls.Draws, draw.VertexCount);\n'
    assert draw.count(needle) == 1
    draw = draw.replace(needle, '    Deko3d::NebbyRecordNs += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - nebbyRecordStart).count());\n' + needle)
    draw = apply_gpu_capture(draw)
    (out / "gfx_deko3d_pica_draw.cpp").write_text(
        "// Generated Switch adaptation of the pinned donor; donor untouched.\n" + draw)
    apply_quarantine(backend, out)
    apply_canonical_depth(out)
    print("deko3d adaptations:", hashlib.sha256(init.encode()).hexdigest()[:16],
          hashlib.sha256(device.encode()).hexdigest()[:16])


if __name__ == "__main__":
    main()
