# Eglantine Ampere lowering (GPL-3.0-or-later)

`shader_recompiler/frontend/ampere/lower_to_maxwell.h` and `program_capture.h` originated from
[Franseven/PokeDinner-a-Eglantine-Fork](https://git.eden-emu.dev/Franseven/PokeDinner-a-Eglantine-Fork), a fork of
Eglantine (an Eden-derived Switch 2 emulator), at the commit in `UPSTREAM_COMMIT`. Copyright 2026 Eden Emulator
Project, GPL-3.0-or-later; their encoding reference is Mesa NAK's sm70_encode.rs (MIT, Copyright 2022 Collabora,
Ltd.).

They rewrite Switch 2 (Ampere, SM86) shader code as Maxwell instructions, which the shader translator this project
already uses can take. `common/common_types.h` is ours: the fixed-width type names the headers expect.

Because these files are GPL-3.0-or-later, DKB Recomp as a whole is distributed under GPL-3.0-or-later (see the
repository's LICENSE).

Local corrections include native branch capture, uniform MOV register-bank mapping,
scalar local-load cache modes, and scalar F16 high-half selection for F2I.
The latter follows Mesa NAK's `SM70Encoder::set_swizzle` and `OpF2I::encode`:
[encoding reference](https://chromium.googlesource.com/external/gitlab.freedesktop.org/mesa/mesa/+/b1fe47e94409d81924c8663f58fac97e66ab4527/src/nouveau/compiler/nak/sm70_encode.rs).

Texture layout and TXQ cross-check (2026-11-02): local Eglantine checkout
`eglantine-current` at `641faa9edbdba006ee643624c8807348f4de4648`:
`src/video_core/textures/decoders.cpp::NativeGobOffset` and
`host_shaders/block_linear_unswizzle_2d.comp::SwizzleOffset` exchange address bits
5/6 for Switch 2 GOBs. The native build's `tex_deswizzle.c` implements this bit
layout independently, enabled with RT_NATIVE_TILING for the Pokopia/Bananza build.
`shader_recompiler/backend/spirv/emit_spirv_image.cpp::EmitImageQueryDimensions`
zero-fills spatial components absent from the actual image type. Translator patch
0014 applies that rule before extracting from Vulkan's image-size result vector.
No upstream code was copied for either change. Ampere TXQ split destination mapping
is checked against Mesa NAK `OpTxq::encode` (same encoding reference above).
