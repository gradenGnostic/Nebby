#pragma once
#include <array>
#include <cstdint>
#include <string_view>
namespace Nebby::SwitchPica {
// Capture-derived stencil-edge post-process signatures, NOT a detector for
// arbitrary black materials, stencil-writing geometry or inverted-hull meshes.
struct MoonOutlineState {
    uint64_t vertex=0,fragment=0;
    uint32_t color=0,depth=0,width=0,height=0,vertices=0;
    uint8_t colorFormat=0,depthFormat=0,mask=0,topology=0;
    bool indexed=false,depthTest=false,depthWrite=false,stencil=false,blend=false;
    uint8_t rgbOp=0,alphaOp=0,srcRgb=0,dstRgb=0,srcAlpha=0,dstAlpha=0;
    unsigned textures=0;
    bool exactStencilTextures=false,edgeShader=false;
};
enum class MoonOutlinePass { None, EdgeAlphaMask, EdgeComposite };
inline constexpr MoonOutlinePass IdentifyMoonOutline(const MoonOutlineState& s) {
    // The vertex program varies (e.g. 60db... field, 3fcb... moving/outdoor)
    // while the outline fragment shader, stencil textures and blend contract
    // stay identical. Fragment/state identity is the discriminator.
    if(s.color!=0x18000000 || s.depth!=0x18300000 ||
       s.width!=256 || s.height!=512 || s.colorFormat!=0 || s.depthFormat!=3 ||
       !s.indexed || s.vertices!=6 || s.mask!=15 ||
       s.depthTest || s.depthWrite || s.stencil || !s.blend || s.rgbOp!=0 || s.alphaOp!=0 ||
       s.textures!=3 || !s.exactStencilTextures || !s.edgeShader)return MoonOutlinePass::None;
    if(s.fragment==0xcb5198a0bf887a70ULL && s.srcRgb==0 && s.dstRgb==1 &&
       s.srcAlpha==1 && s.dstAlpha==0)return MoonOutlinePass::EdgeAlphaMask;
    if(s.fragment==0xbe7cf77078bb260cULL && s.srcRgb==0 && s.dstRgb==14 &&
       s.srcAlpha==8 && s.dstAlpha==0)return MoonOutlinePass::EdgeComposite;
    return MoonOutlinePass::None;
}
inline bool MoonEdgeShader(std::string_view source) {
    return source.find("pica_sample_texture0")!=source.npos &&
           source.find("pica_sample_texture1")!=source.npos &&
           source.find("pica_sample_texture2")!=source.npos &&
           source.find(".rrr) - (vec3(1.0) -")!=source.npos &&
           source.find("color_output_2 * 4.0")!=source.npos;
}
inline bool MoonOutlineToggle(std::string_view value) { return value=="1"; }
}
