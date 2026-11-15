# Moon v23: conversion-cache performance candidate

Baseline: physically confirmed v22 visuals, 2x internal scale, cumulative
61-stage shader pack. This candidate does not change raster state, culling,
outline classification, GPU aliases, guest timing, or resolution.

Changes:

* Cache shader source identities using owned exact-byte snapshots: 128 entries,
  8 MiB per calling thread. Supplied identities still receive full validation;
  keys and pointers alone never authorize a cache hit.
* Cache index min/max ranges using owned exact-byte snapshots: 64 entries and
  1 MiB per index width, per calling thread. Widths have separate caches. Every
  call still checks the current base vertex and current vertex-binding bounds.
* Omit `--deep-trace` and `--render-probe`; retain low-frequency CPU/GPU and
  conversion profiling and error logging.
* No deko3d bind cache. No new worker thread. Existing O2 guest archive and
  optimized release Rust (O3/thin LTO) remain unchanged.

Host evidence: `build/switch/logs/performance-v23/`. Synthetic repeated shader
sources (32 KiB vertex, 8 KiB fragment), 20,000 conversions: cached 45.758 ms,
uncached 2438.768 ms on this host. This is NOT a Switch speedup or FPS claim.
Boundary tests cover stale source identity, same-address source/index mutation,
index bounds and negative base vertex; cache tests cover ownership, collisions,
oversized inputs, and eviction.

## Staged next steps, not enabled here

Physical testing must first confirm both indoor/outdoor correctness and new
conversion/CPU/GPU timings. A worker must not enqueue the current ABI POD: its
binding/attribute/texture arrays are call-local, and shader/uniform/geometry/LUT
spans are borrowed. An asynchronous implementation needs owned packets, bounded
backpressure and ordered fill/transfer/present barriers before guest execution
can overlap safely. Keep GPU command recording on its existing owner thread.

State caching remains deferred: it previously regressed visuals and measured
record time is small. It needs explicit invalidation across fills, transfers,
alias copies and presentation, not just at frame boundaries.

Compiler experiments should be separate candidates after the cache result is
measured. Preserve O0/O2 archives; never replace them with O3 output. Rust is
already O3/thin-LTO. Fat LTO/O3 guest code are not assumed faster or correct.

Do not launch the application automatically. The user performs hardware tests.
