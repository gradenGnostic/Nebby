# Moon outline debug toggle

`MOON_DISABLE_OUTLINES=1` is an **opt-in diagnostic**, not a rendering fix. It
skips exactly two captured stencil-edge post-process passes and leaves all normal
geometry, depth, lighting, textures, other stencil users and display transfers
untouched. The default is **off**.

## Enable

Environment (when invoking the NRO through a launcher that forwards it):

```sh
MOON_DISABLE_OUTLINES=1
```

On the console, edit `sdmc:/switch/nebby/MOON_DISABLE_OUTLINES`. A file whose
first character is `0` or `1` (optional newline) overrides the build default:

```
1
```

Precedence is explicit environment > on-device file > build default. An invalid
environment value is logged and ignored; a valid file value is ignored when the
environment is explicit. The setting is read once in `main()` before guest
execution, then `MOON_OUTLINE_CONFIG MOON_DISABLE_OUTLINES=<0|1>` is logged.
Restart Moon after changing it; it cannot toggle mid-run. Helper:

```sh
python3 tools/switch/set_outline_toggle.py --get
python3 tools/switch/set_outline_toggle.py --set 1
```

`build_switch_runtime.py --disable-outlines` changes the compile-time default to
1; it requires `--performance` and does not change the identity guard.

## What is skipped

The guard is derived from the earlier bounded field capture, not from "looks
black" or a generic stencil test. Both passes must match all of:

| Field | Required |
|---|---|
| Vertex shader key | `60db53680ed914ad` |
| Fragment shader key | `cb5198a0bf887a70` (edge alpha mask) or `be7cf77078bb260c` (composite) |
| Render target / depth | color `18000000`, depth `18300000` |
| Extent / geometry | 256×512, indexed, 6 vertices, color mask 15; topology is logged but not a guard (observed 3, which the backend maps to triangles) |
| Depth / stencil | depth test off, depth write off, stencil test off |
| Blend | enabled, RGB/alpha equations Add |
| Blend factors | `0/1/1/0` or `0/14/8/0` (srcRGB/dstRGB/srcA/dstA) |
| Textures | exactly slots 0,1,2, all at `18300000`, 256×512, RGBA8, type 0, max mip 0 |
| Shader body | samples all three textures, computes the captured `(1-R0)-(1-R1)` and `color_output_2 * 4.0` edge comparison |

A mismatch rejects the skip for that draw. The normal geometry path, depth
comparison/writes, lighting uniforms, material textures and all unrelated
stencil draws remain. In particular this does **not** skip inverted-hull outline
meshes drawn as normal geometry; those were not identified in the capture.

`MOON_OUTLINE_TRACE` records the first eight and every 120th occurrence of either
candidate key, including `match`, `action`, color/depth format, topology, full
blend/stencil state, texture count or why a guard failed. The first v5 hardware
run showed that the shader, stencil texture, target, size and blend all matched
but the guard still rejected both passes because topology was not logged. v6
logged it and showed `topology=3`; v6 still rejected that as geometry-shader
topology, so the skip again did not run. v7 removes topology from the identity
guard entirely: these six-vertex fullscreen passes use topology 3, and the
backend already maps that topology to ordinary triangles. All shader, stencil
texture, target, blend and vertex guards remain exact. Validate a collected log with:

```sh
python3 tools/switch/analyze_outline_traces.py moon-runtime.log
```

The analyzer fails on an unknown pass, a state mismatch, a skipped draw while the
toggle is disabled, or a matched draw that was not skipped while enabled.

## Controlled A/B on the same scene

Use a build with previews off (`--performance` without `--render-stages`) so the
screenshot is the actual final game output.

1. Choose an order and record it. To test the user's hypothesis first, start
   with `set_outline_toggle.py --set 1` (outlines skipped); use `--set 0` for the
   control. Launch Moon manually, load the same save, stand at the same
   spot/camera and take a screenshot. Close Moon and enable FTP.
2. Set the other value; relaunch, return to the identical save, spot and camera,
   and take the second screenshot. Close and enable FTP. Both runs must use the
   same NRO and the same scene/camera for the comparison to be meaningful.
3. Collect logs and both screenshots, then:

```sh
python3 tools/switch/compare_outline_ab.py before.jpg after.jpg \
  --before-panels none --after-panels none --output build/oab
```

The comparison reports luma black fractions, colored-detail fractions, central
and left-character crops, and a side-by-side. It deliberately does not claim
that a lower black fraction is correct: the scene/camera must match, and the
remaining image may still be wrong for other reasons. If the darkness is
unchanged, these two passes are not its cause.

No save, game data, shader pack, system module or firmware is modified. The
toggle does not increase ambient light, force alpha, change clip-space flags,
skip regular draws, alter guest timing or enable an emulator fallback.
