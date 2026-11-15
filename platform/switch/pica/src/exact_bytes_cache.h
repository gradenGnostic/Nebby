// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

namespace Nebby::SwitchPica {
// Owned, bounded FIFO snapshots. Keys only shortlist candidates: even a pointer
// reuse, hash collision or in-place mutation must pass an exact byte comparison.
// Keep one cache per calling thread; no borrowed storage survives a call.
template<class Value, size_t Entries, size_t Budget>
class ExactBytesCache {
    struct Entry { uint64_t key; std::vector<uint8_t> bytes; Value value; };
    std::vector<Entry> entries;
    size_t used = 0;
public:
    bool Find(uint64_t key, const void* data, size_t size, Value& value) const {
        for (auto i = entries.rbegin(); i != entries.rend(); ++i)
            if (i->key == key && i->bytes.size() == size &&
                (!size || std::memcmp(i->bytes.data(), data, size) == 0)) {
                value = i->value;
                return true;
            }
        return false;
    }
    void Insert(uint64_t key, const void* data, size_t size, const Value& value) {
        if (size > Budget) return;
        while (!entries.empty() && (entries.size() >= Entries || used + size > Budget)) {
            used -= entries.front().bytes.size();
            entries.erase(entries.begin());
        }
        Entry entry{key, {}, value};
        if (size) {
            const auto* bytes = static_cast<const uint8_t*>(data);
            entry.bytes.assign(bytes, bytes + size);
        }
        entries.push_back(std::move(entry));
        used += size;
    }
};
}
