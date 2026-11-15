# v31: isolate deko3d library flavor without restoring capture stalls

Unverified hardware candidate, NOT a confirmed graphics fix or 30-FPS build.

## Evidence from v30 regression

User reports black rendering returned while frame rate improved.
Evidence: `build/switch/logs/v30-regression-20261114-215511/`.
The backend log confirms:

```text
shaders: 69 precompiled stages in the pack
MOON_CULL_APPLIED env=0 guest=2 flipped=0 effective=2 front=0
MOON_CULL_APPLIED env=0 guest=0 flipped=0 effective=0 front=1
```

Thus the culling parsing fix did not disappear; the issue cannot honestly be
called solved by that fix alone. No new explicit missing-stage messages appear
in the collected backend log. `RENDERERFIXED.MD` is qualified accordingly.

## Single changed build choice relative to v30

Restore **libdeko3dd**, the validation-enabled library used by physically
working v29, instead of release libdeko3d. Keep everything else at v30 defaults:
both conversion caches on, GPU image capture off, deep trace off, CPU probe and
probe files off, stage previews off. No new graphics adaptation or global wait.
The renderer and frontend archives are unchanged.

This is an isolation candidate. No evidence yet proves the library itself is
faulty; a timing change, another removed diagnostic feature, cache behavior or
an existing resource hazard remains possible. Validation adds CPU checks but
does not, by itself, enable the synchronized image copies or SD image writes
responsible for v29's large diagnostic stalls.

Keep the strict culling fix, exact outline exclusion, shader pack, 2x scale and
720p presentation. Do not restore aggressive bind caching, skip guest frames,
remove real graphics or lower resolution. No game/save/system/clock changes.
Preserve working v29 and regressed v30 as disabled fallbacks.

## Build and deployment evidence

```sh
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Performance_v31.nro \
  --performance --rust-profile release --deko-validation
```

NRO: 156041728 bytes, SHA-256
`efdbbe1fb45e546e1d00e66d3d49aa3230df047327eb9fd0aed31b1abb29f7db`.

Shared cumulative pack remains 69 stages, 454144 bytes, SHA-256
`2ecf888bebe6778b7ebc1a5eb5d60df02fc595836350bff8a153e9bce83e0561`.

Build manifests must differ from v30 only in the chosen library and artifact
identity. Compare frontend/renderer archive hashes with v30 preservation record.
ELF/NRO validation and undefined-symbol audit pass. Link-map verification must
show libdeko3dd and no release libdeko3d. Readback-verify the installed NRO and
unchanged pack; retain existing SD settings. No automatic launch/input injection.

Manual visual scope is Poké Center only; report whether black returns. FPS
must be measured from gameplay intervals, not a menu peak. If v31 is still
dark, this candidate has not repaired it; do not label the library as the cause.
