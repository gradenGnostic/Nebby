#pragma once
#include <cstdint>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Nebby::SwitchPica {
struct ValidatedCommandViews {
    struct Key { const void* source; const void* immutableOwner; size_t size;
        bool operator==(const Key&) const = default; };
    struct Hash { size_t operator()(const Key& k) const {
        return std::hash<const void*>{}(k.source) ^
               (std::hash<const void*>{}(k.immutableOwner) << 1) ^ std::hash<size_t>{}(k.size);
    }};
    std::unordered_set<Key,Hash> entries;
    bool Contains(const void* source, const void* owner, size_t size) const {
        return entries.contains({source,owner,size});
    }
    void Mark(const void* source, const void* owner, size_t size) { entries.insert({source,owner,size}); }
    void Clear() { entries.clear(); }
};
// Valid only inside a synchronous command: the cooperative guest CPU cannot
// write backing memory while this command is being parsed. Clear between IPCs.
struct CommandReadCache {
    std::unordered_map<uint64_t, std::vector<uint8_t>> entries;
    uint64_t bytes = 0, peak = 0, reads = 0, hits = 0, copied = 0;
    size_t budget = 64U << 20;
    template<class Read> std::span<const uint8_t> View(uint32_t address, size_t size, Read read) {
        if (!size || size > budget || uint64_t(address) + size > (uint64_t{1} << 32)) return {};
        ++reads;
        const uint64_t key = (uint64_t(address) << 32) | size;
        if (auto it = entries.find(key); it != entries.end()) { ++hits; return it->second; }
        if (size > budget - bytes) throw std::runtime_error("command snapshot budget exceeded (64 MiB)");
        std::vector<uint8_t> data(size);
        if (!read(address, data.data(), size)) return {};
        auto it = entries.emplace(key, std::move(data)).first;
        bytes += size; copied += size; if (bytes > peak) peak = bytes;
        return it->second;
    }
    void Clear() { entries.clear(); bytes = 0; }
};

struct CacheBudgetStats { uint64_t bytes = 0, entries = 0, evictions = 0; };
// Evict only cache ownership. Immutable snapshots already held by pending
// draws remain alive through shared_ptr, and are never altered or discarded.
template<class Map, class Key, class Cost>
CacheBudgetStats TrimSnapshotCache(Map& cache, const Key& replaced, uint64_t incoming,
                                   uint64_t budget, size_t limit, Cost cost) {
    if (incoming > budget) throw std::runtime_error("snapshot exceeds CPU cache budget");
    CacheBudgetStats result;
    uint64_t resident = 0;
    for (const auto& item : cache) if (!(item.first == replaced)) resident += cost(item.second);
    const bool replacing = cache.find(replaced) != cache.end();
    size_t count = cache.size() - size_t(replacing);
    for (auto it = cache.begin(); it != cache.end() &&
         (resident > budget - incoming || count >= limit);) {
        if (it->first == replaced) { ++it; continue; }
        resident -= cost(it->second); --count; ++result.evictions;
        it = cache.erase(it);
    }
    result.bytes = resident + incoming; result.entries = count + 1;
    return result;
}
}
