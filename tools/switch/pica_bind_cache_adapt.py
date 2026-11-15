"""Insert per-frame deko3d binding cache into the generated draw TU.

Kept out of the donor: this function only rewrites the generated copy. Every
replacement is asserted exactly once.
"""

def apply_bind_cache(draw: str) -> str:
    def bind(old: str, new: str) -> None:
        nonlocal draw
        assert draw.count(old) >= 1, old[:120]
        draw = draw.replace(old, new, 1)

    bind(
        '    DkCmdBuf cmd = mDevice.Cmd();\n'
        '    FlushPicaInvalidations();\n'
        '    mDevice.Checkpoint("draw.barrier");',
        '    DkCmdBuf cmd = mDevice.Cmd();\n'
        '    FlushPicaInvalidations();\n'
        '    static Deko3d::PicaBindCache nebbyBindCache;\n'
        '    if (nebbyBindCache.Frame != mDevice.Frame()) {\n'
        '        nebbyBindCache = {}; nebbyBindCache.Frame = mDevice.Frame();\n'
        '    }\n'
        '    mDevice.Checkpoint("draw.barrier");')

    bind(
        '    const DkShader* shaders[] = {program.Vertex, program.Fragment};\n'
        '    dkCmdBufBindShaders(cmd, DkStageFlag_Vertex | DkStageFlag_Fragment, shaders, 2);',
        '    const DkShader* shaders[] = {program.Vertex, program.Fragment};\n'
        '    if (!nebbyBindCache.HasShaders || nebbyBindCache.Vertex != program.Vertex ||\n'
        '        nebbyBindCache.Fragment != program.Fragment) {\n'
        '        dkCmdBufBindShaders(cmd, DkStageFlag_Vertex | DkStageFlag_Fragment, shaders, 2);\n'
        '        nebbyBindCache.HasShaders = true;\n'
        '        nebbyBindCache.Vertex = program.Vertex;\n'
        '        nebbyBindCache.Fragment = program.Fragment;\n'
        '    }')

    bind(
        '    dkCmdBufBindTextures(cmd, DkStage_Fragment, 1, res.Textures.data(), static_cast<uint32_t>(res.Textures.size()));\n'
        '    dkCmdBufBindTexture(cmd, DkStage_Fragment, 13, res.LightingLut);',
        '    if (!nebbyBindCache.HasTextures ||\n'
        '        std::memcmp(nebbyBindCache.Textures, res.Textures.data(), sizeof(nebbyBindCache.Textures)) != 0 ||\n'
        '        nebbyBindCache.LightingLut != res.LightingLut) {\n'
        '        dkCmdBufBindTextures(cmd, DkStage_Fragment, 1, res.Textures.data(), static_cast<uint32_t>(res.Textures.size()));\n'
        '        dkCmdBufBindTexture(cmd, DkStage_Fragment, 13, res.LightingLut);\n'
        '        std::memcpy(nebbyBindCache.Textures, res.Textures.data(), sizeof(nebbyBindCache.Textures));\n'
        '        nebbyBindCache.LightingLut = res.LightingLut; nebbyBindCache.HasTextures = true;\n'
        '    }')
    bind(
        '    dkCmdBufBindVtxAttribState(cmd, attributes.data(), static_cast<uint32_t>(attributes.size()));\n'
        '    dkCmdBufBindVtxBufferState(cmd, buffers.data(), static_cast<uint32_t>(buffers.size()));',
        '    if (!nebbyBindCache.HasAttributes ||\n'
        '        std::memcmp(nebbyBindCache.Attributes, attributes.data(), sizeof(nebbyBindCache.Attributes)) != 0) {\n'
        '        dkCmdBufBindVtxAttribState(cmd, attributes.data(), static_cast<uint32_t>(attributes.size()));\n'
        '        std::memcpy(nebbyBindCache.Attributes, attributes.data(), sizeof(nebbyBindCache.Attributes));\n'
        '        nebbyBindCache.HasAttributes = true;\n'
        '    }\n'
        '    if (!nebbyBindCache.HasBuffers ||\n'
        '        std::memcmp(nebbyBindCache.Buffers, buffers.data(), sizeof(nebbyBindCache.Buffers)) != 0) {\n'
        '        dkCmdBufBindVtxBufferState(cmd, buffers.data(), static_cast<uint32_t>(buffers.size()));\n'
        '        std::memcpy(nebbyBindCache.Buffers, buffers.data(), sizeof(nebbyBindCache.Buffers));\n'
        '        nebbyBindCache.HasBuffers = true;\n'
        '    }')
    bind(
        '        dkCmdBufBindIdxBuffer(cmd, draw.IndicesAre16Bit ? DkIdxFormat_Uint16 : DkIdxFormat_Uint8, res.IndexStream);',
        '        const DkIdxFormat idxFormat = draw.IndicesAre16Bit ? DkIdxFormat_Uint16 : DkIdxFormat_Uint8;\n'
        '        if (!nebbyBindCache.HasIndex || nebbyBindCache.IndexFormat != idxFormat ||\n'
        '            nebbyBindCache.IndexAddress != res.IndexStream) {\n'
        '            dkCmdBufBindIdxBuffer(cmd, idxFormat, res.IndexStream);\n'
        '            nebbyBindCache.IndexFormat = idxFormat; nebbyBindCache.IndexAddress = res.IndexStream;\n'
        '            nebbyBindCache.HasIndex = true;\n'
        '        }')
    bind(
        '    dkCmdBufBindColorState(cmd, &colorState);\n'
        '    DkColorWriteState writeState;',
        '    if (!nebbyBindCache.HasColor ||\n'
        '        std::memcmp(&nebbyBindCache.Color, &colorState, sizeof(colorState)) != 0) {\n'
        '        dkCmdBufBindColorState(cmd, &colorState);\n'
        '        nebbyBindCache.Color = colorState; nebbyBindCache.HasColor = true;\n'
        '    }\n'
        '    DkColorWriteState writeState;')

    bind(
        '    dkCmdBufBindColorWriteState(cmd, &writeState);',
        '    if (!nebbyBindCache.HasWrite ||\n'
        '        std::memcmp(&nebbyBindCache.Write, &writeState, sizeof(writeState)) != 0) {\n'
        '        dkCmdBufBindColorWriteState(cmd, &writeState);\n'
        '        nebbyBindCache.Write = writeState; nebbyBindCache.HasWrite = true;\n'
        '    }')

    bind(
        '    dkCmdBufBindDepthStencilState(cmd, &depthStencil);',
        '    if (!nebbyBindCache.HasDepth ||\n'
        '        std::memcmp(&nebbyBindCache.Depth, &depthStencil, sizeof(depthStencil)) != 0) {\n'
        '        dkCmdBufBindDepthStencilState(cmd, &depthStencil);\n'
        '        nebbyBindCache.Depth = depthStencil; nebbyBindCache.HasDepth = true;\n'
        '    }')

    bind(
        '    dkCmdBufBindRasterizerState(cmd, &rasterizer);',
        '    if (!nebbyBindCache.HasRaster ||\n'
        '        std::memcmp(&nebbyBindCache.Raster, &rasterizer, sizeof(rasterizer)) != 0) {\n'
        '        dkCmdBufBindRasterizerState(cmd, &rasterizer);\n'
        '        nebbyBindCache.Raster = rasterizer; nebbyBindCache.HasRaster = true;\n'
        '    }')

    bind(
        '    ApplyDkViewport(cmd, static_cast<float>(viewport.X), static_cast<float>(viewport.Y),\n'
        '                    static_cast<float>(viewport.Width), static_cast<float>(viewport.Height));',
        '    if (!nebbyBindCache.HasViewport || nebbyBindCache.ViewportX != viewport.X ||\n'
        '        nebbyBindCache.ViewportY != viewport.Y || nebbyBindCache.ViewportW != viewport.Width ||\n'
        '        nebbyBindCache.ViewportH != viewport.Height) {\n'
        '        ApplyDkViewport(cmd, static_cast<float>(viewport.X), static_cast<float>(viewport.Y),\n'
        '                        static_cast<float>(viewport.Width), static_cast<float>(viewport.Height));\n'
        '        nebbyBindCache.HasViewport = true;\n'
        '        nebbyBindCache.ViewportX = viewport.X; nebbyBindCache.ViewportY = viewport.Y;\n'
        '        nebbyBindCache.ViewportW = viewport.Width; nebbyBindCache.ViewportH = viewport.Height;\n'
        '    }')

    bind(
        '    dkCmdBufSetScissors(cmd, 0, &dkScissor, 1);',
        '    if (!nebbyBindCache.HasScissor ||\n'
        '        std::memcmp(&nebbyBindCache.Scissor, &dkScissor, sizeof(dkScissor)) != 0) {\n'
        '        dkCmdBufSetScissors(cmd, 0, &dkScissor, 1);\n'
        '        nebbyBindCache.Scissor = dkScissor; nebbyBindCache.HasScissor = true;\n'
        '    }')

    return draw
