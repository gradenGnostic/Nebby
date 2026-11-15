#pragma once
#include <cstdint>
#include <cstring>
#include <set>
#include <vector>
using DkGpuAddr=uintptr_t;
struct MockBlock { uint32_t size; };
using DkMemBlock=MockBlock*;
using DkCmdBuf=void*;
struct DkImageDescriptor { uint8_t bytes[32]; };
struct DkSamplerDescriptor { uint8_t bytes[32]; };
struct DkImage { DkGpuAddr address=0; };
inline DkGpuAddr dkImageGetGpuAddr(const DkImage* image) { return image->address; }
constexpr DkGpuAddr DK_GPU_ADDR_INVALID=~DkGpuAddr(0);
constexpr uint32_t DK_UNIFORM_BUF_ALIGNMENT=256;
inline std::set<DkMemBlock> destroyed;
inline uint32_t dkMemBlockGetSize(DkMemBlock b) { return b->size; }
inline void dkMemBlockDestroy(DkMemBlock b) { if(!destroyed.insert(b).second) __builtin_abort(); }
inline DkGpuAddr boundImages=0,boundSamplers=0;
inline void dkCmdBufBindImageDescriptorSet(DkCmdBuf,DkGpuAddr p,uint32_t) { boundImages=p; }
inline void dkCmdBufBindSamplerDescriptorSet(DkCmdBuf,DkGpuAddr p,uint32_t) { boundSamplers=p; }
