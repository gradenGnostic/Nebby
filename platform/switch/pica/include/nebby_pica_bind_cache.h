#pragma once
// Per-frame cache of immutable deko3d pipeline bindings. The PICA stream
// repeats shader/raster/depth/blend state across many draws; resubmitting the
// same command-encoded state costs CPU on the single render thread. Queue state
// persists across command lists, so entries are valid until the next frame,
// when StartFrame/queue state and scanout may have changed. This cache is reset
// on every device frame boundary.
#include <cstdint>
#include <cstring>
#include <deko3d.h>
namespace Fast::Deko3d {
struct PicaBindCache {
    uint64_t Frame = ~0ULL;
    bool HasShaders = false;
    const DkShader* Vertex = nullptr;
    const DkShader* Fragment = nullptr;
    bool HasRaster = false;
    DkRasterizerState Raster{};
    bool HasDepth = false;
    DkDepthStencilState Depth{};
    bool HasStencil = false;
    uint8_t StencilWrite = 0, StencilReference = 0, StencilCompare = 0;
    bool HasColor = false;
    DkColorState Color{};
    bool HasWrite = false;
    DkColorWriteState Write{};
    bool HasBlend = false;
    DkBlendState Blend{};
    bool HasBlendConst = false;
    float BlendConst[4]{};
    bool HasViewport = false;
    float ViewportX = 0, ViewportY = 0, ViewportW = 0, ViewportH = 0;
    bool HasScissor = false;
    DkScissor Scissor{};
    bool HasTextures = false;
    DkResHandle Textures[3]{};
    DkResHandle LightingLut = 0;
    bool HasAttributes = false;
    DkVtxAttribState Attributes[16]{};
    bool HasBuffers = false;
    DkVtxBufferState Buffers[16]{};
    bool HasIndex = false;
    DkIdxFormat IndexFormat = DkIdxFormat_Uint16;
    DkGpuAddr IndexAddress = DK_GPU_ADDR_INVALID;
};
}
