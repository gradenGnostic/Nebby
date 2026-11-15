# Isolated Switch PICA renderer archive

This target cross-compiles **actual deko3d renderer implementation**, not OoT's
generated game code. The real renderer and mandatory services now final-link in
an AArch64 reference executable. It is **not integrated with native Moon** and
has not been GPU-executed. Only the explicitly optional OoT grass enhancement is
disabled; mandatory services use actual implementations.

## Repeat the build

From the Nebby root:

```sh
bash tools/switch/build_pica.sh
```

Requirements: host CMake >=3.24, Ninja, Git, a C++20 host compiler,
devkitA64/libnx/deko3d/switch-zlib, and network access for pinned dependency
fetches. Cross compilation uses **one compiler worker**; host boundary tests are
compiled and run sequentially afterwards (`CXX_FOR_BUILD` overrides host `c++`).
The SDK defaults to `build/switch/sdk/opt/devkitpro`; override its location with
`NEBBY_SWITCH_SDK`. It validates/preserves existing no-space symlinks at
`/tmp/opencode/nebby-switch` and `/tmp/opencode/nebby-devkitpro`; a conflicting
path is an error, never overwritten.

The external, read-only donor defaults to
`/tmp/nebby-switch-refs/TriAevum-Switch` (`NEBBY_PICA_DONOR` overrides it).
To prepare a separate checkout if missing:

```sh
git clone --branch deko3d https://github.com/GustavoHenriqueRocha/TriAevum-Switch.git /tmp/nebby-switch-refs/TriAevum-Switch
git -C /tmp/nebby-switch-refs/TriAevum-Switch checkout --detach 80ca0c240b41e432b2c815459fd1d1aa48727aa8
```

Do not run these preparation commands over an existing checkout with user work.
CMake rejects the wrong HEAD or modified tracked donor runtime files. ImGui is
fetched into the build directory at exact commit
`4806a1924ff6181180bf5e4b8b79ab4394118875` (v1.91.9b-docking), the version the
primary donor requests. No existing Nebby vendor headers are mixed into it.
The local config matches the donor's pointer-sized `ImTextureID` and math options.
JSON is pinned to `9cca280a4d0ccf0c08f47a99aa71d1b0e52f8d03` (v3.11.3).
stb_image is the same revision requested by the donor,
`0bc88af4de5fb022db643c2d8e549a0927749354`, with SHA-256
`c54b15a689e6a1f32c75e2ec23afa442e3e0e37e894b73c1974d08679b20dd5c`.

Outputs, all under `build/switch/`:

* `pica/libnebby_switch_pica.a`: eight deko3d translation units, the actual
  texture decoder, texture-pack/PBR service, GLSL translator, and local C boundary.
* `pica/libnebby_switch_pica_imgui.a`: four ImGui core translation units, no
  SDL/OpenGL platform backends.
* `pica/source-manifest.txt`: exact donor/ImGui pins and source SHA-256 hashes.
* `pica/undefined-symbols.txt`: per-object undefined references (includes
  references satisfied elsewhere inside the archive).
* `pica/pica-combined.o`, `pica/external-symbols.txt`: relocatable link of both
  archives and its remaining external symbols, removing internal false positives.
* `pica/nebby_pica_link_smoke.elf`, `.map`: final-linked C reference frontend.
  `--whole-archive` retains all renderer objects; `--no-gc-sections` prevents
  unused-method elimination from hiding dependencies.
* `pica/final-undefined-symbols.txt`: final ELF unresolved symbols; must be empty.
* `pica/final-defined-symbols.txt`: evidence of actual renderer/service symbols.
* `pica/host-boundary-tests`: executed host transfer-conversion/hook tests.
* `logs/pica-build.log`: append-only configure/build output and failed command,
  line number and exit code. Previous failures are retained.

## Compiled source inventory

Under the donor's `runtime/three_ds_recomp/src/`:

```text
fast/backends/gfx_deko3d.cpp
fast/backends/gfx_deko3d_device.cpp
fast/backends/gfx_deko3d_shaders.cpp
fast/backends/gfx_deko3d_pica_resources.cpp
fast/backends/gfx_deko3d_pica_targets.cpp
fast/backends/gfx_deko3d_pica_draw.cpp
fast/backends/gfx_deko3d_ui.cpp
fast/backends/gfx_deko3d_selection.cpp
fast/oot3d/pica_texture_decode.cpp
fast/oot3d/azahar_texture_pack.cpp
fast/oot3d/azahar_pbr_materials.cpp
fast/renderer3ds/pica_gl_shader_dialect.cpp
```

All source files and their GPL notices remain in the pinned external checkout.
The donor's existing generic UI and scanout shader headers are consumed in place;
no private shader packs, title-generated code, grass/shadow data, ROM assets or
Nintendo-derived DKSH packs are copied into tracked Nebby files.

Local `src/` adds acquire-hook storage/optional grass policy, stb_image's real
implementation, explicit POD transfer conversion and the C lifecycle frontend.

## Resolved services and disabled extension

`Fast::{Set,Get}WindowAcquireHook` uses actual callback storage with the same
render-thread-confinement contract as the donor GL implementation. Host tests
verify set/get, callback invocation before/after acquire, and clearing it.

`NEBBY_PICA_OOT_GRASS=OFF` is an explicit isolated-build policy. Only
`GrassObserveDraw` and `GrassEndFrame`, optional title-enhancement hooks, do
nothing. Enabling the option is rejected because this target intentionally
contains no OoT grass scene data or implementation. Mandatory PICA calls are
never replaced with no-ops. `nebby_pica_oot_grass_enabled()` exposes this policy.

`AzaharTexturePackRuntime` is the actual donor implementation, including its
worker, image decoding, JSON configuration, PBR indexing, PNG/zlib and CityHash
code. The texture pack is not fabricated and no white-texture service stub is
used. The implementation compiles and final-links unchanged; actual SD image
loading/worker behavior remains a runtime validation task.

The actual texture decoder and ImGui's `GetIO` are resolved. CMake exports
deko3d, zlib and companion-ImGui linkage on `nebby_switch_pica`. The final ELF
also resolves libnx, newlib/pthread, C++ runtime and math. Its undefined-symbol
report is empty. Final linkage does not establish GPU execution, shader coverage
or image correctness.

## Narrow C ABI

`include/nebby_pica.h` is usable from C, without any donor C++ headers:

* Opaque handle construction/name/destruction; construction does not create a GPU.
* Initialization and transfer submission return explicit errors; submission before
  initialization fails with `NEBBY_PICA_NOT_INITIALIZED`.
* `nebby_pica_transfer_v1` copies the current Moon facade's shared scalar fields
  into the pinned fork's view **field by field**, with explicit presentation-mode
  mapping. No C++ layout punning is used.
* Moon custom region, aspect and opacity overrides are explicitly rejected, as
  is the donor-only PictureInPicture mode. Unrepresentable behavior is not lost
  silently. Guest-materialization/line-offset retain the donor's false/zero
  defaults; this is not a guest-write/completion integration contract.
* The ABI exposes a real acquire-hook callback adapter.

The reference executable's C `main` references this boundary and actual backend
constructor/destructor. It does not call initialization or GPU draw functions.
There is no Moon draw-POD converter or Moon engine connection yet. The host test
checks full-width identity preservation, transfer field conversion, explicit
unsupported/invalid cases and unchanged output on rejected conversion.

## Native Moon version mismatch

The inspected Nebby donor at `workspace/tools/external/triaevum` was commit
`66261927e0ea089b2f1d323ddc13a3c65606f084`. Its `pica_uniform_layout.h` was
byte-identical to this primary fork, but `pica_render_backend.h` was not:

* Primary fork adds `LightBinding`, uber-fragment source/key/hooks, and
  `TemporalCameraOnly` to the draw facade.
* Nebby's transfer facade has `PresentationRegion`, `PresentationAspect` and
  `PresentationOpaque`; the primary fork lacks these fields and instead adds
  `MaterializeGuest`, `InputLineOffset` and a PictureInPicture mode.
* Primary fork also changes copy identities and snapshot metadata.

Consequently, do not pass Nebby structs across this archive's ABI or combine both
definitions of the `Fast` renderer classes in one program. Moon's current adapter
owns `GfxRenderingAPIVulkan`, creates a Vulkan SDL window, and calls the Vulkan
plan/bridge. A deliberate source-level conversion and compatible shared renderer
version are prerequisites; no unsafe reinterpret-cast adapter is added here.

The primary fork also retains Shadow2D producer skipping, no-shadow consumer
fallbacks and generic readback/framebuffer API stubs. Its shader loader requires
a matching offline `deko3d.pack` and can skip draws with missing stages. A future
Moon port needs Moon shaders, never the OoT pack.

## Recorded verification (2026-11-13)

With the supplied GCC 15.2 SDK:

1. Initial real cross-compile failed on `ImTextureID` in
   `gfx_rendering_api.h`: it directly includes `imconfig.h`, bypassing
   `IMGUI_USER_CONFIG`. Fixed by force-including the local ABI configuration.
2. All eight backend files and the dialect translator compiled and archived.
3. Added the actual standalone texture decoder and four ImGui core files;
   both final archives built and their combined relocatable link succeeded.
4. Final-link work initially hit CMake's unsupported `LINK_LIBRARY:WHOLE_ARCHIVE`
   feature for NintendoSwitch. Replaced that generator expression with explicit
   GNU whole-archive flags. One 120-second tool invocation timed out during the
   single-worker compile; the next invocation resumed and completed successfully.
5. Real `azahar_texture_pack.cpp`, `azahar_pbr_materials.cpp` and stb_image compiled;
   the final ELF linked with zero undefined symbols. Its defined-symbol report
   retains `SubmitPicaDraw`, `SubmitPicaDisplayTransfer`, `Init`, the concrete
   deko3d vtable and texture-pack `Instance/Configure/ResolveOrQueue/PollQueued`.

Actual Moon shader-cache discovery found `data/shader-caches/` empty and
`/tmp/opencode/moon-gpu` absent. A recursive search under `data/` found no `.src`,
vertex/fragment `.glsl`, or shader-cache `.bin` candidates. No substitute OoT
shader pack was compiled. Backend compilation succeeded independently of a pack.

## Licensing

TriAevum originals: GPL-3.0-or-later; preserve donor `LICENSE`,
`LICENSE_SCOPE.md`, `THIRD_PARTY_NOTICES.md` and applicable component notices when
redistributing source/binaries. Existing donor component notices retain their
scope. ImGui is MIT (`build/switch/pica/_deps/imgui-src/LICENSE.txt`). Installed
deko3d/zlib are zlib-licensed, JSON is MIT and stb_image includes its MIT/public
domain terms in the pinned header. This target does not include the restricted iMMERSE/DLSS
modules or OoT PGO/game-generation product targets.
