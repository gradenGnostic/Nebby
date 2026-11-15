# v33: explicit GPU visibility at resource/alias handoffs

Hardware correctness/performance pending. Do not label this a confirmed repair.

## Why this candidate

- v29 has a physically confirmed complete Poké Center GPU output.
- v30 regressed with caches on and diagnostics off; culling remained correct.
- v31 stayed dark after restoring libdeko3dd alone.
- v32 stayed dark with BOTH conversion caches off and libdeko3dd, without probes
  or GPU readbacks. Its logs confirm cache flags 0/0 and correct effective
  culling; no new explicit shader misses/validation messages were reported.
- Therefore cache disabling and validation-library choice have not reproduced
  v29. The GPU readback path also issued full dependencies, explicit L2 cache
  operations, submits and CPU waits; ordinary rendering must not rely on a
  diagnostic readback to establish data visibility.

This evidence motivates a GPU visibility experiment, but does not establish
that a missing barrier is the root cause. deko3d already invalidates caches on
queue flush (`Queue::postSubmitFlush`); v33 extends visibility at the explicit
resource handoffs inside recorded work rather than relying only on submission.

## Code changes, donor untouched

`tools/switch/adapt_deko_sources.py` augments generated
`GfxRenderingAPIDeko3d::FlushPicaInvalidations`: when its existing pending
image/descriptor/shader invalidation flags are nonzero, include
`DkInvalidateFlags_L2Cache` and use `DkBarrier_Full`. Leave zero-flags/no-work
paths alone. Emit only the first four `MOON_GPU_VISIBILITY` lines.

`platform/switch/pica/include/nebby_depth_alias_impl.h` adds L2 invalidation to
the existing full barriers surrounding alias copies and descriptor setup.
This preserves the same images, shaders, geometry, texture handles and draws.

These are commands executed on the GPU. **No `Device::Submit`, `WaitIdle`,
image-copy readback, diagnostic SD image write or global CPU sleep is added.**
GPU dependencies still have a performance cost; measure, do not assume zero.

## Preserved controls / performance

Both exact-byte conversion caches ON; CPU probes, deep trace, GPU captures,
stage previews and probe-file output OFF. Validation library retained from
v31/v32. Keep strict literal-1 culling fix, exact two-pass outline exclusion,
69-stage pack, 2x scale, 720p, generated O2/Rust O3-thinLTO. No aggressive bind
cache, skipped guest frames, graphics removal, resolution reduction, save/game
edits, system changes or overclocking.

NRO: `Pokemon_Moon_Rendering_v33.nro`, 156041728 bytes, SHA-256
`976d64709385f5e93a502e75917728e86a178bfb7b8bd10ac6412606a92205c2`.
Pack unchanged: 69 stages, 454144 bytes, SHA-256
`2ecf888bebe6778b7ebc1a5eb5d60df02fc595836350bff8a153e9bce83e0561`.

Build: `build_pica.sh`, then `build_switch_runtime.py --archive
librecomp_moon_switch_o2.a --output Pokemon_Moon_Rendering_v33.nro --performance
--rust-profile release --deko-validation`.

Five renderer/capture tests, 33 tool tests, host boundary tests, AArch64 build,
ELF/NRO checks and undefined-symbol audit pass. New regression test verifies
L2/full dependency presence and absence of added CPU submits/waits/file writes
in the visibility hook. Hardware behavior remains unverified.

## SD cleanup authorized by user

Archive obsolete renderer app folders to PC and verify every archived file
before remote deletion. Retain physically working v29, historical v14, current
v32 until v33 activation, and protected O0/O2-era baseline folders. Never touch
`/switch/nebby` (game/save/log data), `/switch/oot3dre` (shared pack/config/logs),
other games, protected executables or system files. Preserve fallback binaries
on the PC even when removing their redundant SD copies.

Cleanup tool: `tools/switch/archive_obsolete_moon_builds.py`; manifest:
`build/switch/sd-renderer-cleanup-20261114/manifest.json`.
Evidence/build/deployment: `build/switch/logs/rendering-v33-gpu-visibility/`.

Cleanup completed successfully: 26 obsolete app folders removed, 4056163159
bytes freed (4.06 GB / 3.78 GiB). Manifest confirms every deleted file was
archived and verified first. Retained Moon folders: original Moon,
HardwareDiag_v1, Performance_v1/v2 baselines, Rendering_v14/v29/v32 fallbacks,
and active Rendering_v33. Working v29 and historical v14 were independently
readback-hash verified during cleanup. No shared game/save/config/log folders
were deleted. v33 deployment was readback verified; no app was launched.

Manual check: Poké Center only. No app launch/input injection by assistant.
If still dark, this visibility candidate did not repair it; preserve evidence
and investigate the remaining v29 diagnostic differences without declaring a
barrier fault proven.
