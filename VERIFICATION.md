# Local verification — 2026-10-03

## Scope / preservation

Separate repository: `nebby/` (development sibling of `pokemonMoondecomp/`).
Authoritative Moon source/runtime remain in the sibling `pokemonMoondecomp`.
Baseline commits: pokemoon `3d8bfef`, Zakuro `75c4e66`, TriAevum `7504fa7`.
Existing dirty source files were preserved; no runtime/input/renderer source was
edited. Nebby's Build button performed the existing incremental native-FS port
build, retaining the existing target directory. No resets, cleanup or pushes.

## Gates

```sh
cargo build -j2
cargo test -j2
target/debug/nebby-cli status
target/debug/nebby-cli plan
```

GUI started on real Linux X11/Intel graphics, not a mockup. Branded transparent
asset appears in the header and window icon; runtime switches reflect config.
Build button launched Cargo and completed successfully in 32.44 seconds.
Play button spawned PID 22541; real Pokémon Moon language screen rendered through
TriAevum with 28,148 accepted draws / 300 presented frames in the first recorded
counter snapshot. Loaded 188,195 recomp entry points / 115 modules. Native HID
bypass logged enabled. Native FS legacy call count remained zero. The game used
Nebby's isolated fresh profile, not the owner's existing save. Test game was closed
through its own window; its PID subsequently disappeared.

GUI Runtime Trace checkbox enabled real `RUST_LOG` binding; Native Renderer off
produced `POKEMOON_RENDERER=zakuro`. Closed and restarted Nebby; both settings and
their exact CLI execution plan persisted. Restored Native Renderer on and tracing
off afterward. Core tests also enforce required features, unknown/unavailable mods
and environment conflicts; desktop tests cover persistence, unsafe storage keys,
failed process launch and imported descriptor durability. Android contracts compile
as a workspace member without desktop APIs/dependencies.

## Local artifacts (ignored, not published)

- `evidence/nebby-final.png`: themed UI, runtime/mods/actions/detected files.
- `evidence/nebby-persisted-toggles.png`: state after restart.
- `evidence/moon-launched-by-nebby.png`: real Moon screen, visually inspected.
- `data/logs/build.log`, `data/logs/launch.log`: actual child process output.
- `data/builds/build-plan.json`, `launch-plan.json`: exact execution plans.
- `/tmp/nebby-build.log`, `/tmp/nebby-tests.log`: compiler/test evidence.

Future single-screen/widescreen/60 FPS/camera patches remain disabled until real
implementations exist. Android is groundwork only. Full recomp generation remains
future orchestration; current Build updates the existing static recomp runtime.
