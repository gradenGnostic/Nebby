# Third-party licenses and release scope

The optional Pokopia backend imports a private static-recompilation source snapshot
and tested local runtime modifications into ignored `workspace/pokopia/source`.
Its original `LICENSE` (GPL) and `LICENSE-MIT`, source-file notices and dependency
notices remain there; Nebby's MIT license does not relicense this separate runtime.
Pinned Opus 1.3.1 retains its upstream notices in `workspace/pokopia/deps/opus-1.3.1`.
Neither that private snapshot nor retail-derived generated code/assets are included
in this integration's tracked files. Any later runtime distribution requires its
own corresponding-source and dependency-license review.

The Pokopia-patched DKB/TotK Recomp **source** is vendored at
`vendor/pokopia-static-recomp` for reproducibility. It is GPL-3.0-or-later with
MIT-licensed portions; its `LICENSE`, `LICENSE-MIT`, `THIRD_PARTY_NOTICES.md` and
source notices are retained verbatim. The vendored tree contains no game data,
generated C, build outputs, toolchain binaries or keys.

The launcher also embeds egui's default fonts via `epaint_default_fonts` 0.36.2.
These are not covered solely by the Rust crate's MIT/Apache declarations:
the package collector preserves the upstream `fonts/OFL.txt`, `fonts/UFL.txt`,
`fonts/Hack-Regular.txt` and `fonts/emoji-icon-font-mit-license.txt` under
`licenses/rust-dependencies/epaint_default_fonts-0.36.2/fonts/`.

Native service SDK builds use JSON for Modern C++ 3.11.3 (Niels Lohmann,
2013–2023, MIT). Exported headers retain SPDX/copyright notices; the SDK
also includes the installed dependency's complete copyright/license file
under `workspace/static-recomp-work/native-renderer/deps/usr/share/doc/nlohmann-json3-dev/copyright`.

Nebby's original launcher is MIT (LICENSE). This does not relicense games, character art, runtime donors or linked dependencies.

| Component | Source license declaration | Obligations to preserve |
| --- | --- | --- |
| fearkov/3dsrecomp | MIT | LICENSE and copyright notices |
| fearkov/zakuro | MIT | LICENSE and source notices; explicit experimental backend only |
| Tauri / WRY | MIT or Apache-2.0, upstream notices | Desktop webview shell and Rust bridge; see Cargo.lock and upstream notices. |
| PokeV-Recomp (embedded runtime) | MIT project, third-party notices in upstream distribution | Source vendored under `vendor/pokev-recomp` and linked into Nebby behind `--pokev-runtime`; no PokeV launcher executable is distributed. No games, keys or generated retail code are shipped. |
| coccofresco/TriAevum | GPL-3.0-or-later, mixed provenance | LICENSE, LICENSE_SCOPE.md, LICENSES and source-file notices |
| Azahar-derived TriAevum portions | GPL-2.0-or-later | Original donor notices; see TriAevum's combined-product license scope |
| NRI | MIT | TriAevum LICENSES/NRI-MIT.txt and copyrights |
| Prism | MIT | Exported `vendor/prism/LICENSE`, source notices and local changes |
| Dear ImGui | MIT | Exported `vendor/imgui/LICENSE.txt` and separately licensed example dependencies |
| stb_image | MIT / public-domain alternative | Verbatim dual-license text in `vendor/stb/stb_image.h`; pinned revision and SHA-256 in `PROVENANCE.json` |
| Monocypher | BSD-2-Clause / CC0 dual-license | Exported `vendor/monocypher/LICENCE.md` and individual file notices |
| BS thread-pool | MIT | Exported `vendor/threadpool/LICENSE.txt` and source notices |
| Vulkan Memory Allocator | MIT | Exported `vendor/vma/LICENSE.txt` and source notices |
| Vulkan-Headers | Apache-2.0 / MIT by file | Exported `vendor/vulkan_headers/LICENSE.md`, `LICENSES/` and SPDX headers |
| Rust dependencies | Per-package licenses | Audit locked metadata and preserve required notices per release |
| gilrs / gilrs-core | MIT OR Apache-2.0 | Controller detection/binding capture; retain locked packages' license notices |

Renderer donor sources and local patches are exported under the SDK's
`workspace/static-recomp-work/native-renderer/vendor/`. `PROVENANCE.json`
records Git commits where available, pinned archive declarations and exported
source-tree hashes. License metadata and corresponding-source coverage are
separate from content/path audits; preserve the supplied notices and sources.

The native renderer/game executable are not relicensed MIT by the launcher. Conveying GPL-covered binaries requires corresponding source and applicable license obligations. A link to unmodified upstream does not replace sources of local modifications. Record exact donor commits and ship notices/sources with releases. These are recorded source declarations, not a legal opinion.

Public repository/releases exclude ROMs, keys, firmware, generated recompilation C, game archives/assets, console identities and user saves. Users provide their own compatible dumps and generate game code locally. The earlier private personal-transfer ZIP is not a public release artifact.

The procedural crescent/star and library hero geometry are original Nebby code
under MIT. The launcher also includes the maintainer-selected Nebby/Cosmog icon
and SteamGridDB library artwork. Per-image source URLs and author attribution
are retained in `assets/steamgriddb/PROVENANCE.json`. These images and Pokémon
characters/marks are not covered by Nebby's MIT license. SteamGridDB hosting
alone does not establish redistribution rights; the provenance records do not
claim a license grant from the artwork owners.

The UI loads bundled artwork offline, with procedural branding as fallback.
There is no SteamGridDB API key or online artwork lookup in the launcher.
The local 3dsrecomp checkout declares MIT in Cargo.toml; see
licenses/3dsrecomp/NOTICE.md for the available upstream metadata. Other
components retain their own licenses.

Optional Switch extraction uses SciresM/hactool, pinned by the local preparation
script to `1d64a83450e025622f3468c28fc4164dad2c5ef6`, under its ISC license.
Its source includes separately licensed mbed TLS components; retain those
notices and licenses when redistributing the tool. The preparation script keeps
the complete source under `tools/external/hactool` and copies hactool's license
beside the local executable. Neither that tool nor user's keys/game data are
tracked by this repository.

Android Pokopia compatibility code adapts the classic render-pass implementation
from [LASRecompAndroid](https://github.com/mamcjr/LASRecompAndroid), pinned to
`95dcc2ab07315f023df9cbc204d483cf2765c364`. Its MIT notice is retained in
`platform/android/pokopia/third_party/LAS-RENDER-LICENSE.txt` and in the adapted
source. The BC texture fallback uses Sergii “iOrange” Kudlai's bcdec v0.985,
including the donor's signed-endpoint ARM correction. Its complete dual-license
text and notices remain verbatim in `platform/android/pokopia/third_party/bcdec.h`.

Pokopia 2.0.1 resolution-site analysis and viewport/terrain adjustments are
adapted from [drakolordx7/pokopia-recomp](https://github.com/drakolordx7/pokopia-recomp),
`runtime/games/pkp/pkp_play.cpp` and placed-object LOD, projection and placement-cell distance-site analysis in
`runtime/games/pkp/pkp_quality.cpp`, GPL-3.0-or-later. Android adaptations are in
`platform/android/pokopia/android_resolution.c` and `resolution_overlay.py`.
The overlay checks the owned NSO build ID and leaves original generated files
untouched. These runtime additions are not relicensed by the launcher's MIT license.

Optional local lsfg-vk layer imports retain upstream license texts in ignored
`data/graphics/lsfg-vk/<version>/notices`. The investigated v1 source declares
MIT; the investigated v2 source at `21fbd1b` declares CC BY-NC-ND 4.0 (source
available, not OSI-open-source). See `licenses/lsfg-vk/NOTICE.md` for provenance
and the local-only importer scope. Backend imports do not include proprietary
Lossless Scaling DLLs or shader caches and do not constitute GPU validation.

## Experimental native Nintendo Switch target

`platform/switch/pica/` builds the deko3d/PICA implementation from a separate,
unmodified checkout of GustavoHenriqueRocha/TriAevum-Switch, branch `deko3d`,
commit `80ca0c240b41e432b2c815459fd1d1aa48727aa8`. Its original contributions
are GPL-3.0-or-later; Azahar-derived portions retain GPL-2.0-or-later notices.
The renderer is not relicensed under the launcher's MIT license. Its build pins
ImGui `4806a1924ff6181180bf5e4b8b79ab4394118875` (MIT). The shader host adapter
links the same donor's GLSL dialect translator and shader-pack implementation;
retain GPL corresponding-source obligations when conveying resulting tools.

The isolated SDK is extracted from the official devkitPro/devkita64 linux/amd64
OCI manifest `sha256:82575ea78651b530b2e232bb3799cfd1fe331514e053d5f724bb4b28191fb79d`.
devkitA64, newlib, libnx, deko3d, uam and other toolchain components retain
their own licenses and bundled notices; they are not Nintendo's proprietary SDK.
The source references include devkitPro/deko3d
`373bfd43d8b2d805fa2eb7d406dbb823032df958` and averne/libuam
`f8c9eef01ffe06334d530393d636d69e2b52744b` (uam zlib, imported Mesa MIT).
The diagnostic shaders are original, non-game GLSL. The diagnostic API workflow
was checked against switchbrew/switch-examples
`669786898205b7beb25ff1731e72982e6d0397d3` without copying its shader payloads.

Additional read-only references: JohnUzoka/TriAevum-Switch
`199f309f0a50f1d71a000c39ace1ae54d425eb26`, centollOS/SwitchWakerHD
`136f8d12c10b740be28acc9656db4eb352244e9f` (MPL-2.0, separately licensed
vendored components), coccofresco/TriAevum
`672d13f15cb336bc7651c861d23cf45924a9f936`, and Ryubing
`4d5a19d3311b0980fe91ba17dcce9033f57fd280`. Reference clones live outside
Nebby's source tree. No OoT game-derived shader pack is imported.

Moon generated C, native archives/NROs, validated ExeFS code and game-derived
GLSL/DKSH/pack files are local user outputs under ignored `build/switch/`.
No commercial code/assets, saves, keys or firmware are licensed by these notices
or included in the public Switch tooling. A compiled shader subset is not
evidence of complete shader coverage or successful game execution.

## NebbyLDN

NebbyLDN's optional local-wireless bridge uses the separate
[PokéLDN](https://github.com/Decryptu/pokeldn) project (AGPL-3.0) for its ESP32-S3 radio
implementation and the vendor [LDN](https://github.com/kinnay/LDN) library (GPL-3.0).
They are installed under `research/nebbyldn/pokeldn` and run as an isolated Python process;
Nebby's launcher does not link them. The bridge itself is in `tools/nebbyldn/bridge.py`.
No game assets, keys, firmware blobs, or save data are distributed by Nebby. The user supplies
their own game, keys, ESP32 board, and PokéLDN firmware. See `tools/nebbyldn/README.md`.
