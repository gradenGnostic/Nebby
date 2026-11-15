# v29: fix the proven culling-override parsing bug

This fixes a concrete configuration/renderer mismatch, not a verified diagnosis
of the Poké Center black cutoff. Physical visual result is pending.

The latest collected run (`build/switch/logs/pokecenter-latest-20261114-213559/`)
loads 69 stages and reports no explicit new missing shader keys. The indoor
scene still has black output per the user. Earlier GPU images establish that
the captured partial indoor world is already black in its render target before
the display copy. They do not establish the exact cause.

## Defect and correction

main.c parses the culling setting as strict 0/1 and always exports
`MOON_DISABLE_CULLING` as either `"0"` or `"1"`. The backend adaptation checked
only `getenv(...)` presence. Thus `"0"` still forced `DkFace_None` for every
draw, bypassing the guest cull mode. This was previously retained for controls;
it is now corrected to disable culling ONLY for exact `"1"`.

With existing setting 0, guest face-culling requests now reach the donor's
existing winding/origin mapping. KeepAll draws remain uncullled. Bounded
`MOON_CULL_APPLIED` lines show the guest mode, exported value, effective GPU
cull mode and front-face state. No winding convention change was added.

The fix is justified by the reproducible setting mismatch. Backface rendering
can change visibility, but it has NOT been proved to explain the black half of
the Poké Center. Do not describe this candidate as a confirmed visual repair.

## Controlled comparison

Keep all v28 build flags, conversion-cache-off controls, shader coverage,
GPU validation/capture, bounded CPU diagnostics, 2x and 720p unchanged. No
game/save files, SD settings, system software or clocks changed. No shader
removal, pixel replacement, weather disabling or skipped guest frames.

Active pack remains 69 stages, 454144 bytes, SHA-256
`2ecf888bebe6778b7ebc1a5eb5d60df02fc595836350bff8a153e9bce83e0561`.

Four capture-adaptation tests passed, including host compilation/execution of
the actual generated override condition for null/empty/0/1/10/01 strings.
33 existing tool tests and PICA host boundary tests passed. AArch64 build and
ELF/NRO validation passed, no undefined ELF symbols. libdeko3dd retained.

NRO: `Pokemon_Moon_Rendering_v29.nro`, 156041728 bytes, SHA-256
`b0a312f1b24e6c917a0c1e09a8c4b78c4a2c2d8c02a9745b53aa891ca4327f3a`.

Readback-verify deployment and preserve v28 as a disabled fallback. No automatic
launch. Manual visual check is the Poké Center only; no outdoor test requested.
GPU captures still cause diagnostic stutters and the build is not an FPS claim.
If the cutoff remains, this correction must not be called its root-cause fix.
