# v36: known-range compatible canonical-depth experiment

## FINAL ACCEPTED BY USER — 2026-11-15

User reports no darkness and good-enough FPS and requests this exact NRO be
preserved as FINAL. Do not rebuild, replace, tune or update its shader pack.
Authoritative freeze/restore record: `FINAL_MOON_V36.md`.
The physical report supersedes earlier "not physically verified" status below;
those statements remain as chronological investigation history. No new accepted
run logs or screenshot were obtained (FTP refused connection at acceptance),
and no measured sustained-FPS claim is made. The accepted pack remains 69 stages.

## Current status: deployed directly to the mounted SD card

2026-11-15: user attached SD at `/media/granddijay/SWITCH SD`. Direct readback
of v35 and the 69-stage pack succeeded; card had about 11 GiB free and was
mounted read/write. The failed v36 upload existed as a ZERO-byte disabled file,
so no v36 launch was possible before this deployment. Latest Moon startup flags
still identify v35 (quarantine enabled=1/frames=120, no canonical-depth marker).

Copied v36 through an inactive staging file, flushed it, requested clean-page
cache eviction and readback-verified the complete SD file hash before activation.
v35 is now `.nro.disabled`; v36 is the active Moon candidate. Pack/settings,
saves/game files, firmware, system modules and boot configuration unchanged.
No app was launched; rendering/launch verification remains a physical test.

Active SD path: `/switch/Pokemon_Moon_Rendering_v36_CanonicalDepth/Pokemon_Moon_Rendering_v36_CanonicalDepth.nro`.
156049920 bytes, SHA-256
`316a8d0504fcb2d469fe657692282e24c8d7f3cb111cedd7ce3e690509f80de9`.
Evidence: `build/switch/logs/rendering-v36-canonical-depth/sd-deployment-20261115-130122/`.

Boot-log inspection also preserved Atmosphere fatal reports for system processes
`bcat` and `sdb`, each reporting 2002-3502, plus Hekate/L4T configuration and
`L4T_panic.bin`. They are NOT v36/Moon crashes and are not proven to correspond
to the user's current failure. No boot configuration repair or system changes
were attempted. The separate raw partition could not be inspected without
privileged device access; no partition was formatted, repaired or modified.

Older not-deployed statements below describe the earlier FTP attempt.

**Local candidate; not deployed or physically verified. Not a confirmed fix.**

## Authorized deployment attempt — blocked by FTP storage I/O errors

2026-11-15: user authorized deployment. Local NRO hash and remote 69-stage
pack/settings were verified first. Upload failed with BrokenPipeError after
the disabled destination reached 134217728 of 156049920 bytes. Subsequent
attempts to read the unchanged active v35 executable failed with FTP `426
Connection closed; transfer aborted, I/O error`; a resumed destination open
returned `551 ... I/O error`. A fresh connection/smaller-block retry was also
blocked at the old-executable readback step. No rename/activation occurred.
Final directory listing shows v35's `.nro` still active and the v36 folder
empty. Saves/game/config/shared pack were not modified. This is an unresolved
FTP/storage-access failure, not evidence of an NRO or renderer failure.

Evidence: `build/switch/logs/rendering-v36-canonical-depth/deployment-20261115-124012/`
(including `deployment-blocked.json` and the attempt logs). Need reliable FTP
file reads/writes before completing the readback-verified activation.

## Why this experiment follows v35

v35's resource quarantine actually armed, ran 120 complete frames and drained.
The user still observed darkness. This does not eliminate every lifetime issue,
but the next planned hypothesis is shared guest depth ownership. Preserved
failing logs show host targets at colors `18000000`, `18100000`, `18180000`
all referring to guest depth `18300000`; donor stores independent host depth
images per full framebuffer key. No stale-depth pixel contents have yet been
demonstrated.

## Minimal, guarded scope

`--canonical-moon-depth` sets strict `MOON_CANONICAL_DEPTH=1` by the existing
startup environment/default mechanism; normal builds default OFF. Explicit
valid environment overrides are respected. Startup emits its effective value.
Quarantine defaults OFF in v36 to separate this experiment from v35's interval.

When creating another target, find the map-owned main target at color
`18000000`. Share its existing Z24S8 image ONLY if:

- Namespace matches.
- Both guest depth starts are exactly `18300000` and formats are D24S8 (3).
- Both native dimensions are exactly 256x512 (guest byte range 0x80000).
- Actual host allocation dimensions match (normally 512x1024 at 2x).

The target receives a **copy of the image metadata referencing the same GPU
allocation**, then constructs a view pointing to its own stable map-owned
metadata. Its original allocation remains intact, including unused depth
space, deliberately preserving the baseline's allocation pressure/layout.
Backing storage persists with the main target until the existing idle reset
or shutdown, never freed separately through the copied image metadata.

Creating an alias must NOT synthesize a depth/stencil clear of that shared
surface. Keep the ordinary new color clear; skip only the donor's artificial
new-host-depth clear for a compatible shared image. Actual guest fills,
explicit guest clears, depth comparisons/writes, stencil state and order are
retained. On depth/stencil writes/fills/clears, invalidate the other target
versions sharing the actual GPU image address so cached depth-as-texture
snapshots cannot silently remain stale.

`DepthAliasOverlap` checks byte ranges, not only equal starts. A 128x128 view
or an offset/reinterpreted depth view is **not blindly shared**. It stays
independent and logs `keep-incompatible`. Thus a negative result only tests
compatible full-size ownership; it cannot rule out the smaller overlapping
producer or arbitrary guest-memory coherence bugs. No global alias architecture
rewrite or depth-test bypass is included.

Lightweight creation logs include action, namespace, guest start/byte length,
dimensions/format, target and owner IDs, GPU depth addresses and frame order.
The first 32 shared write records include reason and invalidated view count.
No GPU readback, new barrier, Submit, per-draw fence wait or global WaitIdle is
introduced. Existing v33 visibility operations remain unchanged.

## Tests / build

Pure host policy tests cover exact compatible ranges, partial overlaps,
different starts/formats/namespaces/scales, invalid extents and disjoint ranges.
The real runtime version-invalidation helper is compiled against mock target
objects and verifies shared generations update while incompatible images do not.
Generated-code tests verify image assignment occurs before view initialization,
shared creation does not clear depth, and draw/fill/clear paths propagate writes.

47 Python tests, existing host boundary/draw/cache/alias/outline/parser tests,
quarantine mock tests, canonical-depth ASan/UBSan tests and the AArch64 build
pass. ELF/NRO verification is recorded in the evidence directory. No actual
GPU correctness or performance is claimed.

Build:

```
bash tools/switch/build_pica.sh
python3 tools/switch/build_switch_runtime.py --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Rendering_v36_CanonicalDepth.nro --performance \
  --rust-profile release --deko-validation --canonical-moon-depth
```

NRO: 156049920 bytes, SHA-256
`316a8d0504fcb2d469fe657692282e24c8d7f3cb111cedd7ce3e690509f80de9`.
Evidence: `build/switch/logs/rendering-v36-canonical-depth/`.

Unchanged: 2x/720p, O2 guest, Rust release O3/thinLTO, both conversion caches,
strict culling fix, exact outline exclusion, coordinate conventions, shader
generation and deko3d validation library. No saves/game/system settings edited.

## New shader misses are a separate controlled variable

The v35 run reported 3 real missing fragment stages. All were retrieved and
compiled into a **local** cumulative 72-stage pack. Old 69 DKSH payloads are
identical; audit checks 2604 local source files and 72 unique captured stages.
Pack size 462848 bytes, SHA-256
`461123592c341cdd945dc585213a5c8d828578345efeb1173cab15907f7528d5`.
Path: `build/switch/shader-coverage-v35-72/deko3d.pack`.
Not installed. The 69-stage pack on the Switch was left untouched. Shader
misses may contribute to dialogue disappearance, but no draw association or
successful text-rendering evidence exists. Avoid claiming a text fix or mixing
pack changes into a depth comparison without an explicit new baseline.
