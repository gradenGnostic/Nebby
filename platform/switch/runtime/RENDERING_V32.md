# v32: isolate conversion-cache controls from diagnostic overhead

Hardware outcome pending. This is a correctness-isolation candidate, not a
verified repair or a claimed 30-FPS build.

## v31 evidence

User reports darkness unchanged. Logs:
`build/switch/logs/v31-review-20261114-220142/`.
69 stages loaded; effective guest mode 2 uses back-face culling with env=0.
No explicit new shader misses or validation messages in the collected backend
log. Restoring the debug library alone did not fix the regression.

Retrieved the preserved v29 GPU source files for output calls 731 and 917.
The rotated call-917 image shows a complete Poké Center, not the sharp black
upper-half cutoff visible in the v28 source/output image. Original raw bytes
and text metadata are retained under
`build/switch/logs/v29-fixed-review-20261114-214802/confirmed-good-gpu/`.

## Only controls changed relative to v31

Disable shader-identity and index-range conversion caches, using the existing
independent controls. Keep optimized implementations untouched and available.
Keep libdeko3dd, no GPU image captures, no CPU probes/probe output, no deep trace
or stage previews. Renderer/frontend archives, culling fix, 69-stage pack, 2x
scale, 720p, guest timing and graphics settings remain unchanged.

Both cache paths are intended to produce identical converted draws: source
identity hits validate exact owned bytes, and index caching only memoizes
min/max used for validation. Therefore even if disabling them helps, that alone
does not establish an incorrect cached result: altered allocation/timing could
also expose or hide a separate fault. A successful result would justify
individually checking/re-enabling the caches with actual-device differential
evidence, rather than deleting the optimized code or declaring caching unsafe.

No added global GPU idle waits, image/file readbacks, resolution reduction,
shader removal, gameplay-frame skipping, save/game edits or system changes.
Working v29 and previous diagnostic/performance candidates remain fallbacks.

## Build

```sh
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Rendering_v32.nro \
  --performance --rust-profile release --deko-validation \
  --disable-shader-identity-cache --disable-index-range-cache
```

NRO: 156041728 bytes, SHA-256
`d9a8d696f09aca390c88dae8e2f5b2d8dcd1310b92f009fac3210cb9ba7d7382`.
Same 69-stage pack: 454144 bytes, SHA-256
`2ecf888bebe6778b7ebc1a5eb5d60df02fc595836350bff8a153e9bce83e0561`.

ELF/NRO validation and undefined-symbol audit pass. Verify archive hashes remain
identical to v30/v31, strict culling condition retained, and libdeko3dd linkage.
Readback-verify deployment and unchanged shared pack/config. Do not launch.

Manual scope: Poké Center only. No outside trip needed. Conversion may be slower
because caches are off, but the multi-second GPU capture/image-write overhead
of v29 is not enabled. If still dark, this has not repaired it and the remaining
v29 diagnostic behavior must be isolated without assuming its waits are needed.
