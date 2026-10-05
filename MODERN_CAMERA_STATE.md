# Modern Camera — fixed-follow prototype verified

- Nebby baseline 1b7bb64; native runtime baseline 41539af; decomp 3d8bfef.
- Generic fixed-follow core and experimental semantic Moon adapter work.
  No renderer writes. Full context safety/input/collision/UI remain pending.
- Added `mods/modern-camera/adapters/moon/camera_probe.c`: read-only checked
  guest-span probe of BaseCamera SetPosition 0040D03C / LookAt 0040D2F8.
- Native `moon-native/build.rs` optionally links probe when
  NEBBY_MODERN_CAMERA_ROOT names the mod directory. No generated C edited.
- Compile with NEBBY_MODERN_CAMERA_ROOT=<nebby>/mods/modern-camera,
  CARGO_TARGET_DIR=<moon>/static-recomp-work/native-renderer/moon-target:
  cargo build --release --offline --manifest-path
  <moon>/static-recomp-work/nativeization/remove-zakuro/moon-native/Cargo.toml
- Build passed; /tmp/moon-camera-build.log. Probe compilation passed strict
  warnings (excluding preexisting unused static functions in recomp.h).
- Original working executable retained hard-linked at
  /tmp/pokemoon-native-before-modern-camera. Probe binary now in moon-target.
- Enable trace with NEBBY_MODERN_CAMERA_TRACE=1; original dual-screen only.
- Run native executable with ROM, titles/moon.json, native GSP library args.
  Use current Nebby workspace nativeization/stage1-gsp/build/libctr_native_gsp.so:
  original Moon GSP library predates latest CFG changes and rejected service0
  command1 on save load. First trace /tmp/moon-camera-run.log documents this.
  Current run /tmp/moon-camera-run2.log uses bundled current service library.
- Other env: POKEMOON_RENDERER=triaevum, POKEMOON_SINGLE_SCREEN=0,
  TRIAEVUM_DUAL_SCREEN_SCANOUT=1, POKEMOON_NATIVE_FS_ROOT pointing to existing
  static-recomp-work/single-screen/test-profile (do not modify save).
  POKEMOON_TRIAEVUM_FRONTEND_LIB=static-recomp-work/native-renderer/build-probe/libmoon_triaevum_frontend_native.so
  POKEMOON_NATIVE_FS_LIB=static-recomp-work/native-filesystem/build-bridge/libctr_native_filesystem.so
  Library paths absolute at launch, no machine-specific path in mod source.
- First run confirmed SetPosition interception: owner14f154b0,
  callers00308dec/002fc374, menu camera.
- Run4 succeeded using freshly built /tmp/moon-camera-ctr-build/libctr_native_gsp.so.
  Both previous binaries rejected CFG birthday block A0001,size2; no source fix
  needed, fresh build has current donor implementation. CMake dependency hint:
  -DCTR_JSON_INCLUDE_DIR=<nebby>/workspace/static-recomp-work/native-renderer/deps/usr/include
- Field owner149f515c; FieldRo base006ac000; calls LookAt from module+37170
  (follow subcontroller update entry36F18) and module+33AFC (final area
  controller update entry338B0). Position follows brief right movement.
- /tmp/moon-camera-field.png shows loaded field, original dual screens.
  Quit normally. No game remains running from run4.
- code106.c: area controller r4, camera r5; target pointer controller+F4,
  target virtual slot30; subcontroller pointer+44. Latest probe adds target
  pointer/vtable logging at final LookAt; rebuild pending.
- FieldRo is recomp module m040, extern m040_base; sizeCA540.
- USUM reference CameraManager updates target then CameraUnits; active Unit
  calls controller Update(BaseCamera*). ControllerTypeArea::Update calls
  SetupCameraLookAt after interpolation, support, shake and scroll limits.
- USUM source is reference ONLY; verify Moon callsites/layouts dynamically.
- Generated Moon SetPosition stores Vector3 at BaseCamera+70/74/78.
- Relevant generated functions in code052.c; module FieldRo has no exported
  camera symbols. Recover callers via trace LR minus m040_base.
- Next: load save with current service library; trace FieldRo LookAt callers;
  inspect those generated functions to identify controller/owner and contexts.
- Single process maximum; no pushes; no unrelated source edits.

## Latest stage-two evidence
- Discovery commits Nebby d3a7f45, runtime e0c8c58.
- Generic core core/modern_camera.{h,c}, tests core/test_follow.c.
  cc -std=c11 -Wall -Wextra -Werror core/modern_camera.c core/test_follow.c
  -lm -o /tmp/modern-camera-follow-test; test passes.
- Experimental NEBBY_MODERN_CAMERA_FOLLOW_PROBE=1 overrides only the
  authoritative area controller's final BaseCamera::SetupCameraLookAt call.
  Checked writes to controller stack position/target vectors. Fixed yaw0.5,
  pitch0.22, distance600 (observed game scale), smoothing0.08seconds.
- /tmp/moon-camera-follow.log confirms owner149f515c/controller149f3ae8.
  /tmp/moon-camera-fixed-follow.png and -walk.png show changed field camera
  following player during movement; dual screens. Quit normally, no live game.
- Target object149fc85c, vtable0077deac, pointer from controller+F4.
- Probe stays OFF by default; do not expose it as finished mod until semantic
  context safety is proven. Target focus currently uses game's resolved focus.
- Next3: native gamepad right-stick snapshot through generic mod input bridge;
  test orbit; add relative mouse via SDL host abstraction (no single-screen edits).
- Native host gamepad source runtime/src/platform/gamepad.rs (gilrs).
  SDL window host currently exports input through renderer shared library.
  bootstrap main.rs samples once/vblank. Need keep mod-specific generic logic
  under mods/modern-camera, title binding under adapters/moon.

## Controller/mouse progress
- Generic orbit core radial deadzone, normalized stick speed/time, pitch clamp,
  mouse deltas independent of frame time/deadzone. Strict core tests pass.
- Host gamepad right-stick sampling and optional bootstrap C bridge linked.
  Guest seconds use scheduler::CPU_CLOCK_HZ (268111856), no duplicate clock.
- Virtual Linux uinput controller exercised real gilrs input path:
  /tmp/moon-camera-controller-{before,yaw,pitch,walk}.png.
  Pitch and yaw visibly change; left-stick movement remains possible.
  Recenter button sampled but heading/recenter behavior NOT implemented yet.
- Native HostWindow relative mouse adapter resolves SDL dependency APIs once;
  no X11-specific runtime calls, no single-screen source changes.
  Mouse capture only when probe observes field update; timeout relinquishes.
  Capture/drop flush deltas. Context detection remains prototype/incomplete.
- /tmp/moon-camera-mouse-{orbit,walk}.png prove no-drag relative yaw/pitch
  and simultaneous keyboard movement (IJKL current mapping, WASD pending).
- Quit both tests normally; virtual controller destroyed. No game running.
- Next build adds area-controller entry caller trace plus target virtual
  method address, to identify manager/player/context ownership precisely.

## Context/ownership verification
- Field manager149f3998 from area-entry caller LR=FieldRo+36604,r5.
  Real manager update m040_f_365D8 updates target at+38 then units array+C.
- Field unit149f5118: active+4, BaseCamera+8, controller+C (retail code331B0).
- Manager main+4=0, view+8=-1; validated against source and observed unit loop.
- Target GetCameraTargetPosition method FieldRo+87550: model pointer+150.
  Player18b87180; event-request count+D8, action flag+E0 confirmed retail
  player PostUpdate 0039FD1C's guard before IncRecord (39FD9C..39FDB8).
- Gate requires field main/view, active matching unit/controller/camera,
  expected target method, valid player, zero event/action requests. Unknown
  pointers/context = original. Gate still needs transition/battle evidence.
- /tmp/moon-camera-context-gated.log: initial events1→0, menu events1, normal0,
  Nurse dialogue events2; camera visibly original in menu/dialogue.
  /tmp/moon-camera-context-menu.png and -dialogue2.png. Dialogue return
  animation was still pending when test quit; resume verification remains.
- Baseline executable backup moved intact to
  /dev/shm/pokemoon-native-before-modern-camera to free task build space.
- Added smooth re-entry from retail pose (pending new build/test).
- Added R3 press-edge latch and player quaternion heading for recenter:
  player+F8 CharaModel, model+4 ModelInstanceNode, quaternion node+38..44.
  Verified by retail BaseModel::GetRotationQuat 004A5674. Pending test.

Latest continuation:
- Native movement-angle check FieldRo+35DEC, manager at translator+1C,
  live translator149f57ec matches manager149f3998. Override DIRECT semantics
  only with current safe field ownership/events0/actions0.
- WASD + mouse orbit verified: /tmp/moon-camera-wasd-relative.png.
- Probe launcher now defaults follow ON, WASD, C menu/V Y action.
- bb10953 optional NEBBY_REMOTE_INPUT=1 buffers short key taps three snapshots;
  unit test passes and rapid simulated X taps loaded existing save.
- 6f98ed5 generic collision query/response with validated hit fraction and
  clearance. Not connected to Moon yet, no collision success claim.
- Mesh scene raycast identified FieldRo+6FC94; static intersection0036C140
  observed caller FieldRo+6FD48. Added scene-entry trace (next build).
- Next: build current adapter; identify scene pointer from6FC94 live calls;
  connect checked query via isolated game-call context; verify wall response.

Collision/recenter continuation:
- Runtime fa0c02b: collision bindings, R3 short-click edge latch, mod-off
  skips camera host input/capture calls. Latest source needs final rebuild.
- Retail AdjustGround0039B1CC uses player+39C (ground), live149f32c8.
  CheckValidGround loads player+3A0 (wall), live149ef32c.
- NEBBY_MODERN_CAMERA_COLLISION_PROBE=1 invokes actual FieldRo+6FC94
  with cloned registers/VFP and checked/restored4096-byte guest stack slice.
  No fabricated geometry, no renderer hook. Thin ray, not sphere sweep.
- /tmp/moon-camera-query-run.log: real hit fraction0.092022; eye pulled inward.
  /tmp/moon-camera-collision-hit.png shows too-close character near room exit;
  /tmp/moon-camera-collision-orbit.png shows orbit away from obstruction.
  Collision query works, indoor close-camera handling still needs tuning.
- /tmp/moon-camera-recenter-run.log and /tmp/moon-camera-r3-confirmed.png:
  R3 heading0 yaw-pi, visible camera behind player. Cutaway interior lacks
  geometry from some angles; this is not a renderer regression to fix here.
- Unit obstruction test passed: hit clearance, invalid NaN, fraction0.
- Next: configuration/FOV plus minimum-distance behavior; Nebby mod UI,
  persistence, adapter documentation and disabled-mode runtime proof.

Settings checkpoint 7def20b:
- Per-title/profile settings, UI sliders/toggles/recenter binding implemented.
- Real UI changed distance350 and bindingT; configs/settings.json persisted both.
- Core/desktop tests passed in /tmp/camera-settings-final-tests.log.
- Native build capability gate rejects old camera-less executables.
- FOV50, keyboardR, menu release/resume and mod-off mouse tested previously:
  /tmp/moon-camera-fov50.log, /tmp/moon-camera-original-mode.log.
- Packaged SDK sources synchronized; no push.
- Remaining: close-wall camera behavior, dialogue-return/map-transition proof,
  latest native rebuild and final launcher smoke. Disk free ~160MB: linker
  needs more room; preserve original backup in /dev/shm.

Collision safety checkpoint 30dd4e9:
- Zero-distance look-at rejected, pose unchanged; adapter releases ownership.
- Strict C tests pass. Native rebuild /tmp/moon-camera-collision-safe-build.log.
- Latest smoke /tmp/moon-camera-collision-final.log loaded save, walked,
  mouse/R recenter worked; C menu restored original, Z resumed modern.
- /tmp/moon-camera-final-owned-menu.png verifies original menu camera.
- Near room exit still produces too-close head view (fraction0.092022).
  Thin-ray obstruction response is real; minimum-distance/orbit recovery
  remains unresolved. Do not claim finished camera polish.
- Moon instance closed normally after test; no save written.
- Task-owned test artifacts moved to /dev/shm/modern-camera-test-artifacts
  to allow linking; source/build outputs otherwise preserved.

Close-wall recovery experiment:
- Generic mc_resolve_collision_orbit checks up to5 neighboring azimuths only
  when normal collision response collapses inside minimum distance.
- Every candidate queries real world geometry; no scene-specific corrections.
- /tmp/moon-camera-orbit-recovery2.png: player no longer seen from inside head.
- Recovery return2 adopts resolved yaw to avoid repeated oscillation.
- Latest minimum180 and yaw-adoption changes unit-tested, need runtime rebuild.
- Latest Moon process closed normally, no save writes.

Latest runtime verification:
- /tmp/moon-camera-recovery-final-build.log rebuilt minimum180/yaw adoption.
- /tmp/moon-camera-recovery-final2.png and recovery-walking.png show no
  inside-head clipping at saved exit location; walking/mouse orbit still work.
- NPC dialogue takeover events2, then events0 modern resume verified in
  /tmp/moon-camera-recovery-final.log. Screenshots dialogue-text.png and
  dialogue-choice.png show original dialogue then resumed modern view.
- Process closed normally after brief test, save unchanged.

Nebby integration audit:
- Built current nebby-cli; used Desktop::launch and normal manifest/profile.
- Isolated test configuration /tmp/nebby-modern-camera-ui-test, not user profile.
- Enabled persisted distance350/FOV45/collision/recenterT; loaded existing save.
  /tmp/moon-camera-nebby-enabled.png; normal native launch plan recorded.
- Disabled mod launch restores IJKL/original camera and no relative mouse;
  /tmp/moon-camera-nebby-disabled.png and nebby-off-walk.png.
- Native CTR artifact refreshed from identical current-source test build to
  replace stale cfg-birthday implementation; original preserved at
  /dev/shm/modern-camera-test-artifacts/libctr_native_gsp-before-camera.so.
- Both native processes closed, save unchanged. No push.
