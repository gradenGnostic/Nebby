# Moon black rendering: missing precompiled shader stages

**Historical result:** missing stages explained an earlier failure, with v14
reported correct indoors/outdoors. **The current recurring darkness remains
unresolved**, including after retesting v22. The exclusions below describe the
earlier investigation, not proof that those subsystems are correct in all scenes.

## Current candidate: v28 with 69-stage pack

The v28 run subsequently encountered fragment keys `e2b81ba46e718c4c` and
`7c0cc1afde3512d7`, both explicitly missing in that run. Re-auditing 2749
available source files yields 69 unique stages. Compile both and preserve the
previous 67 payloads unchanged. New installer default:
`platform/switch/shaders/deko3d_moon_v28_69.pack` (454144 bytes), SHA-256
`2ecf888bebe6778b7ebc1a5eb5d60df02fc595836350bff8a153e9bce83e0561`.
The old 67-stage pack is preserved locally and remotely as
`deko3d.pack.pre-v28-69-67stages`. Visual result of the additions is pending.
See `REVIEW_V28.md` for GPU capture findings and limitations.

## Previous candidate: v27 with 67-stage pack

After the 65-stage run explicitly reported two further missing fragments,
`a6261766766a01b3` and `aea908e6319dc014` were compiled offline and added.
All previous 65 DKSH payloads are byte-identical. Previous installer default:
`platform/switch/shaders/deko3d_moon_v27_67.pack` (448512 bytes), SHA-256
`dc8fa49531136c029ca61c5d07380445641ea4ed12cbadd9b9b8bb093c99a1d7`.
The v27 NRO is unchanged. Visual outcome remains pending manual testing.
The 65-stage pack is preserved locally and remotely as
`/switch/oot3dre/shadercache/deko3d.pack.pre-v27-67-65stages`.

## Previous candidate: v27 fresh 65-stage pack

All 65 captured stages were freshly compiled on the PC, preserving all 61 old
keys and adding four subsequently saved stages. Sixty old binaries reproduce
exactly; one vertex binary differs by one reproducible byte. Hardware correctness
is pending. This does not establish shader corruption or a compiler fix.

Previous installer default: `platform/switch/shaders/deko3d_moon_v27.pack`
(443392 bytes, SHA-256
`ba3ea219ef554fdc8de6684bdc80a458d414cf351f0f3bba2e1a354a6c0aab02`).
Original 61-stage local pack is preserved. The old active remote pack is backed
up as `/switch/oot3dre/shadercache/deko3d.pack.pre-v27-61`; earlier backups remain.
See `RENDERING_V27.md` and the per-stage rebuild manifest for the experiment.

## Earlier missing-stage fix

In that earlier investigation, black rendering was attributed to **stages missing from the
precompiled Switch shader pack**, not by culling, stencil testing, lighting,
scissor, viewport, or geometry submission. After adding the missing stages and
fixing one outline-skip identity guard, both the interior and outdoor scenes
rendered correctly on the Switch.

## Symptoms

- Interior field was mostly black, with only the counter/floor and some
  characters visible.
- The black moved with dynamic objects: NPCs/player appeared as black
  silhouettes; static objects looked normal until the camera/player moved.
- Going outside turned the screen black.
- Screen-space outline removal improved the image but could not fix the
  remaining black.

## Evidence

The v13 bounded top-screen trace captured 30,880 top-screen draws. All of them
used the full `240x400` viewport and `scissor=3:0,0-239,399` on the
`18000000` / `256x512` target. Viewport/scissor, culling and stencil testing were
therefore not the cause:

- No global cull inversion helped; it removed front faces and broke the intro.
- Rendering both faces did not reveal the missing upper scene.
- Character draws used stencil `Always`/`Replace`, so they were not rejected by
  a stencil test.
- The color target is cleared gray, then depth/stencil, then black each frame;
  the black top half is the uncovered clear where a missing shader draw should
  have been.

The decisive backend log line was:

```text
shaders: fragment b48533b6822cd936 not in the pack (saved for offline compilation)
```

The backend saves every missing translated stage under:

```text
sdmc:/switch/oot3dre/logs/deko3d_shaders/
```

The failing run produced **29 missing stages** there: 2 vertex and 27 fragment
sources. Moving/outdoor draws switched to new shader variants that had no
pipeline in the 30-stage pack, producing fallback/black output.

A second, related defect: when moving, the outline trace switched to vertex key
`3fcb6098b3f380db` while keeping the same outline fragment shaders, stencil
textures and blend contract. The outline skip still required the interior
vertex key `60db53680ed914ad`, so it reported `match=0 action=keep` and the
outlines returned. The vertex program is not the identity discriminator; the
fragment/state contract is.

## Fix

1. Collected the 29 saved translated GLSL stages from
   `sdmc:/switch/oot3dre/logs/deko3d_shaders/`.
2. Compiled each with the pinned devkitPro `uam` for its stage.
3. Added them to the existing DKP1 pack without replacing the original entries:
   **30 → 59 stages**.
4. Validated the resulting pack with the pinned donor dialect converter:
   `moon-shader-convert --check-pack` reported **59** entries.
5. Uploaded the extended pack with FTP readback verification and preserved the
   original as `deko3d.pack.bak`.
6. Removed only the vertex-key condition from the outline identity guard.
   Fragment shader keys, target/depth, extent, vertex/index count, color mask,
   depth/stencil state, blend equations/factors, stencil-texture layout and the
   edge-shader body remain exact.

### Artifacts

| Item | Value |
|---|---|
| Original pack | `a19d9ed24c26038f8b97cc226b5cd9a9958f9828ee4a047aeba5cbc418267123` (242,944 bytes, 30 stages) |
| Extended pack | `a5d6a48e6b24cde8f2545fe2ca1283b6b8f73193d09f436fa47e8b73196a70a0` (365,312 bytes, 59 stages) |
| Remote pack | `sdmc:/switch/oot3dre/shadercache/deko3d.pack` |
| Remote backup | `sdmc:/switch/oot3dre/shadercache/deko3d.pack.bak` |
| Working NRO | `Pokemon_Moon_Rendering_v14.nro` |
| NRO SHA-256 | `38c26a967543236d7d3a9320d44d7fc01f2d5d57700c1422ce919e4bbf3aa470` |
| Local evidence | `build/switch/logs/rendering-v13-review-20261114-172947/` |

The pack is data on the SD card; updating it does **not** require rebuilding the
NRO. Restart the application after replacing the pack.

## Hardware result

The user physically confirmed after deploying v14 with the 59-stage pack:

> both inside and outside look how they should

This verifies the missing-shader diagnosis for the scenes tested.

## Persistent full pack

`platform/switch/shaders/deko3d_moon.pack` is the canonical cumulative pack
(61 stages at the time of writing, SHA-256
`580ea03fbd37731c2d1cfc0ec269fc08ee4626e052ab93ad3e9c8425503a175a`).
`tools/switch/install_moon_shader_pack.py` uploads it with FTP readback and
keeps the previous file as `deko3d.pack.previous`.
`tools/switch/extend_moon_shader_pack.py` merges newly saved translated stages
from `sdmc:/switch/oot3dre/logs/deko3d_shaders/` into the canonical pack; the
Android/Switch build workflow must run it and update this artifact before
deployment. The 59-stage and original 30-stage remote files are also preserved.

This is all **captured** Moon shader variants, not a mathematical enumeration of
every possible runtime variant. A new area can still request a stage that has
not been seen; that is why the missing-source harvest is part of maintenance.

## Maintenance

- Run coverage is still not proven shader-complete. Any future scene can request
  a variant that is absent.
- After a new black/missing-material report, check the runtime log for
  `not in the pack` and inspect `sdmc:/switch/oot3dre/logs/deko3d_shaders/`.
  Extend the pack from those saved sources and restart.
- Keep `deko3d.pack.bak` until the extended pack has broader scene coverage.
- Do not use cull inversion, brightness boosts, or pass skipping to compensate
  for a missing shader; add the missing stage instead.
- The outline identity guard intentionally does not require a vertex-program
  key. If the outline fragment/state contract changes, update the exact guards
  in `platform/switch/pica/include/nebby_moon_outlines.h`.
