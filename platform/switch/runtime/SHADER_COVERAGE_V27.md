# v27 67-stage coverage audit after weather screenshot

Evidence: `build/switch/logs/shader-coverage-review-20261114-210322/`
and `build/switch/shader-coverage-union-v27/manifest.json`.

Latest album image retrieved from emuMMC Album:
`2026010209491500-8AEDFF741E2D23FBED39474178692DAF.jpg`.
It shows white streak/particle shapes and gray cloud-like bands over a mostly
black background. Appearance is compatible with the reported weather layer;
it does not establish whether the layer, absent underlying geometry, or some
other rendering fault is responsible.

Read-only FTP inventory/download included every saved missing-stage GLSL and
every `.vert`/`.frag` in all eleven rendering-probe directories: 1029 remote
source files. Audit additionally included local historical Moon captures,
translated sources, and prior rebuild sources: 2680 files including duplicates.
Canonical sources were translated with the existing pinned converter. Each
translated source key was compared with the active cumulative pack.

Result: 67 unique captured stages; all 67 already packed; zero additions.
All original 67 DKSH payloads preserved. Repacking the union is byte-identical:
448512 bytes, SHA-256
`dc8fa49531136c029ca61c5d07380445641ea4ed12cbadd9b9b8bb093c99a1d7`.
The active remote pack was downloaded/hash-verified against that value.
The donor parser accepts the union pack. No redundant upload or app launch.

Latest backend log says 67 precompiled stages and contains no explicit new
missing-stage, invalid-shader, scratch refusal, or code-memory-full message.
Its `missing=0` summary is early, not a whole-run guarantee. RecordMissing in
the pinned backend saves unique source text independently of the 20-message
logging limit. Existing dump files suppress repeat messages, so the inventory
comparison matters more than absence of log messages alone.

All *available captured* stages are included. This does NOT establish all
possible gameplay coverage or correctness of compiled stages. Captures are
bounded and cannot reveal every future variant.

Next correctness diagnosis should inspect world draw rejection/depth and the
weather layer's blend/alpha, texture contents and intermediate-target source.
GPU validation and bounded synchronized target readback can distinguish a
black world target from a correctly drawn world hidden by a later layer.
Do not disable weather or other real Moon graphics as a substitute for repair.
