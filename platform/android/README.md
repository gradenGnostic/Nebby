# Nebby Moon — Android port (native static recompilation)

Native Android launcher + platform layer for the existing Moon static
recompilation. This APK is **not** a 3DS emulator: it contains no
Citra/Azahar/Lime3DS/Zakuro runtime and bundles no game content, keys or
decrypted dumps.

## Layout

- `settings.gradle`, `build.gradle`, `app/build.gradle` — Gradle build,
  ABIs `arm64-v8a` (Samsung A25 5G target) + `x86_64` (local emulator debug).
- `app/src/main/AndroidManifest.xml` — Vulkan-required manifest.
- `app/src/main/java/com/nebby/moon/MoonActivity.kt` — lifecycle, SurfaceView,
  touchscreen gamepad overlay (HID bits match
  `workspace/static-recomp-work/nativeization/remove-zakuro/runtime/src/platform/{input,gamepad}.rs`),
  app-private storage, dev-only CXI import via Storage Access Framework.
- `app/src/main/cpp/` — `libmoon_android.so`: lifecycle, `ANativeWindow` →
  `vkCreateAndroidSurfaceKHR` surface (same TriAevum Vulkan backend family as
  desktop, adapted from X11/SDL surfaces to Android surfaces), HID overlay
  state, storage root, dev CXI pointer, honest Vulkan/boot reporting.
- `local.dev.json` — **git-ignored** developer pointer to a decrypted CXI
  already on the workstation (template: `local.dev.json.example`).
  Never commit ROM paths with game bytes, and never bundle a CXI in the APK.

## Host-specific dependency audit (Linux → Android)

| Desktop (Linux/X11)                              | Android adaptation (this port)                                  |
|--------------------------------------------------|-----------------------------------------------------------------|
| SDL2 window + `SDL_Vulkan_CreateSurface` (X11)   | `ANativeWindow` + `vkCreateAndroidSurfaceKHR`; SDL2 Android driver is the follow-up for the full TriAevum window backend |
| Vulkan instance/device, Mali ↔ desktop GPU       | Same Vulkan API; probe at runtime (SwiftShader in emulator, Mali on A25 5G) |
| `mmap`/virtual memory (`ctr_native_memory_*`)    | NDK-compatible: `mmap` with `MAP_PRIVATE\|MAP_ANONYMOUS` works; `MAP_32BIT`/fixed low addresses do **not** — the address-space owner needs an Android pass (see PORT_STATE.md) |
| Filesystem rooted at POSIX paths                 | App-private `filesDir` + SAF document URIs; `nebby-android-stub` already forbids treating document URIs as POSIX paths |
| cpal host audio (ALSA/Pulse)                     | cpal AAudio backend on Android; needs NDK target verification   |
| gilrs gamepads                                   | Touchscreen overlay → same HID bitmask; USB/BT pads via Android input → JNI |
| Threads/pthreads                                 | Unchanged (bionic pthreads); `threadpool` vendor dep is portable |
| dlopen of `libmoon_triaevum_frontend_native.so`  | Same `dlopen` discipline inside the APK's `libDir`; SONAME + packaging wired here |

## Prerequisites (user-space install, no root)

```sh
export JAVA_HOME=/app/.local/jdk
export ANDROID_HOME=/app/.local/android-sdk
export PATH=$JAVA_HOME/bin:$ANDROID_HOME/cmdline-tools/latest/bin:\
$ANDROID_HOME/platform-tools:/app/.local/gradle/gradle-8.10/bin:$PATH
```

SDK packages: `platform-tools`, `platforms;android-34`,
`build-tools;34.0.0`, `ndk;26.3.11579264`, `cmake;3.30.5`, `emulator`,
`system-images;android-34;google_apis;x86_64` (emulator only).

## Reproducible build

```sh
cd platform/android
./build-engine.sh   # real CTR engine staticlibs for arm64-v8a + x86_64
gradle :app:assembleDebug --offline   # or without --offline on first run
# Outputs:
#   runtime-jni/target/*/release/libmoon_android_runtime.a (engine)
#   app/build/outputs/apk/debug/app-debug.apk            (arm64-v8a + x86_64)
# Per-ABI splits are not used; both ABIs ship in the debug APK.
# Release/arm64-only: gradle :app:assembleRelease
```

CMake configures `libmoon_android.so` per ABI from `app/src/main/cpp/`
with the NDK Vulkan headers. Compiler output: pass `--info` or redirect:
`gradle :app:assembleDebug > /tmp/moon-apk-build.log 2>&1`.

## Headless emulator test

```sh
# create once
avdmanager create avd -n moon-x86_64 -k "system-images;android-34;google_apis;x86_64" -d pixel
# launch headless with software/virtual GPU (no /dev/kvm in Docker)
emulator -avd moon-x86_64 -no-window -no-audio -gpu swiftshader_indirect -no-snapshot &
adb wait-for-device
adb install -r app/build/outputs/apk/debug/app-debug.apk
adb shell am start -n com.nebby.moon.debug/com.nebby.moon.MoonActivity
adb logcat -s NebbyMoon:N NebbyMoonNative:I
```

Milestones (each verified independently, see PORT_STATE.md):
APK installs → activity launches → `libmoon_android.so` loads →
Vulkan probe reports → surface attaches → overlay input changes HID state.
Title screen / Moongameplay requires the ARM64 recompiled game + readable
CXI and is **not** claimed from process startup.

## Dev CXI pointer (never committed)

```sh
cp local.dev.json.example local.dev.json   # then edit the absolute path
adb push /path/to/main.fully-decrypted.cxi /sdcard/  # device-side, dev only
```

`local.dev.json`, `local.properties`, `*.apk`, `*.so`, `build/` are ignored.
