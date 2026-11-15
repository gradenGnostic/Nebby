#pragma once
#include "deko3d.h"
#include <memory>
#include <stdexcept>
namespace Fast::Deko3d {
struct StreamSpan { void* Cpu; DkGpuAddr Gpu; uint32_t Bytes; };
class Device {
    std::vector<std::unique_ptr<uint8_t[]>> allocations;
public:
    StreamSpan Stream(uint32_t bytes,uint32_t) {
        allocations.push_back(std::make_unique<uint8_t[]>(bytes));
        auto p=allocations.back().get();return {p,reinterpret_cast<DkGpuAddr>(p),bytes};
    }
    DkCmdBuf Cmd() { return nullptr; }
};
class PicaResources {
public:
    static constexpr uint32_t kMaxImages=4096,kMaxSamplers=512,kReservedImages=2;
    std::set<uint32_t> freed;
    void FreeImageSlot(uint32_t slot) { if (!freed.insert(slot).second) throw std::logic_error("double free"); }
};
inline void Log(const char*,...) {}
}
