# Nebby

A desktop launcher for Nintendo 3DS Pokémon games, with static recompilation,
native runtime support and an experimental Zakuro backend.

## Supported games

- Pokémon Moon EUR v1.0: native runtime and TriAevum/NRI/Vulkan rendering.
- Pokémon Alpha Sapphire EUR Rev2: native runtime in development; field and
  save compatibility are not yet verified.
- Other listed games: experimental Zakuro support. Compatibility varies.

Supply your own compatible, decrypted game dump. Nebby does not include ROMs,
firmware, encryption keys, saves or translated retail game code.

## Linux

The current prebuilt package requires Linux x86_64 with glibc 2.39 or newer
(for example, Ubuntu 24.04), an X11/Wayland desktop and a working Vulkan driver.
Older distributions need a source build; bundled libraries do not replace glibc
or GPU drivers.

Extract the release folder and run `./LaunchNebby.sh`. Keep its folders together:
the launcher uses the included Zakuro and 3dsrecomp executables. Import your game,
then choose **Build / Update Recomp** and **Play**.

Native recompilation requires a C/C++ compiler, Rust/Cargo, CMake 3.30 or newer,
and Vulkan/SDL development dependencies. Missing dependencies appear in the
build log. Desktop executables target Linux x86_64, not Android.

## From source

```sh
cargo run --release -p nebby-ui
```

The bundled `workspace/` supplies the native SDK. Managed tools live in
`tools/3dsrecomp/` and `runtimes/zakuro/`. `NEBBY_DATA_DIR` selects another data
directory; `NEBBY_APP_ROOT` overrides the application resource root.

## Saves and troubleshooting

Saves use separate profiles. Existing saves are never imported automatically.
Select a native profile's root—the directory containing `savedata/` and
`secure-values/`—rather than its `main` file.

Use **View log** for errors. Native Moon does not silently fall back to Zakuro.
Audio may stutter on slower hardware. Experimental games may fail to boot or
require unsupported services.

## Credits and licensing

Nebby uses 3dsrecomp, Zakuro, TriAevum, NRI and other open-source components.
See [third-party notices](THIRD_PARTY_NOTICES.md), `licenses/`, and
[artwork attribution](assets/ATTRIBUTION.md). Keep notices with redistributed
packages. Public-release packaging is being checked before publication.
