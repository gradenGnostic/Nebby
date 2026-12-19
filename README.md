<p align="center">
  <img width="256" height="256" alt="nebby" src="https://github.com/user-attachments/assets/0fe7b8ee-595e-4779-b304-04d092dde288" />
</p>

# Nebby

Nebby is a launcher, recompiler, and mod manager for Pokémon games, with native Nintendo 3DS backends on Linux and Android, native Switch support through a built-in runtime, and a Linux x86-64 static recompilation backend for Pokémon Pokopia on Switch 2.

It is designed to make recompiling, configuring, modding, and launching supported games as simple as possible. Nebby uses [3dsrecomp](https://github.com/fearkov/3dsrecomp) for native recompilation and provides a Zakuro-based compatibility backend for experimental titles before native replacements are available. Native Pokémon Moon does not silently fall back to Zakuro.

> [!NOTE]
> Nebby is under active development. The supported desktop platform is Linux; Windows support is untested. Pokémon Moon also has a native Android ARM64 build verified on Samsung Galaxy A25 5G.

## Features

- **Native Pokémon Moon:** fully supported on Linux desktop with native recompilation, Vulkan rendering, input, audio, saves and mods.
- **Native Pokémon Alpha Sapphire:** native preview runtime with its own title profile and isolated renderer/service builds.
- **Built-in PokeV runtime for Pokémon Violet and Scarlet:** recompiles the Switch games' ARM64 code to native C and runs directly on Vulkan — no emulator process.
- **Pokémon Pokopia:** private Linux x86-64 static-recompilation backend with incremental builds and profile/save management.
- **3dsrecomp integration** for supported Nintendo 3DS titles, with a Zakuro compatibility backend for experimental titles.
- Per-game profiles, saves, mods, resolution and graphics settings.
- **Widescreen and native single-screen UI for Moon:** 16:9/21:9 rendering, native top-screen X menu and Party screens, native battle HUD and compact commands.
- **Global Settings:** persistent spatial-upscaling preferences and process-local, version-aware lsfg-vk frame generation for compatible Vulkan processes. Your own Lossless Scaling DLL is required and never bundled; unsupported paths retain normal gameplay.
- Linux desktop support and a native Android ARM64 build for Pokémon Moon, verified on Samsung Galaxy A25 5G.

## Supported Games

| Game | Platform | Compatible version | Status |
| --- | --- | --- | --- |
| Pokémon Moon | 3DS / Android | EUR base v1.0 | **Fully supported** native runtime on Linux desktop; **Android ARM64 build verified on Samsung Galaxy A25 5G**; gameplay, save/load, input and mods |
| Pokémon Alpha Sapphire | 3DS | EUR Rev2 | **Native preview**: intro, moving-truck field, menus and save/reload verified; battles and later areas unverified |
| Pokémon Violet | Switch | 4.0.0 update | **Supported** through the built-in PokeV native runtime |
| Pokémon Scarlet | Switch | 4.0.0 update | **Supported** through the built-in PokeV native runtime |
| Pokémon Pokopia | Switch 2 | 2.0.1a | **Supported** via the private desktop backend (Linux x86-64): generate, build and launch from your own game files |

Experimental Nintendo 3DS titles via the Zakuro compatibility backend: Pokémon X, Pokémon Y, Pokémon Omega Ruby, Pokémon Sun, Pokémon Ultra Sun and Pokémon Ultra Moon. Listing a game does not guarantee that it boots or plays correctly.

## How It Works

Nebby manages the full process around a game:

```text
Your own compatible game dump
        ↓
      Nebby
        ↓
    3dsrecomp
        ↓
Native recompiled game code
        ↓
Native / compatibility runtime
        ↓
       Play
```

Pokémon Moon and Alpha Sapphire use the native runtime with TriAevum/NRI/Vulkan rendering. Moon does not require or fall back to Zakuro. Zakuro remains available for experimental titles.

The desktop bundle includes the generic recompilation tools and native SDK, not precompiled Pokémon game code. Game code is generated locally from your own compatible dump.

## Getting Started

From the source checkout:

```sh
cargo run --release -p nebby-ui
```

The bundled `workspace/` supplies the native SDK. Managed tools live in `tools/3dsrecomp/` and `runtimes/zakuro/`. `NEBBY_DATA_DIR` selects another data directory; `NEBBY_APP_ROOT` overrides the application resource root.

For development checks, run `bash scripts/check-rust.sh`. This tests both the launcher workspace and the separate native 3DS runtime with all host features enabled. A root-only `cargo test --workspace` does not cover that nested runtime. These tests do not require game data or a GPU; hardware/game integration tests remain separate.

## Mods

Nebby's mod system supports game/version/platform compatibility declarations.
Moon mods include native single-screen menus and battle HUD, widescreen 16:9/21:9
with side panels, modern camera controls, remaster graphics, HD textures, and
optional battle-testing and multiplayer-presence tools.

## Android

**Pokémon Moon runs natively on Android ARM64 and is verified working on a Samsung Galaxy A25 5G.** The Android app requires Android 10 or newer with Vulkan, imports your own decrypted EUR base v1.0 game dump on-device, renders through the native TriAevum Vulkan backend, provides touch controls, and keeps saves on the device.

Pokémon Alpha Sapphire is not yet available on Android. Pokémon Pokopia has an experimental Android ARM64 build that requires your own game data and remains under development.

## Native Moon Runtime

**Pokémon Moon EUR v1.0 is fully supported on Linux desktop.** Its native recompiled runtime includes:

- Native-recompiled game execution with TriAevum/NRI Vulkan rendering
- Keyboard, controller, mouse and touch input
- Native filesystem, save/load and profile support
- GSP/PICA rendering and DSP/audio handling
- Native memory, CTR services, kernel objects, scheduler and bootstrap
- Configurable resolution up to 6×, launcher/mod integration and 60 FPS presentation
- Native single-screen UI, widescreen 16:9/21:9 side panels and battle HUD

### Controllers

Open **Controller & button prompts** for the selected game. Choose a physical
button from the list, or click **Rebind** and press it on your controller.
Assignments are saved per game; assigning an occupied button swaps its binding.
Left stick controls movement. The Switch runtime also supports right-stick camera input.
Deadzone and Xbox, PlayStation or Nintendo labels are configurable. **Auto**
follows the last keyboard/controller input while this panel is open.

These labels appear in Nebby; original in-game Nintendo button artwork is not
replaced. Restart the game after changing bindings. Older runtimes need an update.

Alpha Sapphire uses the shared native runtime with its own title profile and isolated renderer/service builds. Import the compatible EUR Rev2 dump, choose Build / Update Recomp, then Play. Moon's renderer and existing saves are not replaced. The tested checkpoint reaches the moving-truck interior, permits movement and saves/reloads successfully; battles and later areas remain unverified. Unrecompiled ARM paths use the independent portable interpreter. Controls use native CTR HID/shared memory, not Moon's direct game-side input wrapper; neither path requires Zakuro. Audio underruns remain. Offline startup may show a native “Communication failed” dialog; acknowledge it to continue. Other titles may be experimented with through Zakuro before they receive native implementations.

## Pokopia

Pokopia uses its own static-recompilation backend and a private workspace under
`workspace/pokopia/`. Game data, generated code and saves are never committed.

```sh
./target/release/nebby-cli pokopia status
./target/release/nebby-cli pokopia build
./target/release/nebby-cli pokopia build --regenerate
./target/release/nebby-cli pokopia launch
```

Generation requires the private Python environment described by
`scripts/pokopia-requirements.txt`. The workspace can be prepared from an
existing tested snapshot with `python3 scripts/pokopia.py prepare --from PATH`.
The desktop UI exposes the same import, build, profile and launch controls.

## Requirements

Nebby does **not** provide games, ROMs, keys, firmware, saves, copyrighted game assets, or translated retail game code.

You must provide your own compatible decrypted dump. Supported input formats include decrypted CXI/NCSD containers; region and revision must match the selected title profile.

The current prebuilt desktop bundle requires:

- Linux x86_64 with glibc 2.39 or newer, such as Ubuntu 24.04
- An X11/Wayland desktop
- A working Vulkan GPU driver

Older distributions require a source build. Bundled libraries do not replace glibc or GPU drivers.

Building native game code also requires a C/C++ compiler, Rust/Cargo, CMake 3.30 or newer, and Vulkan/SDL development dependencies. Bundled recompilation tools do not replace these build dependencies.

On Ubuntu/Debian, native renderer development packages include `libsdl2-dev`, `libvulkan-dev`, `libshaderc-dev`, `libzip-dev`, `nlohmann-json3-dev`, `libspdlog-dev` and `zlib1g-dev`, plus `build-essential` and `ninja-build`. Install a sufficiently recent CMake separately if your distribution ships an older version.

## Saves and Troubleshooting

Saves use separate profiles; existing saves are never imported automatically. Select the native profile root containing `savedata/` and `secure-values/`, not the individual `main` file.

Use **View log** for launch and build errors. Audio may stutter on slower hardware. Experimental titles may fail to boot or encounter unsupported services.

## Nebby 2.0 desktop UI (Tauri)

The new visual frontend lives in `crates/nebby-tauri` and uses a local HTML/CSS/JS
shell with a Rust Tauri bridge. It provides the grouped library sidebar, logo
hero, Overview/Saves/Mods/Online/Graphics/Controls tabs, mod cards and settings,
Nextendo profile/account views, import and game-file modals, toasts, build
progress events, controller-focus navigation and per-game controller remapping.
Pokopia and Zakuro are wired into the same shell with their real build/import/
launch paths. Controller remapping supports button capture and dropdown fallback;
unsupported backends keep their controls hidden rather than presenting fake settings.

Run it with:

```sh
cargo run -p nebby-tauri
```

The existing egui launcher remains available as `cargo run -p nebby-ui`. Tauri
reuses the same library, config, mod, save and runtime backends; no recompilation
backend was replaced.

## Switch / built-in native runtime

Select **Pokémon Violet** or **Pokémon Scarlet** to use the built-in Switch runtime. The runtime
translates the game's ARM64 code ahead of time into native C for your CPU and
runs it directly on Vulkan; no emulator runs during play. It supports the
4.0.0 update for both titles.

Nebby is the launcher UI. It keeps its library, profile, mod, save and online
presentation, and drives the runtime through its documented command line and data
root:

- **Game files** points at your own `.nsp`/`.xci` plus `prod.keys`, or at an
  extracted `exefs/` + `romfs/` folder. Nothing is downloaded.
- **Prepare / Build** runs the runtime's `--prepare` step in the configured data root.
- **Play** runs the runtime's `--play` path against the prepared data root.
- **Mods** use the runtime's shared `mods/<name>/romfs` library. Nebby installs,
  reorders and toggles them, writes `mods_order` / `mods_off` /
  `mods_violet_off` / `mods_scarlet_off` in `larecomp.ini`, and refuses
  code-changing mods just like the runtime.
- **Saves** follow the runtime's `save/save_0` (Violet) and `save/scarlet/save_0`
  (Scarlet) layout. Nebby can back up, restore and import them without
  overwriting the originals.
- **Nextendo Online (BETA)** is off by default. Sign-in is built into Nebby:
  OAuth 2.0 PKCE opens in the browser, the account is stored in a private
  `0600` session file under Nebby's data root, and the linked account appears
  as a circular profile button in the top-right corner. When Online is on,
  Nebby hands the session to the built-in runtime in its child process.
  No separate launcher window is opened.
- **Graphics & display** edits the runtime's own `larecomp.ini` keys. Unknown keys
  and comments are preserved.

The third-party Switch runtime source is vendored under `vendor/pokev-recomp`
and compiled into the Nebby executable. Nebby launches its own child process;
there is no separate launcher or user-supplied runtime executable. Legal
attribution for PokeV-Recomp is retained in `THIRD_PARTY_NOTICES.md`. Games,
keys and generated native game code are never downloaded or bundled by Nebby.
The original game files and original saves are left untouched.

The first Prepare copies the runtime generator, headers, HLE table and fonts
from the vendored source into the selected data folder. The generator wrapper
uses `uv` or `python3` to create a private `tools/venv` with Unicorn when one is
not already present; that is the runtime's code-generation dependency, not a
retail game component. If the machine is offline, create that venv once and
Prepare will reuse it.

Nextendo sign-in appears in Switch settings. After sign-in, a circular profile
button appears in the top-right corner; clicking it opens the account viewer.
The session stays in Nebby's data root and is passed to the embedded runtime
only when Online is enabled.

Nextendo controls the name shown on its browser consent screen. To use the
`gradenGnostic` name there, register a public Nextendo desktop OAuth app under
that name with a loopback `/callback` redirect and the `identity` and
`game.matchmaking` scopes, then launch Nebby with `NEBBY_NEXTENDO_CLIENT_ID`
set to its public client ID. Without that setting Nebby still uses the
upstream registration. Custom-client sign-in and token renewal have not been
verified; the built-in runtime refresher still uses the upstream client ID.

## Switch graphics settings

For Switch titles, expand **Graphics & display** below Switch settings. Options
are written to the Switch runtime's `larecomp.ini`: resolution, upscaler, anti-aliasing,
shadows, ambient occlusion, indirect light, 60 FPS and audio. Restart the game
to apply changes. 60 FPS is the runtime's dynamic timing mode, not a guarantee.

## Project Goals

Nebby provides native recompilation and launch tooling for Nintendo 3DS, Switch and Switch 2 Pokémon titles from one launcher.

The shared architecture covers recompilation tooling, rendering, input, filesystem, audio, mod loading, save management and platform integration. Switch integration uses the built-in PokeV runtime; Pokopia uses its own Linux static-recompilation backend. Additional 3DS titles remain experimental through Zakuro, and DS support is not available.

## Status

Moon (Linux desktop and Android), Violet/Scarlet and the private Pokopia backend are usable; Alpha Sapphire is a native preview on Linux; other 3DS titles are experimental. Expect ongoing fixes, incomplete edge-case support, further Android work for other titles, and untested Windows setups.

## Credits

Nebby builds on and/or integrates work from projects including:

- [3dsrecomp](https://github.com/fearkov/3dsrecomp) — Nintendo 3DS static recompilation; upstream declares MIT in Cargo.toml
- [Zakuro](https://github.com/fearkov/zakuro) — compatibility runtime and behavioral reference
- [TriAevum](https://github.com/coccofresco/TriAevum) — native 3DS/PICA rendering and shared runtime architecture

See [licensing and component scope](LICENSE.md), [third-party notices](THIRD_PARTY_NOTICES.md), and `licenses/`. Preserve the applicable licenses, notices, and corresponding source when redistributing packages. The 3dsrecomp MIT declaration does not relicense other components.

## Legal

Nebby is an independent fan-made/open-source project and is not affiliated with Nintendo, The Pokémon Company, or Game Freak.

No copyrighted game files are included or distributed by this project. Users are responsible for providing their own legally obtained game data.
