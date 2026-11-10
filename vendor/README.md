# Vendored Pokopia static-recomp source

This directory contains the Pokopia-patched DKB/TotK Recomp source tree used by
Nebby's `pokopia_static` backend.

- Base project: `github.com/Lucas-blip-png/dkb-pc-recomp`, branch `bananza`,
  commit `75d5e7b`.
- Pokopia adaptations are the working-tree changes and new files from the
  owned `pokopia-native-dev` workspace (`HANDOFF.md`,
  `POKOPIA_STATIC_RECOMP.md`, runtime headless stubs, Pokopia tests and
  tooling).
- License: GPL-3.0-or-later, with MIT-licensed portions. The original
  `LICENSE`, `LICENSE-MIT`, `THIRD_PARTY_NOTICES.md` and source-file notices
  are retained verbatim.

Explicitly **not** included: ExeFS/RomFS or any game data, generated C,
object/build outputs, toolchain downloads, keys, saves, or the 6.8 GB
`romfs.bin`.

Building or launching still requires an owned Pokopia workspace. Nebby's
`scripts/pokopia.py` and `docs/POKOPIA.md` describe the import and build
pipeline; none of the private inputs are distributed here.
