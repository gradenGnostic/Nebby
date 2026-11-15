#include "../../platform/switch/pica/src/exact_bytes_cache.h"
#include <cassert>
#include <string>
using Nebby::SwitchPica::ExactBytesCache;
int main() {
    ExactBytesCache<int, 2, 8> cache;
    std::string bytes = "abcd";
    int out = 0;
    assert(!cache.Find(1, bytes.data(), bytes.size(), out));
    cache.Insert(1, bytes.data(), bytes.size(), 42);
    assert(cache.Find(1, "abcd", 4, out) && out == 42);
    bytes[0] = 'x'; // same address, same length, different contents
    assert(!cache.Find(1, bytes.data(), bytes.size(), out));
    assert(!cache.Find(2, "abcd", 4, out));
    assert(!cache.Find(1, "abc", 3, out));
    cache.Insert(1, "efgh", 4, 7); // colliding key must not alias
    assert(cache.Find(1, "abcd", 4, out) && out == 42);
    assert(cache.Find(1, "efgh", 4, out) && out == 7);
    cache.Insert(3, "ijkl", 4, 8);
    assert(!cache.Find(1, "abcd", 4, out)); // bounded eviction
    cache.Insert(4, "oversized", 9, 9);
    assert(!cache.Find(4, "oversized", 9, out));
    assert(cache.Find(3, "ijkl", 4, out) && out == 8);
}
