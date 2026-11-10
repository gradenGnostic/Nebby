# Pokopia runtime measurements

Use copied profiles and the same save, input script, resolution, frame limit and
duration for comparisons. Keep compilers and other game processes out of timed
runs. PC results do not establish Galaxy A25 performance.

Enable existing runtime counters with `TOTK_TRACE=perf`. Export a log without
launching or modifying the game:

```sh
python3 scripts/pokopia.py report --log evidence/run.log \
  --report-out evidence/run.json --steady-after 60
```

The world-seconds filter selects counter windows, not frame-summary windows.
The report includes the original startup and exit summaries separately. Texture
counters represent 60 presented frames; the exporter uses each window's actual
duration rather than interpreting those counters as events per second. Mirror
traffic is a frame-weighted average. Missing measurements are null.

`p50_ms`, `p95_ms` and `p99_ms` use exact frame durations for windows of up to
65,536 frames. `tail_1pct_fps` is the reciprocal average duration of the slowest
1% of frames. Historical logs label reciprocal p99 as “1% low”; keep these
definitions separate. Startup stalls materially affect whole-run tail averages.

Frame-duration storage uses 512 KiB and no per-frame allocation; sorting happens
at summary time. Counters and GPU timestamps add overhead. A standalone overhead
percentage has not been established; compare runs with the same diagnostics.

## Texture and mirror controls

The shared runtime keeps exact source snapshots for repeatedly uploaded,
CPU-owned, single-level RGBA8 images between 64 KiB and 8 MiB. The snapshot
budget is 32 MiB. Equal bytes skip the upload; changed bytes are captured and
that same captured source is uploaded. GPU-owned or storage-written images are
excluded. `TOTK_TEX_SOURCE_CACHE=0` restores unconditional uploads for A/B tests.

`TOTK_MIRROR_EXACT_FLUSH=0` restores the old bounding-span mirror flush. The
default tracks up to 32 separate flush intervals, merges overlaps, and retains
all dirty-page copies. Overflow conservatively copies the bounding union.

Expensive diagnostics are separate switches:

- `TOTK_TEX_AUDIT=1`: source address, image identity, dimensions, format, dirty
  state, GPU ownership, exact equality, hashes and caller/guest PC information.
- `TOTK_MIRROR_AUDIT=1`: requested flush bytes versus bounding spans and dirty
  page bytes.
- `TOTK_BIND_AUDIT=1`: comparison-sampled image bindings.

Do not use hashing/audit runs as clean performance results. Texture memory now
counts owned VMA image allocation bytes, excluding pool-bound images. This is
neither physical residency nor directly comparable with the old guest-layout
byte counter. RSS values are periodic process samples, not kernel peak RSS.

## CPU experiments

Linux x86-64 supports an optional 2 ms process-CPU sampling timer:

```sh
TOTK_PROFILE=1 TOTK_PROFILE_START_FRAME=2600 \
TOTK_PROFILE_OUT=/tmp/pokopia-cpu.tsv python3 scripts/pokopia.py launch
```

The signal handler uses bounded lock-free counters. Samples are statistical;
they are not per-function wall times. Sampling overhead has not been isolated
and profiling must be off for clean FPS comparisons. ARM64 does not use this
x86 sampling implementation.

`TOTK_REC_SPIN` allows bounded recorder spin experiments; its default remains
4,096. A 128-iteration PC experiment did not improve mean FPS and worsened tails.
The existing asynchronous replay path remains opt-in: synchronization must be
validated before changing its default.

Optional private `workspace/pokopia/optimization.json` selects compiler flags
per generated translation unit without editing generated C:

```json
{"format":1,"linux":{"generated":{"main_0136.c":"-O2"}},"android":{"generated":{}}}
```

Only `-O1`, `-O2`, `-O3` and `-Os` are accepted. Incremental signatures rebuild
affected units. No selective optimization is enabled by this example. Global
`-O2` remains rejected by earlier measurements.

## Validation and shader probe

Verify the validation layer is actually installed and active; a zero counter
when the layer is unavailable does not prove Vulkan API validity. The campaign
uses a private local layer under `workspace/pokopia/deps/validation-layer`.

The owned colour-to-depth conversion shader preserves actual GPU texels for
colour comparison resources that Vulkan requires as depth images. Rebuild its
shared header with `python3 platform/android/pokopia/build_color_depth.py`.
`platform/android/pokopia/tests/color_depth_probe.c` exercises actual GPU
conversion and readback, including array and cube-array views. These probes
contain no game data and are not gameplay evidence.

Detailed results and remaining correctness questions are kept in
`evidence/pokopia-extreme/HANDOFF.md`.

## Shadow ownership and staging reuse

Android retains its queue-idle CPU ownership check for nonempty shadow syncs.
An empty touched list skips that wait; `TOTK_SHADOW_SKIP_EMPTY_WAIT=0` restores
the old empty-sync behavior for diagnostics. `TOTK_SHADOW_QUEUE_WAIT=1` enables
the Android-style ownership path on desktop for testing. Do not force it off
on Android as a performance shortcut. Per-window logs report empty syncs, queue
wait counts and wait duration separately from shadow copy CPU time.

Completed upload batches can retain a best-fit cache of staging buffers, capped
at 4 MiB of buffer capacity and 64 entries. Only fence-completed, batch-owned
buffers are reusable. Caller-owned readbacks retain their original lifetime.
`TOTK_STAGING_CACHE_MB=0` disables reuse; positive values are capped at 64 MiB.
The original 128 MiB minimum VMA pool reserve is unchanged. Cache capacity is
not an RSS measurement. Exported staging rates use deltas of startup totals.

Targeted real GPU tests (also CPU/GPU shadow roundtrip and write-watch checks):

```sh
TOTK_PROBE_STAGING_ONLY=1 TOTK_SHADOW=1 TOTK_MIRROR_MB=0 \
TOTK_SHADOW_QUEUE_WAIT=1 TOTK_TRACE=perf \
workspace/pokopia/build/pokopia --probe-vkmem
```

Enable an installed Vulkan validation layer for correctness testing. This
targeted mode does not run the full deswizzle probe, whose existing bpb=1
reference mismatch also reproduces on the preserved original binary.
