# Moon rendering v2: GPU texture aliases and parser lifetime

This successor retains the improved input delivery, release Rust settings and
bounded CPU caches. It makes real rendering/lifetime corrections; their visual
effect and long-run stability still require a manual physical test.

## Captured evidence

The Rendering v1 field capture has full-white ambient light in the main scene
draws. Sampled vertex inputs evaluated on the host produce finite normal
quaternions. These findings do not support forcing ambient brightness as a fix.
Two post-process draws sample physical `0x18300000` (the scene depth/stencil
attachment) as RGBA8 textures; the CPU snapshots are entirely `0xff`. Another
pass samples a GPU color attachment at `0x18100000`. Those CPU snapshots cannot
represent the current GPU-rendered attachments.

That run ends with another `MOON_DEKO_SUBMIT_EXCEPTION std::bad_alloc` and native
GPU rejection. Inspection found that the parser defaults to retaining full
register-write and draw-packet diagnostic histories. The Switch consumed packets
through its synchronous sink but never disabled that unused history, allowing
it to grow throughout the run. V2 calls the parser's existing
`SetDiagnosticHistoryEnabled(false)` before execution; it does not remove actual
draws, current register state, interrupt delivery or bounded timing logs.

## GPU-resident aliases

For exact full-size native RGBA8 color targets and D24S8 depth/stencil targets
sampled as RGBA8 textures, v2 takes a GPU-side snapshot before the sampling draw:

- Color uses a GPU image blit into a separate sampled RGBA8 image.
- D24S8 uses a small fragment conversion pass sampling depth and integer stencil.
  PICA little-endian `[Z0 Z1 Z2 S]` bytes become RGBA `[S Z2 Z1 Z0]`, preserving
  the stencil red channel used by the captured post-process rather than uploading
  the all-`0xff` CPU copy. Depth is reconstructed from normalized 24-bit values.
- Snapshots reverse image rows to match the guest tiled texture-memory convention.
- The sampling draw binds the snapshot, never the still-attached source image;
  it does not read/write the same render attachment through a feedback loop.
- Descriptor streams are immutable within in-flight command buffers. Required
  GPU ordering/cache barriers are recorded without new CPU fence waits,
  queue-idle calls, readbacks or CPU copies of GPU pixels.
- Source versions include depth-only fills. Repeated texture slots can reuse
  a snapshot of the same source version. The renderer's descriptor arrays and
  target binding are restored before the real draw.
- At most 16 alias images, 2 MiB each and 16 MiB total, may be owned. Their
  descriptors and memory are released only at the renderer's existing idle
  reset/shutdown points. Allocation/descriptor/shader errors return a real error.

This is **not general GPU/CPU memory coherence**. Only exact namespace, format,
address, dimensions and single-level native-resolution aliases are accepted.
Depth/stencil aliases are limited to the current attachment; ambiguous external
color-target ownership is rejected rather than choosing an arbitrary image.
Subrectangles, mip chains, other texture/depth formats, arbitrary CPU writes,
shared attachment ownership across incompatible target keys and savestate GPU
capture/restore remain incomplete. No brightness boost, forced light, skipped
pass, guest timing change, overclock or resolution change is used.

`MOON_GPU_ALIAS` reports the first eight conversions of each kind and every 600th
conversion thereafter, including the guest physical address.
The run marker is `SWITCH_MOON_PERFORMANCE v3 ... parser_history=off ...`.
The bounded Rendering v1 CPU probe is **off** in this build, and its old evidence
directories are preserved. The existing 30-stage shader pack is unchanged; two
generic conversion stages are compiled offline and embedded in the NRO.

## Build and manual retest

```sh
bash tools/switch/build_pica.sh
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Rendering_v2.nro --performance --rust-profile release
```

Use full-memory title override. Reach the same field scene, take a screenshot
and stay there for at least 30 seconds. Close manually, then enable Sphaira FTP
for log collection. No automated app launches or injected input are required.
Earlier NROs remain disabled fallbacks, with only the new Moon entry active.
Saves, extdata, game files, system configuration and prior evidence are untouched.
