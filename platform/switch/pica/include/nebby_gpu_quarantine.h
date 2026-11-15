#pragma once
#include <deko3d.h>
#include <cstdint>
namespace Fast::Deko3d {
class Device;
class PicaResources;
void NebbyQuarantineBegin(unsigned slot);
void NebbyQuarantineSubmit(unsigned slot);
uint64_t NebbyQuarantineFenceToken(unsigned slot);
void NebbyQuarantineComplete(unsigned slot, uint64_t token);
void NebbyQuarantineSelect(uint32_t color, uint32_t depth, uint32_t width,
                           uint32_t height, uint64_t vertexKey, bool depthTest,
                           bool depthWrite,uint32_t vertices,uint32_t colorFormat,uint32_t depthFormat);
void NebbyQuarantineSources(const void* images, const void* samplers);
bool NebbyQuarantineBind(Device& device);
void NebbyQuarantineDestroy(DkMemBlock block) noexcept;
void NebbyQuarantineFree(PicaResources& resources, uint32_t slot) noexcept;
// Called only after the existing shutdown/reset queue wait; no new wait.
void NebbyQuarantineDrain() noexcept;
bool NebbyQuarantineHealthy() noexcept;
}
