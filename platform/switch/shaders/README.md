# Moon offline shader preparation

Run from the repository root:

```sh
python3 tools/switch/build_moon_shaders.py
```

This builds a small host C++ adapter against the separately checked-out TriAevum
donor at `80ca0c240b41e432b2c815459fd1d1aa48727aa8`, then runs the saved
`build/switch/logs/desktop-launch-plan.json` command with its environment and
unset list. The save profile is copied to `build/switch/desktop-profile`; capture
uses 1x resolution and the physical Intel Vulkan ICD when available. Launch is
bounded to 35 seconds, with termination restricted to the process it starts.
Native desktop Vulkan capture is independent of Ryubing's OpenGL requirement.

To compile existing local canonical dumps without launching:

```sh
python3 tools/switch/build_moon_shaders.py --input-dir build/switch/moon-shader-sources
```

Use `--donor` and `--uam` to override local tool paths. Compilation is sequential.
The capture directory must be empty for a new launch, avoiding stale-source
coverage claims. A copied profile is reused; the original profile is never the
capture filesystem root.

## Dialect, uniforms, and keys

`convert.cpp` calls the pinned donor's `TranslatePicaShaderToOpenGl43`, matching
`gfx_deko3d.cpp::ResolvePicaStage` before `gfx_deko3d_shaders.cpp::ShaderStore::Find`.
This lowers descriptor-set qualifiers, the GLSL version, and vertex clip depth.
At this pin there is **no additional fragment-uniform lowering** in either path:
the fragment `PicaFragmentUniforms` std140 declaration and binding 4 remain intact.
The tool preserves them rather than inventing a layout that the runtime cannot
upload. Successful compilation does not establish runtime uniform ABI compatibility.

The manifest records canonical, translated, binary and sidecar SHA-256 hashes,
compiler identity, donor dialect identity, and per-stage diagnostics. Python text
keys are checked against the donor's actual C++ `ShaderTextKey` implementation.
Its FNV offset basis is intentionally different from standard FNV-1a. DKSH scratch
requirements are checked against the pinned donor's 8192-byte queue allowance.

Only successfully compiled, scratch-compatible local entries enter
`build/switch/moon-shaders/moon.partial.pack` (DKP1 format). Nothing is installed to
the donor's hardcoded OoT path. The Switch Moon runtime must explicitly load this
Moon pack and supply matching uniform/texture bindings before it is usable.

All game-derived text, register/uniform dumps, texture sidecars, DKSH and pack
data remain under ignored `build/switch/`. Tracked files contain only generic
host tooling. The frontend samples at most 128 fragment state keys and can miss
vertex variants sharing those keys; even a successful title capture is **partial
coverage**, not a finite gameplay-complete shader library. Consult capture logs
to identify which draws actually ran.
