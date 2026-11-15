# Moon performance v1

Goal: measure and improve physical-Switch performance toward 30 FPS, without
changing guest timing, skipping GPU work, forcing save validation, or claiming
that the currently dark 3D is fixed. Hardware measurements are required.

## Build

```sh
python3 tools/switch/build_services.py
bash tools/switch/build_pica.sh
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Performance_v1.nro --performance --rust-profile release
```

Rust uses O3, thin LTO, one codegen unit, no debug info, and panic=abort.
Overflow and bounds checks remain enabled. Dependencies and build-std are built
in the release profile too. The original unoptimized Rust output remains in its
separate `debug/` directory; existing NROs and O0/O2 game archives are preserved.
`--rust-profile dev` remains available for comparisons, but is not allowed with
the performance build marker. No fast-math, overclock, CPU clock configuration,
resolution reduction, frame skipping, or filesystem/validation bypass is added.

## Removed hot-path diagnostics

- The old GSP adaptation opened/wrote/closed `gsp-trigger.log` on every successful
  GPU command submission. Performance mode skips only those successful-submit
  records. Failed trigger stages remain logged, and `NEBBY_SWITCH_TRACE_GSP`
  can explicitly restore full tracing.
- GPU image readbacks are disabled in performance mode, even if an old readback
  configuration flag exists. Users can provide photos/screenshots instead.
- The generated input trace callback is quiet; actual button changes still log.
- Runtime logs use a 64 KiB buffer, flushed periodically (roughly every two
  seconds while messages arrive), and when the runtime returns. An abrupt crash
  can lose the last buffered records. Normal runtime exit flushes them.
- The 250 ms verbose heartbeat is replaced by a two-second timing summary.
  One known repeated wireless-error warning is coalesced after its first four
  occurrences, with every 64th occurrence recording the cumulative count. The
  guest still receives exactly the same error reply; errors are not forged.

## CPU timing

`switch/nebby/logs/moon-runtime.log` contains `SWITCH_MOON_CPU_TIMING` records:

- `window_ms`: actual host wall-clock duration of the measurement interval.
- `frontend_frames` / `frontend_fps`: delta in frontend presentation count /
  host elapsed seconds. This is not inferred from guest cycles, accepted draws,
  unique visible images or the number of vblanks. It is not by itself proof of
  correct gameplay at that rate.
- `guest_realtime_ratio`: guest-cycle delta / guest clock / host seconds.
- `execute_ms`: wall time inside existing linked-AOT slice execution.
- `ipc_wall_ms`: service-dispatch wall time, including filesystem, PICA parsing,
  GPU command preparation/submission, and waits made during dispatch.
- `kernel_ms`, `audio_ms`, `scheduler_ms`: their respective host-wall spans.
- `vblank_wall_ms`: pad sampling, GSP vblank, CTR HID and shared-clock update.
- `sleep_ms`: measured pacer sleep duration, not just requested sleep.
- `slices`, `cycles`, `pc`, `stage`, `rejected`, `fallbacks`: context.

These are disjoint measured spans, not CPU utilization. Logging, the timers
themselves, and other loop overhead remain unattributed. Timers do not adjust
guest clocks or scheduling. Reporting is checked even when no guest thread is
runnable, so a scheduler stall cannot silently stop timing records.

## GPU timing

`SWITCH_MOON_GPU_TIMING` reports the pinned donor's existing `dkperf` counters:
GPU timestamps collected only after the existing in-flight fences complete,
plus measured CPU fence/acquire/present/submit waits. No extra waits, queue-idle
calls, synthetic draws, or readbacks are inserted for timing.

`gpu_ms` spans GPU frame timestamps; `busy_ms` excludes display-acquire waits,
and scene/tail/acquire parts are separate. These are GPU timeline durations,
**not hardware utilization**: CPU command starvation and submissions can leave
idle gaps within them. Timestamp samples arrive later than CPU frame counters
because frames are in flight; the donor's aggregate denominators also have a
small window-boundary skew. A zero-frame/unavailable interval is not a zero-cost
GPU. Do not add CPU and GPU times as if pipelined execution were serial.

The renderer's separate `frames` count is the backend's presentation count.
`host_frames` supplied to the report is the cumulative frontend count. These
must not be mixed when computing FPS across windows.

## Manual test

Use full-memory title override, launch only the new performance entry, load the
same save, and observe the same field scene. Allow several two-second timing
windows after loading. Provide a screenshot/photo of the dark 3D and report
responsiveness. Close manually, start Sphaira FTP, and collect the appended
runtime log plus `switch/oot3dre/logs/deko3d.txt` and frontend log.

Do not reset extdata or overwrite the main save as a performance experiment.
The field-loading diagnostic NRO remains a fallback, but should be disabled in
the launcher when the performance build is deployed to avoid identical-title
confusion. No automatic launches, input injection, or emulator tests are needed.

## Performance v2: input and CPU snapshot fixes

V2 retains the release optimization and disabled readbacks. The marker is
`SWITCH_MOON_PERFORMANCE v2`; build it with the same commands and output
`Pokemon_Moon_Performance_v2.nro` instead. The following changes require a new
physical test; there is no verified 30 FPS or dark-rendering fix yet.

### Input

Physical samples no longer overwrite an unqueried GFL2 pressed/released edge.
Pending edges accumulate until the next generated getter latches them. All
getters share that snapshot until a successful top-screen presentation ends
the render frame. Individual getters do not clear bits, so repeated/multi-mask
queries are consistent. Holding A does not synthesize additional PRESSED edges.
This is a render-frame boundary, not a newly recovered retail GFL2 update hook;
behavior during transitions and with inlined CTR-HID consumers still needs
hardware testing. Actual CTR HID sampling continues to receive raw held state.

For standard controller styles, up to 16 libnx HID history entries recover
press/release events occurring between host polls during synchronous graphics
work. Sampling sequence numbers prevent replay, initial/reconnected history is
not replayed, and a bounded overrun warning identifies gaps too long for the
HID history ring. This cannot recover events older than that finite ring.
`SWITCH_MOON_INPUT_FRAME` records the first 64 edge-bearing latched snapshots.
Logging never calls an input getter merely to format a diagnostic line.

### Resource lifetime, correctness and bounds

- CPU resource reads with identical address/length are reused only inside one
  synchronous PICA command. The cooperative guest CPU cannot write during that
  call, and this frontend has no guest writeback callback. Views are freshly
  captured on the next command, even at the same address. Nested command-list
  fetches are not cached by this mechanism.
- Command-local read storage is limited to 64 MiB. Scope cleanup releases it
  on success, failure and exceptions, and clears borrowed context pointers.
- Geometry snapshots and texture snapshots each have a 64 MiB cache-ownership
  bound. Texture cache entries are additionally limited to 256. Eviction only
  drops cache ownership; immutable shared snapshots in an outstanding draw
  remain alive. Exceeding a resource limit reports a real failure, not success
  with missing GPU work. These bounds are not a cap on all process memory.
- Draws are drained in parser order immediately after each packet has captured
  its resources, rather than retaining a command-list-sized batch of snapshots.
  Reusable vector storage avoids repeatedly allocating a growing draw batch.
- Texture content comparisons already validated for an immutable source/owner
  pair may be reused inside that command. Geometry write-generation tokens are
  command-local epochs. Both reset at command boundaries; changed guest data
  between commands must go through normal comparison/rebuild paths.
- The original audited submission-queue source is not edited. A hash-checked
  Switch-only `.cpp` adaptation adds cache limits and within-command validation.
  Its public class/header layout is unchanged, protecting desktop/Android builds.

### Dispatch profiling

`SWITCH_MOON_DISPATCH_TIMING` splits queue decode, vertex/texture snapshot capture,
draw-plan generation and backend submission, and reports copied bytes, read
reuse counts, peak command storage and CPU cache residency/evictions.
`parse_wall_ms` is INCLUSIVE: draining draws now occurs during parsing, so it
includes capture, plan and backend time. `capture_wall_ms` includes decode and
vertex/texture capture. These nested timings must not be added together.
Most timing/read counters are deltas; cache residency, peak command bytes,
evictions and `texture_compare_reuses_total` are cumulative/current as named.

Photos/screenshots still supply visual evidence; no extra readback stalls are
introduced. Saves, extdata, clocks, resolution and system configuration remain
unchanged. Preserve v1 as a disabled fallback when deploying v2.
