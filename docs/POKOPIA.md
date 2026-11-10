# Pokémon Pokopia in Nebby

Pokopia uses its own `pokopia_static` backend. It runs as a separate native process and does not use Nemo or the 3DS runtime. The current desktop target is Linux x86-64 with AVX2 and Vulkan. An Android ARM64 development build exists, but its current gameplay performance has not been measured on a phone in this checkout. The supported private input is Pokopia 2.0.1a, title ID `0400A3A01EE4C000`.

## Launch on this machine

```sh
cd /home/granddijay/Nebby
./target/release/nebby-ui
```

Select **Pokémon Pokopia** under **Native Switch 2**, then **Play Pokopia**. **Build / Update Recomp** compiles changed sources. **Regenerate & build** runs the guest-code generator before compiling.

**Low-end Performance Mode** is a persisted checkbox in the Pokopia page. Desktop defaults it off; Android defaults it on when no private setting exists. It changes real runtime values, not just a label: earlier texture eviction (70% desktop / 20% Android), +1 mip bias and 1x anisotropy on mipmapped colour samplers, and a 125 Hz gamepad refresh cap. It also requests 75% internal resolution on desktop and 0.3x on Android; the current desktop workspace lacks the generated resolution patch sets, so only the Android scale takes effect today. Selecting the mode forces `TOTK_LOW_END=1`; explicit sub-settings in `totk.ini` or the environment still win.

From the CLI, `./target/release/nebby-cli pokopia launch -- --low-end` applies the same desktop profile. Android exposes the switch in the library page; its in-game Graphics preset can override the resolution for a session.

The same pipeline is available from the command line:

```sh
./target/release/nebby-cli pokopia status
./target/release/nebby-cli pokopia build
./target/release/nebby-cli pokopia launch
./target/release/nebby-cli pokopia build --regenerate
```

Runtime arguments follow `--`, for example:

```sh
./target/release/nebby-cli pokopia launch -- --profile /path/to/isolated-profile --seconds 100
```

Default saves are in `workspace/pokopia/profiles/default`. This is an independent copy of the previous working profile. Testing uses `profiles/test-integration`; a pre-test copy is retained at `profiles/imported-backup`. The original external project and saves remain intact.

## Workspace and recompilation

Everything specific to the imported game is under the ignored `workspace/pokopia/`: consolidated v12 runtime sources, ExeFS, RomFS, generated C, object cache, pinned Opus 1.3.1 sources and static library, shader translator, SDL library, executable and profiles. Builds and launches do not depend on the original external project's paths.

The pipeline requires Python 3, Clang/Clang++, make, a C/C++ toolchain, Vulkan/SDL3/zstd development libraries and static libstdc++. Generation requires the private Python environment:

```sh
python3 -m venv workspace/pokopia/.venv
workspace/pokopia/.venv/bin/pip install -r scripts/pokopia-requirements.txt
```

`pokopia generate` regenerates C from the owned ExeFS. `pokopia build` checks input identity, regenerates when generator sources change, rebuilds changed objects, and links atomically. `build --full` recompiles every generated and runtime object; it can take substantially longer. The imported generated-object cache is checked by source, ABI headers, compiler flags and object hashes. Failed compilation/linking preserves the last executable. A workspace lock prevents simultaneous building and playing. `pokopia verify --full` hashes the complete RomFS as well as ExeFS.

On a fresh Nebby checkout, the importer accepts the existing tested v12 development workspace, rather than arbitrary NSP/XCI files:

```sh
python3 scripts/pokopia.py prepare --from /path/to/pokopia-native-dev
```

This copies owned game data and the prepared source/dependency snapshot; it refuses to overwrite an imported workspace. Set up the private Python environment, then build. The UI offers the same import through a folder picker. Public Nebby sources do not include the private input snapshot, generated game code, executable, game assets, keys or saves.

## Verification on 2026-11-03

The migrated workspace rebuilt all 94 runtime objects and pinned Opus locally. Generation produced 200,431 functions across 331 C chunks with zero unsupported instructions; regenerated C matched the imported C byte for byte. One generated chunk was also compiled locally to exercise the uncached compiler path. A full cold compile of all generated chunks was not repeated.

A launch through Nebby's CLI reached the actual 3D world, terrain, characters and UI and presented 5,762 frames over the 100-second run, with zero Vulkan validation errors, shader failures or unimplemented NVN calls. The later measured movement interval averaged 54.9 FPS with a 20.7 FPS 1% low, including long stalls; steady intervals reached roughly 59 FPS. The default is a 60 FPS target, not a locked 60 FPS claim. The existing v12 audio implementation is retained; this migration test does not independently certify audible playback.

Evidence: `evidence/pokopia-integration/`, including `gameplay.png`, sequential screenshots, generation comparison, build logs, pipeline tests and Rust tests. The default save, settings, and other library entries were checked unchanged after testing.

## Runtime profiling

See [POKOPIA-PERFORMANCE.md](POKOPIA-PERFORMANCE.md) for diagnostics, exact frame percentiles, report export and reproducible compiler experiments. The extreme runtime campaign evidence is under `evidence/pokopia-extreme/`; its original executable remains `workspace/pokopia/build/pokopia-pre-extreme`.

## Disable shadows

The Pokopia page has an independent persisted **Disable shadows** checkbox
(default off). Android offers the switch on the library page and a **Shadows
(restart)** item in the in-game menu. Restart Pokopia after changing it. CLI:
`python3 scripts/pokopia.py launch --no-shadows`; runtime: `TOTK_NO_SHADOWS=1`.

This removes dynamic cast-shadow draws into comparison-sampled D16 shadow
atlases. Their normal clears remain and atlas comparison sampling reports fully lit visibility, while main scene depth, occlusion depth,
terrain, UI and lighting passes remain enabled. Baked lighting and ambient
occlusion may still look like shadows. This is separate from `TOTK_SHADOW`,
which controls guest-memory shadow buffers and must not be disabled to change
visual quality. No fixed guest addresses or texture dimensions identify the
atlases. Actual A25 FPS gains still require testing on the phone.
