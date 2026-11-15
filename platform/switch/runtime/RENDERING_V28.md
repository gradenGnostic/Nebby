# v28: deko3d validation and bounded GPU target captures

Physical GPU execution/visual result pending. This is a diagnostic candidate,
not a claimed fix, not a performance measurement, and not a new renderer.

Continue from v27 with both conversion caches off, bounded CPU probe and deep
trace retained, generated O2/Rust release O3-thinLTO, 2x resolution and 720p
presentation. Existing culling-presence behavior is unchanged for the control.
The complete available-capture cumulative 67-stage pack remains active:
448512 bytes, SHA-256
`dc8fa49531136c029ca61c5d07380445641ea4ed12cbadd9b9b8bb093c99a1d7`.

## Changes

- `--deko-validation` links real `libdeko3dd` instead of `libdeko3d`.
  Link-map evidence must show the debug archive. The existing device callback
  records `deko3d debug:` messages (bounded to the first 256 plus cap notice).
  Device origin/depth conventions remain untouched. This is API validation,
  not a guarantee of correct shader semantics or resource lifetimes.
- `--gpu-capture` creates a fresh `sdmc:/switch/nebby/logs/gpu-v28-<tick>`
  directory. No global SD setting or module change is required. Default normal
  builds do not enable this flag. The old performance readback prohibition is
  bypassed only for this explicitly enabled capture mode.
- At about 8/30/55/80/110 seconds after scene draws begin, select three
  blended draws with depth writes off on 256x512 native RGBA8 targets.
  These are candidates, NOT a classifier proving a draw is weather.
  Capture the real GPU target directly before and after each selected draw.
  Save corresponding shader sources, uniforms, and native texture bytes (each
  evidence file capped at 1 MiB) with state/texture metadata in the backend log.
- At about 15/45/75/105 seconds after valid transfers begin, capture two
  successive transfers' actual RGBA8 source targets and display-copy outputs.
  At most 15 draw pairs and 8 transfer pairs; total GPU bytes capped at 96 MiB.
  Candidate source/uniform/texture evidence is separately bounded by the finite
  15 candidates and per-file cap. Images have dimension/stride text sidecars.
- Readbacks use full barriers, image-to-linear-buffer copies, L2 visibility,
  uncached CPU mappings, submit and queue-idle wait. CPU reads occur only after
  the wait, and the copy destination survives until then. At most one temporary
  readback block at a time (16 MiB maximum; normally ~2 MiB).
  Write sizes/status and pixel checksums/nonblack counts are logged.

Diagnostic waits can hide timing/lifetime faults; report any appearance change
instead of calling such a change a fix. No weather removal, shader replacement,
resolution reduction, frame skipping, or guest timing change is made. This
does not yet capture every sampled GPU texture or the final swapchain image.

## Build and validation

`tools/switch/build_pica.sh` cross-build and host boundary tests passed.
Three new capture-adaptation tests and 33 existing tool tests passed.
Runtime ELF/NRO validation passed, no unresolved ELF symbols.
Link map references `libdeko3dd.a`; no release deko3d archive should be loaded.
Evidence: `build/switch/logs/rendering-v28-gpu-capture/`.

NRO: `Pokemon_Moon_Rendering_v28.nro`, 156041728 bytes, SHA-256
`2e2b851040cb1001b4ec4c046eb15c16f0161d02044a0105297622838c0ace0b`.
Deployment must readback-verify this NRO and verify the unchanged 67-stage pack.
Preserve v27 as a disabled fallback; do not launch automatically.

## Manual test

1. Launch v28 manually. Briefly inspect the indoor scene.
2. Go outside to the weather/dark scene as soon as practical. Remain there,
   moving the camera/player normally, until at least 2 minutes after gameplay
   started (about 2.5 minutes total is safer).
3. Note if the world changes or appears only during/after a capture stutter.
4. Close Moon, reopen FTP, and report whether darkness/weather changed.

If validation aborts or the app crashes, don't repeatedly relaunch; reopen FTP
so the first failure logs can be collected. No FPS improvement is expected.
