# v25: restore full bounded top-screen diagnostics

Controlled comparison against v24. Hardware outcome pending manual testing.

Keep v23 shader-identity/index-range caches, v24 backend and low-frequency
profiling, O2 guest code, release Rust, 2x rendering, the cumulative 61-stage
shader pack, and existing outline/culling configuration unchanged.

Change only diagnostic build defaults:

* `NEBBY_MOON_RENDER_PROBE=1` (same as v24).
* `NEBBY_MOON_RENDER_PROBE_OUTPUT=1`: restore legacy bounded probe files/text
  and synchronous fopen/fwrite/fclose behavior instead of RAM-only snapshots.
* `MOON_DEEP_TRACE=1`: restore top-screen draw-state logging, fill/transfer
  logging, periodic frame summaries, and bounded draw-context/texture scans.

No GPU stage-preview panels or automatic screenshots: these were not enabled
in v22. No GPU synchronization, state, ownership or cache changes.
No per-frame delays added. This is a diagnostic build, not the release default.

```
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Rendering_v25.nro \
  --performance --rust-profile release \
  --render-probe --render-probe-output --deep-trace
```

Trace caps remain 80,000 top-screen draws, 4,000 fills and 4,000 transfers;
fill/transfer tracing also stops when the draw cap is reached. Probe capture
remains at most 48 state keys / 12 MiB payload in a fresh run directory.
Caps are lifetime limits, not frame sampling guarantees. If darkness appears
after a cap is reached, note when it happened. Buffered log tails may be lost
if the application is forcibly terminated.

## Manual test and bisection

Test the same indoor/outdoor scenes as v24, approximately 30 seconds each.
Observe actual geometry, textures, UI, darkness and flickering, not just FPS.
Close the game and reopen FTP; preserve logs and screenshots if available.
v22/v23/v24 stay disabled fallbacks. No automatic launch/input.

If this is visually correct, preserve it, then remove one diagnostic component
per successor. First leave probe output on and turn deep trace off (isolates
the text trace). Then isolate probe file writes versus its CPU-data accesses.
If it is still dark, full diagnostics with caches enabled did not reproduce
v22 correctness; cache-off controls remain appropriate. Do not label caches,
missing shaders or synchronization as the cause without evidence.

Measured v24 before this experiment: peak 28.50 FPS; last ~20 seconds 16.86 FPS;
latest 16.50 FPS. v25 FPS and graphics are unverified. Slower operation is
expected with restored diagnostic I/O; it is not a sustained-30-FPS claim.
