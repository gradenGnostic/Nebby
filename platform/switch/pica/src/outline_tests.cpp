#include "nebby_moon_outlines.h"
#include <cassert>
#include <cstdio>
using namespace Nebby::SwitchPica;

static MoonOutlineState Captured(MoonOutlinePass pass) {
    MoonOutlineState s;
    s.vertex = 0x60db53680ed914adULL;
    s.color = 0x18000000U;
    s.depth = 0x18300000U;
    s.width = 256;
    s.height = 512;
    s.vertices = 6;
    s.mask = 15;
    s.topology = 0;
    s.indexed = true;
    s.colorFormat = 0;
    s.depthFormat = 3;
    s.textures = 3;
    s.exactStencilTextures = true;
    s.edgeShader = true;
    s.blend = true;
    if (pass == MoonOutlinePass::EdgeAlphaMask) {
        s.fragment = 0xcb5198a0bf887a70ULL;
        s.srcRgb = 0; s.dstRgb = 1; s.srcAlpha = 1; s.dstAlpha = 0;
    } else {
        s.fragment = 0xbe7cf77078bb260cULL;
        s.srcRgb = 0; s.dstRgb = 14; s.srcAlpha = 8; s.dstAlpha = 0;
    }
    return s;
}

int main() {
    assert(IdentifyMoonOutline(Captured(MoonOutlinePass::EdgeAlphaMask)) ==
           MoonOutlinePass::EdgeAlphaMask);
    assert(IdentifyMoonOutline(Captured(MoonOutlinePass::EdgeComposite)) ==
           MoonOutlinePass::EdgeComposite);

    // Every guard is meaningful: reject near misses rather than broadening the
    // skip to ordinary geometry, depth-tested lit draws or black materials.
    auto reject = [](auto mutate) {
        auto s = Captured(MoonOutlinePass::EdgeAlphaMask);
        mutate(s);
        assert(IdentifyMoonOutline(s) == MoonOutlinePass::None);
    };
    // Different vertex programs still identify the same outline pass.
    { auto s = Captured(MoonOutlinePass::EdgeAlphaMask); s.vertex = 0x3fcb6098b3f380dbULL;
      assert(IdentifyMoonOutline(s) == MoonOutlinePass::EdgeAlphaMask); }
    reject([](MoonOutlineState& s) { s.fragment = 0x73d6bd3d528bb0c7ULL; });
    reject([](MoonOutlineState& s) { s.depthTest = true; });
    reject([](MoonOutlineState& s) { s.depthWrite = true; });
    reject([](MoonOutlineState& s) { s.stencil = true; });
    reject([](MoonOutlineState& s) { s.blend = false; });
    reject([](MoonOutlineState& s) { s.width = 128; });
    reject([](MoonOutlineState& s) { s.height = 256; });
    reject([](MoonOutlineState& s) { s.mask = 7; });
    reject([](MoonOutlineState& s) { s.vertices = 12; });
    reject([](MoonOutlineState& s) { s.indexed = false; });
    // Topology is logged but deliberately not a guard: these observed passes
    // report 3 while the backend maps them to ordinary triangles.
    assert(IdentifyMoonOutline([] { auto s = Captured(MoonOutlinePass::EdgeAlphaMask); s.topology = 3; return s; }()) == MoonOutlinePass::EdgeAlphaMask);
    reject([](MoonOutlineState& s) { s.textures = 2; });
    reject([](MoonOutlineState& s) { s.exactStencilTextures = false; });
    reject([](MoonOutlineState& s) { s.edgeShader = false; });
    reject([](MoonOutlineState& s) { s.depthFormat = 2; });
    reject([](MoonOutlineState& s) { s.color = 0x18100000; });
    reject([](MoonOutlineState& s) { s.depth = 0x18380000; });
    reject([](MoonOutlineState& s) { s.dstRgb = 2; });
    reject([](MoonOutlineState& s) { s.alphaOp = 1; });

    auto composite = Captured(MoonOutlinePass::EdgeComposite);
    composite.dstRgb = 1;
    assert(IdentifyMoonOutline(composite) == MoonOutlinePass::None);

    const char* edge =
        "vec3 a = clamp((vec3(1.0) - pica_sample_texture0(c).rrr) - "
        "(vec3(1.0) - pica_sample_texture1(c).rrr), vec3(0.0), vec3(1.0));\n"
        "vec3 b = clamp(min(x + x, vec3(1.0)) * "
        "(vec3(1.0) - pica_sample_texture2(c).rrr), vec3(0.0), vec3(1.0));\n"
        "combiner_output = vec4(clamp(color_output_2 * 4.0, vec3(0.0), vec3(1.0)), 1.0);\n";
    assert(MoonEdgeShader(edge));
    assert(!MoonEdgeShader("primary_fragment_color = pica_diffuse_sum;"));
    assert(!MoonEdgeShader("pica_sample_texture0(c); pica_sample_texture1(c);"));

    // The debug switch is literal, never "anything nonempty".
    assert(MoonOutlineToggle("1"));
    assert(!MoonOutlineToggle("0"));
    assert(!MoonOutlineToggle("true"));
    assert(!MoonOutlineToggle(""));
    std::puts("outline tracing: 2 exact passes, 20 near misses rejected, toggle literal");
    return 0;
}
