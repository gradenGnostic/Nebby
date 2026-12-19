# Optional local lsfg-vk backends

`scripts/install-lsfg-backend.py EXTRACTED_PREFIX [--version v1|v2]` imports
the recognized layer manifests and ELF libraries into ignored
`data/graphics/lsfg-vk/v1` or `v2`. The source prefix contains `lib/` and
`share/vulkan/implicit_layer.d/`. `--release` records a caller-supplied release
identifier; `--notice PATH` retains an additional upstream text notice.
Root-level LICENSE/NOTICE text files in the prefix are retained automatically.
Existing installations are preserved and must be moved or removed explicitly
before replacement. The receipt records file hashes, absolute library paths,
disable switches and manifest/ELF-header validation. It does not certify GPU
compatibility, loaded dependencies, frame generation or presentation rate.

Upstream: https://github.com/PancakeTAS/lsfg-vk

- The investigated v1 checkout identifies as `v1.0.0` (locally modified checkout)
  and declares MIT in `LICENSE.md`, copyright (c) 2025 lsfg-vk.
- The investigated v2 checkout at `21fbd1b` declares Creative Commons
  Attribution-NonCommercial-NoDerivatives 4.0 International in `LICENSE.txt`.
  This is source-available licensing, not an OSI-open-source declaration. The
  extracted release is labeled `2.0.0.r16.g21fbd1b`.
- The corresponding upstream license text is retained with each local import
  via `--notice`. Nebby's MIT license does not relicense either backend.

Only the backend layer libraries/manifests and notices are imported. Proprietary
Lossless Scaling DLLs, extracted/translated shader caches, upstream UI binaries,
desktop entries and icons are not imported. No system or user-default Vulkan
layer directory is written. The importer does not activate a layer or load its
library. A launch integration must explicitly expose the selected manifest
directory to the Vulkan loader.
