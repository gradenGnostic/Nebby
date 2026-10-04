# Nebby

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
Cargo incremental builds are reused. Clean-machine packaging and fresh-generation
validation remain in development.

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
- `nebby-ui`: custom indigo/lilac/gold RPG-menu theme, icon, collection,
  runtime switches, mod catalog, build/play, folder pickers and asset status.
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

Build/Update invokes incremental `cargo build --release -j2` on the working native
filesystem port, retaining its existing target directory and generated recomp.
It updates the runtime; full ROM analysis/code-generation orchestration is future
work. Buttons start real processes asynchronously, prevent duplicate app-owned
jobs, report exit status and retain logs. Closing Nebby does not kill a running game.

## Branding

`assets/nebby-original.jpg`: downloaded user-specified Pinterest image:
https://i.pinimg.com/736x/10/5e/8d/105e8d4544d3a1d21be202c934576c00.jpg

`assets/nebby.png`: transparent-background adaptation using the built-in imagegen
tool, used in both the app header and native window icon. Prompt: remove only the
baked checkerboard, preserve Cosmog colors/shape/stars/crescent/droplets, clean
transparent app-icon edges. The adaptation slightly varies the illustration.
Original artist/license unknown; Pokémon imagery remains its owners' property.
Do not redistribute branded assets without appropriate permission. No retail
game data, translated retail code or save files are included in this repository.

## Next

Binary patch installation, full recomp generation wizard, build variants,
shader-cache inspection/clear, richer multiple-profile selection and Android UI.
Existing shader cache behavior remains runtime-owned; Nebby reserves cache metadata
storage without pretending to override unsupported runtime cache paths.
