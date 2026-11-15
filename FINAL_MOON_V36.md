# FINAL ACCEPTED Pokémon Moon Switch build — v36

### Subsequent audio request

The user separately authorized adding sound after accepting v36. Audio work is
isolated as `Pokemon_Moon_Audio_v37.nro`, not an overwrite of this accepted NRO.
The frozen renderer/pack and archive remain unchanged. The build tool now
refuses to overwrite the existing accepted v36 output name. Audio hardware
validation is a separate milestone, not grounds to relabel v36 as unaccepted.

Preservation completed: 21,233 regular files verified; checked tar.gz archive
992949468 bytes, SHA-256
`11eeca0fff007d21aac07853a047e8ec7cb816d920ffdbedf44cd5fcc58a63bf`.
The companion `moon-v36-final-20261115-VERIFIED.json` contains the verification
record. These numbers describe the immutable snapshot, not later audio work.

## User acceptance — 2026-11-15

> v36, it has good enough fps, and no darkness... this is it. RECORD SAVE
> EVERYTHING IN RELATION TO THIS NRO, THIS IS THE FINAL ONE.

**Freeze this exact artifact. No further renderer tuning, rebuild, replacement,
shader-pack update or experimental deployment is authorized by this acceptance.**
Use a new name for any separately requested future experiment; never overwrite
the accepted build or the private preservation bundle.

The physical success evidence is the user's report. No screenshot or new
successful-run logs were obtained at acceptance: read-only FTP collection was
attempted but the service refused the connection. The last deployment itself
was fully flushed and readback-hash verified on the mounted SD card.
Do not turn "good enough fps" into a claim of measured sustained 30 FPS.
Do not claim dialogue text or every untested scene was separately verified.

## Exact artifact and active location

- Filename: `Pokemon_Moon_Rendering_v36_CanonicalDepth.nro`
- Size: **156049920 bytes**.
- SHA-256: **`316a8d0504fcb2d469fe657692282e24c8d7f3cb111cedd7ce3e690509f80de9`**.
- SD location: `/switch/Pokemon_Moon_Rendering_v36_CanonicalDepth/Pokemon_Moon_Rendering_v36_CanonicalDepth.nro`.
- Original local artifact: `build/switch/Pokemon_Moon_Rendering_v36_CanonicalDepth.nro`.
- Private preservation bundle: `preserved/switch/moon-v36-final-20261115/`.
- Companion checked archive: `preserved/switch/moon-v36-final-20261115.tar.gz`.

The frozen bundle contains the exact NRO, ELF/map/NACP, final link inputs,
generated renderer/service/frontend sources, project source snapshot, donor
references, compiler/SDK files, manifests, tests, build logs, deployment/boot
evidence, prior comparison evidence and user acceptance. Its `SHA256SUMS` and
`FREEZE_MANIFEST.json` record file contents and provenance. The generated guest
O2 archive is private; do not publish the bundle or game-derived artifacts.
No game installation or save data needs to be replaced to restore the NRO.

## Active shader pack — do NOT substitute the local 72-stage experiment

The accepted deployment used the unchanged **69-stage** pack:

- SD: `/switch/oot3dre/shadercache/deko3d.pack`.
- Local: `platform/switch/shaders/deko3d_moon_v28_69.pack`.
- Size: **454144 bytes**.
- SHA-256: **`2ecf888bebe6778b7ebc1a5eb5d60df02fc595836350bff8a153e9bce83e0561`**.

The later locally compiled 72-stage pack was **NOT installed** and is not part
of the physically accepted configuration. Preserve it as separate evidence,
but do not activate it as part of "saving v36".

## Effective configuration

```
resolution_scale=2
resolution_scale_docked=2
MOON_DISABLE_OUTLINES=1
MOON_DISABLE_CULLING=0
MOON_CANONICAL_DEPTH=1       # v36 build default
MOON_GPU_RESOURCE_QUARANTINE=0  # v36 build default; no SD override
NEBBY_MOON_SHADER_IDENTITY_CACHE=1
NEBBY_MOON_INDEX_RANGE_CACHE=1
NEBBY_MOON_RENDER_PROBE=0
NEBBY_MOON_RENDER_PROBE_OUTPUT=0
MOON_DEEP_TRACE=0
```

1280x720 output; 2x internal scale; normal Switch clocks; guest O2; Rust release
O3/thinLTO; `libdeko3dd` validation library; no GPU capture; no new per-frame
global idle waits. Preserve device flags `DepthMinusOneToOne | OriginUpperLeft`.
The strict literal-1 culling parsing fix remains part of the accepted renderer.

## Renderer change associated with the successful report

v35's bounded immutable-resource quarantine engaged for 120 frames and completed,
but the user still saw darkness. v36 disabled quarantine and enabled compatible
canonical depth ownership for the known guest D24S8 range
`[0x18300000,0x18380000)`.

Previously, full framebuffer keys could allocate separate host depth images
despite referencing the same guest depth memory. v36:

1. Shares the main target's depth image with another compatible full-size view
   (same namespace, native 256x512, D24S8 format 3, same depth start and matching
   actual scaled allocation dimensions).
2. Does not issue an artificial new-host-depth clear when creating that alias.
3. Propagates depth/stencil write/fill/clear invalidation to other views sharing
   the same GPU image, preventing stale cached depth-as-texture snapshots.
4. Leaves incompatible 128x128 or reinterpreted/offset views independent rather
   than blindly assigning an incompatible image.

Implementation:
`tools/switch/canonical_depth_adapt.py`,
`platform/switch/pica/include/nebby_canonical_depth_policy.h`,
`platform/switch/pica/include/nebby_canonical_depth_impl.h`.
`RENDERERFIXED.MD` and `platform/switch/runtime/RENDERING_V36.md` retain history
and limitations. The positive physical report supports this correction for the
tested configuration; it is not a proof of universal guest framebuffer coherence.

## Recorded build command — provenance, NOT an instruction to rebuild

```
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Rendering_v36_CanonicalDepth.nro \
  --performance --rust-profile release --deko-validation --canonical-moon-depth
```

`build_pica.sh` was run first. Pinned donor:
`80ca0c240b41e432b2c815459fd1d1aa48727aa8`.
Recorded verification: 47 Python tests; existing host boundary/draw/cache/alias/
outline/parser tests; canonical-depth ASan/UBSan; AArch64 link/NRO validation;
zero unresolved symbols. Those are build checks, not fresh physical FPS data.

## Restoration

Copy the **frozen NRO bytes**, not a fresh rebuild, to the recorded SD location.
Verify SHA-256 after copying. Restore the recorded 69-stage pack only if it is
missing or differs, preserving any existing pack before replacement. Keep the
recorded settings and avoid multiple active Moon experiment NROs. Do not alter
saves, game data, firmware, system modules or protected baseline executables.

The bundle and archive are separate copies on the same local storage device;
they are not a substitute for an off-device disaster-recovery backup.
