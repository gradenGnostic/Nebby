<p align="center">
  <img width="256" height="256" alt="nebby" src="https://github.com/user-attachments/assets/0fe7b8ee-595e-4779-b304-04d092dde288" />
</p>

# Nebby

Nebby is a launcher, recompiler, and mod manager for Pokémon games, with Nintendo 3DS backends, native Switch support through a built-in native runtime, and a Linux x86-64 static recompilation backend for Pokémon Pokopia on Switch 2.

It is designed to make recompiling, configuring, modding, and launching supported games as simple as possible. Nebby uses [3dsrecomp](https://github.com/fearkov/3dsrecomp) for native recompilation and provides a Zakuro-based compatibility backend for experimental titles before native replacements are available. Native Pokémon Moon does not silently fall back to Zakuro.

> [!NOTE]
> Nebby is an experimental project and is still under active development. It has only been tested on Linux. I don't use Windows, so Windows support is untested. Android remains in development.

## Features

- **Pokémon Pokopia:** generate, incrementally compile, and launch the private static recompilation inside Nebby. The patched source is vendored at `vendor/pokopia-static-recomp`; game data and generated builds stay private.

- Recompile supported Nintendo 3DS games with **3dsrecomp**
- Launch and manage native-recompiled games
- **Zakuro compatibility backend** for experimental titles
- Per-game profiles and configuration
- Mod management
- Resolution and graphics settings
- **Global Settings:** persistent spatial-upscaling preferences and process-local,
  version-aware lsfg-vk frame generation for compatible Vulkan game processes.
  Your own Lossless Scaling DLL is required and never bundled. Unsupported paths
  retain normal gameplay; interpolation is not a promise of higher real FPS.
- Separate save profiles
- Linux desktop support
- Cross-platform architecture, with Android support in development
- Designed to support multiple Nintendo 3DS Pokémon games

## Planned Game Support

Nebby is being designed around the Nintendo 3DS Pokémon titles:

- Pokémon X
- Pokémon Y
- Pokémon Omega Ruby
- Pokémon Alpha Sapphire
- Pokémon Sun
- Pokémon Moon
- Pokémon Ultra Sun
- Pokémon Ultra Moon

Current native targets:

| Game | Compatible version | Status |
| --- | --- | --- |
| Pokémon Moon | EUR base v1.0 | Native runtime; gameplay and save/load working |
| Pokémon Alpha Sapphire | EUR Rev2 | Native preview; intro, moving-truck field movement, menus and save/reload verified |

Other listed titles use the experimental Zakuro backend. Listing a game does not guarantee that it boots or plays correctly.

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

Pokémon Moon uses the native runtime with TriAevum/NRI/Vulkan rendering. It does not require the Zakuro runtime. Zakuro remains available for experimental titles.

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

Nebby is being built with Android support in mind. ARM64 runtime work exists, but Android gameplay is not yet verified as working; current builds may black-screen.

The intended Android experience is:

```text
Install Nebby
    ↓
Import your own compatible game dump
    ↓
Select Pokémon game
    ↓
Play
```

The goal is to prepare native ARM64 builds without requiring compilation on the phone. Per-game home-screen shortcuts are also planned.

## Current Development

**Pokémon Moon is the primary working native target.**

Current Pokémon Moon work includes:

- Native-recompiled game execution
- Native Vulkan rendering through TriAevum and NRI
- Native keyboard/controller input and touch
- Native filesystem and save support
- Native GSP/PICA and DSP/audio handling
- Native memory, CTR services, kernel objects, scheduler, and bootstrap
- Native host window and audio output
- Resolution configuration and Nebby launcher integration
- Mod infrastructure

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

Nebby is starting with Nintendo 3DS Pokémon games, with plans to support Nintendo DS and Nintendo Switch Pokémon games in the future.

The shared architecture covers recompilation tooling, rendering, input, filesystem, audio, mod loading, save management, and platform integration. Switch integration uses the built-in native runtime; DS support is not available yet. Additional titles and platforms still need implementation and testing.

## Status

**Very experimental.**

Expect bugs, incomplete game support, breaking changes, and unfinished platform integrations.

## Credits

Nebby builds on and/or integrates work from projects including:

- [3dsrecomp](https://github.com/fearkov/3dsrecomp) — Nintendo 3DS static recompilation; upstream declares MIT in Cargo.toml
- [Zakuro](https://github.com/fearkov/zakuro) — compatibility runtime and behavioral reference
- [TriAevum](https://github.com/coccofresco/TriAevum) — native 3DS/PICA rendering and shared runtime architecture

See [licensing and component scope](LICENSE.md), [third-party notices](THIRD_PARTY_NOTICES.md), and `licenses/`. Preserve the applicable licenses, notices, and corresponding source when redistributing packages. The 3dsrecomp MIT declaration does not relicense other components.

## Legal

Nebby is an independent fan-made/open-source project and is not affiliated with Nintendo, The Pokémon Company, or Game Freak.

No copyrighted game files are included or distributed by this project. Users are responsible for providing their own legally obtained game data.
