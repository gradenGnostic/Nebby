# Moon rendering investigation v1

This successor preserves Performance v2's input latching, HID history recovery,
release Rust optimizations and bounded CPU caches. It **does not establish a
fix for dark 3D**. It corrects discarded immutable texture hashes and collects
the missing CPU-side evidence needed to investigate the rendering failure.

## Evidence from the v2 physical run

The last ten timing windows contain 149 frontend presentations in 20.108436
seconds, or 7.4098 FPS. IPC wall time is 81.53% of that interval. This is not a
30 FPS result; the user's observation separately confirms better responsiveness
and unchanged dark 3D. No `std::bad_alloc` or `NATIVE_GPU_REJECT` appears in this
collected run. That is not proof of unlimited memory stability.

Finer dispatch timings put about 1.25 seconds of each two-second steady window
in backend submission, compared with about 101 ms of snapshot capture and
121 ms of draw-plan work. GPU busy timestamps remain around 2.4–2.7 ms/frame.
The adapter was not forwarding the texture content/base-mip hashes provided by
the immutable snapshots. Forwarding them avoids a redundant backend byte hash
per texture per draw. It does not bypass capture validation or trust mutable
guest memory across command boundaries.

The field logs also show a multi-texture post-process sampling physical
`0x18300000`, which is used as a depth/stencil target by earlier draws. Its CPU
snapshot contains all `0xff` bytes. The current backend uploads CPU snapshots
as textures; general GPU depth/stencil reinterpretation/writeback is incomplete.
This is a concrete coherence concern, **not yet proof of the dark-scene cause**.
No brightness boost, forced ambient light, omitted pass, or guessed shader
replacement has been applied.

## Bounded probe

Build explicitly with:

```sh
bash tools/switch/build_pica.sh
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Rendering_v1.nro \
  --performance --rust-profile release --render-probe
```

`--render-probe` requires performance mode. Ordinary builds do not enable the
probe. It starts after an indexed draw with more than 24 vertices and a fragment
shader containing lighting evaluation, then captures at most 48 distinct
shader/target/blend/mask/stencil combinations and 12 MiB of payload. These are
finite limits, not a game-complete capture. It records:

- std140-packed vertex/fragment uniform blocks (1616/6112 bytes);
- the exact canonical shader sources supplied for those draws;
- native tiled texture bytes and up to four input rows per vertex binding;
- attribute formats/offsets and relevant lighting, depth/stencil, blend and
  render-target fields in `deko-frontend.log`.

Files are under a unique `sd:/switch/nebby/logs/rendering-v1-<tick>/` directory;
prior-run captures are not overwritten. Only existing CPU inputs
are copied; **no GPU readbacks, new GPU waits or GPU idle calls are added**.
The initial bounded SD writes may cause a temporary hitch, so do not use that
capture interval as a steady-state speed comparison. Snapshots may be incomplete
if SD writes fail; failures are logged rather than treated as successful evidence.

All game-derived evidence stays private in ignored local build/log directories.
No saves, extdata, original game files, firmware or system settings are modified.

## Manual next test

Launch using full-memory title override, reach the same field scene and remain
there for roughly 30 seconds. Close manually and enable Sphaira FTP. The run
marker is `SWITCH_MOON_RENDERING v1`; capture records are `MOON_RENDER_PROBE`.
A screenshot is sufficient for visual evidence; the CPU probe is not an image
and cannot prove rendering correctness. The previous Performance v2 NRO remains
a disabled fallback when this successor is active.

For local analysis of collected packed blocks:

```sh
python3 tools/switch/analyze_render_probes.py path/to/rendering-v1
```

Native C++ sidecars from older desktop shader captures have different layouts
and must not be interpreted as these packed blocks. No automated application
launches, emulator runs or input injection are needed for collection/analysis.
