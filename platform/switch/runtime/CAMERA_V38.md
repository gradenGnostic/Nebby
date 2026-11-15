# v38: modern camera + accepted native audio/renderer

## Status

### FTP deployment completed

User authorized upload; v38 is now active at
`/switch/Pokemon_Moon_Camera_v38/Pokemon_Moon_Camera_v38.nro`.
Uploaded through inactive staging and full-file SHA-256 readback verified both
before and after activation. Accepted v37 remains intact at its original path
with `.nro.disabled` suffix; its full readback hash matches the accepted build.
The shared 69-stage pack was verified unchanged before/after. No game launched;
physical modern-camera/Joy-Con confirmation remains pending. Deployment evidence:
`build/switch/logs/camera-v38/ftp-deployment.json`. Earlier ready/not-uploaded
statements below describe the predeployment state.

Built locally; ready for FTP. **Not uploaded or launched.** User requested a
ready-to-upload NRO, not automatic deployment. Actual camera controls, comfort,
collision and room rendering still require physical Joy-Con testing.

- NRO: `build/switch/Pokemon_Moon_Camera_v38.nro`
- Size: 156074496 bytes.
- SHA-256: `a9fb5c9ca59993867e0056abfd794e3416b8dc5e3087235cf5facc3f4d3f24d1`.
- Existing installed/accepted v37 remains active and unchanged.
- Both v36 and v37 are preserved privately with verified archives.
- Accepted 69-stage pack stays unchanged; do not install the local 72-stage pack
  as part of this camera experiment.

## Joy-Con controls

| Input | Action |
| --- | --- |
| Left stick | Normal walking, using existing camera-relative adapter behavior |
| Right stick | Orbit camera horizontally and vertically |
| Right stick click (R3) | Recenter behind the player |
| Game action buttons / D-pad / shoulders | Existing game bindings unchanged |

Uses the same real libnx PadState as normal controls: handheld attached
Joy-Cons, a detached paired Joy-Con set, or a Pro Controller. No controller
injection, mouse emulation or guessed 3DS C-stick address. A lone sideways
Joy-Con lacks two sticks and is not the supported two-stick camera layout.
Raw right-stick coordinates are normalized/clamped; the existing mod applies
its radial 15% deadzone. R3 uses rising-edge recentering and HID-history recovery
for short clicks during synchronous graphics work. Host monotonic seconds drive
the existing adapter's frame-rate-independent orbit. Left-stick axes and guest
button bit mapping are untouched; R3 is not also sent as a game action.

## Exact integration

Compiles the existing, unmodified Moon EUR v1.0 adapter
`mods/modern-camera/adapters/moon/camera_probe.c` and the shared
`mods/modern-camera/core/modern_camera.c` into the Switch composition.
Nine GNU linker wrappers route generated ABI dispatcher entries (including
continuations) into that adapter, whose `__real_*` calls retain original bodies.
No guest code patching, guest archive rebuild or renderer-matrix replacement.
Final ELF table bytes are independently checked to prove the wrappers really
own dispatch, not merely that unused symbols linked successfully.

Configuration enables follow/orbit, camera-relative movement and the existing
retail scene-collision edge-ray path. Defaults retain distance 600, smoothing
0.08 s, unmodified retail FOV, no axis inversion and stick angular speed 2 rad/s.
No zoom shortcut is invented. Adapter ownership checks restrict writes to the
recognized FieldRo area free-roam controller, with no active player events,
actions or camera animation. Unknown/scripted ownership retains retail camera.
Cutscenes, menus and battles are not a free-camera feature.

Collision uses bounded retail rays with isolated guest registers/VFP and a
checked/restored guest scratch stack. It is not a full swept sphere. Unknown
collision or an orbit collapsed within 100 units of the player retains retail
view. Indoor cutaway geometry can remain missing at unusual angles; camera
collision cannot create walls the original game never provided. Preserve the
accepted renderer rather than hiding this limitation with rendering changes.

## Build and checks

```
python3 tools/switch/build_switch_runtime.py --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Camera_v38.nro --performance --rust-profile release \
  --deko-validation --canonical-moon-depth --audio --modern-camera
```

The guest O2 archive, PICA/frontend/ImGui/native service libraries, canonical
depth, strict culling fix, sound queue, pack and 2x/720p settings are unchanged.
No GPU capture, quarantine, global idle wait or renderer rebuild introduced.
Build refuses to overwrite accepted v36 or v37 output paths.

Evidence: `build/switch/logs/camera-v38/`:

- All Switch Python tests, including actual input.c compiled against a mock HID
  device: **53 tests passed** across the suite, including
  handheld and detached-pair modes: separate stick routing, preserved
  left movement/game buttons, R3 and recovered short-click edges.
- Actual Moon adapter host execution tests: live LookAt changes on orbit/pitch,
  recenter from player quaternion, protected ownership, continuations/unmapped
  vectors and collision register/stack isolation; ASan/UBSan.
- AArch64/NRO validation, zero unresolved symbols and all nine wrapper routes
  verified against final dispatcher entry-table bytes.
- Hash comparison against accepted v37 freeze: no accepted binary, renderer,
  native-service, guest archive or shader-pack bytes changed.

These are not a substitute for physical confirmation. Test in the Poké Center:
right-stick orbit, vertical orbit, R3 recenter, walking after orbit; enter/exit
dialogue and confirm retail camera ownership resumes safely. No outdoor trip
is required. Check sound continues and no darkness regression. Do not call v38
accepted until the user reports the result.
