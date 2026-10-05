# Modern Camera — active discovery

- Nebby baseline 1b7bb64; native runtime baseline 41539af; decomp 3d8bfef.
- No modern camera behavior implemented yet. No renderer writes.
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
