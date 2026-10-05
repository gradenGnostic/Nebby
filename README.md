# Nebby

Personal-server checkout: artwork, the generic native SDK under `workspace/`,
Linux runtime shared libraries under `lib/`, and both managed tools are included
in Git. Paths resolve from the checkout/executable, not another development tree.
Run `cargo run --release -p nebby-ui`. Import your compatible game dump before
Build/Update. Existing missing workspace settings automatically select the
bundled SDK. Native builds still need the C/C++/Rust and CMake/development
dependencies described below; games and generated game code are not in Git.
The included community artwork is for this personal server, not cleared for a
public release.

The personal-server source checkout includes Linux x86_64 executables at
`tools/3dsrecomp/3dsrecomp` and `runtimes/zakuro/zakuro`; cloning does not require
building these tools separately. They are generic tools, not a Moon game build.
Their donor notices remain under `licenses/`. Other host architectures need
matching tool builds; these binaries are not universal or Android executables.

A game library, recompiler frontend and mod manager for Nintendo 3DS Pokémon.
Linux-first Rust desktop launcher using egui/eframe; native Moon uses NRI/Vulkan.

## Support policy

- Native: Pokémon Moon EUR base v1.0 only. Normal Play uses the independent
  native CTR runtime, native filesystem/input/audio and TriAevum renderer.
  Native failures are reported; no automatic Zakuro fallback.
- Experimental / Zakuro only: Pokémon Sun, Ultra Sun, Ultra Moon, X, Y,
  Omega Ruby and Alpha Sapphire. These are not native-supported games.
  No experimental retail dump has been launch-tested in this redesign yet.

Import your own decrypted compatible CXI/NCSD dump using Import game.
Identity comes from NCCH metadata and executable hash, not filenames.
Imports and keyboard mappings persist per title. Build / Update Recomp invokes
managed 3dsrecomp analysis/generation and the independent native build without
blocking the UI. View log exposes details. Existing generated Moon archives and
Cargo incremental builds are reused. Recompilation caches validate the game,
tool, overrides and generated archive; runtime/source changes mark builds outdated.
Clean-machine public packaging remains under validation.

No ROMs, keys, firmware, generated retail code or saves are distributed by the
public project. Supply your own game data. See THIRD_PARTY_NOTICES.md and
assets/ATTRIBUTION.md before preparing a public release.

![Real Nebby library UI](docs/screenshots/library.png)

## Run

```sh
cd nebby
cargo run -p nebby-ui
# Headless diagnostics / exact command plan / real actions:
cargo run -p nebby-cli -- status
cargo run -p nebby-cli -- plan
cargo run -p nebby-cli -- build
cargo run -p nebby-cli -- launch
```

Set `POKEMOON_WORKSPACE` on first run or browse in the app. Defaults to the
sibling `pokemonMoondecomp`. `NEBBY_DATA_DIR` overrides local `data/`.
No existing game saves are imported, rewritten or deleted. To use an existing
native profile, select its **root** (the directory containing `savedata/` and
`secure-values/`), not the `main` file. Default is an isolated fresh Nebby profile.
Moon native saves are separate from Zakuro storage. Native DSP and host PCM
output are active; audio may stutter on weak hardware. Native input and services
are required by the independent Moon executable.

## Structure

- `nebby-core`: serde manifests, configuration, validation and command plans;
  storage/build/launch traits without OS APIs.
- `nebby-desktop`: disk persistence, file detection, native process execution,
  redirected build/runtime logs and folder opening.
- `nebby-ui`: native cosmic library/sidebar, Native/Experimental sections,
  title details, import/build/play, graphics controls, settings and logs.
- `nebby-cli`: same core plans and desktop implementation without a GUI.
- `nebby-android-stub`: SAF document URI access and activity/runtime contracts;
  never interprets content URIs as Linux paths. An Android shell can share the
  manifests/config and provide its own storage/runtime adapters. JNI and mobile
  runtime packaging are intentionally not implemented.
- `titles/*.json`: title ID, identity, relative data/build/runtime paths and
  capability metadata. Add other titles here once matching builds exist.
- `mods/catalog.json`: supported titles/platforms, availability and environment
  bindings. Planned mods are disabled, not fake active patches. Installed trusted
  descriptors can specify non-conflicting runtime environment flags.
  **Runtime Trace** is a working diagnostic mod. Use **Import mod descriptor**
  for trusted JSON descriptors with `available: true` and nonempty `environment`.
  Imports persist in `data/mods/installed.json`; core validation rejects runtime
  flag conflicts and incompatible title/platform combinations before launch.
- `data/configs`, `profiles`, `builds`, `shader-caches`, `mods`, `logs`: predictable
  launcher data layout. Existing game builds remain in the authoritative workspace.

Build/Update invokes managed `3dsrecomp analyze` and, when the verified cache is
not current, `3dsrecomp port` with the native input overrides. Packaged SDK builds
also compile native CTR services, filesystem and the production renderer through CMake,
then build the independent runtime using incremental Cargo. Generated game code
and build caches remain local. Desktop build prerequisites include a C/C++ toolchain,
Rust/Cargo, CMake 3.30+ and the SDK's Vulkan/SDL development dependencies; missing tools
produce an actionable build failure, never an automatic Zakuro launch.
Buttons start real processes asynchronously, prevent duplicate app-owned jobs,
report exit status and retain logs. Closing Nebby does not kill a running game.

The staged native build has been launched from Nebby with a copied save:
loading, field movement, a normal menu and orderly quit were verified in dual-screen
mode. Experimental backend routing has structural tests; real experimental-title
gameplay remains unverified without a compatible user-owned test dump.

## Branding

The current launcher uses original procedural crescent/star branding and abstract
title artwork; no scraped Pokémon artwork is bundled. See
[asset provenance](assets/ATTRIBUTION.md). Earlier Cosmog bitmaps have unknown
redistribution rights: they remain untracked, ignored local development assets,
are not used by the redesigned launcher, and must not be packaged without permission.
No retail game data, translated retail code or save files are included in the
public repository/package candidate.

## Next

Binary patch installation, build variants,
shader-cache inspection/clear, richer multiple-profile selection and Android UI.
Existing shader cache behavior remains runtime-owned; Nebby reserves cache metadata
storage without pretending to override unsupported runtime cache paths.
