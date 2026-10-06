# Linux packaging

The desktop bundle includes Nebby, Zakuro, 3dsrecomp, the native SDK and shared
libraries. It never includes game dumps, saves or generated game executables.

Resources resolve relative to the installed executable. `LaunchNebby.sh` sets
the bundle's resource, SDK and library paths. GPU drivers come from the host.
Native game builds still require the development tools listed in the README.

## Prepare a bundle

1. Build `nebby-ui` in release mode.
2. Run `scripts/stage-desktop.sh NEW-output-directory`.
3. Export the native SDK and renderer dependencies using
   `export-native-sdk.py` and `export-sdk-dependencies.py`.
4. Collect shared libraries with `stage-libraries.py`; use independent copies,
   not hardlinks, when patching library search paths.
5. Preserve licenses, corresponding sources and notices for every component.
6. Run `audit-stage.py` and `write-package-manifest.py` against the bundle.
7. Test the extracted bundle from another directory without development-path
   environment variables, then test importing, building and launching a game.

`audit-public.py --current-tree-only` checks tracked source files. The full
history audit also detects excluded material retained in earlier commits.
Do not publish private development history containing uncleared artwork.

## Outstanding release checks

The upstream 3dsrecomp manifest declares MIT; its available metadata is recorded
in `licenses/3dsrecomp/NOTICE.md`. Bundled dependency source coverage is audited
separately. Preserve applicable notices and corresponding source with the bundle.
Passing a content or path audit does not establish license compliance.

Public publication requires the maintainer's review and approval.
