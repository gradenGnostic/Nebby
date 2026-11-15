#pragma once
#include <cstdint>
#include <cstddef>
#include <unordered_set>
#include <vector>
#include <cstring>
#include <cstdlib>

namespace Nebby::SwitchPica {
inline bool RenderFlag(const char* name) {
    const char* value = std::getenv(name);
    return value && value[0]=='1' && value[1]=='\0';
}
// CPU-only copies of the same bytes that the original probe passed to fwrite.
// Own storage rather than retaining borrowed draw spans. No GPU API is called.
class RenderProbeSnapshots {
    std::vector<std::vector<uint8_t>> snapshots;
    size_t used = 0;
public:
    bool Copy(const void* data, size_t size) {
        if (size > (12U<<20)-used || (size && !data)) return false;
        std::vector<uint8_t> bytes(size);
        if (size) std::memcpy(bytes.data(), data, size);
        snapshots.push_back(std::move(bytes));
        used += size;
        return true;
    }
    size_t Bytes() const { return used; }
    size_t Count() const { return snapshots.size(); }
};
// A finite CPU-side evidence budget; no GPU reads, synchronization or waits.
class RenderProbeBudget {
    std::unordered_set<uint64_t> seen;
    uint64_t remaining;
    size_t limit;
public:
    explicit RenderProbeBudget(uint64_t bytes=12U<<20, size_t entries=48)
        : remaining(bytes), limit(entries) {}
    bool Claim(uint64_t key, uint64_t bytes) {
        if (seen.size()>=limit || bytes>remaining || seen.contains(key)) return false;
        seen.insert(key); remaining-=bytes; return true;
    }
};
}
