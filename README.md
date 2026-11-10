<p align="center">
  <img width="256" height="256" alt="nebby" src="https://github.com/user-attachments/assets/0fe7b8ee-595e-4779-b304-04d092dde288" />
</p>

# Nebby

Nebby is a launcher, recompiler, and mod manager for Pokémon games, with Nintendo 3DS backends, Switch support through Nemo, and a Linux x86-64 static recompilation backend for Pokémon Pokopia on Switch 2.

It is designed to make recompiling, configuring, modding, and launching supported games as simple as possible. Nebby uses [3dsrecomp](https://github.com/fearkov/3dsrecomp) for native recompilation and provides a Zakuro-based compatibility backend for experimental titles before native replacements are available. Native Pokémon Moon does not silently fall back to Zakuro.

> [!NOTE]
> Nebby is an experimental project and is still under active development. It has only been tested on Linux. I don't use Windows, so Windows support is untested. Android remains in development.

## Features

- **Pokémon Pokopia:** generate, incrementally compile, and launch the private static recompilation inside Nebby. The patched source is vendored at `vendor/pokopia-static-recomp`; game data and generated builds stay private. See [Pokopia setup and commands](docs/POKOPIA.md).

- Recompile supported Nintendo 3DS games with **3dsrecomp**
- Launch and manage native-recompiled games
- **Zakuro compatibility backend** for experimental titles
- Per-game profiles and configuration
- Mod management
- Resolution and graphics settings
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

Nebby's mod system supports game/version/platform compatibility declarations. Pokémon Moon work includes modern camera controls and an unfinished single-screen layout.

Further planned features include widescreen, 60 FPS patches, UI improvements, gameplay tweaks, and title-specific enhancements. These are development goals, not a promise that every listed mod is ready.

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
Left stick controls movement. Nemo also supports right-stick camera input.
Deadzone and Xbox, PlayStation or Nintendo labels are configurable. **Auto**
follows the last keyboard/controller input while this panel is open.

These labels appear in Nebby; original in-game Nintendo button artwork is not
replaced. Restart the game after changing bindings. Older runtimes need an update.

Alpha Sapphire uses the shared native runtime with its own title profile and isolated renderer/service builds. Import the compatible EUR Rev2 dump, choose Build / Update Recomp, then Play. Moon's renderer and existing saves are not replaced. The tested checkpoint reaches the moving-truck interior, permits movement and saves/reloads successfully; battles and later areas remain unverified. Unrecompiled ARM paths use the independent portable interpreter. Controls use native CTR HID/shared memory, not Moon's direct game-side input wrapper; neither path requires Zakuro. Audio underruns remain. Offline startup may show a native “Communication failed” dialog; acknowledge it to continue. Other titles may be experimented with through Zakuro before they receive native implementations.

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

## Switch / Nemo preview

Select Pokémon Violet to use Nemo. Violet is the tested title; other imported Switch titles remain unverified. Nemo currently uses hybrid AOT recompilation and interpreter/JIT fallback, not a fully source-native runtime.

Import an existing extracted title folder containing `exefs/` and `romfs/`, or a base-game NSP, XCI, or NCA. Container extraction uses optional [hactool](https://github.com/SciresM/hactool); install the local tool with `bash scripts/prepare-switch-extractor.sh`, or set its executable path in Switch settings. Supply your own compatible `prod.keys`. Rights-encrypted content also needs your own `title.keys` in hactool's standard `~/.switch/` location. No games or keys are downloaded.

A separately prepared Violet 4.0.0 install can be launched with
`python3 scripts/run-violet-update.py`. Its local path lives in
`data/configs/violet-update.json`; the launcher verifies the prepared runtime,
ExeFS and control metadata and requires a separate copied user directory.
Use `--check --verify-resources` to also verify the extracted RomFS hashes.
The normal Nebby base-game launch remains intact. This uses the standard Switch
profile; native Switch 2 enhancements are not enabled. See
[the verification notes](docs/VIOLET_400.md).


Imports validate NPDM title identity and NSO metadata. Original dumps are left untouched; extracted files go into Nebby's private data directory. Updates/DLC alone and NSZ/XCZ are unsupported. Encrypted retail-container extraction still needs end-to-end testing with compatible user data.

Nemo source is included as the pinned `runtimes/nemo/source` submodule. After pulling, run `git submodule update --init --recursive`; for a fresh clone use `git clone --recurse-submodules`. Nebby detects it automatically. The Linux x86_64 `nemo-recomp` tool is included under `tools/nemo/`.

Import your game, then choose Build / Update Switch Recomp. On a fresh checkout this prepares pinned open-source runtime dependencies and creates a separate per-title build from your own game data. CMake 3.31+, Ninja and the development packages listed in Nemo's README are required. Games, keys and precompiled retail game code are not included. An existing Nemo executable/source can still be selected in Switch settings. Nemo saves remain in the executable's portable `user/` folder; saves are not automatically moved between builds. Nebby prevents starting another Nemo instance while one is already running.

## Nemo graphics settings

For Switch titles, expand **Graphics & display** below Switch settings. Each game saves its own internal resolution (25–200%), texture detail, anisotropic filtering, anti-aliasing, upscaling filter, VSync and shader-cache settings. Restart the game to apply changes. Older Nemo builds are rejected when advanced overrides are selected rather than silently ignoring them.

Texture detail selects existing mipmaps; it does not replace textures or reduce their allocations. Render distance remains controlled by the game and is not adjustable yet. Lower graphics settings do not resolve CPU recompilation bottlenecks.

## Project Goals

Nebby is starting with Nintendo 3DS Pokémon games, with plans to support Nintendo DS and Nintendo Switch Pokémon games in the future.

The shared architecture covers recompilation tooling, rendering, input, filesystem, audio, mod loading, save management, and platform integration. Switch integration is an experimental Nemo preview; DS support is not available yet. Additional titles and platforms still need implementation and testing.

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
