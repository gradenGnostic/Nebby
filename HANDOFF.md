# Nebby K01E handoff — Pokémon Moon on ARMv7 / GLES 3.0

Last updated: 2026-10-20 (post-renderer-inspection; supersedes the earlier same-day checkpoint)

## Latest checkpoint — LG K42 running Moon in 3D, 2026-10-20

LG K42 deployed successfully. Serial LMK420DUM7AEJRYLBI, Android12/API31,
32-bit ABI only, PowerVR RogueGE8320 GLES3.2. Installed :k01e ARMv7 APK
(com.nebby.moon.k01e/.K01eActivity), game privately files/moon.cxi and PCsave
plus .format in files/moon-fs/savedata/0004000000175E00. Verified game size and
beginning/middle/end64KiB samples; PCsave byte-exact. Temporary transfer files
removed from /data/local/tmp. PCsave source unchanged.

**Verified actual3D:** continued granddijay / Pokémon League /17:33 PCsave,
character and League room render on phone. Left there for user, no moving/saving.
Evidence /tmp/lg-moon-world.png, /tmp/lg-moon-working.log. Audio still silent.
Runtime still logs missing display-transfer source (likely lower screen); top
screen does show real3D. Do not claim perfect graphics/performance/full gameplay.

LG startup initially rejected clamp-to-border. Fixed GLES3.2/EXT/OES native
border clamp capability check, borderRGBA cache identity and actual bordercolor
sampler upload in gfx_opengl_pica.cpp. No edge-clamp approximation.
Scoped glFinish per-draw workaround to Adreno320 detection only, so PowerVR
runs asynchronously. K01E preserves workaround. Final :k01e build succeeded,
APK installed and on-device movie, Continue menu and 3D scene verified.

Earlier K01E task requested12FPS; not achieved/verified. Main A25/ARM64 app and
other device apps/settings unchanged. K01E disconnected. K01E PCsave backup
is data/android-backups/k01e-pc-save-20261020-143255. Current PCsave source is
data/profiles/alola/saves/savedata/0004000000175E00/main (441856 bytes).
Older checkpoints below describe intermediate diagnostics; latest above wins.

## Active 3D crash follow-up — 2026-10-20

User reached first3D scene and reported crash. Latest crash was a controlled
renderer rejection: ES300 fragment shader used unsupported `fma` (8 cascading
compile errors); process returned IPC/GSP error. Added ES300-only scalar/vec2/3/4
nebby_fma ordinary highp multiply/add fallback; GL43 unchanged. Actual captured
failing fragment now compiles on tablet EGL/GLES3 (status1, GL error0), host
GLSL validation passes, shader dialect suite5/5 pass.

Reproducing via English ->Begin game ->A on settings-saved message revealed a
SECOND issue: actual Adreno GPU execution hang/context loss, thread waiting in
adreno_waittimestamp, no further frames. Force-stopped only Nebby package.
Temporary diagnostic build installing session27902: ring8 program sources in
private files/program-N.vert/.frag, MOON_PROGRAM_BUILD/BEGIN/END + glFinish on
first use of eachprogram to identify offending GPU shader. Remove diagnostics
after fix. App is still isolated com.nebby.moon.k01e, serialEAOKCX275389.
Do not claim3D fixed yet. Language/settings selection was performed to reproduce;
no story/save gameplay progression. Quick taps still sometimes missed, holds work.
Latest crash logs /tmp/k01e-crash-*.log; original failed3D shader
/tmp/k01e-failed-3d.frag, fixedversion /tmp/k01e-fixed-3d.frag.
Private gl-compile/fixed-3d.frag and /data/local/tmp/k01e-gl-compile,
k01e-fixed-3d.frag are our scratch to remove later.

## Current state — Moon boots and renders, 2026-10-20

**Real Pokémon Moon language menu is visible and animated on K01E.** D-pad
navigation was verified (English -> Español); no language was confirmed and
no gameplay/story/save progression was performed. Full 3D gameplay is untested.
Audio is currently silent in this API21 host. Performance is limited.

- Device `EAOKCX275389`, isolated package `com.nebby.moon.k01e`, activity
  `.K01eActivity`. Upper display by default; SCREEN toggles lower/upper.
  EXIT stops the native process gracefully. Installed via adb install -r;
  user apps/settings were not modified.
- Build: `bash platform/android/build-k01e.sh`. ARMv7/API21, offline source
  caches from existing ARM64 build (never reuse compiled ARM64 libraries).
- New thin adapter `platform/android/k01e-frontend` feeds existing PICA frontend,
  shared draw-plan bridge and GfxRenderingAPIOGL. No new renderer.
- `k01e-jni/src/boot.rs` boots actual AOT (188195 entries/115 modules), native
  services, scheduler, HID. Short touch presses are latched into native HID.
- Private `files/moon.cxi`: 3,202,183,168 bytes. Local ignored decompression
  `data/android-imports/moon-k01e.cxi`. Strict code identity check passes.
- Fixed API21 RNG source and ARMv7 tick conversion without __int128.
- Fixed API21 32-bit rooted FS reads beyond2GiB with retained pread64 handle;
  on-tablet sparse3GiB/persistence/traversal/symlink regression passed.
- GL fixes: ES300 scanout shader, explicit EGL extent, tiled FB row-alias
  transfers (Moon padded256x512 ->240x400/320), ES300 isnan overload workaround
  and signed switch labels for old Adreno compiler.
- **Actual geometry root cause:** Adreno320 miscompiles integer ternaries with
  compound conditions. `offset >= -128 && offset <=127 ? offset : 0` returns0
  even for33, despite both comparisons true. GPU TF exposed bad lookup f32
  instead of f65. Tiny standalone GLES GPU test proved it; equivalent explicit
  branch fixes both default uniforms and UBO lookup. ES300 translator now
  rewrites this exact decompiler helper; desktop GL43 stays unchanged.
  Do NOT add giant96-case lookup (compiler OOMs) or move uniforms out of UBO:
  neither is needed. These abandoned experiments were removed.
- Removed TF/CPU raw dumps/framebuffer readbacks from final build and disabled
  IPC trace env. Bounded failed-shader dump remains for future diagnosis.
- Shader dialect regression suite:4/4 pass. On-device GPU lookup test passes
  with branch workaround. Final APK rebuilt without diagnostic varyings.
- Final installation/boot verification in progress: session40202.
- Evidence before cleanup: `/tmp/k01e-top-fixed.png` (language menu),
  `/tmp/k01e-moon-input-hold.png` (Español selected), logs `/tmp/k01e-*.log`.
- Android5: explicit `/system/bin/cat`; pull logs then host tail/rg. No tail or
  pidof executable. Native.log truncates each launch; boot.log appends.
- Launcher integration and full gameplay/audio work are separate follow-ups.
  Legacy launcher may still mark Moon unsupported. Launch standalone K01E app.
- Preserve other repo changes, main A25/ARM64 behavior and saves. No agents.
  User wants extremely terse communication.

## Historical probe and reconnaissance notes

Everything below describes the earlier probe-only checkpoint. Its missing-work
and blocker lists are historical; the current state above supersedes them.

## Target

| Item | Value |
| --- | --- |
| Device | ASUS K01E (Transformer Pad TF300T class) |
| OS | Android 5.0.2, API 21 |
| CPU | ARMv7 (32-bit only) |
| GPU | Adreno 320, GLES 3.0, no Vulkan |
| RAM | ~847 MB |
| adb serial | `EAOKCX275389` |
| Package | `com.nebby.moon.k01e` (`com.nebby.moon.debug` is the ARM64 launcher) |
| Activity | `com.nebby.moon.k01e/.K01eActivity` |

## What is verified on device (2026-10-20)

Installed APK: `platform/android/k01e/build/outputs/apk/debug/k01e-debug.apk`
(3,216,776 bytes, only `lib/armeabi-v7a/`, `libmoon_k01e.so` 1,761,584 bytes,
`libc++_shared.so`).

Logcat from the final rebuilt APK:

```
GL_VERSION=OpenGL ES 3.0 V@84.0 AU@05.00.02.006.019 (CL@)
GL_RENDERER=Adreno (TM) 320
GL_VENDOR=Qualcomm
GLSL=OpenGL ES GLSL ES 3.00
max_texture=4096 max_vs_uniform=256 max_fs_uniform=224 max_varyings=16
PicaVertexUniforms block=1 size=1616
PicaFragmentUniforms block=0 size=1168
PICA-shaped FBO complete 480x800
GLES 3.0 foundation ready
engine status bitmask = 15 (input=1 memory=2 services=4 32bit=8)
stats: gl=ready frames=720 draws=1440 gl_errors=0 last=0x0000 surface=1280x752 fbo=480x800
```

Screenshot: `/home/granddijay/.cache/opencode-tmp/k01e_after_cleanup.png`
(textured cube, correct orientation after scanout, no GL errors).

What this proves:

- EGL/GLES 3.0 context on `ANativeWindow` works on the Adreno 320.
- PICA-style GLSL ES 3.00 shaders from TriAevum's dialect translator compile
  and link on-device (vertex + fragment + scanout program).
- The 480×800 FBO is complete; presentation works without glReadPixels.
- Real 32-bit engine code (`pokemon3ds-runtime`) executes: input, memory page
  span, service namespace, and 32-bit `usize` all report true (bitmask 15).
- No GL error across 1440 draws.

What this does **not** prove:

- Any Moon command list was submitted.
- Any Moon framebuffer/display transfer was produced.
- The game archive/CXI is available on the device.
- The PICA backend is linked into the APK (it is only syntax-compiled; see below).

## Components

### `:k01e` Android module — `platform/android/k01e/`

Separate from the working ARM64 `:app` / `runtime-jni`; nothing in those was
changed for this module.

- `src/main/cpp/k01e_gles.cpp` — EGL init, GLES 3.0 FBO, PICA-shaped shaders,
  scanout (portrait 480×800 → landscape 1280×752), render loop, JNI.
- `src/main/cpp/CMakeLists.txt` — armv7 target; links the 32-bit engine
  staticlib, the ES 3.00 shader dialect TU, EGL/GLESv3/android/log/dl.
- `src/main/java/com/nebby/moon/k01e/K01eActivity.kt` — SurfaceView, render
  loop, status overlay.
- `src/main/java/com/nebby/moon/k01e/GlBridge.kt` — `System.loadLibrary("moon_k01e")`
  and JNI declarations (`nativeStart/Stop/Frame/Info/Stats/EngineStatus/PushInput`).

### `k01e-jni` Rust crate — `platform/android/k01e-jni/`

- Only `native-input` is enabled. `host-audio` (cpal/AAudio, API 26) and
  `host-gamepad` (gilrs) are deliberately excluded: either would add
  `DT_NEEDED libaaudio.so`, which does not exist on API 21, and the loader
  would reject the entire `.so`.
- `src/lib.rs` exports `Java_com_nebby_moon_k01e_GlBridge_nativeEngineStatus`
  and `..._nativeEnginePushInput`. It executes genuine runtime code, not stubs.
- Verified ELF32 ARM, NEEDED: `libEGL`, `libGLESv3`, `libandroid`, `liblog`,
  `libdl`, `libm`, `libc++_shared`, `libc`.

### Moon AOT archive (ARMv7)

- `platform/android/game-libs/armeabi-v7a/librecomp_android.a` — 208 MB,
  compiled from 143 recompiled Moon sources + 8 shims, `recomp_abi` present.
- This archive is **not yet linked into the APK** and no game data is on the
  tablet. `/data` has 6.7 GB free; no CXI was found on `/sdcard`.

### Vendored TriAevum

- Path: `workspace/tools/external/triaevum` (HEAD `f25001282c716b36d83386793eec7bd47f7770e3`).
- Reference clone outside Nebby: `/home/granddijay/TriAevum-gles-reference`
  at `17218b0cfdb944645bb5cde5249f313dca7e53ce` (record this SHA; do not
  confuse it with the vendored HEAD above).

Changes made in the earlier part of this session:

1. `runtime/three_ds_recomp/include/fast/renderer3ds/pica_gl_shader_dialect.h`
   and `src/.../pica_gl_shader_dialect.cpp` — added
   `TranslatePicaShaderToOpenGlEs300(source, vertexStage, output, error)`.
   It rewrites GLSL 4.30 PICA shaders to GLSL ES 3.00, including the epilogue
   `gl_Position = vec4(x, y, -2*z - w, w)` and sampler/UBO differences.
   Host tests pass; rejects Shadow2D image stores and SSBOs explicitly.
2. `src/fast/backends/gfx_opengl_pica.cpp` — added a `NEBBY_PICA_GLES3` path
   (2020 lines now). It **syntax-compiles** for armv7/API 21 with
   `USE_OPENGLES` + `NEBBY_PICA_GLES3`; it is **not yet compiled into :k01e**
   and no link has been attempted.
   - Desktop-only rejection guards now accept the ES path.
   - `glDrawBuffer` → `glDrawBuffers(1, ...)`.
   - `glClearDepth` → `glClearDepthf`.
   - `glMemoryBarrier` → no-op.
   - `glLogicOp` → `ApplyPicaGlLogic`: COPY/NOOP/CLEAR map to blend/color-mask;
     other modes fall back to COPY and are counted/logged
     (`NEBBY_GLES_LOGIC_OP_FALLBACK`, first 8 only). This is a visible
     limitation, not a silent skip.
   - `glDrawElementsBaseVertex` → CPU rebase through a scratch element buffer
     (correct for 8/16-bit indices; base 0 is a direct draw).
   - Desktop logic-op enums supplied manually because GLES 3.0 headers omit them.
   - UBO bindings assigned by block index (vertex 0, fragment 4) after link,
     because GLSL ES 3.00 has no `layout(binding=)` for uniform blocks.
   - PICA Shadow2D producer (`FragmentOperationMode == 3`) explicitly rejected
     with "requires OpenGL ES 3.1 (image load/store)" instead of drawing wrong.
   - `glBindImageTexture` and `GL_TEXTURE_LOD_BIAS` are guarded out on ES.
   - The remaining warning is a pre-existing tautological `ByteStride` compare
     in the desktop path.
   - The same file still syntax-compiles with the ARM64/API 21 toolchain and
     without `USE_OPENGLES`, so the working ARM64 OpenGL path was not broken.

Syntax-check command used (no link):

```sh
NDK=/opt/android-sdk/ndk/29.0.14206865/toolchains/llvm/prebuilt/linux-x86_64/bin
$NDK/armv7a-linux-androideabi21-clang++ -std=c++20 -fsyntax-only \
  -DENABLE_OPENGL -DUSE_OPENGLES -DNEBBY_PICA_GLES3 \
  -Iworkspace/tools/external/triaevum/runtime/three_ds_recomp/include \
  -Iworkspace/tools/external/triaevum/runtime/three_ds_recomp/src \
  -Iworkspace/tools/external/triaevum/runtime \
  -Iplatform/android/_deps/sdl-build-arm64-v8a/include \
  -Iplatform/android/_deps/sdl-build-arm64-v8a/include/SDL2 \
  -Iplatform/android/_deps/sdl-build-arm64-v8a/include-config-release/SDL2 \
  -Iplatform/android/_deps/renderer-build-arm64-v8a/_deps/imgui-src \
  workspace/tools/external/triaevum/runtime/three_ds_recomp/src/fast/backends/gfx_opengl_pica.cpp
```

## Renderer inspection (2026-10-20, latest work)

These files were inspected in full/part; the conclusion is that almost all
renderer logic already exists and must be reused.

### `Fast3dWindow.cpp` / `Fast3dWindow.h`

This is the legacy Fast3D/Interpreter window (`mInterpreter`, `Gfx*`
commands). It is **not** the native PICA path and is not needed for Moon.
Its `InitWindowManager()` is still useful as the reference for how SDL2
selects OpenGL vs Vulkan, but Moon submits PICA command lists directly.

### `GfxRenderingAPI` (`include/fast/backends/gfx_rendering_api.h`)

- Derives from `::Fast::Renderer3ds::PicaRenderBackend`.
- The base class already declares `SubmitPicaDraw`,
  `SubmitPicaDisplayTransfer`, `ClearPicaRenderTarget`,
  `SubmitPicaMemoryFill`, `PublishPicaCompositionSequence`,
  `QueuePicaCompletion`, `TakePicaCompletions`, `ResetPicaState`, plus the
  VRAM capture/restore hooks.
- Defaults reject with an explicit error, so any backend that does not
  implement PICA fails visibly rather than silently.

### `GfxRenderingAPIOGL` (`gfx_opengl.cpp` + `gfx_opengl_pica.cpp`)

Already implements everything the thin adapter needs:

- `SubmitPicaDraw`: builds/caches GL programs, creates render targets keyed by
  physical address/extent/format, uploads vertex/index/uniform buffers, binds
  textures and lighting LUTs, applies blend/depth/stencil/scissor, draws.
- `SubmitPicaDisplayTransfer`: copies the source target with
  `glBlitFramebuffer`, then optionally presents with the scanout program.
- `SubmitPicaMemoryFill`, `ClearPicaRenderTarget`, `PublishPicaCompositionSequence`,
  `QueuePicaCompletion`, `TakePicaCompletions`, `ResetPicaState`.
- `CapturePicaColorTargets`, `CapturePicaTextureCache`,
  `CapturePicaPresentationState` and the matching restore functions.
- `Init()` only requires a current GL context. It does **not** swap buffers;
  `EndFrame()` is `glFlush()`.
- `SubmitPicaDisplayTransfer(Present=true)` currently calls
  `SDL_GL_GetCurrentWindow()` / `SDL_GL_GetDrawableSize()` / `SDL_GetWindowSize()`.
  With the k01e custom EGL surface there is no SDL window, so Present=true
  throws. The GPU copy itself completes before that point. This is the one
  presentation seam that must be added (see next steps).

### `gfx_sdl2.cpp`

- Android takes the `use_opengl = !mUsesVulkan` path and creates an SDL
  window + `SDL_GL_CreateContext`, but **does not request a GLES 3.0 context**
  on Android (no `SDL_GL_CONTEXT_PROFILE_ES` / major 3 / minor 0). If SDL is
  used as the window provider, add those attributes.
- SDL's Android video backend expects the SDLActivity Java glue to supply the
  surface. Embedding it in the existing `K01eActivity` is more work than using
  the EGL context already created by `k01e_gles.cpp`.
- For the first proof, do not use SDL at all: use the existing current EGL
  context, `SubmitPicaDisplayTransfer` with `Present=false`, then read the
  display target or blit it to the default FBO in the host loop.

### `moon_triaevum_frontend.cpp` (ARM64 Vulkan frontend)

- The actual PICA work is:
  `Oot3dPicaFrontend` + `CtrPicaBackend` + `Oot3dPicaSubmissionQueue` +
  `BuildOot3dPicaVulkanDrawPlan` + `SubmitOot3dPicaVulkanDrawPlan`.
- Despite the name, `SubmitOot3dPicaVulkanDrawPlan` is **backend-agnostic**:
  it packs uniforms, builds spans, and calls
  `Oot3d::Renderer::PicaRenderBackend::SubmitPicaDraw` on whatever backend is
  passed. No Vulkan objects are created there.
- `moon_pica_draw_submission.cpp` in Nebby is the local copy with title
  vertex artifacts removed; use this one, not the upstream Vulkan-specific
  variant.
- The rest of the ARM64 file is presentation/HUD/battle/SDL/Vulkan
  composition policy and should not be copied wholesale.

### `moon_triaevum_submit_pica` data flow to reuse

1. Runtime passes `(paddr, bytes, size, memoryContext, guestRead)`.
2. `CtrPicaBackend::SubmitCommand` parses the command list into a queue.
3. `Oot3dPicaSubmissionQueue::TakePendingDraws` yields resolved submissions.
4. `BuildOot3dPicaVulkanDrawPlan` resolves shader sources, uniforms, vertex
   bindings, indices, textures and framebuffer state from guest memory.
5. `SubmitOot3dPicaVulkanDrawPlan(backend, plan, ...)` turns that into a
   `PicaDrawView` and calls `backend.SubmitPicaDraw`.
6. `moon_triaevum_display_transfer` maps to
   `backend.SubmitPicaDisplayTransfer` (`Present=false` for offscreen).
7. `moon_triaevum_memory_fill` maps to `backend.SubmitPicaMemoryFill`.

The adapter therefore only owns: lifetime/mutex, guest-memory callback scope,
the four C entry points, backend construction, and presentation.

## Scratch data (removed)

A 3.0 GB decompressed Moon CXI was created at
`/home/granddijay/.cache/opencode-tmp/moon-cxi/main.fully-decrypted.cxi`
from
`/home/granddijay/.cache/opencode-tmp/opencode/pokemoon-yellow-migration-20260903/main.fully-decrypted.cxi.zst`
to attempt a host capture. It was **not** placed in the repo or APK and has
been deleted again. Recreate only if a real capture is intended:

```sh
mkdir -p /home/granddijay/.cache/opencode-tmp/moon-cxi
zstd -d -T0 --force \
  /home/granddijay/.cache/opencode-tmp/opencode/pokemoon-yellow-migration-20260903/main.fully-decrypted.cxi.zst \
  -o /home/granddijay/.cache/opencode-tmp/moon-cxi/main.fully-decrypted.cxi
```

Host runner (not executed this session):

```sh
cd /home/granddijay/Nebby
POKEMOON_RENDERER=triaevum POKEMOON_SINGLE_SCREEN=0 TRIAEVUM_DUAL_SCREEN_SCANOUT=1 \
POKEMOON_TRIAEVUM_FRONTEND_LIB=$PWD/workspace/static-recomp-work/native-renderer/build-probe/libmoon_triaevum_frontend_native.so \
POKEMOON_NATIVE_FS_LIB=$PWD/workspace/static-recomp-work/native-filesystem/build-bridge/libctr_native_filesystem.so \
POKEMOON_NATIVE_FS_ROOT=$PWD/workspace/static-recomp-work/nativeization/stage0-baseline/test-profile \
workspace/static-recomp-work/native-renderer/moon-target/release/pokemoon-native \
  /home/granddijay/.cache/opencode-tmp/moon-cxi/main.fully-decrypted.cxi \
  workspace/static-recomp-work/nativeization/remove-zakuro/titles/moon.json \
  workspace/static-recomp-work/nativeization/stage1-gsp/build/libctr_native_gsp.so
```

The runner takes exactly `<game> <profile> <native CTR library>`, needs the
host Vulkan frontend and a display, and has no capture flag. To use it for a
genuine first-command-list capture, add a bounded dump in the frontend
(command list bytes plus every `guestRead` range) before running it.
Do this **after** the thin adapter exists, not before.

## Why Moon still does not boot — ordered blockers

1. **No GLES Moon ABI adapter (critical).** The runtime `dlopen`s a library
   exporting:
   - `moon_triaevum_submit_pica(uint32_t address, const uint8_t* bytes, uint32_t size, void* memory, GuestRead read) -> uint64_t` (draw count, `UINT64_MAX` = reject)
   - `moon_triaevum_display_transfer(...)` (input, output, inputSize, outputSize, flags, memory, read)
   - `moon_triaevum_memory_fill(uint32_t start, uint32_t end, uint32_t value, uint32_t width)`
   - optional `pokemon3ds_pica_save_vram` / `pokemon3ds_pica_restore_vram`

   Window/host ABI needed by `HostWindow::open`:
   `pokemon3ds_host_window_running`, `pokemon3ds_host_shutdown`,
   `moon_single_screen_input`, `moon_single_screen_press_edges`; optional
   `moon_triaevum_wanted_scene_aspect`,
   `moon_triaevum_observe_scene_projection`, `moon_android_layout`,
   `moon_android_touch`, and the `moon_native_battle_*` observers.

   Minimal implementation: a ~200-line C++ file that owns
   `Oot3dPicaFrontend`, `CtrPicaBackend`, `Oot3dPicaSubmissionQueue` and a
   `Fast::GfxRenderingAPIOGL`, using the current EGL context. No second
   renderer.

2. **PICA runtime not linked for armv7.** `gfx_opengl_pica.cpp` compiles, but
   `GfxRenderingAPIOGL`, `pica_geometry_registry`, `pica_shadow2d`,
   `pica_composition_schedule`, texture decode, SDL2 (build-time only for the
   GL backend) and the PICA frontend/plan sources are not in the `:k01e` link.
   Build the renderer runtime as an armv7 CMake target with
   `USE_OPENGLES=ON`, `NEBBY_PICA_GLES3=ON`, `THREE_DS_RECOMP_ENABLE_VULKAN=OFF`
   and link it plus the frontend source set from
   `platform/android/renderer/CMakeLists.txt` (minus `vulkan_android_compat.cpp`
   and the Vulkan/NRI libraries).

3. **Presentation seam.** `GfxRenderingAPIOGL::SubmitPicaDisplayTransfer`
   hard-codes SDL for Present=true. Add either:
   - a `SetPicaPresentationExtent(int width, int height)` hook used when
     `SDL_GL_GetCurrentWindow()` is null (draw to the current default FBO;
     the host loop calls `eglSwapBuffers`), or
   - a host callback that performs the final blit.
   The transfer copy and scanout program should stay in the backend.

4. **Scanout shader is desktop GLSL.** `InitNativePica()` embeds
   `#version 430` scanout vertex/fragment shaders and a
   `layout(binding=0) uniform sampler2D`. GLSL ES 3.00 rejects both. Translate
   them the same way as PICA shaders (`#version 300 es`, `precision`, bind
   `pica_scanout` with `glUniform1i`). Until fixed, `InitNativePica()` throws
   on device.

5. **Game data absent / archive not linked.** The 208 MB ARMv7
   `librecomp_android.a` is built but unused. Linking it requires a boot entry
   point and a CXI source on the device. The only CXI available on the
   workstation is the compressed cache copy (3.0 GB decompressed); do not load
   it whole into the 847 MB tablet. Stream/region-read it.

6. **Shadow2D producer needs ES 3.1.** Moon may use `FragmentOperationMode 3`
   (shadow map). It is explicitly rejected on ES 3.0. Implement a fallback
   (sample the shadow render target as a texture, or emulate depth compare)
   before claiming full rendering.

7. **Audio/gamepad.** API 21 has no AAudio. The k01e crate correctly omits it.
   A boot path must use OpenSL ES or start silent; do not reintroduce
   `host-audio` into this crate.

8. **Logic-op fidelity.** Non-COPY/NOOP/CLEAR PICA logic ops fall back to COPY.
   Moon's 2D/UI passes may rely on them; count and inspect the logged
   `NEBBY_GLES_LOGIC_OP_FALLBACK` lines once real command lists run.

## Prioritized next steps

1. **Build the thin adapter (do this first).**
   Create `platform/android/k01e-frontend/` with:
   - `moon_gles_frontend.cpp`: mutex, guest-memory scope, `PicaFrontend`
     equivalent for GL, the four exported C functions, and optional
     save/restore.
   - `CMakeLists.txt`: armv7 target linking the armv7 renderer runtime
     (built with `USE_OPENGLES` + `NEBBY_PICA_GLES3`), the PICA frontend /
     plan / shader-gen source set, `moon_pica_draw_submission.cpp`, EGL,
     GLESv3, android, log, dl.
2. **Use the existing EGL context.** Instantiate `GfxRenderingAPIOGL`,
   call `Init()` while `k01e_gles.cpp`'s context is current. Do not create a
   second context or a second surface. Do not use `Fast3dWindow`.
3. **Add the presentation hook** and translate the scanout shaders to
   `#version 300 es`. Verify `InitNativePica()` succeeds on the Adreno 320.
4. **Prove one genuine submission before full boot.**
   - Synthetic first: build a `PicaDrawView` through
     `SubmitOot3dPicaVulkanDrawPlan` and confirm `SubmitPicaDraw` returns true
     with no GL error. This checks the adapter plumbing but is **not** the
     Moon proof.
   - Genuine: add a bounded capture to the host frontend (command list bytes +
     every `guestRead` range), run `pokemoon-native` once to the first draw,
     then replay that exact command list and memory ranges on the tablet via
     the adapter. Report draw count > 0 and non-empty pixels from the target
     framebuffer. Only then claim a genuine Moon PICA submission works.
5. **Then build out the full frontend**: window ABI, input, save/restore,
   display transfer pairing, and finally the boot path (link
   `librecomp_android.a`, CXI provider, OpenSL ES or silent audio).
6. Handle Shadow2D via ES 3.0 fallback; measure PSS (probe ~45 MB, game
   archive will dominate).
7. Keep the ARM64 `:app` untouched and green throughout.

## Hard constraints

- Do not reset/clean/re-clone/rebase/discard/push. All changes are
  uncommitted local work; preserve untracked files.
- Do not switch to Citra or implement ARM direct execution.
- Do not claim Moon renders from the cube/probe or from a UI screenshot.
- Do not bundle copyrighted game data in the APK or repo.
- Keep the working ARM64 port functional; isolate 32-bit changes.
- Tablet API 21: never add `libaaudio.so` / API 26 symbols to `libmoon_k01e.so`.
- Reuse `GfxRenderingAPIOGL` and `SubmitOot3dPicaVulkanDrawPlan`; do not fork
  renderer logic or replace PICA operations with no-ops.

## Quick state check

```sh
cd /home/granddijay/Nebby
git status --short          # expect many modified/untracked files; do not clean
adb -s EAOKCX275389 shell dumpsys window | grep mCurrentFocus
adb -s EAOKCX275389 logcat -d | grep "NebbyK01E" | tail -30
```

If the overlay says `gl=ready ... gl_errors=0`, the foundation is healthy.
That is the current, honest state — not a Moon boot.
