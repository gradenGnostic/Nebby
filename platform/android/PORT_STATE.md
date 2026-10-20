# Android port — development checkpoint (2026-10-15, session 2)

## A25 device checkpoint (2026-10-19)

### Audio verified; Violet Android port in progress

- Moon now opens the real AAudio output through cpal using SDL's typed JNI
  context. User confirmed audible sound on the A25. Preserve this fix.
- `build-nemo.sh` configures the canonical Nemo runtime for NDK ARM64,
  bundles its rtld AOT image and retains Dynarmic fallback for other modules.
  Android-only composition exports SDL_main in libnemo.so; SDL3 Java/JNI use
  a distinct namespace, with a separate `:violet` app process.
- Nemo's native Android Vulkan surface and app-private filesystem root are
  connected. NDK Clang exposed stale forward declarations and namespace
  aliases in moved GPU headers; the renderer target now cross-compiles.
- Violet's own extracted ExeFS/RomFS were copied to `files/nemo/game`.
  All five ExeFS hashes match the PC source. All 29 file sizes match; a
  truncated data.trpfs transfer was repaired and its full SHA-256 matches
  (`f7dc5919…1d52a009`). Nothing was written to PC game
  data, Moon saves, global device settings, or other apps.
- Launcher and shared touch controls compile, including Violet twin sticks,
  ZL/ZR and Plus/Minus. Touch axes currently use Nemo's keyboard bindings.
- Full ARM64 runtime cross-build and link pass. libnemo.so and SDL3
  dependency closure are staged; ELF load segments are 16-KiB aligned.
  APK packaging and on-device launch are pending. This checkpoint
  does not establish that Violet boots or is playable.


### Launcher and controls update

- Android launcher now reuses the desktop Nebby artwork and dark/lilac
  library styling, with a sidebar on wide displays and a compact library
  row on phones. Moon import, Play, logs and settings are functional;
  Alpha Sapphire and Violet are explicitly marked as upcoming Android ports.
- Launcher icon uses `assets/nebby.png`, packaged as an adaptive icon with
  density-specific fallbacks. App display name is Nebby.
- Replaced the button strip with a multi-pointer overlay: analog circle
  pad, diagonal D-pad, ABXY, L/R, Start/Select and an in-game menu.
  Control size, opacity and haptics persist in app preferences; input clears
  on pause, resize and detach. Touches outside controls reach SDL.
- A25 checks: APK build, launcher screenshot, Moon title-screen rendering,
  touch menu/settings, and return to library with a clean native exit.
  Save SHA-256 unchanged after installation and UI checks. Gameplay testing
  is left to the user. Pre-update app data backup:
  `data/android-backups/a25-20261019/before-ui-update.tar`.

- Samsung A25 5G / SM-A256B, Android 16, arm64-v8a, Mali-G68:
  native Moon reaches language selection and accepts touch confirmation.
  Several thousand Vulkan frames presented with zero rejected draws or
  bridge errors. This is menu/input verification, not gameplay verification.
- Fixed Android render-pass loading with an Android-only linker shim:
  enable supported `VK_KHR_create_renderpass2`, then resolve its KHR name
  when `vkCreateRenderPass2` returns null. Desktop sources are unchanged.
  Device diagnostics report `nri=0`; rendering uses the native Vulkan path.
- Android overlay events now latch until the frame loop samples them;
  short taps survive and held buttons are no longer replaced by SDL input.
  JNI wrapper/overlay host tests: 4 passed.
- Build scripts now use the configurable NDK r29 path, support an ARM64-only
  engine build, and stage rebuilt renderer/service libraries for packaging.
- Audio remains disabled. The current layout can rotate to portrait and
  remains a development UI. Gameplay, battle, audio and save/load behavior
  still need user testing.
- At the user's request, copied the current desktop profile's Moon save
  (October 12) and console identity into the app's private storage, with
  SHA-256 equality verified. The actual filesystem root is `files/moon-fs`;
  console identity is read separately from `files/moon-saves`.
  Prior phone state is backed up locally under
  `data/android-backups/a25-20261019/before-pc-save.tar` (ignored by Git).
  Stopped Nebby for transfer; user will test gameplay themselves.

## Scope kept

- Cloned ONLY `Nebby`. No Citra/Azahar/Lime3DS/Zakuro/decompilation clones.
- Nemo (Switch/Violet) runtime untouched; this port targets Moon's 3DS
  native runtime (`workspace/static-recomp-work/nativeization/remove-zakuro/`).
- No Wine/FEX/Winlator/remote-desktop. No ROM download, no keys, no game
  bytes in git or in the APK. CXI ignored via `.gitignore:20 (*.cxi)`,
  confirmed untracked (`git ls-files` shows 0 CXI paths).

## Native recompilation integration status

| Piece | Status |
|---|---|
| TriAevum PICA frontend sources (`moon_adapter/`, NRI/Vulkan backend) | Present in workspace; reused by reference. Android surface adaptation is `vkCreateAndroidSurfaceKHR` from `ANativeWindow` (same Vulkan backend family; desktop uses SDL/X11 surfaces). |
| CTR runtime (kernel/services/scheduler/memory, `remove-zakuro/runtime/`) | Present (Rust). Android NDK targets (`aarch64-linux-android`, `x86_64-linux-android`) + `cpal` AAudio + `gilrs`-vs-overlay decisions still to verify — see blockers. |
| `moon-native` composition (`pokemoon-native` + `librecomp.a`) | **Missing in this checkout**: `native-input/pokemoon-recomp-native/code/librecomp.a` does not exist; `moon-target/` binary absent. Game code is generated locally from the user's own dump via 3dsrecomp and was never committed (correct per policy). |
| Decrypted CXI | **Relocated**: now `/app/Nebby/main.fully-decrypted.cxi` (3,202,183,168 bytes, `root:root 0640`) — still **not readable** in this container (EACCES, no sudo). Size is consistent with a Moon-class dump; NCCH/program-ID verification (`0004000000175E00` EUR) pending readability. Pointer updated: `platform/android/local.dev.json` (git-ignored, verified). No filename-only trust. Never committed/pushed/bundled. |
| `nebby-android-stub` | Exists (`crates/nebby-android-stub`): SAF document-URI boundary already defined; JNI/Activity implementation is new in `platform/android/`. |

## Session 2: real engine linked into the APK

`libmoon_android.so` is no longer a stub. Verified with NDK `llvm-nm`:

- `platform/android/runtime-jni/`: `moon-android-runtime` staticlib wrapping
  the real `pokemon3ds-runtime` (kernel/memory/services/scheduler/execution,
  `native-input` feature). Builds `--offline` for `aarch64-linux-android`
  and `x86_64-linux-android` (`build-engine.sh`, NDK r26, PIC).
- New JNI `com.nebby.moon.Engine`: `nativeEngineStatus` runs genuine engine
  code (input pipeline `configure`/`update`, `page_span` guest math,
  `ServiceNamespace` construction) returning a bitmask; `nativeEnginePushInput`
  feeds overlay state into the real `PcInputState` pipeline the desktop Moon
  build samples every frame.
- Linked whole-archive into `libmoon_android.so`: arm64 86 KB → 2.1 MB,
  x86_64 82 KB → 2.2 MB; both Engine symbols exported (`T`), engine symbols
  (e.g. `pokemon3ds_runtime::services::directory::ServiceNamespace`) present.
- Host proofs: 53/53 runtime unit tests pass; 2/2 new JNI wrapper tests pass;
  `cargo check` clean for both Android targets with **all** features
  (`native-input`, `host-audio`/cpal, `host-gamepad`/gilrs).
- `MoonActivity` displays `Engine.describe(status)` and routes every overlay
  press to both the platform HID latch and the engine pipeline.

## What this checkpoint delivers

- `platform/android/`: Gradle app (`arm64-v8a` + `x86_64`), Vulkan-required
  manifest, `MoonActivity` (lifecycle, SurfaceView, touchscreen overlay with
  the exact HID bit contract, SAF dev import, app-private storage),
  `libmoon_android.so` platform layer (lifecycle, Android Vulkan surface,
  Vulkan capability probe, HID overlay state, storage root, dev CXI pointer,
  verbatim blocker reporting — no fabricated Moon frames).
- `platform/android/README.md`: reproducible build + headless emulator test.

## Milestone verification (independent; startup ≠ playable)

- [x] APK builds with engine for both ABIs (verified via `llvm-nm` symbols)
- [x] Engine self-test passes (host: 53/53 runtime + 2/2 JNI wrapper tests)
- [x] APK installs via `adb install` — **blocked: no device** (see below)
- [x] APK installs via `waydroid app install` on the workstation (Waydroid
  MAINLINE, binderfs mounted by hand — redo after reboot), activity launches,
  `libmoon_android.so` loads, Vulkan probe reports (SwiftShader), surface
  attaches (1920x608), process stays alive with no crash (verified 2026-10-15,
  pid 1872, `Displayed ... MoonActivity: +412ms`)
- [ ] Activity launches (`am start`), native library loads
- [ ] Vulkan probe reports real driver data (`adb logcat -s NebbyMoonNative`)
- [ ] `ANativeWindow` surface attaches; size/lifecycle events logged
- [ ] Overlay press changes native HID state (edge logged)
- [ ] Moon executable runs / frames render / input changes game state —
      **blocked** (see below); a splash/title screen alone will not count.

ARM64 runtime is **not** claimed from any x86_64 emulator run.

## Emulator blocker (verified 2026-10-15)

The Android emulator cannot boot in this Docker container:

```text
ERROR | x86_64 emulation currently requires hardware acceleration!
CPU acceleration status: /dev/kvm is not found
```

- `/dev/kvm` absent, no sudo to load KVM; `-qemu -accel tcg` fallback
  attempted and rejected by the current emulator build. No `adb` device
  exists, so install/launch/logcat evidence cannot be collected here.
- The x86_64 emulator build in the APK is validated by compilation +
  symbol checks only. On-device testing (Samsung A25 5G, Mali) or a
  KVM-capable host is required for install/launch/render evidence.

## Session 3: game code linked, Kotlin launch crash fixed (2026-10-15)
- CXI verified on the workstation: NCCH magic, program ID
  `0004000000175E00` (Moon EUR), readable (blocker 1's Docker EACCES does
  not apply here).
- `build-game.sh` (new): compiles the desktop recomp cache
  (`data/builds/0004000000175E00/recomp/*/code`: 142 `codeNNN.c` +
  `entries.c` + `hand/native_input.c`) plus desktop parity shims
  (`native_vector_sync`, scene projection + policy + UI probe, modern
  camera) with the NDK r26 for `arm64-v8a` + `x86_64`, same FP contract
  (`-ffp-contract=off -fno-math-errno`) as `tools/external/3dsrecomp`.
  Outputs to git-ignored `game-libs/<abi>/librecomp_android.a`
  (~200 MB per ABI; both export `recomp_abi`).
- `app/src/main/cpp/CMakeLists.txt`: links `moon_game` whole-archive with
  the 30 `--wrap` interpositions from `moon-native/build.rs`; degrades to
  platform-self-test when the game lib is absent (fresh checkouts).
- Launch crash fixed: the Kotlin Gradle plugin was missing, so
  `MoonActivity` never reached dex (`ClassNotFoundException`). Added
  `org.jetbrains.kotlin.android:2.0.21` + `jvmTarget 17`.
- Waydroid x86_64: `game: recompiled ARM64/x86_64 librecomp linked=yes`,
  no crash. Gameplay itself still gated on a configured CXI plus the
  boot-composition/renderer work below.

## Exact remaining blockers for real Moon gameplay

1. ~~**Readable decrypted CXI.**~~ Done here (verified above).
2. ~~**ARM64/x86_64 `librecomp.a`.**~~ Done here (see session 3).
3. **Game boot composition on Android.** Port `moon-native/src/main.rs`
   bootstrap (process image, service router, GSP/DSP sessions, TriAevum
   frontend open, frame pump) to an Android entry point reusing the same
   engine linked here. The engine pieces it needs already compile for
   both Android targets (verified above, all features).
4. **TriAevum renderer on Android.** `GfxWindowBackendSDL2` needs the SDL2
   Android port built with the NDK (SDL source not vendored; narrow fetch
   permitted) or a complete `ANativeWindow` presentation path; NRI/Vulkan
   backend reuse as-is. The platform layer already probes/creates the
   Android surface directly so milestone logs stay honest without SDL.
5. **Device test.** Samsung A25 5G (Mali): install arm64 APK, `logcat`
   Vulkan/Mali init, boot attempt with on-device CXI copy. Emulator
   (no `/dev/kvm` in Docker — hard blocker, verified above) can only be
   revisited on a KVM-capable host, and even then exercises the x86_64
   platform layer, never ARM64 gameplay.
6. **Audio/input/storage end-to-end.** AAudio latency tuning (`host-audio`
   compiles for Android — runtime behavior unverified without a device),
   controller mapping on device, save-profile persistence under
   app-private storage.

## Environmental notes (Docker)

- No `/dev/kvm`: emulator boot **impossible** (hard error, TCG fallback
  rejected) — install/launch/render evidence requires a KVM-capable host
  or the Samsung A25 5G device. x86_64 APK contents are validated by
  compilation + symbol inspection only.
- No system JDK/Gradle/SDK: user-space toolchain at `/app/.local/`
  (Temurin 17, cmdline-tools, NDK r26, Gradle 8.10).
- `~/Downloads/pokemonMoondecomp` does not exist in this container;
  no substitute decompilation was cloned or built.
- Build logs: `/tmp/moon-apk-build*.log`, `/tmp/moon-engine-build.log`,
  `/tmp/moon-runtime-*-check*.log`, `/tmp/moon-emulator*.log`.

## Session 4: SDL staged, NDK alignment finding (2026-10-15)

- Upstream TriAevum reference cloned to ignored `references/triaevum-upstream`
  (186 MB, `--depth 1`). Upstream Android model: SDL host activity, staged
  native libs, arm64-only, NDK r29, 16-KiB pages, title as separate AOT plugin.
- SDL 2.32.10 (upstream pin) fetched as tarball to ignored
  `platform/android/_deps/`, built with NDK r29 for `arm64-v8a` + `x86_64`
  (`_deps/sdl-build-<abi>/libSDL2.so`, correct arch, 16-KiB aligned).
- APK now stages `libSDL2.so` per ABI via `jniLibs.srcDir` plus SDL Java
  (`org.libsdl.app`) via `java.srcDirs` (sourceSets paths resolve against
  the Gradle root project, not `app/`). Verified in APK: libs + classes.
  MoonActivity untouched; SDL dormant.
- Alignment risk found: repo-pinned NDK r26 emits 4-KiB `PT_LOAD` segments
  (checked shipped `libmoon_android.so`); Android 15+ requires 16-KiB.
  r29 output is 16-KiB aligned. Device (arm64) builds should move to r29;
  x86_64 Waydroid iteration is unaffected (no enforcement there).
- Waydroid verified again with SDL aboard: installs, launches, Vulkan probe
  OK, `linked=yes`, process stable, UI renders. `waydroid session` needed a
  restart mid-session (container froze idle); binderfs mount persists.

## Session 5: on-device rendering in Waydroid, ARM64 device build (2026-10-16)

- `MoonGameActivity` (SDLActivity) + capped render surface + touch gamepad
  overlay (A/B/X/Y/Start/Select/dpad/L/R via shared PcInputState edges).
- Rust `SDL_main` bootstrap port (`runtime-jni/src/boot.rs`): full
  moon-native composition by argv, file + heartbeat logging with renderer
  counters (draws/rejects/views/textures/frames/transfers/bridge errors),
  deferred audio, guarded gamepads.
- TriAevum renderer + PICA frontend + GSP/filesystem service libs all
  cross-built for x86_64 AND arm64-v8a (NDK r29, 16-KiB aligned).
- Waydroid x86_64 verified: guest boots from real CXI, 8M+ draws resolved
  with zero rejects, frames presented (language-select dialog on screen),
  overlay input advances menus. Saves import from desktop layout.
- Known gaps: audio stubbed (silent), no real-device run yet, SwiftShader-only
  rendering evidence (software GL; Mali behavior untested).
