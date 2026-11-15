# v34: fence-owned resource quarantine experiment

### One-frame result — invalid ownership test, 2026-11-15

User reports unchanged darkness. Retrieved runtime confirms quarantine enabled
with frames=1, but backend has **no ARM/BEGIN/FRAME/END markers** through the
collected run (runtime GPU timing reaches host frame 1003). The v29-specific
vertex-state key did not trigger protection. Do not record this as a negative
quarantine result or eliminate lifetime faults. Current outline state keys
differ too (`60db53680ed914ad` versus v29's `e66bd36e0e08f43e`); this does not
identify the missing world key or prove a shader fault.

Evidence: `build/switch/logs/rendering-v34-resource-quarantine/quarantine-1f-review-20261115-121720/`.
Both conversion caches ON, probes/tracing OFF, 69 stages, correct culling,
2x target allocations. No collected quarantine-abort, fence-timeout/slot-unsafe,
explicit missing-stage or deko3d validation messages. Multiple host depth
allocations still share guest depth start `18300000`.

v35 replaces the brittle exact state key with a host-tested structural selector
and extends observation to a bounded 120 frames. The ownership mechanism is
otherwise unchanged. See `RENDERING_V35.md`. v34 binaries remain preserved.

### Current activation — one-frame quarantine, 2026-11-15

User reports v34 Control has the same black-screen issue. Collected control
logs confirm quarantine OFF, both conversion caches ON, probes/deep trace OFF,
69 precompiled stages and correct effective culling. No slot-unsafe, explicit
missing-stage or deko3d debug messages appeared in the extracted control logs.

At the user's request the next candidate, `v34_Quarantine_1f`, was uploaded,
readback-verified and activated. Control is preserved as `.nro.disabled`.
Pack/settings are unchanged; the quarantine override file is absent, allowing
this candidate's ON default. No app was launched. Physical result and ARM/
BEGIN/completion markers are pending. One protected frame may not be visible
to the observer, so an unchanged appearance alone is not a valid negative test.

Active: `/switch/Pokemon_Moon_Rendering_v34_Quarantine_1f/Pokemon_Moon_Rendering_v34_Quarantine_1f.nro`
— 156045824 bytes, SHA-256
`1d1844f9f46da2f82fb9af1d0fd46b06a4fec7ee26e2da0bea444cf1379b8ce7`.
Control run logs and pretest offsets:
`build/switch/logs/rendering-v34-resource-quarantine/quarantine-1f-deployment-20261115-121239/`.

**Not a confirmed graphics fix. Not installed or run on a Switch.** No FTP
connection, app launch or controller input was performed for this work.

### Subsequent authorized control deployment — 2026-11-15

At the user's request to try the first listed NRO, v34 Control was uploaded,
readback-hash verified and activated. v33 was preserved as `.nro.disabled`;
v29 was not touched. Pack/settings were checked unchanged and the quarantine
override file was absent (control default OFF). No application was launched.
Physical control result is pending. The not-installed/access-limit statements
elsewhere describe the earlier implementation session, not this later deployment.

Active: `/switch/Pokemon_Moon_Rendering_v34_Control/Pokemon_Moon_Rendering_v34_Control.nro`
— 156045824 bytes, SHA-256
`8458d519fc6f5192d8a6b278394bb56cc4f994f4532d51f6de0047747bd6a03a`.
Deployment evidence and pretest log offsets:
`build/switch/logs/rendering-v34-resource-quarantine/control-deployment-20261115-120934/`.

## Actual ownership audit

Pinned donor: TriAevum `80ca0c240b41e432b2c815459fd1d1aa48727aa8`.
All changes are Nebby-side generated adaptations; donor remains untouched.
Paths below are under `runtime/three_ds_recomp/src/fast/backends/` unless
otherwise noted.

| Resource | Allocation/update/use/free chain | Established ownership / gap |
|---|---|---|
| Global image table | `PicaResources::Init` allocates one CPU-uncached/GPU-cached block; `CreateImage`/`AllocateImageSlot` allocate IDs; texture upload or `WriteImageDescriptor` writes bytes; `BeginFrame` binds the table; draw commands bind handles; `Destroy`/`FreeImageSlot` return IDs | Global table, not per-slot. Existing slots can be written in place. No explicit per-generation last-use fence on a descriptor; callers provide lifetime discipline. Actual harmful overwrite not demonstrated. |
| Sampler table | `SamplerSlot` deduplicates state, appends a new initialized slot, then caches it; shutdown clears cache | No ordinary sampler overwrite/recycling found. Existing entries immutable. Whole block lives until shutdown. |
| Native textures/LUTs | `TextureHandle`/`LightingLutHandle` cache by contents/key; new generation gets new image memory and slot; `UploadLevel` copies from device stream; `Prepare` records handles; `Evict` -> `Destroy` frees memory and slot | `LastUsedFrame` is the **device GPU-frame serial**, not an unrelated guest timer. `EnsureFrame` waits before resource `BeginFrame`/eviction. Minimum idle 2 matches 2 slots if every wait succeeds and use is tracked. Not intrinsically proof of an early-free defect. |
| Vertex/index/uniform uploads | `Prepare` copies borrowed CPU spans into `Device::Stream`; uniform reuse requires same `mFrame` and exact bytes; `Stream` allocates disjoint ranges in slot blocks | Synchronous frontend drain; borrowed spans are not held by a new worker. Slot blocks persist until Device shutdown. Arena cursors reset in `Device::BeginFrame` after that slot's fence. No ordinary overwrite found in the audited path. |
| Commands | `Device::BeginFrame` selects slot and feeds command slices; overflow blocks retained per slot; `EndFrame` records signal, submits, marks fenced | Same slot fence protects command arenas, **except donor timed-out waits still fell through to reset**. v34 makes failure fail closed. |
| Shader code/constants | `ShaderStore::Load` appends to persistent code block; constant/fallback memory created in resource init | No ordinary code-slot overwrite/eviction found. Shutdown already waits idle. Not cloned by this experiment. |
| Targets | `PicaTargets::Get` allocates a color+Z24S8 block for each full key, initializes map-owned image/view metadata; persists until reset/shutdown | Reset already submits open work and waits idle. Different color keys can create independent depth images for the same guest depth start. Actual divergent depth contents not established. |
| Display images | `GetDisplay` replaces allocation on extent change, retires old block/slot at current serial; `BeginFrame` frees retired items after 2 frames | Intended to follow same device-slot completion invariant. Quarantine additionally holds actual requested frees to completion tokens. |
| UI texture/staging | `UploadUiTexture` stages in independent memory; size changes retire previous image; staging and resized image held in `mUiRetired`; `CollectUiRetired` frees after 2 frames | UI writes/copies use render queue; same-size pixel updates are ordered GPU copies, not CPU writes into GPU image memory. Quarantine covers actual free requests and descriptors. |
| GPU alias snapshots | Nebby `nebby_depth_alias_impl.h` allocates bounded persistent images; updates are GPU commands; special depth descriptors use `Device::Stream`; free on reset/shutdown | No large image clones added. Alias descriptors/backing blocks now route through quarantine retirement when protection applies. |

### Definite safety defect, NOT established cause of darkness

`Device::BeginFrame` previously attempted the same slot fence five times, each
with a two-second timeout, then cleared `slot.Fenced` and reset command/stream
cursors even if every wait failed. v34 throws before any reset unless a wait
actually succeeded. The existing C ABI returns a backend error; repeated calls
cannot bypass the fence. This fix applies to the control as well.

Collected v29/v31/v32 backend logs contain **no matching fence-timeout/queue-error
messages**. Therefore this defect is not evidence that timeout reuse caused
those runs' darkness.

### Newly extracted depth-alias evidence

`build/switch/logs/rendering-v34-resource-quarantine/existing-evidence-audit.json`
contains the exact preserved log lines. Failing v31 **and** v32 created:

```
native 256x512, color 18000000, depth 18300000 -> host 512x1024
native 128x128, color 18180000, depth 18300000 -> host 256x256
native 256x512, color 18100000, depth 18300000 -> host 512x1024
```

Donor `Get` allocates a distinct host depth image for each of these different
target keys. Thus multiple independent host depth images sharing a guest start
address are **observed**, not merely hypothetical. The known world D24S8 range
is `[0x18300000,0x18380000)`; a same-format 128x128 view would cover its first
0x10000 bytes. Creation lines do not record guest format or read/write order
for the smaller target, so compatibility/coherence is NOT proved.

v29's collected backend reports only the first target, and its 13,984 deep-draw
records expose only that world target/depth key. Different temporal coverage
or gameplay paths could explain this difference. **Do not call it the cause**
without an ordering/contents comparison. Do not blindly share a 128x128 host
image with the incompatible 256x512 allocation. No canonical-depth patch is
enabled in v34; isolate the ownership experiment first.

## Quarantine implementation

- New mode `MOON_GPU_RESOURCE_QUARANTINE`, strict literal `1` only.
- Build flag `--gpu-resource-quarantine` sets its default; optional SD file
  `sdmc:/switch/nebby/MOON_GPU_RESOURCE_QUARANTINE` overrides with exact 0/1,
  using the same startup mechanism as culling/outlines. No file is created.
- `--gpu-resource-quarantine-frames 1..120` selects sequence length, default 1.
- Selector: guest **state key** `423be6509314245c`, depth testing enabled,
  color `18000000`, depth `18300000`, native 256x512. This key is passed through
  from Moon's resolved draw packet, **not** confused with a GLSL text-pack hash.
  It appears in the preserved v29 world trace starting at frame 309/submission
  1755. No elapsed-time menu capture budget is used.
- Match arms the **next whole device frame**, not the middle of the matched
  frame. It is a known world signature, not a proof of exact scene/save state.
  A missing ARM/BEGIN marker means the experiment did not engage.
- Before ordinary PICA/UI/scanout draw binding, copy both complete descriptor
  tables into existing frame-owned stream storage if table bytes changed.
  Rebind immutable snapshot addresses. No table ranges or handle IDs change.
  Earlier snapshots cannot be overwritten. Rebinding an unchanged snapshot
  adds no new dependency; new CPU writes use the existing upload-invalidation
  path. Special depth-alias tables were already stream-owned.
- All actual PICA texture/LUT, target/display, UI/staging and alias memory frees
  and image-slot returns pass through one retirement queue while protected or
  while the selected generation is draining. Requests conservatively belong
  to the current recording token; no freed ID is returned early.
- A token names a slot generation. EndFrame marks it submitted **after** the
  existing signal/submit. BeginFrame captures that slot's token before waiting
  and completes that exact generation only after successful wait. Stale token,
  unsubmitted token and wrong-slot reuse are rejected. A single ordered render
  queue lets completion of N establish completion of earlier submitted work.
- No independent texture clones, async workers, per-draw submits, new fences,
  global idle waits, sleeps, readbacks or diagnostic image writes.
- Existing reset/shutdown idle waits are unchanged; their completion drains
  retained allocations before the resource owner is destroyed.

### Bounds and failure behavior

Snapshot copies: at most 32 MiB per protected frame. Existing slot stream
blocks remain reusable at their high-water mark; at most about 64 MiB of
additional snapshot payload across two slots, plus block rounding and existing
geometry/upload storage. Retired allocations: soft 256 MiB/8192 entries, counted
by actual `dkMemBlockGetSize`, with fixed retirement metadata and eviction-batch
headroom (16384 total entries). No new GPU allocation is made to retire a block.

Budget/coverage failure latches `MOON_QUARANTINE_ABORT`, records token/completion,
bytes/entries and descriptor counters, and refuses further rendering at the
C ABI. It does NOT silently release in-flight resources or revert to an
unprotected draw. Shutdown's existing wait permits cleanup. An emergency hard
metadata overflow fails the process rather than freeing unsafe allocations;
it must not be interpreted as a valid graphics result.

Bounded ARM/BEGIN/FRAME/END counters are normal buffered backend log lines,
not a deep trace or per-draw SD flush. No success result should be inferred if
END/drain is absent or an abort/slot-unsafe message occurs.

## Candidates and comparisons

Local only, under `build/switch/`:

- `Pokemon_Moon_Rendering_v34_Control.nro`: quarantine off.
- `Pokemon_Moon_Rendering_v34_Quarantine_1f.nro`: requested one complete frame.
- `Pokemon_Moon_Rendering_v34_Quarantine_120f.nro`: same protection over a
  bounded observable 120-frame sequence; not the permanent rendering mode.

All use the same rebuilt renderer/frontend, generated O2 archive, Rust release,
debug deko3d validation library, both conversion caches ON, heavy probes/deep
trace/GPU capture OFF, v33's existing visibility changes, strict culling fix,
exact outline classifier and unchanged cumulative 69-stage pack. 2x/720p and
device coordinate flags are retained. File/environment overrides still take
precedence: verify CONFIG plus ARM/BEGIN before interpreting a comparison.

Build command (common prefix):

```
python3 tools/switch/build_switch_runtime.py --archive librecomp_moon_switch_o2.a \
  --performance --rust-profile release --deko-validation --output <candidate>.nro
```

Add `--gpu-resource-quarantine` for 1f; add that plus
`--gpu-resource-quarantine-frames 120` for 120f. Run `build_pica.sh` first.
Artifact hashes, source hashes, controls and link validation are recorded in
`build/switch/logs/rendering-v34-resource-quarantine/`.

## Verification and interpretation

- Python Switch tooling tests, existing boundary/draw/cache/alias/outline/
  parser-history host tests, and real AArch64 renderer/smoke/NRO links.
- Real `gpu_quarantine.cpp` compiled against a mocked deko3d API, not just a
  second handwritten lifetime model. Tests cover stable descriptor bytes,
  images/target/staging+ID retention, two live slots, correct completion,
  stale generation rejection, failed/missing submission, failed wait, 10,000
  token generations, a 120-frame churn/drain, mode 0, and budget-stop cleanup.
- AddressSanitizer/UndefinedBehaviorSanitizer cover all four quarantine
  scenarios and the exact-byte cache test. No hardware GPU execution claimed.

The control must reproduce the bad scene before interpreting a positive
quarantine comparison. One frame may be visually imperceptible; 120f exists
for observation, not to replace exact evidence. Improvement would support the
ownership family but also changes descriptor placement/upload work, so it is
not proof of a specific early free. Next isolate one resource class, then
implement only the demonstrated permanent fix. A negative result is meaningful
only if the intended scene was inside the protected interval with no failure.

**Blocker:** no physical v34 rendering evidence is available. The user stated
they will not reconnect FTP; no attempt was made. Cannot determine outcome A/B/C
or claim a permanent darkness repair from host tests. Preserve v29 good GPU
image and all old NROs/evidence; no files on the Switch were changed.
