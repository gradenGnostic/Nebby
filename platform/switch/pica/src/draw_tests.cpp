// SPDX-License-Identifier: GPL-3.0-or-later
// Synthetic inputs only. These test ABI semantics and memory extents, not GPU output.
#include "draw_conversion.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>
#include <type_traits>
using Nebby::SwitchPica::ConvertedDraw;
using Nebby::SwitchPica::ConvertDraw;
namespace R = Fast::Renderer3ds;
namespace {
struct Fixture {
    std::array<uint8_t, NEBBY_PICA_VERTEX_UNIFORM_BYTES> vu{};
    std::array<uint8_t, NEBBY_PICA_FRAGMENT_UNIFORM_BYTES> fu{};
    std::array<uint8_t, 36> vertex{};
    std::array<uint8_t, 256> texels{};
    std::array<uint32_t, NEBBY_PICA_LIGHTING_LUT_WORDS> lut{};
    nebby_pica_vertex_binding binding{0, 0, 12, {vertex.data(), vertex.size()}};
    nebby_pica_vertex_attribute attribute{0, 0, NEBBY_PICA_F32, 3, 0};
    nebby_pica_texture texture{};
    nebby_pica_draw_v1 draw{};
    Fixture() {
        static const char vs[] = "#version 450\nvoid main(){gl_Position=vec4(0,0,0,1);}";
        static const char fs[] = "#version 450\nlayout(location=0) out vec4 c;void main(){c=vec4(1);}";
        draw.struct_size = sizeof(draw); draw.abi_version = 1;
        draw.submission_id = 0xf123456789abcdefULL;
        draw.render_target_namespace = 0x8123456789abcdefULL;
        draw.canonical_vertex_program_id = 0xa123456789abcdefULL;
        draw.canonical_fragment_program_id = 0xb123456789abcdefULL;
        draw.canonical_raster_state_id = 0xc123456789abcdefULL;
        draw.canonical_pipeline_id = 0xd123456789abcdefULL;
        draw.canonical_dynamic_state_id = 0xe123456789abcdefULL;
        draw.canonical_full_register_state_id = 0xf123456789abcdefULL;
        draw.canonical_descriptor_schema_version = 7;
        draw.vertex_shader_key = 0xfedcba9876543210ULL;
        draw.fragment_shader_key = 0xabcdef9876543210ULL;
        draw.geometry_identity = 0x923456789abcdef0ULL;
        draw.geometry_content_version = 0x823456789abcdef0ULL;
        draw.geometry_identity_available = 1;
        draw.position_attribute_location = 0; draw.texcoord0_attribute_location = 0xff;
        draw.composition_domain = 1; draw.composition_layer = 2; draw.composition_provenance = 2;
        draw.composition_source_pc = 0x12345678; draw.composition_native_value = 0x87654321;
        draw.command_list_address = 0x18001000; draw.command_list_offset_words = 7;
        draw.vertex_shader_source = {vs, sizeof(vs)-1}; draw.fragment_shader_source = {fs, sizeof(fs)-1};
        draw.vertex_uniforms = {vu.data(), vu.size()}; draw.fragment_uniforms = {fu.data(), fu.size()};
        draw.vertex_bindings = {&binding, 1}; draw.vertex_attributes = {&attribute, 1};
        draw.vertex_count = 3; draw.framebuffer_width = 480; draw.framebuffer_height = 400;
        draw.framebuffer_color_address = 0x18100000; draw.framebuffer_depth_address = 0x18300000;
        draw.framebuffer_depth_format = 3; draw.viewport_width = 480; draw.viewport_height = 400;
        draw.depth_range = 1; draw.color_write_mask = 15;
        draw.logic_operation = 3; draw.alpha_compare = 1; draw.depth_compare = 5;
        draw.stencil.compare = 1; draw.stencil.pass = 7;
        draw.blend.source_rgb = 14; draw.blend.source_alpha = 1;
        draw.blend.equation_rgb = 2; draw.blend.constant_color[2] = 0.75f;
        texture.width = 8; texture.height = 8; texture.native_bytes = {texels.data(), texels.size()};
        texture.physical_address = 0x18002000; texture.native_wrap_s = 2; texture.native_wrap_t = 3;
        texture.native_content_hash = 0xf23456789abcdef0ULL; texture.native_content_hash_available = 1;
        texture.native_base_level_content_hash = 0xe23456789abcdef0ULL; texture.native_base_level_content_hash_available = 1;
        draw.textures = {&texture, 1};
        draw.lighting_lut = {lut.data(), lut.size()};
        draw.lighting_lut_hash = 0xd23456789abcdef0ULL; draw.lighting_lut_hash_available = 1;
    }
};
void Reject(const nebby_pica_draw_v1& input, int status, const char* diagnostic) {
    ConvertedDraw out;
    out.view.SubmissionId = 55;
    std::string error;
    assert(ConvertDraw(&input, out, error) == status);
    assert(error.find(diagnostic) != std::string::npos);
    assert(out.view.SubmissionId == 55); // rejection never publishes partial metadata
    char short_error[8];
    assert(nebby_pica_validate_draw(&input, short_error, sizeof(short_error)) == status);
    assert(short_error[sizeof(short_error)-1] == '\0');
}
}
int main() {
    static_assert(std::is_standard_layout_v<nebby_pica_draw_v1>);
    static_assert(std::is_trivially_copyable_v<nebby_pica_draw_v1>);
    Fixture f;
    ConvertedDraw out;
    std::string error;
    assert(ConvertDraw(&f.draw, out, error) == NEBBY_PICA_OK && error.empty());
    const auto& v = out.view;
    assert(v.SubmissionId == f.draw.submission_id && v.RenderTargetNamespace == f.draw.render_target_namespace);
    assert(v.CanonicalVertexProgramId == f.draw.canonical_vertex_program_id);
    assert(v.CanonicalFragmentProgramId == f.draw.canonical_fragment_program_id);
    assert(v.CanonicalRasterStateId == f.draw.canonical_raster_state_id && v.CanonicalPipelineId == f.draw.canonical_pipeline_id);
    assert(v.CanonicalDynamicStateId == f.draw.canonical_dynamic_state_id);
    assert(v.CanonicalFullRegisterStateId == f.draw.canonical_full_register_state_id);
    assert(v.GeometryIdentity == f.draw.geometry_identity && v.GeometryContentVersion == f.draw.geometry_content_version);
    assert(v.GeometryIdentityAvailable && v.VertexShaderKey == f.draw.vertex_shader_key && v.FragmentShaderKey == f.draw.fragment_shader_key);
    assert(v.VertexBindings.data() == out.bindings.data() && v.VertexAttributes.data() == out.attributes.data());
    assert(v.Textures.data() == out.textures.data());
    assert(v.VertexBindings[0].Bytes.data() == f.vertex.data() && v.VertexUniformBytes.data() == f.vu.data());
    assert(v.FragmentUniformBytes.size() == 6112 && v.VertexUniformBytes.size() == 1616);
    assert(v.Textures[0].NativeBytes.data() == f.texels.data());
    assert(v.Textures[0].NativeContentHash == f.texture.native_content_hash);
    assert(v.Textures[0].NativeBaseLevelContentHash == f.texture.native_base_level_content_hash);
    assert(v.LightingLut.ContentHash == f.draw.lighting_lut_hash && v.LightingLut.PackedEntries.data() == f.lut.data());
    assert(v.Blend.SourceRgb == R::NativeBlendFactor::SourceAlphaSaturate);
    assert(v.Blend.EquationRgb == R::NativeBlendEquation::ReverseSubtract && v.Blend.ConstantColor[2] == 0.75f);
    assert(v.DepthCompare == R::PicaCompareFunction::LessOrEqual && v.Stencil.Pass == R::PicaStencilAction::DecrementWrap);
    assert(v.CompositionDomain == R::PicaCompositionDomain::Scene && v.Composition.Layer == R::PicaCompositionLayer::TransparentWorld);
    assert(v.LogicOperation == R::PicaLogicOperation::Copy && v.VertexBindings[0].ByteStride == 12);

    auto d = f.draw;
    d.vertex_bindings.size = UINT64_MAX; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "vertex_bindings");
    d = f.draw; d.vertex_attributes.size = 17; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "vertex_attributes");
    d = f.draw; d.textures.size = 4; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "textures");
    d = f.draw; d.vertex_uniforms.size--; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "1616");
    d = f.draw; d.fragment_uniforms.size++; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "6112");
    d = f.draw; d.vertex_uniforms.data = nullptr; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "vertex_uniforms");
    // The frontend expands geometry-stage packets before this boundary; the
    // donor accepts the resulting GeometryShader topology as a triangle list.
    d = f.draw; d.topology = 3;
    assert(ConvertDraw(&d, out, error) == NEBBY_PICA_OK);

    assert(out.view.Topology == R::PicaTopology::GeometryShader);
    d.topology = 4; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "enum");
    d = f.draw; d.fragment_operation_mode = 3; Reject(d, NEBBY_PICA_UNSUPPORTED_DRAW, "Shadow2D");
    d = f.draw; d.required_features = NEBBY_PICA_REQUIRE_SHADER_HOOKS; Reject(d, NEBBY_PICA_UNSUPPORTED_DRAW, "required_features");
    d = f.draw; d.blend.source_rgb = 15; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "enum");
    d = f.draw; d.viewport_width = std::numeric_limits<float>::infinity(); Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "nonfinite");
    d = f.draw; d.lighting_lut.size--; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "lighting_lut");
    d = f.draw; d.lighting_lut_hash_available = 0; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "lighting_lut");
    d = f.draw; d.vertex_source_identity.id = 1; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "source_identity");
    const auto source = R::IdentifyPicaShaderSource(v.VertexShaderSource);
    d = f.draw; d.vertex_source_identity = {source.Id, source.SecondaryHash, source.Size};
    assert(ConvertDraw(&d, out, error) == NEBBY_PICA_OK);
    // A warmed cache must detect mutation at the same address and byte count.
    std::string mutable_source(d.vertex_shader_source.data, d.vertex_shader_source.size);
    d.vertex_shader_source.data = mutable_source.data();
    assert(ConvertDraw(&d, out, error) == NEBBY_PICA_OK);
    mutable_source.back() ^= 1;
    Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "source_identity");
    mutable_source.back() ^= 1;
    d.vertex_source_identity.secondary_hash ^= 1;
    Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "source_identity");

    f.texture.native_format = 14; Reject(f.draw, NEBBY_PICA_UNSUPPORTED_DRAW, "native_format");
    f.texture.native_format = 0; f.texture.native_type = 2; Reject(f.draw, NEBBY_PICA_UNSUPPORTED_DRAW, "Shadow2D");
    f.texture.native_type = 0; f.texture.border_rgba = 1; Reject(f.draw, NEBBY_PICA_UNSUPPORTED_DRAW, "BorderRGBA");
    f.texture.border_rgba = 0; f.texture.native_wrap_s = 1; Reject(f.draw, NEBBY_PICA_UNSUPPORTED_DRAW, "wrap");
    f.texture.native_wrap_s = 0; f.texture.native_bytes.size = 255; Reject(f.draw, NEBBY_PICA_INVALID_ARGUMENT, "truncated");
    f.texture.native_bytes.size = 256;
    f.binding.binding = 15; Reject(f.draw, NEBBY_PICA_INVALID_ARGUMENT, "reserved"); f.binding.binding = 0;
    f.attribute.format = 4; Reject(f.draw, NEBBY_PICA_INVALID_ARGUMENT, "format"); f.attribute.format = NEBBY_PICA_F32;
    f.binding.bytes.size = 35; Reject(f.draw, NEBBY_PICA_INVALID_ARGUMENT, "fetch exceeds"); f.binding.bytes.size = 36;
    uint8_t indices[] = {0,0,1,0,2,0}; // intentionally byte-addressed, no uint16_t pointer cast
    d = f.draw; d.indexed = 1; d.indices_are_16bit = 1; d.indices = {indices, sizeof(indices)};
    assert(ConvertDraw(&d, out, error) == NEBBY_PICA_OK && out.view.IndexBytes.data() == indices);
    d.indices.size--; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "index width"); d.indices.size++;
    indices[4] = 3; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "fetch exceeds"); indices[4] = 2;
    d.base_vertex = -1; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "negative");
    nebby_pica_vertex_binding duplicates[] = {f.binding, f.binding};
    d = f.draw; d.vertex_bindings = {duplicates, 2}; Reject(d, NEBBY_PICA_INVALID_ARGUMENT, "duplicate");
    char message[1] = {'x'};
    assert(nebby_pica_validate_draw(nullptr, message, 1) == NEBBY_PICA_INVALID_ARGUMENT && message[0] == 0);
    assert(nebby_pica_validate_draw(&f.draw, nullptr, 1) == NEBBY_PICA_INVALID_ARGUMENT);
    assert(nebby_pica_validate_draw(&f.draw, nullptr, 0) == NEBBY_PICA_OK);
    std::puts("pica draw boundary: identities, borrowed spans, render-state mapping and invalid/unsupported inputs passed");
    return 0;
}
