# Rendering v3: image-memory mapping correction

Rendering v2 regressed at the Continue/load-save menu. Two collected Atmosphere
reports both symbolize to `dkQueueAcquireImage` through `Device::AcquireWindow`
and the display-transfer scanout. This is deko3d's abort when the graphics queue
is already in an error state; the stack is the detection point, not necessarily
the offending GPU command. The last backend record is the first RGBA8 GPU alias
at physical `18100000`. No depth conversion was logged before that abort.

Inspection found that the new alias image memory used only
`DkMemBlockFlags_GpuCached`, omitting `DkMemBlockFlags_Image`. deko3d creates its
generic block-linear and compressed image GPU mappings only with the Image flag.
The alias layout is block-linear, so its image address was not backed by the
required mapping. Existing renderer image allocations correctly include this
flag. Rendering v3 corrects the alias allocation to
`DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image` and adds a tooling regression
check. This is a concrete invalid-image-allocation defect, consistent with the
observed queue fault; the physical retest is still needed to confirm resolution.

All Rendering v2 lifetime/input/alias constraints remain; see RENDERING_V2.md.
The internal performance marker remains v3 (it describes performance settings),
while the executable is `Pokemon_Moon_Rendering_v3.nro`. No save repair, reset,
brightness change, system modification, automatic launch or input injection is
part of this correction. Earlier builds remain disabled fallbacks.

Build:

```sh
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Rendering_v3.nro --performance --rust-profile release
```

Rebuild the PICA library first with `bash tools/switch/build_pica.sh` when starting
from source. Manually use full-memory title override, check Continue/load-save,
then enter the same field scene. Report whether the menu crash is gone and send
a field screenshot; close manually and enable FTP for follow-up logs. Neither
the crash correction nor visually correct 3D is hardware-verified before this
manual run.
