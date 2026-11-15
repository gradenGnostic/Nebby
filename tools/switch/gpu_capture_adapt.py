"""Bounded v28 GPU evidence hooks, generated without modifying donor sources."""


def apply_gpu_capture(draw):
    anchor = '    const uint32_t bytes = width * height * 4U;'
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, '''    static uint64_t totalBytes = 0;
    const uint64_t requested = uint64_t(width) * height * 4U;
    if (requested > 16U*1024U*1024U || totalBytes + requested > 96U*1024U*1024U) return;
    totalBytes += requested;
''' + anchor)
    anchor = '''        std::fwrite(cpu, 1, bytes, file);
        std::fclose(file);'''
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, '''        const size_t written = std::fwrite(cpu, 1, bytes, file);
        const int closed = std::fclose(file);
        Fast::Deko3d::Log("NEBBY_READBACK_FILE path=%s written=%zu expected=%u close=%d", path, written, bytes, closed);
        char metadata[272];
        std::snprintf(metadata,sizeof(metadata),"%s.txt",path);
        if (FILE* meta=std::fopen(metadata,"w")) {
            std::fprintf(meta,"width=%u\\nheight=%u\\nstride=%u\\nformat=RGBA8\\nlinear=1\\nstage=%s\\ncall=%llu\\nwritten=%zu\\n",width,height,width*4U,stage,(unsigned long long)call,written);
            std::fclose(meta);
        }''')
    anchor = '''        if (std::getenv("NEBBY_MOON_PERFORMANCE")) return false;'''
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, '''        if (std::getenv("NEBBY_MOON_GPU_CAPTURE") && std::getenv("NEBBY_MOON_READBACK_DIR")) return true;
''' + anchor)
    helper = r'''
namespace {
// Wall-clock epochs reach gameplay rather than exhausting all captures in menus.
bool NebbyCaptureEnabled() {
    const char* value = std::getenv("NEBBY_MOON_GPU_CAPTURE");
    return value && std::strcmp(value,"1") == 0 && std::getenv("NEBBY_MOON_READBACK_DIR");
}
bool NebbyDrawCapture(const Fast::GfxNativePicaDrawView& draw) {
    if (!NebbyCaptureEnabled()) return false;
    using Clock = std::chrono::steady_clock;
    static const auto start = Clock::now();
    static unsigned epoch=0, remaining=0;
    constexpr unsigned seconds[] = {8,30,55,80,110};
    const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(Clock::now()-start).count();
    if (!remaining && epoch < 5 && elapsed >= seconds[epoch]) {
        remaining=3; ++epoch;
    }
    // Candidate only, NOT a claim of identifying Moon's weather pass.
    if (!remaining || draw.FramebufferWidth!=256 || draw.FramebufferHeight!=512 ||
        draw.FramebufferColorFormat!=0 || !draw.Blend.Enabled || draw.DepthWriteEnabled) return false;
    --remaining;
    return true;
}
bool NebbyTransferCapture() {
    if (!NebbyCaptureEnabled()) return false;
    using Clock = std::chrono::steady_clock;
    static const auto start = Clock::now();
    static unsigned epoch=0, remaining=0;
    constexpr unsigned seconds[] = {15,45,75,105};
    const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(Clock::now()-start).count();
    if (!remaining && epoch < 4 && elapsed >= seconds[epoch]) {
        remaining=2; ++epoch;
    }
    if (!remaining) return false;
    --remaining; return true;
}
void NebbyCaptureDrawEvidence(const Fast::GfxNativePicaDrawView& draw, uint64_t call) {
    const char* directory=std::getenv("NEBBY_MOON_READBACK_DIR");
    if (!directory) return;
    const auto save=[&](const char* suffix, const void* bytes, size_t size) {
        if (!size || size>1024U*1024U) return;
        char path[256];
        std::snprintf(path,sizeof(path),"%s/draw-%06llu.%s",directory,(unsigned long long)call,suffix);
        if(FILE* f=std::fopen(path,"wb")) {
            const size_t written=std::fwrite(bytes,1,size,f);
            const int closed=std::fclose(f);
            Fast::Deko3d::Log("NEBBY_GPU_EVIDENCE path=%s written=%zu expected=%zu close=%d",path,written,size,closed);
        }
    };
    save("vert",draw.VertexShaderSource.data(),draw.VertexShaderSource.size());
    save("frag",draw.FragmentShaderSource.data(),draw.FragmentShaderSource.size());
    save("vertex-uniforms",draw.VertexUniformBytes.data(),draw.VertexUniformBytes.size());
    save("fragment-uniforms",draw.FragmentUniformBytes.data(),draw.FragmentUniformBytes.size());
    for (const auto& texture:draw.Textures) {
        char suffix[40];
        std::snprintf(suffix,sizeof(suffix),"texture-%u.native",unsigned(texture.Slot));
        save(suffix,texture.NativeBytes.data(),texture.NativeBytes.size());
        Fast::Deko3d::Log("NEBBY_GPU_TEXTURE call=%llu slot=%u address=%08x size=%ux%u format=%u type=%u mips=%u/%u wraps=%u/%u native_bytes=%zu",
            (unsigned long long)call,unsigned(texture.Slot),texture.PhysicalAddress,unsigned(texture.Width),unsigned(texture.Height),
            unsigned(texture.NativeFormat),unsigned(texture.NativeType),unsigned(texture.MinMipLevel),unsigned(texture.MaxMipLevel),
            unsigned(texture.NativeWrapS),unsigned(texture.NativeWrapT),texture.NativeBytes.size());
    }
    Fast::Deko3d::Log("NEBBY_GPU_DRAW call=%llu target=%08x depth=%08x vertices=%u textures=%zu blend=%d ops=%u/%u factors=%u/%u/%u/%u depth_test=%d depth_write=%d color_mask=%u",
        (unsigned long long)call,draw.FramebufferColorPhysicalAddress,draw.FramebufferDepthPhysicalAddress,
        draw.VertexCount,draw.Textures.size(),int(draw.Blend.Enabled),unsigned(draw.Blend.EquationRgb),unsigned(draw.Blend.EquationAlpha),
        unsigned(draw.Blend.SourceRgb),unsigned(draw.Blend.DestRgb),unsigned(draw.Blend.SourceAlpha),unsigned(draw.Blend.DestAlpha),
        int(draw.DepthTestEnabled),int(draw.DepthWriteEnabled),unsigned(draw.ColorWriteMask));
}
}
'''
    anchor = 'namespace Fast {'
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, helper+'\n'+anchor)
    anchor = '    if (RecordPicaDraw(draw, program, key, *target)) {'
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, '''    const bool gpuCapture = NebbyDrawCapture(draw);
    if (gpuCapture) {
        NebbyCaptureDrawEvidence(draw,mCalls.Draws);
        NebbyReadback(mDevice,target->ColorView,target->Extent.Width,target->Extent.Height,"draw-before",mCalls.Draws);
    }
''' + anchor)
    anchor = '    mDevice.Checkpoint("draw", mCalls.Draws, draw.VertexCount);'
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, '''    if (gpuCapture) NebbyReadback(mDevice,target->ColorView,target->Extent.Width,target->Extent.Height,"draw-after",mCalls.Draws);
''' + anchor)
    anchor = '    const bool probe = readbacks && totalProbes < 12U && (initialProbes++ < 4U || scheduled);'
    assert draw.count(anchor) == 1
    draw = draw.replace(anchor, '''    const bool probe = key->ColorFormat == 0 && readbacks &&
        (NebbyCaptureEnabled() ? NebbyTransferCapture() :
         (totalProbes < 12U && (initialProbes++ < 4U || scheduled)));''')
    return draw
