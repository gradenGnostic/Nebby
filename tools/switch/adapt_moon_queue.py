#!/usr/bin/env python3
"""Generate a Switch-only bounded CPU snapshot-cache adaptation; donor untouched."""
from pathlib import Path
import hashlib
import sys


def adapt(text):
    prefix = '''#include "nebby_command_cache.h"
namespace { uint64_t nebbyCacheStats[7]{}; Nebby::SwitchPica::ValidatedCommandViews nebbyValidated; }
extern "C" void moon_queue_begin_command() { nebbyValidated.Clear(); }
extern "C" void moon_queue_cache_stats(uint64_t* out, size_t size) {
    for (size_t i=0; out && i<size && i<7; ++i) out[i]=nebbyCacheStats[i];
}
'''
    start = '''        const bool cacheHit =
            cacheMetadataAvailable &&'''
    assert text.count(start) == 1
    text = text.replace(start, '''        const bool verifiedThisCommand = cacheMetadataAvailable && cached->second.SourceBytes &&
            nebbyValidated.Contains(source->data(),cached->second.SourceBytes.get(),source->size());
        if (verifiedThisCommand) ++nebbyCacheStats[6];
        const bool cacheHit = verifiedThisCommand ||
            cacheMetadataAvailable &&''')
    marker = '''        resource.SharedBytes = cached->second.ResolvedBytes;'''
    assert text.count(marker) == 1
    text = text.replace(marker, '''        if (cached->second.SourceBytes)
            nebbyValidated.Mark(source->data(),cached->second.SourceBytes.get(),source->size());
''' + marker)
    marker = '''        if (!cacheHit || cached->second.ResolvedBytes == nullptr) {
            auto sourceBytes ='''
    assert text.count(marker) == 1
    text = text.replace(marker, '''        if (!cacheHit || cached->second.ResolvedBytes == nullptr) {
            // Replacement/eviction may free an owner and recycle its address.
            // Drop pointer identities before allocating or mutating the cache.
            nebbyValidated.Clear();
            auto sourceBytes =''')
    marker = '''            cached = mTextureSnapshotCache.insert_or_assign('''
    assert text.count(marker) == 1
    text = text.replace(marker, '''            const auto budget = Nebby::SwitchPica::TrimSnapshotCache(
                mTextureSnapshotCache, key,
                entry.SourceBytes->size() + (entry.ResolvedBytes != entry.SourceBytes ? entry.ResolvedBytes->size() : 0),
                64U << 20, 256, [](const auto& e) {
                    return (e.SourceBytes ? e.SourceBytes->size() : 0) +
                        (e.ResolvedBytes && e.ResolvedBytes != e.SourceBytes ? e.ResolvedBytes->size() : 0);
                });
            nebbyCacheStats[0]=budget.bytes; nebbyCacheStats[1]=budget.entries;
            nebbyCacheStats[2]+=budget.evictions;
''' + marker)
    marker = '''    cached =
        mGeometrySnapshotCache.insert_or_assign(key, std::move(entry)).first;'''
    assert text.count(marker) == 1
    text = text.replace(marker, '''    const auto budget = Nebby::SwitchPica::TrimSnapshotCache(
        mGeometrySnapshotCache, key, entry.Bytes->size(), 64U << 20, kGeometrySnapshotCacheLimit,
        [](const auto& e) { return e.Bytes ? e.Bytes->size() : 0; });
    nebbyCacheStats[3]=budget.bytes; nebbyCacheStats[4]=budget.entries;
    nebbyCacheStats[5]+=budget.evictions;
''' + marker)
    return prefix + text


if __name__ == "__main__":
    source, output = map(Path, sys.argv[1:])
    text = source.read_text()
    expected = "ceb9a377ea8ab008a82d0793016e3d0d16c23987703c564ceaf45129f475e757"
    if hashlib.sha256(source.read_bytes()).hexdigest() != expected:
        raise RuntimeError("Audited Moon queue changed; review adaptation before updating hash")
    output.write_text(adapt(text))
    print("Moon queue source SHA256", hashlib.sha256(source.read_bytes()).hexdigest())
