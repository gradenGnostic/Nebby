# v26: controlled return to v22 draw-conversion behavior

Status: hardware result pending. Not an established rendering fix.

v25's diagnostics were **active**, not accidentally disabled. The collected
run contains approximately 80,000 top-screen draw traces and 40 probe captures;
the runtime flags report probe=1, probe_output=1, deep_trace=1. The user's
darkness report therefore disproves that restoring those diagnostics alone
was sufficient with conversion caches enabled.

The ELF comparison against preserved v22 found function-size differences in
conversion, adapter/probe, and presentation instrumentation, not deko3d backend
functions. Build records show the v23 backend-library rebuild changed
draw_conversion.o, not raster/texture/alias implementation objects. This is
not a proof that every runtime state or scene matches; it identifies no separate
v22 GPU fix that can responsibly be transplanted.

## Candidate

Use the v22 conversion behavior: recompute shader source identities from actual
bytes on every call, and scan every current index with its current base vertex.
Construct/consult neither conversion cache in the disabled paths. Keep all ABI,
attribute/buffer extent, identity and render-state validation. Both optimized
paths remain implemented and default ON for builds without these switches.
Each can be enabled independently for subsequent bisection.

Keep v25's full bounded trace/probe-output defaults and the same graphics
backend, 2x scale, O2 guest code, release Rust, shared cumulative 61-stage pack,
outline and culling configuration. No GPU synchronization, raster-state,
framebuffer substitute, resolution or guest timing change is included.

```
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Rendering_v26.nro \
  --performance --rust-profile release \
  --render-probe --render-probe-output --deep-trace \
  --disable-shader-identity-cache --disable-index-range-cache
```

Runtime marker: `SWITCH_MOON_CONVERSION_FLAGS shader_identity_cache=0
index_range_cache=0`. Explicit valid environment 0/1 values override build
defaults. Cache counters should show no hits in this control run.

## Interpretation

This temporarily sacrifices conversion speed for a necessary controlled test;
it does not permanently remove the optimizations or presume them guilty. If
darkness disappears, preserve v26 and re-enable the shader and index caches one
at a time. Also consider allocation/timing changes before alleging stale-cache
results. If darkness remains, compare the untouched v22 executable in the same
scene/settings instead of continuing speculative GPU changes.

Host boundary and sanitizer tests run in four independent processes covering
both cache settings individually and together. Host tests cannot establish
Switch visual correctness. Physical test is manual: ~30 seconds indoors and
~30 outdoors, observe darkness/missing geometry/flicker, close app, reopen FTP.
Keep v22-v25 artifacts as disabled fallbacks. No app launches or input injection.

Evidence: `build/switch/logs/v25-review-20261114-203544/` and
`build/switch/logs/rendering-v26-v22-conversion/`.
