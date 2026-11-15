# v24-A: probe-on, caches-on, deep trace off

Hardware outcome: **pending manual test**. No claim that the probe fixes the
black rendering or that 30 FPS is sustained. v22 and v23 remain fallbacks.

## Controlled candidate

Artifact: `Pokemon_Moon_Rendering_v24.nro`. Based on v23 with shader-identity
and index-range cache algorithms unchanged. Low-frequency cache hit/miss counters
have been added, not different cache keys or validation rules.

Build command:

```
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Rendering_v24.nro \
  --performance --rust-profile release --render-probe
```

Defaults: `NEBBY_MOON_RENDER_PROBE=1`,
`NEBBY_MOON_RENDER_PROBE_OUTPUT=0`, `MOON_DEEP_TRACE=0`,
`NEBBY_MOON_PERFORMANCE=1`. Explicit valid 0/1 diagnostic environment values
override build defaults. Flags are independent; `0` does not mean enabled.
`--render-probe-output` explicitly restores legacy file/text probe evidence.
No configuration files, resolution, rasterization or GPU commands are changed.
2x scale and the cumulative 61-stage pack must be verified at deployment.

The experiment is NOT a byte-for-byte recreation of v22's probe: file writes
are intentionally replaced by bounded CPU-owned snapshots. This isolates
probe data access/copy/allocation from SD-write delays and verbose logging.
The existing 48-key / 12 MiB budget and selected data remain: packed uniforms,
shader sources, first four vertices per binding, and native texture bytes.
No automatic screenshots or repeated shader-source file dumps.

## Probe audit

`Adapter::probeDraw` executes synchronously immediately before ABI submission.
The original performs CPU reads, directory creation, fopen/fwrite/fclose and
bounded text logging. It has **no deko3d API calls**, fence waits, CPU-cache
flushes, GPU invalidations, command submission, framebuffer copies/readbacks,
surface writeback, target ownership changes or state resets. It does not copy
indices or complete vertex buffers, and cannot itself guarantee GPU completion.

The RAM mode owns its snapshots rather than extending borrowed pointer lifetimes.
It changes allocation layout and CPU timing, so correctness with it would be
evidence, not proof of a synchronization or lifetime root cause.

## Lifetime/synchronization review (not a proof of correctness)

* Draws drain synchronously under `gMutex`; local plans live through
  `SubmitOot3dPicaVulkanDrawPlan` and `nebby_pica_submit_draw`. The batch's
  shared owners are cleared only after those calls return.
* Backend `Resources::Prepare` copies vertex/index/uniform bytes into GPU
  streaming memory before returning. Texture/LUT upload uses stream staging.
  No worker is introduced for borrowed ABI spans.
* `Device::Stream` uses CpuUncached/GpuCached blocks. Frame slots wait on their
  fences before stream/command storage is rewound, and command memory is fed
  explicitly after `dkCmdBufClear`. These mechanisms are already present.
* Source cache hits compare owned exact bytes and still validate all supplied
  identity fields. Index caches compare owned exact bytes, separate widths,
  and recheck base vertex and current binding extents on every conversion.
* General texture retirement, alias ownership, surface coherence and all
  fill/transfer transitions are not proven correct by this review.
* Existing fence-timeout handling can eventually reuse a slot after repeated
  failures; do not interpret that path as safe. No timeout was established as
  the cause here, and no synchronization changes are included in v24-A.
* Culling setting is preserved exactly. The pre-existing adaptation uses a
  getenv-presence check for MOON_DISABLE_CULLING, so a configured `0` is not
  proof of normal effective culling. Fix separately, not during this comparison.

References reviewed, not blindly copied:

* https://github.com/devkitPro/deko3d : public `include/deko3d.h` barrier,
  invalidation, memory-access and fence APIs. A CPU copy is not a GPU fence.
* https://github.com/centollOS/SwitchWakerHD : local reference
  `runtime/src/gfx/deko/memory.cpp`, frame_begin/frame_end and stream_alloc:
  uncached CPU stream slices, fence-before-reuse, explicit command-memory feed.
  Nebby's backend already has the corresponding basic frame-slot mechanisms.

## Measurements and test procedure

Every ~10 seconds, fixed-size in-memory frame-interval sampling emits
`MOON_FRAME_STATS`: average frontend-presentation FPS, median/p99/max interval,
1% low (1000 / mean of slowest ceil(N/100) intervals), cumulative shader/index
cache counters and retained probe bytes. Existing CPU/GPU and conversion timing
reports remain. These are frontend presentation intervals, not physical scanout
timestamps. Startup/transitions must not be mislabeled steady gameplay.
Probe bytes are not total application peak RSS; complete allocation/peak-memory
instrumentation remains future work.

Test manually: ~30 seconds indoors and ~30 seconds outdoors; note black/missing
geometry/flickering. Close the app and reopen FTP. Retrieve the new log suffix
using deployment offsets/graphics-flags marker, then compare the same scenes.
Only v24-A is built initially; B/C/D remain untested proposed controls.
If A works, preserve it before removing further side effects. If A fails,
absence of SD I/O remains a confounder and caches have not been exonerated.
