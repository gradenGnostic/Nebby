# Nebby Android local development

This build consumes the existing local generated Moon C and compiles it for
Android ARM64; it never runs 3dsrecomp on a phone or regenerates the game output.
Generated objects, game assets, saves and SDK contents are not tracked.

Build from the Nebby checkout:

```sh
bash scripts/build-android.sh
```

Required local tools: JDK 17+ (tested compiler JDK 21), Android SDK platform/build
tools 34, NDK 27.2.12479018, Rust aarch64-linux-android, CMake >=3.30, Ninja,
Gradle 8.10.2 / Android Gradle Plugin 8.7.3. Defaults use this workstation's
existing installations; override ANDROID_HOME, ANDROID_NDK_HOME, NEBBY_CMAKE,
NEBBY_GRADLE and POKEMOON_WORKSPACE as needed. NEBBY_BUILD_JOBS defaults to 2.

ABI: arm64-v8a only. minSdk 29 matches the existing TriAevum Android floor;
targetSdk/compileSdk 34. Vulkan 1.2 loader/device is required by the production
instance path; actual additional capabilities are negotiated by TriAevum. Version metadata alone does
not prove a given device can execute every production path.

Install without clearing existing app data:

```sh
~/android-sdk/platform-tools/adb install -r android/app/build/outputs/apk/debug/app-debug.apk
```

Import Game uses SAF, copies once into private app storage, and verifies the
container title ID plus decompressed executable SHA-256 against authoritative
local Moon EUR v1.0 configuration. No ROM/assets/keys are bundled.
The runtime is loaded in-process through SDLActivity; desktop process launching
and the shelved Single Screen feature are not used. Audio initially muted.

Private paths: games/<title>/game.cxi; saves/<title>/default; library.json.
Shortcuts identify a game as nebby://launch/<title_id>, never an absolute path.
The launcher resolves the current library entry and launches GameActivity directly.

Device verification still required: import/restart persistence, visible Moon,
controls/touch/gamepad, save/relaunch/load, background/surface recreation,
pinned shortcut creation and direct launch. No device currently attached.

Provenance: runtime/ depends on Nebby core and existing local Zakuro GPL runtime;
native/ links the existing TriAevum production renderer and its attributed PICA
frontend sources plus rooted filesystem. Source headers and donor notices stay
in their original checkouts. This developer build is local, not a published ROM
or translated game-code distribution.
