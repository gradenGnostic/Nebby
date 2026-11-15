# Pokémon Moon renderer: FINAL ACCEPTED v36 and investigation history

## Accepted audio addition — v37

User physically confirms v37 plays sound and has no black screen (2026-11-15).
Exact NRO SHA-256:
`c29cd0cb72ed277919aefa7d0f22fdf8b7423c63310bf4bbdef5059198d1a753`,
156058112 bytes; unchanged accepted renderer and 69-stage pack. Preserve as the
working audio+graphics fallback alongside v36. See `platform/switch/runtime/AUDIO_V37.md`.
Subsequent modern-camera work is a separate v38; no change to this acceptance.

v38 modern-camera candidate is built locally and ready for FTP, not deployed or
physically accepted. See `platform/switch/runtime/CAMERA_V38.md` for Joy-Con
right-stick/R3 controls, ownership/collision limitations and verified unchanged
dependencies. v37 was the active known-working audio+graphics build at that point.

Subsequently, user authorized v38 FTP installation. v38 is now active with
full NRO readback verification; accepted v37 is the hash-verified disabled SD
fallback. Pack unchanged. Camera/Joy-Con physical test still pending; neither
accepted v36 nor accepted v37 artifact bytes changed.

## FINAL ACCEPTED — 2026-11-15

User reports v36 has no darkness and good-enough FPS and explicitly selects it
as the final build. Freeze the exact accepted NRO and the unchanged 69-stage
pack. No more tuning, rebuilding or deployments. See `FINAL_MOON_V36.md` for
the authoritative identity, configuration, preservation/restore instructions
and evidence qualifications. Successful physical evidence is the user's report;
new run logs/screenshot and sustained-30-FPS measurements are not available.

NRO SHA-256: `316a8d0504fcb2d469fe657692282e24c8d7f3cb111cedd7ce3e690509f80de9`.
The compatible canonical-depth ownership change in v36, not culling alone or
the unsuccessful lifetime experiment, is associated with this successful run.

## v36 direct SD deployment

User attached the SD card after FTP failures. v36's failed upload was a zero-byte
disabled file; latest Moon logs still identified v35, not a v36 launch. v36 is
now copied, flushed and readback-hash verified directly on the SD, with v35
retained disabled. Shared shader pack and graphics/system settings unchanged.
No physical launch or correct rendering is yet verified. See `RENDERING_V36.md`
for deployment and boot-evidence limitations; system fatal reports found are
for bcat/sdb, not Moon, and do not establish the user's current boot failure.

## v35 engaged quarantine result and next depth experiment

v35 armed at token 519, protected 520–639, drained with no outstanding retained
resources and peaked at 6.5 MiB retention. User still observed darkness and
missing dialogue. This is not v34's failed trigger; protection actually ran.
No reported GPU validation/fence/budget failure. Three explicit new missing
fragment stages were retrieved and compiled into a local cumulative 72-stage
pack, not installed. Their relationship to the missing text is unproved.

v36, locally built but not deployed, tests shared canonical host depth only for
compatible full-size aliases of the known `18300000` guest depth range. It does
not blindly share the incompatible 128x128 view or claim to repair all aliases.
See `platform/switch/runtime/RENDERING_V36.md` for exact scope and limitations.

## v34 quarantine did not engage

User observed unchanged darkness, but collected one-frame test logs contain
enabled=1 with no ARM/BEGIN/FRAME/END markers. Thus the v29-specific state-key
selector did not engage and this is NOT a valid rejection of the ownership
hypothesis. v35 corrects the selector to depth-writing geometry on the known
main target, retaining the same resource mechanism and using a bounded 120-frame
window. See `platform/switch/runtime/RENDERING_V35.md`.

## v34 ownership experiment (local, hardware untested)

The latest audit found that donor slot-fence timeout exhaustion still reset
the arena; v34 now refuses reuse without successful completion. Collected
v29/v31/v32 logs do not show these timeout messages, so this is a safety fix,
not a demonstrated cause of darkness. A bounded fence-owned descriptor/image
quarantine and matched control are built locally. No FTP access or deployment
was performed. See `platform/switch/runtime/RENDERING_V34.md` for call-path
audit, host tests, bounds, experimental limitations and the physical-test blocker.

Existing failing v31/v32 logs also show three distinct target allocations
sharing guest depth start `18300000`, whereas the collected v29 log reports
one. This concretely motivates the depth-alias investigation if a correctly
engaged quarantine fails; it does not establish divergent contents or root cause.

## v32 result and v33 visibility candidate

The user reports v32 remains dark. Its collected log confirms both conversion
caches were OFF, effective culling was correct, and 69 stages were loaded.
Thus disabling the conversion caches did not restore v29's good output without
its diagnostics. Do not delete the optimized cache implementations or claim a
cache bug was demonstrated by v30's regression.

v33 keeps both caches ON and heavy diagnostics OFF. It adds full on-GPU
dependencies with L2 invalidation at existing resource-visibility boundaries
and color/depth-alias handoffs, matching a visibility operation present in v29
readbacks without copying images or waiting for the queue on the CPU. This is
an unverified synchronization/cache-visibility candidate, NOT a proved cause or
confirmed repair. See `platform/switch/runtime/RENDERING_V33.md`.

## v31 result and concrete good reference

The user reports v31 remains dark. Its logs confirm correct effective culling,
69 loaded stages, and no explicit new shader-miss or validation messages.
Restoring libdeko3dd alone did not restore correctness.

The v29 image `readback-0917-output.rgba` was subsequently retrieved from the
preserved working-run GPU directory and converted without editing the source.
It visibly contains the complete Poké Center (upper walls, nurse/counter and
characters), unlike the earlier partial-black GPU capture. Local reference:
`build/switch/logs/v29-fixed-review-20261114-214802/confirmed-good-gpu/`.
This confirms a concrete good GPU-output reference, not just a verbal report.

v32 isolates both conversion caches off relative to v31, without restoring GPU
captures or deep tracing. Its result is not yet verified. Optimized cache code
remains intact. See `platform/switch/runtime/RENDERING_V32.md`.

## Important qualification after v30

The user reports darkness returned in performance v30. Its collected backend
log **still confirms the corrected effective culling state** and loads the same
69-stage pack without new explicit missing-stage messages. Therefore the
culling parsing defect below is real and must remain fixed, but it is **not a
proven sufficient explanation or standalone repair for recurring darkness**.
The physically working control is the complete v29 configuration, not merely
its culling predicate. v30 also changed conversion caches, deko3d library flavor
and diagnostic/readback controls; those differences are not yet isolated.

See `platform/switch/runtime/PERFORMANCE_V31.md`: v31 changes only the deko3d
library choice relative to v30, retaining caches on and expensive diagnostics
off. Its visual/performance result is unverified until a physical test.

## Status — physical confirmation, 2026-11-14

After testing **Pokémon Moon Rendering v29**, the user reported:

> “ITS FUCKING WORKING NO MORE BLACK SCREEN BUT FPS IS SHITTING ITSELF”

This confirms the previously broken **Poké Center** is no longer black in the
user's v29 test. Do not extend this confirmation to every outdoor area, weather
effect, or sustained 30 FPS. Those have not been verified for this build.

**Preserve the culling correction below during all subsequent optimization.**
Do not revert it while removing diagnostics or re-enabling conversion caches.

## Exact change that made the successful candidate different

File: `tools/switch/adapt_deko_sources.py`.
Generated backend: `build/switch/pica/generated/gfx_deko3d_pica_draw.cpp`.
The separately pinned TriAevum donor checkout was not edited.

The adapter injects a culling override immediately after the donor computes its
PICA rasterizer cull mode and front-face winding, before the rasterizer state is
bound to the GPU.

### Broken code, through v28

```cpp
if (std::getenv("MOON_DISABLE_CULLING")) {
    rasterizer.cullMode = DkFace_None;
}
```

`platform/switch/runtime/main.c` already strictly parses the setting and always
exports either `"0"` or `"1"`. A non-null pointer to `"0"` is still true in C++.
Consequently, **setting 0 incorrectly disabled culling**, just like setting 1.
The backend rendered both faces instead of honoring the game's cull requests.
The setting file and startup configuration log did not reveal the effective GPU
state; the logged 0 was not proof that culling was active.

### Corrected code in v29

```cpp
const char* disableCulling = std::getenv("MOON_DISABLE_CULLING");
if (disableCulling && disableCulling[0]=='1' && disableCulling[1]=='\0') {
    rasterizer.cullMode = DkFace_None;
}
```

Now **only exact `"1"` disables culling**. With `"0"`, the donor's existing
`PlanPicaCull(...)` result is preserved. Unset/empty/invalid strings do not force
both-face rendering. Guest `KeepAll` draws still correctly use `DkFace_None`.
No new winding inversion or origin/depth convention was introduced.

The other source change in this candidate adds bounded `MOON_CULL_APPLIED`
logging, once per guest-mode/flipped combination. It records the exported
setting and the actual GPU state rather than just the requested configuration.

## Physical-run log confirmation

Evidence directory:
`build/switch/logs/v29-fixed-review-20261114-214802/`.

Files collected read-only via FTP: `runtime.log`, `frontend.log`, `backend.log`.
Runtime/frontend downloads start at the saved predeployment offsets; backend
log is the complete current file. Computed summary is in `summary.json`.

The successful run contains:

```text
MOON_CULLING_CONFIG MOON_DISABLE_CULLING=0 scope=diagnostic-both-faces
MOON_CULL_APPLIED env=0 guest=2 flipped=0 effective=2 front=0
MOON_CULL_APPLIED env=0 guest=0 flipped=0 effective=0 front=1
shaders: 69 precompiled stages in the pack
```

In the installed deko3d header, `DkFace_Back = 2`, `DkFace_None = 0`, and
`DkFrontFace_CW = 0`. Thus guest mode 2 now reaches real back-face culling;
guest mode 0 remains uncullled as intended. The old startup `scope` wording
describes the override option, not the effective state; use `MOON_CULL_APPLIED`
to audit actual behavior.

The collected backend log contains **no explicit new missing-stage messages**
and **no `deko3d debug:` validation messages**. Absence of these messages does
not establish all future shader coverage or universal API/shader correctness.

## Why this is not another shader-pack-only fix

v28 with the cumulative **69-stage** pack still rendered black per the user.
v29 uses the **same 69-stage pack** and the same build controls; its graphics
behavior correction is the culling override parsing above.

Earlier shader additions addressed real captured coverage gaps, but did not
resolve this recurring Poké Center fault. Do not attribute the v29 success to
new shader binaries: none were added between this comparison's v28 and v29.

The initial controlled change and physical report supported the culling fix,
but the subsequent v30 regression with correct culling prevents treating it as
a sufficient root-cause fix. The precise
per-triangle sequence by which both-face rendering produced the black area was
not separately reconstructed; do not invent a GPU-level explanation beyond
the verified incorrect state and successful correction.

## Reproducible working artifact and preserved settings

- Active NRO: `/switch/Pokemon_Moon_Rendering_v29/Pokemon_Moon_Rendering_v29.nro`.
- Size: **156041728 bytes**.
- SHA-256:
  `b0a312f1b24e6c917a0c1e09a8c4b78c4a2c2d8c02a9745b53aa891ca4327f3a`.
- Deployment was upload/readback-hash verified; evidence:
  `build/switch/logs/rendering-v29-culling/ftp-deployment.json`.
- v28 remains a disabled fallback; older preserved builds were not removed.
- Shared pack: `/switch/oot3dre/shadercache/deko3d.pack`, **69 stages**,
  **454144 bytes**, SHA-256
  `2ecf888bebe6778b7ebc1a5eb5d60df02fc595836350bff8a153e9bce83e0561`.
- Versioned local pack: `platform/switch/shaders/deko3d_moon_v28_69.pack`.
- `resolution_scale=2`, `resolution_scale_docked=2`; 720p presentation retained.
- `/switch/nebby/MOON_DISABLE_CULLING=0` — now actually honored.
- `/switch/nebby/MOON_DISABLE_OUTLINES=1` — same two captured edge passes only.
- `DkDeviceFlags_DepthMinusOneToOne | DkDeviceFlags_OriginUpperLeft` retained.
- Generated guest archive: `librecomp_moon_switch_o2.a`.
- Rust release O3/thin LTO retained. No game-file edits, save edits, firmware or
  clock changes, resolution reduction, black-pixel filtering, or weather removal.

Build command for this candidate:

```sh
bash tools/switch/build_pica.sh
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Rendering_v29.nro \
  --performance --rust-profile release \
  --render-probe --render-probe-output --deep-trace \
  --disable-shader-identity-cache --disable-index-range-cache \
  --gpu-capture --deko-validation
```

The build is reproducible as a configuration, not promised byte-identical:
toolchain/build timestamps can affect the final artifact hash.

Validation before deployment: four capture-adaptation tests, 33 existing tool
tests, PICA host boundary tests, AArch64 build and ELF/NRO checks passed; no
undefined ELF symbols. The culling test compiles and executes the actual
generated predicate against null/empty/0/1/10/01 inputs. The link map confirms
`libdeko3dd`, not release `libdeko3d`.

## FPS: confirmed bad; this remains a diagnostic build

Current-run timing evidence:

| Scope | Measurement |
| --- | --- |
| All 32 saved timing windows | 454 frontend frames / 112.296 s = **4.04 FPS** |
| Last 10 saved windows | 98 frames / 35.351 s = **2.77 FPS** |
| Latest saved interval | 1 frame / 2.625 s = **0.381 FPS** |
| One saved non-stalling frame-stat window | 84 samples, **8.387 average FPS**, 118.365 ms median |
| Captured frame-stat maximum stall | **16059.047 ms** |

These include menus, capture stalls and gameplay; they are not a representative
sustained-gameplay benchmark. The non-stalling window is not a whole-run FPS
claim. There is **no verified sustained 30 FPS** result.

The logs explicitly confirm:

```text
SWITCH_MOON_GRAPHICS_FLAGS probe=1 probe_output=1 deep_trace=1 perf_log=1
SWITCH_MOON_CONVERSION_FLAGS shader_identity_cache=0 index_range_cache=0
SWITCH_MOON_GPU_CAPTURE ... validation=libdeko3dd timing=perturbed
```

Expensive diagnostic controls are still active:

1. Synchronized GPU image captures: submit/queue-idle waits and SD image writes.
2. Debug deko3d API validation.
3. Bounded deep draw tracing and CPU probe file output.
4. Both conversion caches deliberately disabled for prior controlled tests.

Latest saved conversion profiles report approximately **925–937 ms conversion**,
**25 ms preparation**, and **17 ms command recording** per profile interval.
These are not per-frame times. The latest 2624.548 ms runtime interval attributes
2598.723 ms to IPC wall time; that encompasses service/frontend work and waits,
not proof of 2598 ms of GPU execution. The evidence does not separate the exact
cost of every diagnostic feature. The user's bad-FPS report is fully consistent
with the measured stalls and high uncached conversion cost.

## Handoff / do not silently change the successful control

This turn only collected logs, analyzed them and wrote this record. **No new
build, deployment, application launch, setting change or performance toggle was
performed after the successful v29 report.** The user will specify what to do
next. Preserve the successful artifact and this exact culling fix before any
subsequent performance work.

## Follow-up authorized: v30 performance candidate

After the report above, the user requested restoring performance optimizations
while retaining this renderer fix. `PERFORMANCE_V30.md` under
`platform/switch/runtime/` records that candidate: both conversion caches on;
GPU capture, debug validation, deep trace and CPU probes off; release deko3d;
same culling correction, 69-stage pack, 2x and graphics settings. v29 is preserved
as the physically confirmed fallback. This follow-up does not retroactively
turn v29's poor FPS into a 30-FPS result or confirm untested v30 visuals/FPS.
