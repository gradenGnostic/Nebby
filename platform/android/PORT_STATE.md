# Android port — development checkpoint (2026-10-15)

## Scope kept

- Cloned ONLY `Nebby`. No Citra/Azahar/Lime3DS/Zakuro/decompilation clones.
- Nemo (Switch/Violet) runtime untouched; this port targets Moon's 3DS
  native runtime (`workspace/static-recomp-work/nativeization/remove-zakuro/`).
- No Wine/FEX/Winlator/remote-desktop. No ROM download, no keys, no game
  bytes in git or in the APK.

## Native recompilation integration status

| Piece | Status |
|---|---|
| TriAevum PICA frontend sources (`moon_adapter/`, NRI/Vulkan backend) | Present in workspace; reused by reference. Android surface adaptation is `vkCreateAndroidSurfaceKHR` from `ANativeWindow` (same Vulkan backend family; desktop uses SDL/X11 surfaces). |
| CTR runtime (kernel/services/scheduler/memory, `remove-zakuro/runtime/`) | Present (Rust). Android NDK targets (`aarch64-linux-android`, `x86_64-linux-android`) + `cpal` AAudio + `gilrs`-vs-overlay decisions still to verify — see blockers. |
| `moon-native` composition (`pokemoon-native` + `librecomp.a`) | **Missing in this checkout**: `native-input/pokemoon-recomp-native/code/librecomp.a` does not exist; `moon-target/` binary absent. Game code is generated locally from the user's own dump via 3dsrecomp and was never committed (correct per policy). |
| Decrypted CXI | `/app/main.fully-decrypted.cxi` (3,202,183,168 bytes) exists but is **not readable** in this container (`root:root 0640`, no sudo). Size is consistent with a Moon-class dump; title identity (program ID `0004000000175E00` EUR) could not be verified from NCCH metadata. Stored pointer: `platform/android/local.dev.json` (git-ignored; created from `.example` at build time, never committed). No filename-only trust: verification pending readability. |
| `nebby-android-stub` | Exists (`crates/nebby-android-stub`): SAF document-URI boundary already defined; JNI/Activity implementation is new in `platform/android/`. |

## What this checkpoint delivers

- `platform/android/`: Gradle app (`arm64-v8a` + `x86_64`), Vulkan-required
  manifest, `MoonActivity` (lifecycle, SurfaceView, touchscreen overlay with
  the exact HID bit contract, SAF dev import, app-private storage),
  `libmoon_android.so` platform layer (lifecycle, Android Vulkan surface,
  Vulkan capability probe, HID overlay state, storage root, dev CXI pointer,
  verbatim blocker reporting — no fabricated Moon frames).
- `platform/android/README.md`: reproducible build + headless emulator test.

## Milestone verification (independent; startup ≠ playable)

- [ ] APK installs via `adb install`
- [ ] Activity launches (`am start`), native library loads
- [ ] Vulkan probe reports real driver data (`adb logcat -s NebbyMoonNative`)
- [ ] `ANativeWindow` surface attaches; size/lifecycle events logged
- [ ] Overlay press changes native HID state (edge logged)
- [ ] Moon executable runs / frames render / input changes game state —
      **blocked** (see below); a splash/title screen alone will not count.

ARM64 runtime is **not** claimed from any x86_64 emulator run.

## Exact remaining blockers for real Moon gameplay

1. **Readable decrypted CXI.** `/app/main.fully-decrypted.cxi` is
   permission-blocked (`EACCES`, root-owned). Needed to (a) verify EUR
   Moon title identity via NCCH/program ID and (b) feed 3dsrecomp.
2. **ARM64/x86_64 `librecomp.a`.** Regenerate from the readable dump with
   the workspace `tools/external/3dsrecomp`, then compile the generated
   code with the NDK Clang for `arm64-v8a` (device) and `x86_64`
   (emulator). Link into `libmoon_android.so` (or a `libmoon_game.so`
   opened via the existing `dlopen` discipline).
3. **Rust runtime NDK build.** `pokemon3ds-runtime` + `pokemoon-native`
   for `aarch64-linux-android`/`x86_64-linux-android` (cargo-ndk):
   verify `cpal` AAudio output, replace/retire `gilrs` on Android
   (overlay supplies HID), confirm `mmap`-backed address-space owner
   under bionic (no `MAP_32BIT`/low fixed maps).
4. **SDL2 Android (full renderer).** `GfxWindowBackendSDL2` drives the
   desktop Vulkan backend; on Android it needs the SDL2 Android port
   built with the NDK (or a complete ANativeWindow presentation path in
   TriAevum). Current layer probes/creates the surface directly so the
   milestone logs are honest without SDL.
5. **Device test.** Samsung A25 5G (Mali): install arm64 APK, `logcat`
   Vulkan/Mali init, boot attempt with on-device CXI copy. Emulator
   (SwiftShader, no `/dev/kvm` in Docker) can only validate the
   platform layer, never ARM64 gameplay.
6. **Audio/input/storage end-to-end.** AAudio latency tuning, controller
   mapping on device, save-profile persistence under app-private storage.

## Environmental notes (Docker)

- No `/dev/kvm`: emulator runs with `swiftshader_indirect`; ARM64 system
  images are not viable here — x86_64 only, and it exercises the
  platform layer, not Moon gameplay.
- No system JDK/Gradle/SDK: user-space toolchain at `/app/.local/`
  (Temurin 17, cmdline-tools, NDK r26, Gradle 8.10).
- `~/Downloads/pokemonMoondecomp` does not exist in this container;
  no substitute decompilation was cloned or built.
