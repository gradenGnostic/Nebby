# Rendering v4: locate the dark rendering stage without image readbacks

This is an **investigation build**, not a verified fix for the nearly black
field scene. It retains Rendering v3's image mapping correction, optimized Rust,
bounded ownership and improved input. CPU draw capture and GPU image readbacks
are off; no new CPU fence waits are introduced. All guest draws still execute.

## Evidence from the manual Rendering v3 run

The latest screenshot has overwhelmingly black pixels with a few dim surfaces.
The backend logs show working color and depth/stencil alias command submission,
including repeated conversions of `18300000`. The extracted latest run has no
`bad_alloc` or native GPU rejection (the append-only frontend log still includes
older failures). Ten complete late field windows contain 189 presentations over
20.096705 seconds, about 9.4045 FPS, not sustained 30 FPS.

Earlier actual packed field uniforms contain white ambient light. Decoding four
captured field textures with the same CPU decoder used by the Switch backend
produces ordinary nonblack material images (mean RGB channels about 113–208,
alpha 255). That does not prove their GPU uploads or sampling are correct, but
does not support a blanket ambient/exposure boost or replacing the ETC decoder.
Sampled CPU vertex outputs are finite, but that alone never established correct
geometry visibility, camera transforms, culling, depth or final composition.

## New screenshot evidence

Once the existing exact D24S8-as-RGBA8 effect path is reached, each frame:

1. Before the **first** depth-as-color sampling draw, make a separate GPU color
   snapshot of its current attachment. This is once per host render frame, not
   once for each texture slot. The sampling draw and all following draws run
   unchanged.
2. Present the normal final output, then overlay two small diagnostic previews:
   - **Red border, bottom left:** the color attachment before that depth effect.
     Ordinary RGB, no brightness boost, exposure, tone mapping or alpha blending.
   - **Green border, bottom right:** the stencil-as-red channel reconstructed by
     the GPU alias conversion, shown as grayscale. It is data, not a material.
   - **Background:** the normal final game output, with no guest passes omitted.

The previews show the complete rotated attachment, not the final cropped display
transfer; their placement/orientation is diagnostic. A bright pre-effect image
and dark final image would localize the fault to later composition/effects. If
the pre-effect image is already dark, investigate earlier geometry, actual GPU
uniform/texture delivery, culling and depth instead. The green panel helps check
whether the supposed all-white stencil texture now contains meaningful data.
The panel drawing itself still needs hardware validation; its absence is not
proof of a particular cause. `MOON_RENDER_STAGE_PREVIEWS` logs panel activity.

The one additional color image remains inside the existing 16-image/16 MiB alias
budget. New generic preview shader code is compiled offline and embedded in the
NRO; the existing 30-stage SD shader pack is untouched. `--render-stages` must be
explicit and requires `--performance`; normal builds show no panels.

```sh
bash tools/switch/build_pica.sh
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a --output Pokemon_Moon_Rendering_v4.nro \
  --performance --rust-profile release --render-stages
```

Manually launch with full-memory title override, enter the same field scene and
take a screenshot **including both colored panels**, then close and enable FTP.
No automated launch/input, save edits, system changes, brightness compensation
or claims of a solved scene are part of this investigation.

## Web references consulted

- deko3d Primer: <https://github.com/devkitPro/deko3d/blob/master/Primer.md>
  Documents explicit shader bindings, independent origin/clip conventions,
  GPU image mappings, synchronization, and the lack of shader linking. It
  supports retaining matching clip-space flags and checking actual GPU state.
- Current 3dbrew GPU registers:
  <https://www.3dbrew.org/wiki/GPU/Internal_Registers>
  Documents register/FIFO semantics. The current command header defines the
  extra-parameter field as **20–27**, with 28–30 unused. An older web-search
  revision says 20–30; it is not justification for widening the parser to 11 bits.
- PICA lighting: <https://www.3dbrew.org/wiki/GPU/Fragment_Lighting>
  Describes fragment-lighting/quaternion inputs; correct finite CPU inputs do
  not by themselves prove the final GPU lighting result.
- Azahar PICA implementation consulted read-only:
  <https://github.com/azahar-emu/azahar/blob/master/src/video_core/pica/pica_core.cpp>
  Its VS-to-GS uniform mirroring is consistent with the existing parser; no
  speculative reverse-mirroring or emulator fallback was added.
