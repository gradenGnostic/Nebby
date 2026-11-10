# Android Moon mods

2026-10-19: Port the existing PC Modern Camera and Single Screen into the
working A25 build. Reuse the shared camera adapter, screen policy, native
battle UI hooks and renderer composition; add only Android input/configuration
bridges. Do not modify the desktop launcher's work.

Baseline: Android already links modern_camera_probe/core but never feeds their
host entry points. Its archive still contains ui_projection_probe rather than
the current ui_projection and battle_ui hooks. Single-screen renderer policy is
shared; touch input needs to use that policy rather than fixed dual-screen
coordinates. C/C++ mod enable flags cache per process, so each game session must
start in a fresh app-owned game process for settings changes to apply reliably.

Phone save/profile/preferences snapshot before work:
`data/android-backups/a25-20261019/mods/before-mods.tar`.
SHA-256 baseline: `mods/save-before.sha256` in that directory. Game archive
backup: `mods/librecomp-before.a`. No game data is committed or published.

Knowledge-base lookup: `um kb search 'Pokémon Moon'` returned no matches.

2026-11-04: Shared Pokopia runtime low-end pass.

- Unified Android with the desktop runtime instead of port-only patches:
  `port.py` and `mali.py` no longer inject a separate event loop, joystick
  update or sampler override. `source/runtime` owns those paths, so Android
  generation no longer double-applies them.
- Added the shared `TOTK_LOW_END`, `TOTK_MIP_BIAS`, `TOTK_ANISO` and
  `TOTK_PAD_HZ` settings. Low-end applies +1 mip bias and 1x anisotropy only to
  mipmapped colour samplers; comparison/UI samplers and explicit overrides are
  untouched. VRAM pressure defaults to 70% in low-end and 90% otherwise, and a
  75% render-scale request is honored only where generated resolution patches
  exist (the current desktop workspace keeps its own resolution; Android uses
  its own 0.3x path).
- `TOTK_PAD_HZ` (default 125) caps manual `SDL_UpdateGamepads`; the SDL hint
  stops the event pump from re-reading every report. Android now polls events
  in bounded batches and sleeps 2 ms in the runtime instead of inside SDL's
  timed wait.
- Android defaults low-end on (0.3x render scale, +1 mip bias, 1x anisotropy,
  20% pressure) when no private setting exists. The library page has a
  persisted Low-end Performance Mode switch; the in-game Graphics preset still
  overrides resolution. The Android LOD-distance reduction now keys off
  `TOTK_LOW_END` rather than the old `POKOPIA_LOW_GRAPHICS` variable.
- Validation is explicitly disabled through `VK_LOADER_LAYERS_DISABLE` when
  `runtime/validation` is not `1`, so Android's global GPU debug setting no
  longer forces the layer in benchmark runs. Validation remains available for
  debugging through the same file.
- Added texture-cache counters (hits, misses, uploads, re-uploads, evictions,
  resident MiB) to `TOTK_TRACE=perf`. Also log the active sampler profile.
- Generated guest C stays at `-O1`: a measured `-O2` PC build regressed replay
  from ~5.5 ms to ~6.9 ms and 1% low from 19.1 to 17.5 FPS. Android generated
  objects add only `-fvisibility=hidden` (link passes with `--no-undefined`).
- PC gameplay, same scene: normal 52.3 FPS mean / 15.3 1% low at 60 s;
  low-end 52.4 / 18.7; final 15 s intervals 58.2 / 24.8 and 57.7 / 23.1.
  Prior build's matching interval was 49.7 / 19.6, so no regression.
- APK rebuilt (326 MiB), SHA-256
  `9560a1ba2ba77be50bcfee21641f6f2f1d5e6c0c54dabd6191f812f3b619403f`.
- Physical A25 not attached, so current Android FPS is unmeasured. Do not
  claim 30 FPS from these PC results.

### 2026-11-04 measured shared runtime optimization

- Exact source comparison skips redundant CPU-owned RGBA8 uploads; changed bytes still upload and GPU-owned/storage-written images are excluded. A bounded 32 MiB source cache uses about 12 MiB in the measured scene.
- Shared mirror synchronization preserves disjoint flush intervals instead of copying their bounding span. Desktop mirror transfers fall from about 141 to 14.7 MiB/frame. Android currently uses shadows with mirrors disabled, so this is not an Android performance result.
- Actual desktop validation exposed missing SPIR-V storage-image read capability and colour comparison resource incompatibility. The shared runtime now handles supported capability declarations and GPU conversion to depth images; own array/cube-array probes pass. Android duplicate capability injection removed.
- Added runtime frame percentile JSON and CLI report export; optional Linux CPU sampling is excluded from performance tests. Recorder spin and selective guest -O2 experiments did not justify changing defaults.
- ARM64 final runtime101/game334 objects and native link pass; APK rebuilt. Current hash is in `evidence/pokopia-extreme/android-apk-final.sha256`. No A25 test or 30 FPS claim.

Latest follow-up: shared empty-shadow waits and fence-completed staging reuse implemented and tested. See `evidence/pokopia-shadow-pass/SUMMARY.md` and `HANDOFF.md`. Staging creations reduced about91%; no demonstrated PC FPS gain. Android APK rebuilt, hash in `evidence/pokopia-shadow-pass/android-apk.sha256`. Physical A25 still untested.

Latest feature: persisted **Disable shadows** (default off) on desktop and Android library/pause menu; restart required. Actual comparison-sampled D16 atlas caster draws disabled, comparison visibility forced fully lit, scene depth preserved. PC real3D and active Vulkan validation pass; Android APK rebuilt but phone untested. See `evidence/pokopia-no-shadows/SUMMARY.md` and latest APK hash there. Original memory `TOTK_SHADOW` remains separate.
