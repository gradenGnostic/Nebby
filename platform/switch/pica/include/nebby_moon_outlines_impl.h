#pragma once
#include "nebby_moon_outlines.h"
#include <cstdlib>
#include <cstring>
namespace Fast::Deko3d {
inline bool NebbyTraceMoonOutline(const Renderer3ds::PicaDrawView& draw) {
    using namespace Nebby::SwitchPica;
    MoonOutlineState s;
    s.vertex=draw.VertexShaderKey;s.fragment=draw.FragmentShaderKey;
    s.color=draw.FramebufferColorPhysicalAddress;s.depth=draw.FramebufferDepthPhysicalAddress;
    s.width=draw.FramebufferWidth;s.height=draw.FramebufferHeight;s.vertices=draw.VertexCount;
    s.colorFormat=draw.FramebufferColorFormat;s.depthFormat=draw.FramebufferDepthFormat;
    s.mask=draw.ColorWriteMask;s.topology=uint8_t(draw.Topology);s.indexed=draw.Indexed;
    s.depthTest=draw.DepthTestEnabled;s.depthWrite=draw.DepthWriteEnabled;s.stencil=draw.Stencil.Enabled;
    s.blend=draw.Blend.Enabled;s.rgbOp=uint8_t(draw.Blend.EquationRgb);s.alphaOp=uint8_t(draw.Blend.EquationAlpha);
    s.srcRgb=uint8_t(draw.Blend.SourceRgb);s.dstRgb=uint8_t(draw.Blend.DestRgb);
    s.srcAlpha=uint8_t(draw.Blend.SourceAlpha);s.dstAlpha=uint8_t(draw.Blend.DestAlpha);
    s.textures=draw.Textures.size();s.exactStencilTextures=s.textures==3;
    unsigned slots=0;
    for(const auto& t:draw.Textures) {
        if(t.Slot>=3 || (slots&(1U<<t.Slot))) {s.exactStencilTextures=false;continue;}
        slots|=1U<<t.Slot;
        s.exactStencilTextures &= t.PhysicalAddress==s.depth && t.Width==256 && t.Height==512 &&
                                  t.NativeFormat==0 && t.NativeType==0 && t.MaxMipLevel==0;
    }
    s.exactStencilTextures &= slots==7;
    s.edgeShader=MoonEdgeShader(draw.FragmentShaderSource);
    const auto pass=IdentifyMoonOutline(s);
    // Read once: main.c sets the environment before guest execution starts.
    // Avoid an environ scan on every PICA draw.
    static const bool disabled=[] {
        const char* value=std::getenv("MOON_DISABLE_OUTLINES");
        return value && MoonOutlineToggle(value);
    }();
    // Trace recognized shader candidates even when a state guard rejects them.
    // Never expand the skip rule just because a draw looks black.
    if(s.fragment==0xcb5198a0bf887a70ULL || s.fragment==0xbe7cf77078bb260cULL) {
        static uint64_t counts[2]{};
        const unsigned i=s.fragment==0xcb5198a0bf887a70ULL?0:1;
        const auto count=++counts[i];
        if(count<=8 || count%120==0)
            Log("MOON_OUTLINE_TRACE pass=%s count=%llu match=%u action=%s vs=%016llx fs=%016llx target=%08x depth=%08x size=%ux%u fmt=%u/%u topology=%u indexed=%u vertices=%u color_mask=%u depth_test=%u depth_write=%u stencil=%u stencil_ref=%u stencil_masks=%u/%u blend=%u ops=%u/%u factors=%u/%u/%u/%u textures=%u stencil_textures=%u shader_edge=%u",
                i?"edge-composite":"edge-alpha-mask",(unsigned long long)count,unsigned(pass!=MoonOutlinePass::None),
                disabled && pass!=MoonOutlinePass::None?"skip":"keep",(unsigned long long)s.vertex,
                (unsigned long long)s.fragment,s.color,s.depth,s.width,s.height,
                unsigned(s.colorFormat),unsigned(s.depthFormat),unsigned(s.topology),unsigned(s.indexed),s.vertices,
                unsigned(s.mask),unsigned(s.depthTest),unsigned(s.depthWrite),unsigned(s.stencil),
                unsigned(draw.Stencil.Reference),unsigned(draw.Stencil.CompareMask),unsigned(draw.Stencil.WriteMask),
                unsigned(s.blend),unsigned(s.rgbOp),unsigned(s.alphaOp),unsigned(s.srcRgb),unsigned(s.dstRgb),
                unsigned(s.srcAlpha),unsigned(s.dstAlpha),s.textures,unsigned(s.exactStencilTextures),unsigned(s.edgeShader));
    }
    return disabled && pass!=MoonOutlinePass::None;
}
}
