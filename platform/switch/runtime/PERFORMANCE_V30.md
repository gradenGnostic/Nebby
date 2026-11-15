# v30: performance controls restored, v29 renderer correction preserved

Target: retain the physically confirmed Poké Center rendering fix and remove
diagnostic overhead. Sustained 30 FPS and v30 physical visuals are unverified.
Do not claim 30 FPS merely from this build's name, defaults or a peak sample.

## Preserve the working renderer

- Keep v29's exact literal-1 `MOON_DISABLE_CULLING` check in
  `tools/switch/adapt_deko_sources.py`. Value `"0"` must NOT disable culling.
- Keep the existing guest cull/winding mapping and bounded `MOON_CULL_APPLIED`
  effective-state logs. Regression tests compile/execute the actual predicate.
- Reuse the same fixed renderer/frontend archives; no replacement renderer.
- Keep 2x handheld/docked scale and 720p presentation, origin/depth conventions,
  target/alias fixes and exact two-pass outline exclusion unchanged.
- Keep the cumulative 69-stage pack byte-identical (454144 bytes, SHA-256
  `2ecf888bebe6778b7ebc1a5eb5d60df02fc595836350bff8a153e9bce83e0561`).
- Preserve physically working v29 as a disabled fallback. No save/game/system
  modifications, overclocking, frame skipping or guest timing changes.

## Restore performance

- Shader-identity cache **on**: bounded owned exact-byte hit validation.
- Index-range cache **on**: validates current base vertex and buffer extents,
  independent index-width caches. Optimized code is unchanged.
- GPU image capture **off**: no diagnostic queue-idle waits or image writes.
- Release `libdeko3d`, not debug-validation `libdeko3dd`.
- Deep per-draw tracing **off**, CPU render probe **off**, probe-file output
  **off**, stage previews **off**. Low-rate timings/frame statistics retained.
- Keep Rust release O3/thin LTO and generated O2.
- Do NOT restore aggressive bind caching: its earlier visual regression is not
  justified by its small measured recording benefit.

Flags are build defaults; existing strict environment overrides remain supported.
No persistent SD debug settings are changed by this deployment. Normal
performance mode suppresses the legacy readback sentinel path; v30 does not
set the explicit GPU-capture opt-in used by v28/v29.

## Build / evidence

```sh
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Performance_v30.nro \
  --performance --rust-profile release
```

Artifact: 156013056 bytes, SHA-256
`983b7bcf21382270128545876720f51b95ff27802b2941be134c7be942ac0fde`.

Evidence: `build/switch/logs/performance-v30-fixed-renderer/`.
Four renderer/capture regression tests, 33 tool tests, host draw tests under all
four cache-toggle combinations, ELF/NRO validation and undefined-symbol audit
passed. Link map must confirm release deko3d only. Generated rasterizer code
must retain the strict literal-1 culling condition. Verify the deployed NRO by
readback hash and verify the shared 69-stage pack and unchanged SD settings.

Physical test: Poké Center first. Confirm correct graphics and assess FPS, then
close Moon/reopen FTP for actual measurements if desired. No outdoor test is
required to check preservation of the already confirmed indoor fix. No automatic
application launch. If a regression appears, preserve logs and restore v29;
do not revert the culling correction or reduce resolution to hide it.
