# Native Pokémon Moon / Horizon port — experimental

This is an isolated **incomplete port**, not a playable Switch release. The
launcher, desktop/Android runtime sources, existing game binaries and saves are
not replaced. Switch outputs and private game-derived inputs are ignored under
`build/switch/`. No commits or remote pushes are part of this work.

## Reusable implementation audited

* Existing generated ABI-4 C: 142 `codeNNN.c` translation units, `entries.c`,
  `hand/native_input.c`, and 118 headers. The local generation exposes 188,195
  main entry addresses and 115 relocatable modules. It is reused, not regenerated.
* `android/titles/pokemon_moon/arm64/librecomp.a` already contains 144 AArch64
  objects. Android's Bionic/NDK archive is **not** assumed libnx-compatible;
  the Switch build recompiles those existing sources against devkitA64/newlib.
* The working process, scheduler, native service routing and module loader are
  Rust in `workspace/static-recomp-work/nativeization/remove-zakuro/runtime/`.
  The Android boundary stub is not that runtime. Its `std` and dynamic-library
  dependencies require an actual Horizon adaptation.
* TriAevum owns the C++ CTR services and mapped physical memory. The active
  Moon memory owner is vector-backed; fixed-address host `mmap` is not a general
  requirement. Two ABI page tables consume 16 MiB on a 64-bit host.
* The present Moon renderer builds a concrete Vulkan/NRI draw plan and frontend.
  The Switch fork supplies a real deko3d PICA backend, but interface/version
  differences and OoT-specific hooks prevent treating it as a drop-in library.
* Shader generation can be reused. OoT's DKSH pack cannot substitute for Moon's
  shaders. Actual Moon shader capture/translation is performed separately.

The initial host baseline passed 101 Rust tests, 0 failed, 5 ignored:
`build/switch/logs/desktop-baseline.log`. Android device execution has not been
retested during this port; Android source/build targets are unchanged.

## Performance v2 follow-up (2026-11-14)

The v1 hardware result remains the measured baseline: about **6.13 FPS** in
steady field gameplay, mostly CPU-side IPC work; nearly black 3D and the final
`std::bad_alloc` are not claimed fixed by counter changes.

The Switch-only v2 follow-up adds pending input-edge accumulation, consistent
multi-getter snapshots ending at a top-screen presentation, and standard-style
libnx HID history recovery for short taps between polls. This render-frame
boundary is an approximation, not a verified retail GFL2 logical-update hook.
CTR HID held-state semantics are unchanged. See `platform/switch/runtime/PERFORMANCE.md`
for the finite history-ring and transition limitations.

Graphics capture now reuses identical reads within a synchronous command, uses
command epochs for geometry validation, and bounds geometry/texture CPU cache
ownership to 64 MiB each (texture entries also limited to 256). Command-read
storage is separately limited to 64 MiB. Draw-by-draw draining releases queued
immutable owners without dropping GPU work. Snapshot validation is reset before
replacement/eviction so recycled allocation addresses cannot cause stale hits.
The audited donor queue stays untouched; adaptations are generated only for the
Switch build. Limits are not a cap on total heap or proof of the original
allocation-failure cause.

`SWITCH_MOON_DISPATCH_TIMING` adds nested capture/decode/plan/backend timing,
copy/reuse counters and CPU cache accounting without timing-only GPU waits or
readbacks. Evidence and build/test logs are retained in
`build/switch/logs/performance-v2-build/`. The successor requires manual physical
testing for A-button behavior, allocation stability, visual correctness and
sustained gameplay FPS. No hardware run is automated, no save/extdata or system
configuration is changed, and older executables remain fallback copies.

V2 local validation: final NRO is 155,980,288 bytes, SHA-256
`20e534fe746800b405dd46aae9c39eb49e6774fcacc32b44a11b67c5d5ae2abb`.
Final AArch64 ELF has zero undefined symbols; NRO segments/assets, Moon branding
and linked v2/input/dispatch markers passed validation. Runtime host tests passed
159 tests with 5 ignored; 22 Python tooling tests passed; input regression passed
in normal, performance and Switch-HID-mock modes, including a HID tick straddling
the held-state poll without a duplicated press. C++ cache tests passed normally
and under AddressSanitizer/UndefinedBehaviorSanitizer. Original v1, diagnostic,
branded NRO and O2 generated-archive checksum checks passed.

Deployment completed through Sphaira FTP: the v2 NRO, README and checksum file
were uploaded and fully readback-verified before changing launcher entries.
Active app is now
`sd:/switch/Pokemon_Moon_Performance_v2/Pokemon_Moon_Performance_v2.nro`;
v1 is preserved as `Pokemon_Moon_Performance_v1.nro.disabled`. The older
diagnostic and original branded copies remain disabled. Final directory listings
show only v2 active among these Moon apps. No app was launched or input injected.
The deployment manifest is `performance-v2-build/ftp-deployment.json` under the
evidence directory above. Hardware improvements remain unverified until a manual
retest; the requested 30 FPS and dark 3D fixes are not yet established.

## V2 physical feedback and rendering investigation (2026-11-14)

The user reports faster loading/higher FPS and markedly improved A input, but
unchanged dark 3D. Read-only FTP collection is retained at
`build/switch/logs/performance-v2-review-20261114-135537/`. The final ten timing
windows measure 149 frontend presentations over 20.108436 seconds: **7.4098 FPS**,
with 81.53% of wall time inside IPC. No allocation exception or native GPU
rejection appears in the extracted v2 run. This does not establish 30 FPS or
prove long-run memory stability.

The adapter discarded immutable texture-content hashes even though the capture
layer supplied them. Hash forwarding is corrected in the rendering successor;
it avoids redundant backend byte hashing without weakening source validation.
That omission is not established as a visual failure cause.

Lit draw uniforms and texture provenance were not retained by the current logs.
In particular, a field post-process samples the depth/stencil physical address
`0x18300000` through CPU texture snapshots containing all `0xff`, despite earlier
GPU use of that memory. General depth/stencil GPU reinterpretation/coherence is
still incomplete; whether it explains the scene darkness requires actual draw
state evidence. The bounded, explicit CPU-only rendering probe and manual test
are documented in `platform/switch/runtime/RENDERING.md`. There is no GPU readback,
forced ambient/brightness hack, skipped pass, or claimed verified visual fix.

Rendering investigation v1 local build is 155,980,288 bytes, SHA-256
`290816b7c4a27b4e22239c3c6a5fd96435be16b44b61318979bae00fa2f9af5f`.
Final AArch64 ELF has zero undefined symbols; NRO/assets, Moon branding, input,
dispatch and actual render-probe directory/attribute markers were checked in the
linked image. Validation passed 159 Rust tests (5 ignored), 25 tooling tests,
input tests in three modes, C++ boundary/draw/transfer/cache checks, and cache/
probe-budget checks under ASan/UBSan. The donor runtime is unchanged and all five
protected baseline checksums (including v2 and the O2 archive) passed. Build and
test evidence is in `build/switch/logs/rendering-v1-build/`.

The rendering-investigation NRO, README and checksum file were fully FTP
readback-verified before activation. Active path is now
`sd:/switch/Pokemon_Moon_Rendering_v1/Pokemon_Moon_Rendering_v1.nro`.
Performance v2 is preserved as `.nro.disabled`, as are the other older Moon
entries. Final directory listings confirm one active Moon NRO among these
entries. No application was launched and no input was injected. Remote changes
were limited to this app deployment and disabling the redundant v2 entry; saves,
extdata, game data and system configuration were not touched. See
`rendering-v1-build/ftp-deployment.json` for hashes/readback and listing evidence.
Dark 3D is not yet fixed or verified; the remaining blocker is the missing
hardware field-draw input evidence collected by the next manual run.

## Rendering v1 field evidence and rendering v2 corrections (2026-11-14)

The next manual 30-second field run was collected read-only into
`build/switch/logs/rendering-v1-review-20261114-141821/`, including 40 bounded
CPU draw snapshots in `rendering-v1-1886c7969615dc28/`. Main field draws have
white global ambient; sampled vertex inputs evaluated on the host produce
finite normal quaternions. This rules out simply assuming missing ambient values,
but is not a GPU shader execution or visual-correctness test. Captures confirm
post-process textures at depth/stencil address `18300000` are all-`ff` CPU copies;
an earlier pass also samples color-target address `18100000`. The backend had
no live GPU attachment texture-alias path for either.

The last ten timing windows were 189 presentations over 20.092264 seconds,
**9.4066 FPS**, before a renewed `MOON_DEKO_SUBMIT_EXCEPTION std::bad_alloc`,
native GPU rejection and runtime result 3. Thus the earlier absence of an
allocation error in the v2 performance run did not establish stability.
Inspection found a concrete unbounded retention path: parser diagnostic history
defaults to enabled, while the Switch sink consumes draws directly and never
drained that history. Rendering v2 disables it using the existing parser API.
A host regression delivered 100,001 real parser packets while verifying that
GSP/register/draw histories remain empty after disabling history; live register
state and sink delivery remain intact. This fixes that retention defect, not
proof that every possible allocation failure is resolved.

Rendering v2 adds bounded GPU-resident snapshots for exact native-size,
single-mip RGBA8 color aliases and current D24S8 attachments sampled as RGBA8.
Color snapshots use an image blit. A generic embedded conversion shader samples
integer stencil and normalized depth, reconstructing PICA RGBA channels
`[S Z2 Z1 Z0]`, with reversed rows matching guest tiled-memory coordinates.
Textures bind a separate snapshot rather than feedback-sampling the active
attachment or uploading stale CPU bytes. Depth-only fills invalidate versions.
Ambiguous external color ownership is rejected. New allocations are bounded to
16 images, 2 MiB each/16 MiB total; cleanup uses existing idle reset/shutdown
points. Required GPU ordering barriers add no CPU fence waits or readbacks.
This is deliberately not a claim of general GPU/CPU coherence, shared-depth
ownership, arbitrary CPU writes, mip/subrectangle aliases or GPU savestates.
See `platform/switch/runtime/RENDERING_V2.md` for exact limits and the manual test.

The Rendering v2 NRO is 155,992,576 bytes, SHA-256
`94e64dd8d60fb36147ee0d310322d137b7053091bf55e8e78a21c97c2852b2a0`.
It has optimized Rust, unchanged improved input and a `SWITCH_MOON_PERFORMANCE v3`
marker with `parser_history=off`. The CPU probe is off; old captures are preserved.
The 30-stage SD shader pack is unchanged; two generic conversion stages were
compiled offline and embedded. Final AArch64 linkage has zero undefined symbols;
NRO/assets/branding/linked alias and input markers passed validation. Tests:
159 Rust passed/5 ignored, 27 tooling tests, input in three modes, C++ boundary/
draw/transfer/cache/alias-layout checks, sanitizer checks, and the 100,001-packet
parser regression. These are not hardware validation of the new GPU conversion.
All six preserved NRO/archive baseline checksum checks passed; pinned donor
sources remain untouched. Build/test/source evidence is retained under
`build/switch/logs/rendering-v2-build/`.

The NRO, README and checksum file were uploaded and fully FTP readback-verified
before activation. Active path is
`sd:/switch/Pokemon_Moon_Rendering_v2/Pokemon_Moon_Rendering_v2.nro`.
Rendering v1 and all previous Moon builds remain `.nro.disabled` fallbacks;
final listings show only this successor active among those entries. No app was
launched, focused or given injected input; no saves, extdata, game files, shader
pack or system configuration were modified. Deployment evidence is
`rendering-v2-build/ftp-deployment.json`. Visual improvement, sustained 30 FPS
and long-run allocation stability require the next manual physical test.

## Rendering v2 menu crash correction (Rendering v3, 2026-11-14)

The user reported a load-save-menu crash with Rendering v2. Read-only FTP
collection in `build/switch/logs/rendering-v2-crash-20261114-145930/` contains
runtime/frontend/backend logs and two Atmosphere crash reports, with local
symbolization and evidence hashes. Both reports abort in `dkQueueAcquireImage`
through `Device::AcquireWindow`/display scanout: deko3d detects that its graphics
queue is already in an error state. The last backend alias log is the first
RGBA8 alias at `18100000`; no depth alias conversion had been logged.

The new alias image allocation omitted `DkMemBlockFlags_Image`. Inspection of
deko3d's `dk_memblock.cpp` confirms that flag creates the block-linear GPU image
mapping; without it the generic image address is not mapped. Rendering v3 adds
the required Image flag alongside GpuCached, matching existing backend image
allocations, and a tooling regression asserts its presence. This is a concrete
allocation defect consistent with the queue fault. The report's acquire stack
is the detection site, not proof of the exact faulting GPU instruction; hardware
confirmation remains pending. No save modification or save-corruption remedy
is justified by these reports.

Built/validated `Pokemon_Moon_Rendering_v3.nro`, 155,992,576 bytes, SHA-256
`541e531d7a12a891ccf7e0f9b98436b99aeffe937799e290b196ce610b1b7278`.
27 tooling tests pass, NRO/ELF validation passes with zero undefined symbols,
and all preserved baseline checksum checks pass. An additional optional parser
sanitizer compile exceeded 120 seconds and is not counted as passed. Existing
Rendering v2 host-parser and cache sanitizer results remain separate evidence.
Build/deployment evidence is in `build/switch/logs/rendering-v3-build/`.
NRO, README and checksums were fully FTP readback-verified before activation at
`sd:/switch/Pokemon_Moon_Rendering_v3/Pokemon_Moon_Rendering_v3.nro`.
Rendering v2 is now disabled alongside all previous fallbacks. No app launch,
injected input, save/game/system/shader-pack changes or remote Git push occurred.
See `platform/switch/runtime/RENDERING_V3.md`; the next manual test must first
confirm the menu crash is gone, then assess field rendering. Neither is yet
hardware-verified.

## Rendering v3 screenshot review and GPU stage previews (2026-11-14)

User confirmed menu-crash recovery but unchanged nearly black movable field.
Read-only collection is `build/switch/logs/rendering-v3-review-20261114-150925/`.
Latest screenshot `2026010203551400-8AEDFF741E2D23FBED39474178692DAF.jpg`
confirms a mostly black image with several dim surfaces. The extracted latest
runtime and frontend runs have no native GPU rejection or `bad_alloc`; older
failures remain in append-only logs and must not be attributed to this run.
Color and D24S8-as-RGBA8 aliases are logged repeatedly. Ten complete late field
windows contain 189 presentations over 20.096705 seconds, 9.4045 FPS. Neither
the alias path nor parser-history correction solved the visual problem.

Host decoding of four actual captured field textures using the backend's CPU
decoder yields ordinary nonblack textures, mean RGB channels about 113–208 and
alpha 255. Material PNGs/stats and host decoder source are kept locally under
the review's `texture-review/`. This does not establish correct GPU upload or
sampling. Earlier white ambient/finite sampled quaternions likewise do not
establish correct camera transforms, geometry coverage, culling or GPU shader
execution. There is not yet a justified additional rendering correction.

Web research checked the deko3d Primer, current 3dbrew internal-register and
fragment-lighting documentation, and Azahar PICA uniform-mirroring code. No
guessed brightness boost, cull inversion, clip-mode change, shader replacement
or emulator fallback was applied. An obsolete search result says command-header
extra parameters occupy bits 20–30; the current reference says 20–27, and the
existing parser's 8-bit field was correctly retained. URLs and interpretation
are documented in `platform/switch/runtime/RENDERING_V4.md`.

Rendering v4 is explicitly an **investigation build**, enabled by opt-in
`--render-stages` (requires performance mode). All guest draws execute normally.
Before the first depth-as-color effect per host frame, it makes one additional
GPU color snapshot. After the normal final scanout, it overlays a red-bordered
bottom-left preview of that earlier color attachment, plus a green-bordered
bottom-right grayscale stencil-red preview. Normal final output remains the
background. The previews show complete rotated attachments rather than cropped
display transfers. This distinguishes a scene already dark before the effects
from later composition darkening it; neither hypothesis is yet established.
It adds no CPU pixel readbacks, fence waits, exposure/ambient changes, skipped
guest passes or CPU capture-file writes. Additional memory stays within the
existing alias budget. The embedded preview shader and overlays themselves
still require manual hardware verification.

Built/validated `Pokemon_Moon_Rendering_v4.nro`, 155,992,576 bytes, SHA-256
`a06d33282c91c255d0be9011771ff7f30a8a360d95f21b89750f2d0629ab0420`.
28 tooling tests pass after preserving the old CPU-probe validation error text;
both probe modes reject builds without performance mode. Full PICA host checks,
parser retention regression, input tests and cache ASan/UBSan checks passed;
NRO/ELF validation has zero undefined symbols and linked preview/input markers.
Earlier baseline checks and the Rendering v3 checksum were verified unchanged.
Evidence is in `build/switch/logs/rendering-v4-build/`.

NRO/README/checksums were fully FTP readback-verified before activation at
`sd:/switch/Pokemon_Moon_Rendering_v4/Pokemon_Moon_Rendering_v4.nro`.
Rendering v3 is preserved disabled, as are earlier fallbacks. No app launch,
focus, input injection, save/game/system changes or SD shader-pack replacement
occurred. The next required manual evidence is a field screenshot including
both colored preview panels, followed by FTP logs. Correct 3D and 30 FPS remain
unachieved/unverified; this deployment must not be described as a visual fix.

## Rendering v5: opt-in stencil-edge (outline) skip (deployed for A/B)

The user reported that the red pre-effect preview showed textured models
(including part of Nurse Joy) while the final image stayed black, and asked
whether outlines cause it. Earlier captured draws 35/36 were re-identified as
two stencil-edge post-processes: identical vertex shader `60db53680ed914ad`,
fragment shaders `cb5198a0bf887a70` (alpha mask) and `be7cf77078bb260c`
(composite), color `18000000`, depth `18300000`, 256x512, indexed 6 vertices,
color mask 15, depth test/write off, stencil test off, blend Add with factors
0/1/1/0 and 0/14/8/0. Both sample RGBA8 textures at stencil address `18300000`
in slots 0/1/2, and their captured GLSL compares `(1-R0)-(1-R1)` and uses
`color_output_2 * 4.0`. These are consistent with outline/mask composition;
their game role is still established only by shader/state evidence and needs A/B.

`MOON_DISABLE_OUTLINES=1` now enables a narrow skip. It is read once at startup
from the environment or `sdmc:/switch/nebby/MOON_DISABLE_OUTLINES` (`0`/`1`),
defaults off, and requires an exact match of every shader key, target/depth
address, extent, topology, vertex/index count, color mask, depth/stencil state,
blend equations/factors, texture slots/addresses/formats/mips and shader body.
A mismatch leaves the draw untouched. The skip happens after resource
preparation and omits only those two GPU draws. It does not skip normal
geometry, inverted-hull outline meshes, lighting, depth-tested draws, other
stencil users, clears, fills or transfers; it does not change ambient light,
clip flags, alpha force or guest timing. Trace lines `MOON_OUTLINE_TRACE`
record matches, guard state and action. `tools/switch/analyze_outline_traces.py`
rejects unknown passes, guard mismatches, a skip while disabled, or a match that
was not skipped while enabled. `tools/switch/compare_outline_ab.py` compares
manual screenshots without treating lower black fraction as correctness.

Local tests: 32 tooling tests pass; the new host trace test recognizes exactly
two captured passes and rejects 22 near-miss states; full PICA boundary/draw/
transfer/cache/parser/input tests pass, including cache ASan/UBSan; NRO/ELF
validation has zero undefined symbols; preserved baselines are unchanged.
Built `Pokemon_Moon_Rendering_v5.nro`, 155,996,672 bytes, SHA-256
`5a2e7877d747c08f59284261a0865c75daf61bddfa0379bcb13ce9821a1d3a9e`, with
`outlines=opt-in` and no previews. Evidence is under
`build/switch/logs/rendering-v5-build/`.

Deployment succeeded after FTP returned. NRO/README/checksums were fully readback
verified before activation; active path is
`sd:/switch/Pokemon_Moon_Rendering_v5/Pokemon_Moon_Rendering_v5.nro`. Rendering v4
and all earlier builds remain disabled fallbacks. The on-device toggle was set to
`1` and readback-verified, so the next manual launch tests outlines skipped. No
app was launched, focused or given input. No screenshots have been captured yet.
As a reference only, the two v4 screenshots have 95.36%/97.66% black pixels and
about 2.1% colored-detail pixels outside their preview panels. Capture the same
scene with outlines skipped, then set the toggle to `0` for the control run.
Do not claim a fix before the paired screenshots and traces are compared. The
current physical result still has unverified correct 3D and about 10.17 FPS,
not sustained 30 FPS.

## Rendering v6: outline guard trace correction after v5 no-skip run

The first v5 hardware run used the new build (`outlines=opt-in`,
`MOON_OUTLINE_CONFIG MOON_DISABLE_OUTLINES=1`) but produced **no skips**: the
backend trace recorded both passes with `match=0 action=keep`. Every printed
shader, target, 256x512 extent, six-vertex/indexed geometry, color mask, depth/
stencil, blend factor and stencil-texture field matched. The old guard also
required TriangleList, but topology was not in the trace, so the only
unlogged non-identifying field was the likely rejection. The scene therefore
looked unchanged because outlines were still drawn, not because they were
disabled and exonerated. The user's "green preview" was v4's diagnostic panel;
v5/v6 have no previews. No new album screenshot was present for the v5 run.

v6 logs color/depth format and topology in `MOON_OUTLINE_TRACE`, and rejects
only geometry-shader topology instead of requiring TriangleList. All identifying
guards remain exact: both fragment keys and the vertex key, target/depth
addresses, 256x512, indexed six vertices, color mask 15, depth/stencil off,
Add blend with `0/1/1/0` and `0/14/8/0`, exactly three stencil textures at
`18300000` with matching RGBA8/type/mip, and the edge-comparison shader body.
No geometry, lighting, depth-tested draw, clear, fill or transfer behavior was
changed. The toggle remains read once at startup, environment > file > default.

Rendering v6 NRO is 155,996,672 bytes, SHA-256
`e4989ead3519cefe718bb97d7079579ba1352a0b9f3f347f6bd11c98187a76f9`.
It was fully FTP readback-verified and activated at
`sd:/switch/Pokemon_Moon_Rendering_v6/Pokemon_Moon_Rendering_v6.nro`; v5 and all
earlier builds remain disabled fallbacks. The toggle file is still `1`. No app
was launched and no screenshots are yet available for the corrected skip. The
next manual run must confirm `match=1 action=skip` and capture the scene; only
then can we say whether these two passes contribute to the black image. Do not
claim a visual fix or 30 FPS.

## Rendering v7: topology guard removed after second no-skip run

The v6 hardware run again produced `match=0 action=keep` for both stencil-edge
passes. The new trace showed why: `topology=3`. The backend maps that observed
topology to ordinary triangles for these six-vertex fullscreen passes, so
rejecting it was wrong. The v6 scene therefore still had outlines enabled; it
was not an outline-disabled test. No new album screenshot existed for v5 or v6
(the album still ended at the earlier v4 images), so there is no new visual
capture to compare.

v7 removes topology from the outline identity guard altogether. Every remaining
guard matched the hardware trace exactly: both fragment keys plus the vertex
key, target/depth `18000000`/`18300000`, 256x512, indexed six vertices, color
mask 15, depth/stencil off, Add blend with `0/1/1/0` and `0/14/8/0`, exactly
three 256x512 RGBA8 type-0/mip-0 stencil textures at `18300000`, and the captured
edge-comparison shader body. Topology is still logged for evidence.

Current best-supported explanation, not yet proven: the second outline pass is a
fullscreen composite with RGB source factor Zero and destination factor
SourceAlphaSaturate (`min(As, 1-Ad)`). The first pass writes alpha from the
stencil-edge shader. Where that alpha is 1 over flat stencil regions, the second
pass multiplies destination RGB by zero, which would black those regions while
leaving only edge/detail areas. That is consistent with the mostly black final
image and the earlier red pre-effect preview containing textured models. However,
the red preview also had substantial black areas before this effect, so these
passes may be only one contributor. The v7 skip run is required to separate them.

Ruled out for the latest runs: native GPU rejection, `bad_alloc`, missing draw
submission (the frame reports 637 issued/0 skipped/0 rejected), global ambient
being absent (captured main draws carry white ambient), and textures being
entirely black (decoded field material textures are nonblack). These do not
prove correct GPU sampling or geometry coverage.

v7 NRO is 155,996,672 bytes, SHA-256
`55012a53d849eb0e140328fe019bf401e7a27d6dc77a2384ec34aa519e16ee58`, fully
readback-verified and active at
`sd:/switch/Pokemon_Moon_Rendering_v7/Pokemon_Moon_Rendering_v7.nro`; v6 and
earlier builds are disabled fallbacks. Toggle is `1`. No app was launched.
If v7 logs `match=1 action=skip` and the scene is unchanged, the outline passes
are exonerated and the black cause lies earlier. If it becomes visible, the
proper next fix is the alpha/blend interpretation, not permanent removal.

## Rendering v8: cull test result and no-cull diagnostic

The global cull-inversion test (`deko3d_cull_invert=1`) made the image clearly
worse: black rose to 93.00%, colored detail fell to 5.61%, the intro did not
play, Nurse Joy's face disappeared and the counter front was replaced by an
inside-out/white surface. The config file did not exist before the test and was
deleted; readback confirmed reversion. This rules out a single global winding
flip. It also shows culling is materially active: some previously hidden
back-facing geometry appeared at the top right while front faces vanished.

The remaining black after v7 is therefore not global culling inversion, missing
draw submission, global ambient absence or entirely black textures. The pattern
(top half nearly pure black, sharp boundaries, holes in the counter, thin
pillars surviving) is consistent with a **subset of background geometry** being
culled or missing/black, but that is not yet proven. The v7 skip does not cause
it: the red pre-effect preview already showed the same dark regions.

Rendering v8 adds an opt-in `MOON_DISABLE_CULLING=1` diagnostic (environment or
`sdmc:/switch/nebby/MOON_DISABLE_CULLING`, precedence env > file > default off).
It forces `DkFace_None` for PICA draws, keeping both faces without skipping
draws or changing geometry/lighting/depth. It can cause z-fighting and
inside-out closed meshes; it is diagnostic only. v8 also retains the outline
skip and the same performance/alias/input behavior.

v8 NRO is 155,996,672 bytes, SHA-256
`fae7f0e1c5f5c91d946a2281f5eb3394c9147a087dd66daef7e52a0344c0102c`,
readback-verified and active at
`sd:/switch/Pokemon_Moon_Rendering_v8/Pokemon_Moon_Rendering_v8.nro`; v7 and
earlier are disabled fallbacks. Both toggles are `1` for the diagnostic run.
No app was launched. If the walls/ceiling appear without losing the counter,
the remaining cause is per-draw culling/winding; if the top half stays black,
culling is not the cause and the next target is missing/black geometry or a
separate overlay. No fix is claimed.

## Confirmed root cause: missing shader-pack stages (2026-11-14)

The remaining black rendering was caused by **29 shader stages missing from the
precompiled SD shader pack**, not culling, stencil, lighting, scissor or
submission. The backend logged stages such as `fragment b48533b6822cd936 not in
the pack` and saved them under `sdmc:/switch/oot3dre/logs/deko3d_shaders/`.
Moving/outdoor draws selected those variants, had no pipeline, and rendered
black. In addition, moving outline draws switched to vertex key
`3fcb6098b3f380db`, so the old vertex-key guard produced `match=0 action=keep`
and outlines returned.

The 29 saved stages were compiled with pinned `uam` and added to the pack,
extending it from **30 to 59 entries**. The pack was validated by the pinned
dialect converter, uploaded with readback verification, and the original was
preserved as `deko3d.pack.bak`:
original `a19d9ed24c26038f8b97cc226b5cd9a9958f9828ee4a047aeba5cbc418267123`,
extended `a5d6a48e6b24cde8f2545fe2ca1283b6b8f73193d09f436fa47e8b73196a70a0`.
The outline guard now ignores only the varying vertex-program key; all fragment,
blend, stencil-texture, target, size and geometry guards remain exact.

Rendering v14 (`Pokemon_Moon_Rendering_v14.nro`, SHA-256
`38c26a967543236d7d3a9320d44d7fc01f2d5d57700c1422ce919e4bbf3aa470`) is active.
The user physically confirmed: **both inside and outside look how they should**.
The pack is data-driven; future missing variants can be added by compiling the
saved sources and restarting, without rebuilding the NRO. Full evidence and
maintenance instructions are in `platform/switch/runtime/SHADER_PACK.md`.

## Reproduce local builds

From the workspace root (host paths containing spaces are supported):

```sh
python3 tools/switch/bootstrap_toolchain.py
python3 tools/switch/build_probe.py
python3 tools/switch/stage_moon.py '/path/to/owned/main.fully-decrypted.cxi'
./tools/switch/build_moon.sh --jobs 2 --optimization 0
bash tools/switch/build_pica.sh
python3 tools/switch/build_moon_shaders.py --input-dir build/switch/moon-shader-sources
python3 tools/switch/test_switch_tools.py
python3 tools/switch/build_static_modules.py
python3 tools/switch/build_registry_smoke.py
```

The toolchain bootstrap verifies pinned official OCI SHA-256 blobs and extracts
only devkitPro files into the isolated build tree. No root, container daemon,
Nintendo SDK, keys or firmware download is required. Package-server access was
HTTP 403 on this host; the official container extraction avoids that blocker.
The manifest is pinned in `bootstrap_toolchain.py`. devkitA64 GCC is 15.2.0.

Generated source compilation uses `-ffp-contract=off -fno-math-errno`, the
existing ABI, `aarch64-none-elf`, Cortex-A57 tuning, and no more than two compiler
workers. O0 is for bring-up build turnaround, **not performance testing**. Use
O2 only for later measurements. Incremental signatures include the compiler,
flags, generated headers and source hash. Existing desktop/Android archives are
never overwritten.

`build/switch/pokemon_moon.nro`, when built, is the **native-execution diagnostic**.
It must not be mistaken for a game-rendering port: it validates the owned ExeFS
image, maps segments, calls the actual existing recompiled entry functions, and
stops at the first unsupported runtime boundary. It does not return fabricated
SVC results or substitute a 3DS emulator. See `platform/switch/moon/README.md`.

## Ryubing: OpenGL only

```sh
python3 tools/switch/run_ryubing.py build/switch/probe/nebby_switch_probe.nro --seconds 110
python3 tools/switch/run_ryubing.py build/switch/pokemon_moon.nro \
  --assets build/switch/assets/pokemon_moon --seconds 180
```

The runner checks `graphics_backend == OpenGl`, rejects artificial GL-version
overrides and a pre-existing emulator instance, stages the NRO under
`~/Nebby-Switch/`, captures windows/emulator/guest logs, and terminates only its
test instance at the timeout. A timeout is not reported as a guest exit result.
It does not switch to Vulkan or depend on the HOME menu.

**Flatpak-specific fix:** installed Ryubing 1.3.3 opens NRO files with
`FileStream(path, FileMode.Open)`, requesting read/write access. Its default
`home:ro` permission causes an `IOException: Read-only file system` before guest
startup. The runner supplies a **per-invocation write grant to the staged test
directory only**, not a persistent global permission override.

The deko3d renderer is the guest API; OpenGL is the emulator host backend.
They are intentionally different layers. The saved emulator configuration and
startup log both select OpenGL. No host GL version is spoofed.

## Verified evidence so far

* Milestone A: libnx initialization, heap allocation/readback, RomFS, HID and
  touch initialization confirmed by `A_READY` from the guest.* Milestone B: a real deko3d triangle is visible in
  `build/switch/logs/nebby_switch_probe-20261113-143240/window-65.png`.
  Ryubing identifies the Intel GPU. The earlier finite 600-present test returned
  `PROBE EXIT status=0 reason=frame_limit`; the later extended test was stopped
  by its external timeout. Neither is Moon gameplay or a game-FPS result.
  A separate run (`nebby_switch_probe-20261113-143927`) recorded real controller
  A press/release and touch contact/release after controlled input injection.
* The probe heap was bounded to 64 MiB, reducing reported process memory from
  ~3.2 GiB to ~65 MiB. The native-execution diagnostic reserves 128 MiB.
* The actual deko3d PICA source files compile into AArch64 static libraries;
  compilation alone does not establish runtime integration.
* Two vertex and two fragment shaders captured from actual initial Moon draws
  compiled to DKSH: 4 unique stages, 0 failures, 0 text-key mismatches. The donor
  pack parser accepted `build/switch/moon-shaders/moon.partial.pack`. This is
  **partial coverage**, not a title-screen/gameplay-complete shader library.
* Stock Rust's freestanding Switch target fails building `std`. An isolated
  Unix/newlib target permits compilation, but selecting the old Horizon/3DS
  libc bindings causes measured stat/pthread/socket ABI mismatches. See
  `platform/switch/rust/TOOLCHAIN_INVESTIGATION.md`; do not use that experimental
  archive as a validated runtime.
* A strict static module registry now cross-compiles as
  `build/switch/static-modules/libdl.a` and passes its host tests. It permits the
  unchanged runtime's C-ABI lookup wrappers to resolve registered linked
  functions without loading shared objects. Missing services still fail; no
  placeholder service implementation or successful game bootstrap is implied.
* **Milestone C (partial), verified:** `build/switch/pokemon_moon.nro` loaded in
  Ryubing with OpenGL, independently validated the owned Moon ExeFS hash and
  segments, and executed the **existing generated ARM64 code** from `0x00100000`.
  The guest ran libctr0 initialization and stopped at its first unported kernel
  call, `svc 0x21` (CreateAddressArbiter, `r0=0x0fffffe0` output pointer,
  `sp=0x0fffffdc`, `lr=0x00104b9c`). About 197,000 guest instructions executed in
  the first 200,000-instruction slice (remaining budget 3,078). Evidence:
  `build/switch/logs/pokemon_moon-20261113-150500/window-45.png` and its
  `flatpak-output.log`. No SVC result was fabricated and no rendering occurs.
* The guest was stopped because the port lacks the native 3DS kernel/object and
  IPC service implementation at that boundary. The desktop Rust runtime already
  implements these (`process/svc.rs`, services, scheduler) and is the correct
  code to integrate; duplicating a partial kernel in the C diagnostic was
  deliberately avoided.
* **Rust `std` on libnx: verified in Ryubing.** 294 measured ABI
  layout/constant checks and 49 paired function-signature checks pass, the
  unchanged runtime crate compiles, and the probe logs
  `allocation/hash/TLS PASS`, `write/stat/read/readdir/unlink PASS`,
  `Instant/Mutex/Condvar timed wait PASS`, `ALL PASS`, `C result=0`.
  Evidence: `build/switch/logs/rust-runtime-probe-20261113-153456/flatpak-output.log`.
  Caveat found: requesting a small custom `__nx_heap_size` (8-64 MB) is rejected
  by Ryubing 1.3.3 (`SetHeapSize ... LimitReached`); libnx's default heap path
  (`__nx_heap_size = 0`) works and must be used.
* **Static C-ABI service integration: verified in Ryubing.**
  `build/switch/registry-smoke.nro` registers the real CTR memory service from
  `libctr_native_memory.a`, resolves it through the same `dlopen`/`dlsym`
  boundary the Rust runtime uses, then creates a 128 MiB guest address space.
  Logged: app/system/base regions `04000000/02000000/02000000`, allocation
  `0x24000000`, real physical write/readback PASS, aligned map/unmap PASS,
  unaligned map rejected PASS, free PASS, `ALL PASS`. Evidence:
  `build/switch/logs/registry-smoke-20261113-1537*/flatpak-output.log`.

## Integrated Rust CTR kernel (current state)

`build/switch/pokemon_moon.nro` is now produced by
`tools/switch/build_switch_runtime.py`, which links:

- the existing desktop runtime crate (`pokemon3ds-runtime`) for the same
  NativeProcess, scheduler, SVC dispatcher, IPC router and service objects;
- the existing generated Moon ABI-4 C (144 objects, 188,195 entries, 115 modules);
- the real CTR memory/GSP/DSP/HID/APT/NDM/FS service archives;
- the static C-ABI registry generated from those archives (65 + 14 symbols);
- a libnx entry that supplies SD access, pad/touch and std shims.

Verified in Ryubing (log `build/switch/logs/pokemon_moon-20261113-160536/`):

- `SWITCH_MOON_IMAGE program=0004000000175E00 entry=00100000 code=5713920`
- `SWITCH_MOON_RUNTIME kernel ready; entries=188195 modules=115 (linked ABI)`
- `svc 0x21` CreateAddressArbiter executes through the real Rust kernel and the
  guest resumes; subsequent SVCs also execute: `0x02` QueryMemory, `0x2B`
  GetProcessInfo, `0x2D` ConnectToPort, `0x38` GetResourceLimit, `0x3A`
  GetResourceLimitCurrentValues, `0x23` CloseHandle, `0x01` ControlMemory,
  `0x27` DuplicateHandle, `0x28` GetSystemTick, `0x13` CreateMutex, `0x08`
  CreateThread, `0x24`/`0x25` WaitSynchronization, `0x17` CreateEvent, `0x19`
  ClearEvent, `0x14` ReleaseMutex, `0x22` ArbitrateAddress.

This satisfies C1/C2 and most of C3. The guest then continues executing Moon
boot code (observed PCs in the `0x004D0000`-`0x00510000` range, cycles advancing,
multiple native threads).

**Measured limitation (long-run test):** the guest advanced to 76 dispatched
SVCs across multiple native threads (cycles `344052`, PCs in `0x0027-0x0051`
ranges) at roughly 10^5-10^6 guest cycles/second. The emulator then aborted with
exit 134 under host memory pressure (`dmesg`: journald flushing caches) while
using the 338 MB O0 NRO plus the 3.2 GB CXI on an 8 GB host with ~2 GB free disk.
Ryubing is therefore a correctness harness, not a path to GPU init on this
machine at O0; a physical Switch executes the same code natively, and an O2 build
would substantially shrink the NRO and JIT footprint.

Still missing for D1-D4: the GPU/vblank path. `process.gpu` is deliberately not
attached because the deko3d Moon frontend (`moon_triaevum_submit_pica`,
`moon_triaevum_display_transfer`, `moon_triaevum_memory_fill`) is not implemented
yet. Without GPU interrupts/vblank, the guest eventually blocks on a GPU-related
wait; with no GPU it cannot present. That is the next concrete integration.

No Moon title screen, interaction, sound or gameplay is established by the above
milestones. Consult actual `MOON_NATIVE_BEGIN`/`MOON_RETURN`/`MOON_STOP` logs
before claiming native game execution inside the NRO.

## Sources and licenses

Separate references under `/tmp/nebby-switch-refs/`:

| Repository | Revision |
|---|---|
| GustavoHenriqueRocha/TriAevum-Switch (`deko3d`) | `80ca0c240b41e432b2c815459fd1d1aa48727aa8` |
| JohnUzoka/TriAevum-Switch (`english`) | `199f309f0a50f1d71a000c39ace1ae54d425eb26` |
| devkitPro/deko3d | `373bfd43d8b2d805fa2eb7d406dbb823032df958` |
| averne/libuam | `f8c9eef01ffe06334d530393d636d69e2b52744b` |
| centollOS/SwitchWakerHD | `136f8d12c10b740be28acc9656db4eb352244e9f` |
| coccofresco/TriAevum | `672d13f15cb336bc7651c861d23cf45924a9f936` |
| switchbrew/switch-examples | `669786898205b7beb25ff1731e72982e6d0397d3` |
| Ryubing source reference | `4d5a19d3311b0980fe91ba17dcce9033f57fd280` |
| Ryubing installed 1.3.3 source tag | `e2143d43bcb6762340d8a01f20e7b5fdf104f02f` |

Installed Flatpak commit:
`096c5ffb45b6f6781b0a9bccd171f45557300b915e8105ded258437b85cdb467`.
The current source reference is newer than that installed release; do not infer
installed loader behavior solely from the newer checkout.

See `THIRD_PARTY_NOTICES.md`. GPL components are not relicensed as MIT. Private
generated code/assets/shaders/saves/keys/firmware are outside these license grants.

## Physical chipped Switch follow-up

First run the independent probe as full application homebrew, verify graphics,
input/touch, logging and exit, and compare any emulator-only failures. Then run
the native-execution diagnostic with the validated local assets and collect its
exact first boundary. A working emulator probe does not establish physical
hardware compatibility, or a completed Pokémon Moon port. Full gameplay still
requires the native kernel/service composition, compatible Rust ABI, deko3d
frontend integration, screen/touch presentation and audio/lifecycle validation.

## GPU bring-up findings (historical; corrections below)

- deko3d device/swapchain now initialize in Ryubing. Three Ryubing-specific
  requirements were found: the donor must create a 720p (not docked 1080p)
  swapchain, `DkDeviceFlags_OriginUpperLeft|DepthMinusOneToOne` cause
  `dkSwapchainCreate` to abort, and `consoleInit()` must not be used (its
  framebuffer window conflicts with the deko swapchain).
- A controlled yellow-clear test in the generated Switch backend reached the
  screen, proving render-target -> display-transfer -> presentation works.
- Display transfers read sub-buffers inside the 3D target (VRAM offsets
  `0x1c000`/`0x30000` in the 256x512 target). A range-aware target lookup was
  added to the generated Switch backend; transfers now resolve and create
  display images instead of being rejected.
- Real PICA draws execute through the Moon frontend: 500+ accepted draws,
  1000+ transfers, 270+ presented frames in a 10-minute run, zero draw rejects.
- Frames are black at this stage because the game is still in its black intro:
  the first sampled texture (512x256 RGBA in FCRAM) is all zero, exactly as in
  the desktop capture (`draw-1.texture-0`, 524288 bytes, zero). The desktop's
  first non-black texture appears around draw 1879. Under Ryubing the guest runs
  ~2.6M cycles/s (double emulation), so reaching that point needs a long run;
  the renderer config `resolution_scale` is set to 1 to reduce GPU cost.

### Correction: black-screen cause remains unverified

The preceding conclusions overstated the evidence. A synthetic yellow clear
reached scanout, but does not validate the guest's transfer byte offsets,
tiling, draw output, or framebuffer selection. An all-zero first texture also
occurs on desktop; that does not establish that the persistent black screen is
merely slow boot. Real Moon graphics and title-screen interaction have **not**
been verified. Range lookup remains an unsafe diagnostic approximation that
discards source offsets. Accepted frontend counters include no-copy paths.

The game is already statically compiled from generated C to AArch64. Ryubing
adds Switch emulation on this x86 PC; there are not two CPU emulators for the
statically compiled path. No physical Switch performance, boot time, or FPS
has been measured; previous numerical hardware forecasts are unsupported.

Current investigation adds bounded opt-in synchronized RGBA8 GPU readbacks of
the actual source render target and transferred output. Diagnostics are
enabled by `sdmc:/switch/oot3dre/config/nebby_readback`, and write under the
ignored emulator SD log directory. These are evidence gathering, not a fix.

Concrete audit findings (not yet hardware-validated):

- The shader translator emits `-2*z-w` for GL depth, while an experimental
  device adaptation removed `DepthMinusOneToOne`. Restore the donor device
  convention and retest initialization; the older swapchain claim was
  confounded by console framebuffer ownership.
- Moon GPU memory fills were discarded despite an existing typed fill ABI.
  Forward them with mapped-VRAM normalization and queue pre-frame fills, as
  desktop does. Guest RAM fills alone cannot clear GPU depth attachments.
- For captured 256x512 RGBA8 targets, tiled row pitch is `256*8*4` bytes.
  Transfers at offsets `0x1c000` and `0x30000` begin at rows 112 and 192,
  respectively, not zero. Copying 400/320 rows then reaches row 512 exactly.
  A tested helper accepts only format/pitch-matching, aligned, bounded aliases.
  Other layouts need memory reconciliation, not a guessed image rectangle.
- Remove no-copy transfer success so NativeGpu can run its real CPU fallback.
  Separate completion IDs from accepted-transfer counts.
- Auto-advance now uses the configured keyboard A mapping (Z on this PC), not
  Return. The saved Plus mapping is `Plus`, previously tested with `equal`.
- Generated GFL2 hand overrides read `pc_input_*` snapshots, but those snapshots
  were only refreshed after `nebby_switch_moon_run` returned. Refresh them at
  each gameplay HID sample too. Hold injected A for two seconds so a slow
  guest-vblank sampler can observe it; a default 12ms X event can be missed.
- Shared native IPC diagnostic lines remained unconditional INFO even after
  the environment tracing switch was removed. Move those three lines to DEBUG.

References inspected read-only: desktop Vulkan transfer row calculation;
ScarletNX `src/3ds/gpu/{transfer.c,vk/transfer.c,vk/render.c}` (Azahar-derived
layout/reference and overlap synchronization); SwitchWakerHD deko
`surfaces.cpp` (GPU copy/readback synchronization, explicitly linear-only
writeback). General tiled guest-memory writeback is still not implemented by
this narrow aligned-image fix.

Numeric ordering of **all** desktop texture dumps also corrects the earlier
draw-1879 claim: draw 585 already has 1540 nonzero bytes out of 2048, and draw
587 has 442798/524288. Lexical filename ordering hid these captures. That
threshold is not a guarantee of matching gameplay timelines across runs.

The first diagnostic-readback baseline had an invalid deko buffer pitch:
`DkCopyBuf.rowLength` is in bytes, not pixels. Most staging bytes retained the
0xCD sentinel. Do not interpret those nonblack counts as image content.
Correct the pitch to width*4 and add L2 synchronization before trusting dumps.

### Synchronized readback evidence (2026-11-14)

Run `pokemon_moon_correctness-20261114-000226` initialized successfully with
the original donor depth/origin flags restored. This falsifies the old claim
that these flags must be removed for Ryubing initialization. Screenshot
`window-manual-firstdraw.png` shows a gray strip, not recognizable Moon art.
The gray is the actual guest fill `0x4D4D4DFF`, not a synthetic test clear.

At transfer call 120 (bottom screen), fully overwritten, checksum-verified
RGBA8 staging buffers establish an additional coordinate mismatch:

- target 256x512, 54272 nonblack pixels, FNV `e7749e38b1aa7325`;
- output 240x320, 46080 nonblack pixels, FNV `4941aecf3874d325`;
- target rows 0..319: first 240 pixels black, remaining 16 gray;
- target rows 320..511: all gray;
- the output copied 192 gray rows because the first offset fix used guest
  tiled row 192 directly as host image Y.

Desktop's Vulkan transfer code explicitly converts these coordinate systems:
`hostY = hostHeight - sourceRowOffset - copiedHeight`. For Moon the top
`512-112-400` and bottom `512-192-320` both select host row zero. Add this
conversion with overflow/bounds tests; do not confuse physical byte-row
offsets with host render-image coordinates. Test the resulting build next.

### First genuine Moon graphics verified in Ryubing OpenGL

`pokemon_moon_correctness-20261114-000226/window-manual-late.png` visibly
shows the real German Continue/save menu: “Weiter”, trainer “Lilo”,
“Mount Lanakila”, Pokédex/play-time labels and the menu artwork. This is
neither a diagnostic clear nor inferred from counters. It proves the save
profile is recognized. This build still uses the wrong host Y crop and has a
gray strip / clipped right-side content; do not ship it as fully correct.

Before intentionally stopping that owned emulator instance, the final
heartbeat recorded 3,187,680,471 cycles, 12,823 frontend accepted draws, 654
accepted transfers, 327 frontend frames, zero frontend rejects. These are
not substitutes for backend-issued draw counts. No service-dispatch error,
GPU rejection, or Rust panic was found in that run's collected runtime log.
Exit 137 reflects the explicit local Flatpak kill, not a spontaneous crash.

The next tested artifact is `build/switch/pokemon_moon_correctness_v3.nro`,
SHA-256 `cb1bf08e4b293f79a4f754233915964d0db004b5fa7d074c137dc801a7a3bc64`.
It includes the tested opposite-row conversion, first-valid/both-screen
readbacks, actual backend shader/issued-draw counter logging, functional fills,
game input refresh, real missing-source CPU fallback, and reduced diagnostic
verbosity. A new OpenGL run with configured-A injection is active. Full menu
framing and successful save-load interaction remain to be verified.

Regression results: host Rust runtime 159 passed / 5 ignored / 0 failed;
Switch Python tooling 13 passed; pure C++ transfer/draw boundary and new
tile-row/host-Y alias tests passed; final AArch64 link has no undefined symbols.

### Pokemon Moon name/icon (metadata only; no new launch)

User requested the app title **Pokemon Moon** and the Downloads cover image.
The actual local file is `~/Downloads/images.jpeg` (not `.jpg`). It was
normalized to a 45,512-byte 256x256 RGB JPEG and embedded with matching NACP
title metadata. All 16 NACP language title slots are verified. Canonical icon,
control template and future-forwarder manifest are in ignored
`build/switch/branding/pokemon_moon/`; see `platform/switch/FORWARDER.md`.

New output: `build/switch/Pokemon_Moon.nro`, SHA-256
`68f46355d54ffb7a9aedc75394079c9b50c52811a85f32547d68b8f0c3972275`.
Also staged at `~/Nebby-Switch/Pokemon_Moon/Pokemon_Moon.nro` for manual launch.
The entire executable prefix is byte-identical to correctness_v3; only appended
NRO presentation assets changed. Old baselines remain untouched. No emulator
was launched, no 3D test performed, and no NSP built or claimed verified.
Future integrated builds now use the same title/icon preparation by default.

### Physical Switch SD deployment (copy verified)

Detected mounted `/dev/mmcblk0p1`, FAT32 label `SWITCH SD`, with an existing
Atmosphere installation and about 24 GiB free. Do not modify the emuMMC
partition, firmware, bootloader, or Atmosphere configuration.

Staging the branded, otherwise unchanged correctness_v3 NRO as
`/switch/Pokemon_Moon/Pokemon_Moon.nro`, plus its hardcoded runtime dependencies:
`/switch/nebby/pokemon_moon/{game.cxi,profile.json,save/}` and
`/switch/oot3dre/shadercache/deko3d.pack`. Logs directories are created.
The isolated test save is copied, never moved or passed through to originals.
Guest resolution stays 1x; optional widescreen is explicitly disabled, no
Nebby mods enabled, and the GPU readback diagnostic flag is not copied.
The CXI is 3,202,183,168 bytes, below FAT32's per-file limit. Copying uses
temporary names, fsync, SHA-256 verification and refuses existing destinations.
Verification results will be recorded in ignored
`build/switch/logs/physical-sd-staging.json`. No game or app is launched.

Completed: all nine NRO/data/profile/shader/save files matched their source
SHA-256 checksums, configuration writes were fsynced, and filesystem writes
were synced. The first copy wrapper timed out at two minutes; its remaining
writer was handled before a no-timeout resume verified the partial CXI and
completed staging. Atmosphere and the emuMMC partition remain unchanged.
Physical execution and 3D gameplay are still awaiting the user's test.

### Physical language-selection stall and hardware diagnostic v1

The user's physical test reaches language selection without showing choices.
Read-only FTP evidence was saved under
`build/switch/logs/hardware-ftp-20261114-121332/`. The save, format, console
identity and secure-value bytes still match the staged checksums. Runtime logs
show successful opens and secure-value lookup, followed by `LangSelect` loading
and ongoing execution/render submissions. This does not establish save
acceptance, correct rendering, or working controller input. No input transition
records appeared in those runs. An issued-draw checkpoint had no shader misses;
this does not exclude other rendering faults.

Separate read-only Atmosphere reports under
`build/switch/logs/atmosphere-ftp-20261114-122022/` include hbl/ftpd-classic
memory faults and bsdsocket user-break reports. They do not prove a core
Atmosphere defect. No system modules/configuration were changed.

On user request, build a separately named
`build/switch/Pokemon_Moon_HardwareDiag_v1.nro`, retaining Moon branding and the
existing O2-generated-code archive. It unifies live pad sampling, fixes the log
formatter's would-have-written length handling, and adds bounded, explicitly
enabled input/save-read/CFG/module-context diagnostics and synchronized images.
See `platform/switch/runtime/HARDWARE_DIAGNOSTICS.md` for limits and the manual
test. It does not force save validity or bypass language selection. Build/test
evidence is in `build/switch/logs/hardware-diagnostic-v1-build/`.

No new game/app launch or FTP write is authorized by the earlier read-only FTP
inspection. Keep this artifact local for manual deployment; do not claim the
hardware stall fixed without another physical test.

Built and structurally validated diagnostic v1: 157,495,808 bytes, SHA-256
`6a413d9f9b159cfdb31d120c58474f8f90c197eb67eb86084f28bd8d4de14026`.
A checksum-verified manual copy and README are at
`~/Nebby-Switch/Pokemon_Moon_HardwareDiag_v1/`. The original branded NRO and
correctness_v3 checksums still match their baselines. Host regressions: 159 Rust
passed / 5 ignored, 17 Python tooling tests passed, one compiled input-bridge
test passed, C++ boundary/draw/alias checks passed, final AArch64 link and NRO
format validation passed. Diagnostic markers were checked in the linked NRO.
No hardware run or deployment of this new NRO has occurred.

The user subsequently authorized FTP upload of diagnostic v1. Deploy only to
the separate `/switch/Pokemon_Moon_HardwareDiag_v1/` directory at the supplied
FTP endpoint, preserving the original app, save and system configuration.
Upload under a temporary filename and read back for SHA-256 verification before
publishing the launchable NRO name. Record the completed transfer in
`build/switch/logs/hardware-diagnostic-v1-build/ftp-deployment.json`.
This authorization does not include launching an app or changing Atmosphere.

FTP deployment completed: the 157,495,808-byte diagnostic NRO was read back
in full and matched SHA-256
`6a413d9f9b159cfdb31d120c58474f8f90c197eb67eb86084f28bd8d4de14026`
before renaming the newly uploaded temporary file to its final NRO name.
README and SHA256SUMS were also uploaded and readback-verified. No original app,
save or Atmosphere file was changed, and no application was launched.

### Diagnostic v1 physical run review

Read-only evidence: `build/switch/logs/hardware-diag-review-20261114-124025/`.
The user launched both similarly branded entries. The appended runtime log
contains the hardware-v1 marker and capture directory, proving diagnostic v1
ran. Its initial input sample reports connected Joy-Con dual style, no buttons
held. No later button transitions were recorded in the captured run; this does
not establish an input failure without knowing when buttons were pressed.

All 38 logged main-save reads (432,462 returned bytes) match the corresponding
reference-save slices; no diagnostic save-read errors appear. The run still
loads LangSelect. Twelve synchronized image dumps (six target/output pairs)
were downloaded and their sizes, pitches, statistics and hashes validated.
At calls 120/121 they show the beach and a German bottom-screen error:
"Die Zusatzdaten auf deiner SD Card sind fehlerhaft. Drücke den A-Knopf, um sie
zurückzusetzen." This explicitly concerns extdata, not main savedata. Locally
rotated/mirrored images named `*-readable.png` were made for inspecting the text;
this offline presentation adjustment is not a claim about physical scanout.

An SD staging omission is now confirmed: hardware extdata title directory
`save/extdata/0000000000001648/` contains only `.format`, whereas the PC source
also has empty directories `btvideo`, `dummy1`, `dummy2`, `dummy3`, `reg`.
Missing directory structure is a concrete candidate for the game's extdata
error. Restore structure or trace the extdata validation with separate write
authorization; do not delete/reset the main save or force save-valid replies.
No fix has yet been deployed or verified for this error.

The new Atmosphere report `01767313339_010000000000100d.log` identifies a Data
Abort at `ftpd + 0xdfb14`, build ID matching the installed `ftpd.nro`. Installed
FTPD/Classic SHA-256 hashes differ from the official release's rebuilt NROs.
Official mtheall v3.2.1 assets were rebuilt November 19, 2025, explicitly for
21.0.0. That note does not establish verified support for firmware 23.x.
The pack manifest advertises support up to 23.0.1, not the running firmware.
Actual system version is not established by these FTP files/crash reports.
Web sources also document Sphaira's built-in FTP via its Network menu, an
alternative without adding a sysmodule. No FTP application was installed or
replaced during this review, and no remote files were changed.

### Authorized extdata directory repair

The user authorized repair while FTP remained connected. In
`build/switch/logs/extdata-structure-repair-20261114-124355/`, preserve the
before-state files, directory listings and `repair-manifest.json`. Confirmed
the reference contains only `.format` and five empty directories, and the
hardware `.format` exactly matches it. Created only missing `btvideo`, `dummy1`,
`dummy2`, `dummy3`, `reg` under the isolated Moon extdata title directory.
Verified all are empty and the resulting directory structure matches the PC.
Main save (441,856 bytes), extdata metadata, console identity and secure value
were read back before/after and remain SHA-256 identical. No existing remote
file was overwritten, reset or deleted. No app was launched or FTP/system
configuration changed. Physical retest is required to establish whether the
game now accepts its extdata and advances beyond the displayed error.

### Physical test after extdata repair: field loads, dark 3D and severe lag

The user reports reaching 3D with a barely visible player outline and severe
lag, then enables Sphaira FTP. Read-only collection succeeded on port 5000
(banner `220 Service ready for new user.`). Evidence is under
`build/switch/logs/hardware-3d-review-20261114-125229/`.

Latest diagnostic run loads MovieLib, TitleMenu, then FieldRo (frontend frame
255), FieldMenu (285) and FieldGimmickPokecen (294), rather than LangSelect.
Real A press/release transitions are recorded by raw libnx and the CTR/generated
bridge with matching bit 0. Thus the earlier absent-input suspicion is not
supported for this run. Guest execution continues to 3.426 billion cycles,
403 frontend frames and 15,438 accepted frontend draws; these are not FPS or
proof of correct gameplay graphics. Repeated `nwm::UDS` request 001b0302 replies
with c9411002 occur in the field; no evidence yet ties this to black rendering.

Sixteen image dumps were downloaded and byte/pitch/checksum validated, but
the last pair is transfer 480/481 (frame ~240), BEFORE FieldRo at frame 255.
Those black transition captures do not diagnose the user's dark gameplay.
At frame 305, backend counters show 7,603 issued draws, zero skipped draws or
shader misses and zero resource/stream failures; late field draws after that
checkpoint lack sampled backend state. Do not blame missing shaders solely
from the symptom, or treat earlier zero misses as excluding later faults.

Two important next diagnostic changes: capture after FieldRo/field draws begin
(including active offscreen colour targets, not only the scanout source), and
measure host CPU/GPU/frame timings. The generated C archive is O2, but the Rust
runtime builder uses the unoptimized dev profile; optimizing that is a concrete
performance avenue, not a measured explanation of all lag. Readback stalls,
frequent flushed logging, texture/lighting state and GPU/guest target coherence
must be separated by measurements. No new NRO or remote file change occurred
during this read-only collection; no application was launched.

### Performance v1 work (user-requested 30 FPS target)

The user will supply images and requests CPU/GPU timing plus optimized Rust.
Build a separate `Pokemon_Moon_Performance_v1.nro` using the unchanged O2 game
archive and Rust release O3/thin-LTO/one-codegen-unit (including dependencies and
build-std), retaining overflow and bounds checks. Preserve the existing NROs
and O0/O2 archives; baseline checksums and the old GSP service archive are under
`build/switch/logs/performance-v1-build/`.

A concrete hot-path cost was found: `NebbyTriggerTrace("submit",...)` performed
an SD fopen/write/fclose for each successful GPU command submission. Performance
mode suppresses only those success traces (explicit opt-in restores them),
while retaining trigger failure-stage diagnostics. GPU image readbacks are
disabled, generated input callback spam is disabled without changing actual
input polling, and runtime logging is buffered. One repeated expected UDS error
warning is coalesced without changing its guest reply. No clocks, guest timing,
resolution, draw semantics, validation or save files are changed.

Two-second wall-time reports attribute AOT execution, IPC (including GPU/FS
work and blocking), kernel, vblank/HID, audio, scheduler and pacer sleep. FPS is
frontend presentation-count delta / actual host seconds. GPU reporting reuses
the donor's asynchronous timestamp/fence/acquire/present/submit accounting;
no additional waits or readbacks are introduced. GPU timeline durations are not
utilization and may include CPU command starvation; CPU/GPU frame denominators
can differ across window boundaries with frames in flight. Details and manual
testing guidance: `platform/switch/runtime/PERFORMANCE.md`.

The goal is 30 FPS, not a verified result or guarantee. Dark gameplay rendering
is still unresolved. Do not claim a performance or graphics improvement before
another physical test. Do not automatically launch or restart games.

Performance v1 built successfully: 155,968,000 bytes, SHA-256
`2b0fa3fd11dca4d12121ec8661fff10aced0920184513f1f3fb3dd40e5ac60df`.
The actual Cargo log confirms `Finished release profile [optimized]`, and the
final link uses `release/libnebby_switch_moon.a` with the O2 generated archive.
NRO/ELF format checks and linked timing-marker checks passed. Tests: 159 host
Rust passed / 5 ignored, 20 Python tooling tests passed, three timer tests
passed, and the compiled input test passed in both normal and performance
configurations. C++ boundary/draw/alias tests and final AArch64 link passed.
All recorded original-NRO and O0/O2 game-archive checksums remain unchanged.
Deploy the new build only after readback checksum verification, then disable
the previous diagnostic launcher entry as a preserved `.nro.disabled` fallback.

Deployment completed through Sphaira FTP: the full performance NRO, README and
SHA256SUMS were uploaded to `/switch/Pokemon_Moon_Performance_v1/` and read back
with matching checksums. Only after verification, renamed the prior diagnostic
NRO to `.nro.disabled`, preserving it as a fallback and leaving one active Moon
entry. `ftp-deployment.json` and `manifest.json` record the transfer and source
hashes. Final performance ELF has zero undefined symbols; the icon is identical
to diagnostic v1 and all 16 NACP titles remain Pokemon Moon. No save, extdata,
Atmosphere or clock configuration was changed. No app was launched. Physical
performance and dark-3D rendering remain unverified for this new build.

### Performance v1 physical measurement and Album screenshot

User reports better subjective speed, continuing dark rendering and needing to
mash A. Read-only FTP evidence:
`build/switch/logs/performance-v1-review-20261114-131132/`. Downloaded only the
latest requested Album screenshot from the emuMMC Album path; local
`user-album-latest.jpg` visibly shows a dark Pokemon Center-like interior,
some textured floor surfaces and a nearly black player silhouette. This is
not a fully missing scene and is not fixed by the performance work.

The latest performance run has 70 timing windows. Before FieldRo, frontend
presentation rate mostly ~12 FPS with ~94% of window time in IPC. Initial
field/loading intervals briefly reach ~26 FPS; they are not sustained gameplay.
The last eight field windows cover 16.142437 host seconds / 99 frontend frames:
6.1329 FPS weighted average, 5.365–6.494 FPS individual windows, 85.59% of wall
time in IPC dispatch. GPU timeline busy duration is ~2.5 ms per backend frame,
with very small fence/acquire/present CPU waits in those steady field windows.
This identifies a service/graphics-dispatch host bottleneck, not evidence that
the GPU shader execution time alone is limiting the field to ~6 FPS.

Input transitions reach libnx -> CTR/GFL2 bridge. Static inspection finds a
press-edge lifetime hazard: `phases()` replaces PRESSED/RELEASED each virtual
vblank sample, while generated GFL2 getters may query at a later logical update.
A missed edge while HELD remains set is consistent with mashing; it is not yet
a proven per-press hardware trace. Avoid blindly turning held A into repeated
presses or clearing an edge on the first getter (multiple consumers need a
consistent logical-frame snapshot). Also account for slower-than-wall-time HID
polling under heavy synchronous IPC. An actual game-update boundary/edge queue
is needed for a correct fix, with multi-consumer and short-tap regression tests.

This run ends in `MOON_DEKO_SUBMIT_EXCEPTION std::bad_alloc`, then a native PICA
command-list rejection at 17cc0300, size 0x6060, GSP trigger failure stage6, and
runtime result 3. This is not a demonstrated shader-miss stop or normal exit.
The CPU texture-snapshot cache inspected in the shared submission queue has no
normal eviction in this path (unlike the separate 64 MiB GPU texture budget),
which is a concrete memory-pressure candidate, not a proven allocation site.
Next profiling should split dispatch into command parsing, snapshot capture,
shader/plan work and backend submission and measure CPU cache bytes/heap use.
No new NRO, save or configuration change was made during this inspection.
