#include "nebby_gpu_quarantine.h"
#include "nebby_gpu_completion.h"
#include "nebby_gpu_quarantine_select.h"
#include "gfx_deko3d_pica_resources.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace Fast::Deko3d {
namespace {
using Nebby::SwitchPica::GpuCompletion;
GpuCompletion timeline;
bool Enabled() {
    const char* s=std::getenv("MOON_GPU_RESOURCE_QUARANTINE");
    return s && s[0]=='1' && s[1]=='\0';
}
struct Retired {
    uint64_t token;
    DkMemBlock memory;
    PicaResources* resources;
    uint32_t slot;
};
// No host allocation when retiring resources inside noexcept donor methods.
// The soft entry limit leaves headroom for the rest of an eviction batch.
std::array<Retired,16384> retired{};
size_t retiredCount=0;
bool failed=false;
uint64_t retainedBytes=0, peakBytes=0, lastProtected=0;
uint64_t snapshots=0, snapshotBytes=0;
unsigned framesLeft=0;
bool armed=false, used=false, active=false;
const void* masterImages=nullptr;
const void* masterSamplers=nullptr;
constexpr uint32_t imageBytes=PicaResources::kMaxImages*sizeof(DkImageDescriptor);
constexpr uint32_t samplerBytes=PicaResources::kMaxSamplers*sizeof(DkSamplerDescriptor);
constexpr uint32_t tableBytes=imageBytes+samplerBytes;
std::vector<uint8_t> previous;
DkGpuAddr snapshot=DK_GPU_ADDR_INVALID;
bool Protect() { return Enabled() && (active || !timeline.safe(lastProtected)); }
void Collect(bool idle=false) {
    auto keep=retired.begin();
    for (auto it=retired.begin();it!=retired.begin()+retiredCount;++it) {
        if (idle || timeline.safe(it->token)) {
            if (it->memory) {
                retainedBytes-=dkMemBlockGetSize(it->memory);
                dkMemBlockDestroy(it->memory);
            } else it->resources->FreeImageSlot(it->slot);
        } else *keep++=*it;
    }
    retiredCount=keep-retired.begin();
}
void Fault(const char* kind) {
    if (failed) return;
    failed=true;
    Log("MOON_QUARANTINE_ABORT kind=%s token=%llu completed=%llu retained=%llu entries=%zu snapshots=%llu snapshot_bytes=%llu",
        kind,(unsigned long long)timeline.latest(),(unsigned long long)timeline.done(),
        (unsigned long long)retainedBytes,retiredCount,(unsigned long long)snapshots,
        (unsigned long long)snapshotBytes);
}
[[noreturn]] void Exhausted(const char* kind) {
    Fault(kind);
    throw std::runtime_error("GPU quarantine stopped: resource budget/coverage failure");
}
}
void NebbyQuarantineBegin(unsigned slot) {
    if (!Enabled()) return;
    timeline.begin(slot);
    Collect();
    active=false;
    if (armed) {
        armed=false;
        // Bounded observable sequence; every frame has its own completion token.
        const char* value=std::getenv("MOON_GPU_RESOURCE_QUARANTINE_FRAMES");
        char* end=nullptr;
        const auto count=value?std::strtoul(value,&end,10):1;
        framesLeft=(count>=1 && count<=120 && (!value || (end && *end=='\0')))?count:1;
        Log("MOON_QUARANTINE_BEGIN token=%llu frames=%u selector=world-depth-geometry scene_not_proven=1",
            (unsigned long long)timeline.latest(),framesLeft);
    }
    if (framesLeft) {
        active=true; --framesLeft; lastProtected=timeline.latest();
    }
    if (used && !active && timeline.safe(lastProtected) && lastProtected) {
        Log("MOON_QUARANTINE_END completed=%llu retained=%llu entries=%zu peak=%llu",
            (unsigned long long)timeline.done(),(unsigned long long)retainedBytes,
            retiredCount,(unsigned long long)peakBytes);
        lastProtected=0;
    }
    snapshot=DK_GPU_ADDR_INVALID;
    previous.clear(); snapshots=0; snapshotBytes=0;
}
void NebbyQuarantineSubmit(unsigned slot) {
    if (!Enabled()) return;
    timeline.submitted(slot);
    if (active && (framesLeft==0 || framesLeft%30==0))
        Log("MOON_QUARANTINE_FRAME token=%llu remaining=%u snapshots=%llu descriptor_bytes=%llu retained=%llu entries=%zu",
            (unsigned long long)timeline.latest(),framesLeft,(unsigned long long)snapshots,
            (unsigned long long)snapshotBytes,(unsigned long long)retainedBytes,retiredCount);
}
uint64_t NebbyQuarantineFenceToken(unsigned slot) { return Enabled()?timeline.owner(slot):0; }
void NebbyQuarantineComplete(unsigned slot,uint64_t token) { if (Enabled()) timeline.complete(slot,token,true); }
void NebbyQuarantineSelect(uint32_t color,uint32_t depth,uint32_t width,uint32_t height,
                           uint64_t vertexKey,bool depthTest,bool depthWrite,
                           uint32_t vertices,uint32_t colorFormat,uint32_t depthFormat) {
    if (Enabled() && !used && Nebby::SwitchPica::IsMoonQuarantineWorld(
        color,depth,width,height,depthTest,depthWrite,vertices,colorFormat,depthFormat)) {
        used=true; armed=true;
        Log("MOON_QUARANTINE_ARM token=%llu next_frame=1 selector=world-depth-geometry vs=%016llx vertices=%u target=%08x depth=%08x",
            (unsigned long long)timeline.latest(),(unsigned long long)vertexKey,vertices,color,depth);
    }
}
void NebbyQuarantineSources(const void* images,const void* samplers) {
    masterImages=images; masterSamplers=samplers;
}
bool NebbyQuarantineBind(Device& device) {
    if (failed) throw std::runtime_error("GPU quarantine stopped; no further GPU work permitted");
    if (!active) return false;
    if (!masterImages || !masterSamplers) Exhausted("descriptor-sources");
    const bool changed=previous.size()!=tableBytes ||
        std::memcmp(previous.data(),masterImages,imageBytes) ||
        std::memcmp(previous.data()+imageBytes,masterSamplers,samplerBytes);
    if (changed) {
        if (snapshotBytes+tableBytes>(32U<<20)) Exhausted("descriptor-snapshot-budget");
        auto span=device.Stream(tableBytes,DK_UNIFORM_BUF_ALIGNMENT);
        if (!span.Cpu) Exhausted("descriptor-stream-allocation");
        std::memcpy(span.Cpu,masterImages,imageBytes);
        std::memcpy(static_cast<uint8_t*>(span.Cpu)+imageBytes,masterSamplers,samplerBytes);
        try {
            previous.assign(static_cast<uint8_t*>(span.Cpu),static_cast<uint8_t*>(span.Cpu)+tableBytes);
        } catch (...) { Exhausted("descriptor-shadow-allocation"); }
        snapshot=span.Gpu; ++snapshots; snapshotBytes+=tableBytes;
    }
    // Rebind even without a mutation: depth-alias passes use their own tables.
    dkCmdBufBindImageDescriptorSet(device.Cmd(),snapshot,PicaResources::kMaxImages);
    dkCmdBufBindSamplerDescriptorSet(device.Cmd(),snapshot+imageBytes,PicaResources::kMaxSamplers);
    // Request the existing upload dependency only when this CPU snapshot is
    // new, not on every draw. Rebinding unchanged tables adds no GPU wait.
    return changed;
}
void NebbyQuarantineDestroy(DkMemBlock block) noexcept {
    if (!block) return;
    if (!Protect()) { dkMemBlockDestroy(block); return; }
    const auto bytes=dkMemBlockGetSize(block);
    if (retiredCount>=8192 || retainedBytes+bytes>(256U<<20)) Fault("retained-image-budget");
    // This was already a live GPU allocation; preserving it allocates no new
    // GPU memory. The C ABI refuses ALL further rendering after Fault().
    if (retiredCount==retired.size()) std::abort(); // emergency fail-stop, never unsafe free
    retired[retiredCount++]={timeline.latest(),block,nullptr,0};
    retainedBytes+=bytes; peakBytes=std::max(peakBytes,retainedBytes);
}
void NebbyQuarantineFree(PicaResources& resources,uint32_t slot) noexcept {
    if (slot<PicaResources::kReservedImages || slot>=PicaResources::kMaxImages) return;
    if (!Protect()) { resources.FreeImageSlot(slot); return; }
    if (retiredCount>=8192) Fault("retired-descriptor-budget");
    if (retiredCount==retired.size()) std::abort();
    retired[retiredCount++]={timeline.latest(),nullptr,&resources,slot};
}
void NebbyQuarantineDrain() noexcept { Collect(true); }
bool NebbyQuarantineHealthy() noexcept { return !failed; }
}
