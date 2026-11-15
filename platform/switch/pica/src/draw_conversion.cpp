// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw_conversion.h"
#include "exact_bytes_cache.h"
#include "nebby_conversion_stats.h"
#include "fast/oot3d/pica_uniform_layout.h"
#include "fast/oot3d/pica_texture_predecode.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <limits>

namespace Nebby::SwitchPica {
namespace {
using namespace Fast::Renderer3ds;
constexpr uint64_t max_bytes = 64ULL << 20;
template<class Span> bool SpanValid(const Span& s, uint64_t limit) {
    return s.size <= limit && (s.size == 0 || s.data != nullptr);
}
template<class E, size_t N> bool Map(uint8_t value, E& out, const E (&table)[N]) {
    if (value >= N) return false;
    out = table[value];
    return true;
}
constexpr PicaVertexFormat formats[] = {PicaVertexFormat::SignedByte, PicaVertexFormat::UnsignedByte,
    PicaVertexFormat::SignedShort, PicaVertexFormat::Float};
constexpr PicaTopology topologies[] = {PicaTopology::TriangleList, PicaTopology::TriangleStrip, PicaTopology::TriangleFan, PicaTopology::GeometryShader};
constexpr NativeCullMode culls[] = {NativeCullMode::KeepAll, NativeCullMode::KeepClockwise, NativeCullMode::KeepCounterClockwise};
constexpr PicaCompareFunction compares[] = {PicaCompareFunction::Never, PicaCompareFunction::Always,
    PicaCompareFunction::Equal, PicaCompareFunction::NotEqual, PicaCompareFunction::Less,
    PicaCompareFunction::LessOrEqual, PicaCompareFunction::Greater, PicaCompareFunction::GreaterOrEqual};
constexpr PicaStencilAction stencils[] = {PicaStencilAction::Keep, PicaStencilAction::Zero,
    PicaStencilAction::Replace, PicaStencilAction::Increment, PicaStencilAction::Decrement,
    PicaStencilAction::Invert, PicaStencilAction::IncrementWrap, PicaStencilAction::DecrementWrap};
constexpr NativeBlendEquation equations[] = {NativeBlendEquation::Add, NativeBlendEquation::Subtract,
    NativeBlendEquation::ReverseSubtract, NativeBlendEquation::Min, NativeBlendEquation::Max};
constexpr NativeBlendFactor factors[] = {NativeBlendFactor::Zero, NativeBlendFactor::One,
    NativeBlendFactor::SourceColor, NativeBlendFactor::OneMinusSourceColor, NativeBlendFactor::DestColor,
    NativeBlendFactor::OneMinusDestColor, NativeBlendFactor::SourceAlpha, NativeBlendFactor::OneMinusSourceAlpha,
    NativeBlendFactor::DestAlpha, NativeBlendFactor::OneMinusDestAlpha, NativeBlendFactor::ConstantColor,
    NativeBlendFactor::OneMinusConstantColor, NativeBlendFactor::ConstantAlpha,
    NativeBlendFactor::OneMinusConstantAlpha, NativeBlendFactor::SourceAlphaSaturate};
constexpr PicaLogicOperation logic_ops[] = {PicaLogicOperation::Clear, PicaLogicOperation::And,
    PicaLogicOperation::AndReverse, PicaLogicOperation::Copy, PicaLogicOperation::Set,
    PicaLogicOperation::CopyInverted, PicaLogicOperation::NoOp, PicaLogicOperation::Invert,
    PicaLogicOperation::Nand, PicaLogicOperation::Or, PicaLogicOperation::Nor, PicaLogicOperation::Xor,
    PicaLogicOperation::Equivalent, PicaLogicOperation::AndInverted,
    PicaLogicOperation::OrReverse, PicaLogicOperation::OrInverted};
constexpr PicaCompositionDomain domains[] = {PicaCompositionDomain::Unknown, PicaCompositionDomain::Scene, PicaCompositionDomain::Ui};
constexpr PicaCompositionLayer layers[] = {PicaCompositionLayer::Unknown, PicaCompositionLayer::OpaqueWorld,
    PicaCompositionLayer::TransparentWorld, PicaCompositionLayer::Atmosphere, PicaCompositionLayer::Ui};
constexpr PicaCompositionProvenance provenances[] = {PicaCompositionProvenance::Unknown,
    PicaCompositionProvenance::NativeCmbDrawPass, PicaCompositionProvenance::NativeControlFlow,
    PicaCompositionProvenance::NativeUiLifecycle};
bool WrapSupported(uint8_t wrap) { return wrap == 0 || wrap == 2 || wrap == 3 || wrap == 6 || wrap == 7; }
std::span<const uint8_t> Bytes(nebby_pica_bytes bytes) { return {bytes.data, static_cast<size_t>(bytes.size)}; }
bool SourceIdentity(nebby_pica_text text, nebby_pica_source_identity supplied, PicaShaderSourceIdentity& out) {
    // Do not trust the ABI's supplied identity or a source pointer alone.
    // memcmp on an owned snapshot is substantially cheaper than the two scalar
    // source hashes and still detects mutation and incorrect supplied identities.
    static const bool enabled = [] {
        const char* value = std::getenv("NEBBY_MOON_SHADER_IDENTITY_CACHE");
        return !value || std::strcmp(value,"0")!=0;
    }();
    if (!enabled) {
        ++conversionCacheStats.shaderMisses;
        out = IdentifyPicaShaderSource({text.data, static_cast<size_t>(text.size)});
    } else {
        thread_local ExactBytesCache<PicaShaderSourceIdentity, 128, 8U << 20> cache;
        if (!cache.Find(supplied.id, text.data, text.size, out)) {
            ++conversionCacheStats.shaderMisses;
            out = IdentifyPicaShaderSource({text.data, static_cast<size_t>(text.size)});
            cache.Insert(supplied.id, text.data, text.size, out);
        } else ++conversionCacheStats.shaderHits;
    }
    return (supplied.id == 0 && supplied.secondary_hash == 0 && supplied.size == 0) ||
        (supplied.id == out.Id && supplied.secondary_hash == out.SecondaryHash && supplied.size == out.Size);
}
}

int ConvertDraw(const nebby_pica_draw_v1* input, ConvertedDraw& output, std::string& error) {
    const auto invalid = [&](const char* why) { error = why; return NEBBY_PICA_INVALID_ARGUMENT; };
    const auto unsupported = [&](const char* why) { error = why; return NEBBY_PICA_UNSUPPORTED_DRAW; };
    static_assert(NEBBY_PICA_VERTEX_UNIFORM_BYTES == Fast::Oot3d::kPicaPackedVertexUniformSize);
    static_assert(NEBBY_PICA_FRAGMENT_UNIFORM_BYTES == Fast::Oot3d::kPicaPackedFragmentUniformSize);
    static_assert(NEBBY_PICA_LIGHTING_LUT_WORDS == kPicaLightingLutPackedEntryCount);
    if (!input || input->struct_size != sizeof(*input) || input->abi_version != 1)
        return invalid("draw: null pointer, incorrect struct_size or ABI version");
    const auto& in = *input;
    // Validate outer counts before dereferencing any element, including malicious
    // oversized spans whose pointer only addresses one element.
    if (!SpanValid(in.vertex_bindings, NEBBY_PICA_MAX_BINDINGS) || in.vertex_bindings.size == 0)
        return invalid("draw.vertex_bindings: expected 1..15 accessible bindings");
    if (!SpanValid(in.vertex_attributes, NEBBY_PICA_MAX_ATTRIBUTES) || in.vertex_attributes.size == 0)
        return invalid("draw.vertex_attributes: expected 1..16 accessible attributes");
    if (!SpanValid(in.textures, NEBBY_PICA_MAX_TEXTURES)) return invalid("draw.textures: expected at most 3 accessible textures");
    if (in.required_features != 0) return unsupported("draw.required_features: temporal/hooks/artifacts/persistent geometry/GPU copies/shadows are unsupported");
    if (in.fragment_operation_mode == 3) return unsupported("draw.fragment_operation_mode: Shadow2D producers are not implemented");
    if (in.fragment_operation_mode != 0) return unsupported("draw.fragment_operation_mode: only normal fragment operations are implemented");
    if (in.scissor_mode != 0 && in.scissor_mode != 3) return unsupported("draw.scissor_mode: exclude/unknown scissor is unsupported");
    const uint8_t booleans[] = {in.indexed, in.indices_are_16bit, in.geometry_identity_available,
        in.lighting_lut_hash_available, in.w_buffering, in.framebuffer_flipped, in.blend.enabled,
        in.alpha_test_enabled, in.depth_test_enabled, in.depth_write_enabled, in.stencil.enabled};
    for (auto flag : booleans) if (flag > 1) return invalid("draw: boolean field must be 0 or 1");
    if (!SpanValid(in.vertex_shader_source, 4U << 20) || in.vertex_shader_source.size == 0 ||
        !SpanValid(in.fragment_shader_source, 4U << 20) || in.fragment_shader_source.size == 0)
        return invalid("draw.shader_source: expected nonempty accessible text, at most 4 MiB per stage");
    if (!SpanValid(in.vertex_uniforms, NEBBY_PICA_VERTEX_UNIFORM_BYTES) ||
        in.vertex_uniforms.size != NEBBY_PICA_VERTEX_UNIFORM_BYTES)
        return invalid("draw.vertex_uniforms: packed Moon block must be exactly 1616 bytes");
    if (!SpanValid(in.fragment_uniforms, NEBBY_PICA_FRAGMENT_UNIFORM_BYTES) ||
        in.fragment_uniforms.size != NEBBY_PICA_FRAGMENT_UNIFORM_BYTES)
        return invalid("draw.fragment_uniforms: packed Moon block must be exactly 6112 bytes");
    if (!SpanValid(in.indices, max_bytes) || in.vertex_count == 0 || in.vertex_count > (1U << 24))
        return invalid("draw.indices/vertex_count: invalid pointer, length or count");
    if (in.indexed) {
        if (in.indices.size != uint64_t(in.vertex_count) * (in.indices_are_16bit ? 2U : 1U))
            return invalid("draw.indices: byte count must exactly match vertex_count and index width");
    } else if (in.indices.size || in.indices_are_16bit || in.base_vertex != 0)
        return invalid("draw.indices/base_vertex: non-indexed backend draws cannot use these fields");
    const float floats[] = {in.viewport_x, in.viewport_y, in.viewport_width, in.viewport_height,
        in.depth_range, in.near_plane, in.blend.constant_color[0], in.blend.constant_color[1],
        in.blend.constant_color[2], in.blend.constant_color[3]};
    for (auto value : floats) if (!std::isfinite(value)) return invalid("draw.viewport/blend: nonfinite value");
    if (in.viewport_width <= 0 || in.viewport_height <= 0 ||
        !in.framebuffer_width || !in.framebuffer_height || in.framebuffer_width > 16384 || in.framebuffer_height > 16384)
        return invalid("draw.framebuffer/viewport: invalid extent");
    if (in.framebuffer_color_format > 4 || (in.framebuffer_depth_format != 0 &&
        in.framebuffer_depth_format != 2 && in.framebuffer_depth_format != 3))
        return unsupported("draw.framebuffer: unsupported native color/depth format");
    if (in.color_write_mask > 15 || (in.scissor_mode == 3 &&
        (in.scissor_x1 > in.scissor_x2 || in.scissor_y1 > in.scissor_y2)))
        return invalid("draw.color_write_mask/scissor: invalid mask or inverted rectangle");

    ConvertedDraw candidate;
    auto& view = candidate.view;
    if (!Map(in.topology, view.Topology, topologies) || !Map(in.cull_mode, view.CullMode, culls) ||
        !Map(in.logic_operation, view.LogicOperation, logic_ops) ||
        !Map(in.alpha_compare, view.AlphaCompare, compares) || !Map(in.depth_compare, view.DepthCompare, compares) ||
        !Map(in.stencil.compare, view.Stencil.Compare, compares) || !Map(in.stencil.fail, view.Stencil.Fail, stencils) ||
        !Map(in.stencil.depth_fail, view.Stencil.DepthFail, stencils) || !Map(in.stencil.pass, view.Stencil.Pass, stencils) ||
        !Map(in.blend.equation_rgb, view.Blend.EquationRgb, equations) ||
        !Map(in.blend.equation_alpha, view.Blend.EquationAlpha, equations) ||
        !Map(in.blend.source_rgb, view.Blend.SourceRgb, factors) || !Map(in.blend.dest_rgb, view.Blend.DestRgb, factors) ||
        !Map(in.blend.source_alpha, view.Blend.SourceAlpha, factors) || !Map(in.blend.dest_alpha, view.Blend.DestAlpha, factors) ||
        !Map(in.composition_domain, view.CompositionDomain, domains) ||
        !Map(in.composition_layer, view.Composition.Layer, layers) ||
        !Map(in.composition_provenance, view.Composition.Provenance, provenances))
        return invalid("draw.render_state: unknown enum value");
    if (!SourceIdentity(in.vertex_shader_source, in.vertex_source_identity, view.VertexShaderSourceIdentity) ||
        !SourceIdentity(in.fragment_shader_source, in.fragment_source_identity, view.FragmentShaderSourceIdentity))
        return invalid("draw.shader_source_identity: supplied identity does not match source bytes");

    uint32_t binding_mask = 0, attribute_mask = 0;
    uint64_t stream_bytes = 0;
    for (size_t i = 0; i < in.vertex_bindings.size; ++i) {
        const auto& src = in.vertex_bindings.data[i];
        if (src.binding >= NEBBY_PICA_MAX_BINDINGS || src.per_instance > 1 || !src.byte_stride ||
            !SpanValid(src.bytes, max_bytes) || !src.bytes.size || (binding_mask & (1U << src.binding)))
            return invalid("draw.vertex_binding: invalid/reserved/duplicate binding, stride or bytes");
        binding_mask |= 1U << src.binding;
        stream_bytes += (src.bytes.size + 15U) & ~uint64_t(15);
        if (stream_bytes > max_bytes) return invalid("draw.vertex_bindings: aggregate stream exceeds 64 MiB");
        candidate.bindings[i] = {src.binding, src.byte_stride, src.per_instance != 0, Bytes(src.bytes)};
    }
    int64_t max_vertex = in.vertex_count - 1;
    if (in.indexed) {
        static const bool enabled = [] {
            const char* value = std::getenv("NEBBY_MOON_INDEX_RANGE_CACHE");
            return !value || std::strcmp(value,"0")!=0;
        }();
        if (!enabled) {
            // v22 path: scan every index and validate the current base vertex.
            // Do not construct or consult TLS caches in this control path.
            ++conversionCacheStats.indexMisses;
            max_vertex = 0;
            for (uint32_t i = 0; i < in.vertex_count; ++i) {
                uint32_t index = in.indices.data[i];
                if (in.indices_are_16bit) index = uint32_t(in.indices.data[i*2U]) | (uint32_t(in.indices.data[i*2U+1]) << 8U);
                const int64_t vertex = int64_t(index) + in.base_vertex;
                if (vertex < 0) return invalid("draw.indices: base_vertex produces a negative vertex index");
                max_vertex = std::max(max_vertex, vertex);
            }
        } else {
        struct IndexRange { uint32_t min, max; };
        thread_local ExactBytesCache<IndexRange, 64, 1U << 20> caches[2];
        auto& cache = caches[in.indices_are_16bit];
        IndexRange range{UINT32_MAX, 0};
        const uint64_t key = in.geometry_identity;
        if (!cache.Find(key, in.indices.data, in.indices.size, range)) {
            ++conversionCacheStats.indexMisses;
            for (uint32_t i = 0; i < in.vertex_count; ++i) {
                uint32_t index = in.indices.data[i];
                if (in.indices_are_16bit) index = uint32_t(in.indices.data[i*2U]) | (uint32_t(in.indices.data[i*2U+1]) << 8U);
                range.min = std::min(range.min, index);
                range.max = std::max(range.max, index);
            }
            cache.Insert(key, in.indices.data, in.indices.size, range);
        } else ++conversionCacheStats.indexHits;
        if (int64_t(range.min) + in.base_vertex < 0)
            return invalid("draw.indices: base_vertex produces a negative vertex index");
        max_vertex = int64_t(range.max) + in.base_vertex;
        }
    }
    for (size_t i = 0; i < in.vertex_attributes.size; ++i) {
        const auto& src = in.vertex_attributes.data[i];
        auto& dst = candidate.attributes[i];
        if (src.location >= 16 || src.binding >= 15 || src.component_count == 0 || src.component_count > 4 ||
            src.byte_offset >= (1U << 14) || !(binding_mask & (1U << src.binding)) ||
            (attribute_mask & (1U << src.location)) || !Map(src.format, dst.Format, formats))
            return invalid("draw.vertex_attribute: invalid format/location/components/offset or missing/duplicate binding");
        attribute_mask |= 1U << src.location;
        const auto* binding = std::find_if(in.vertex_bindings.data, in.vertex_bindings.data + in.vertex_bindings.size,
            [&](const auto& b) { return b.binding == src.binding; });
        const uint32_t scalar_bytes[] = {1, 1, 2, 4};
        const uint64_t end = src.byte_offset + uint64_t(src.component_count) * scalar_bytes[src.format] +
            uint64_t(binding->per_instance ? 0 : max_vertex) * binding->byte_stride;
        if (end > binding->bytes.size) return invalid("draw.vertex_attribute: vertex/index fetch exceeds supplied binding bytes");
        dst.Location = src.location; dst.Binding = src.binding;
        dst.ComponentCount = src.component_count; dst.ByteOffset = src.byte_offset;
    }
    if ((in.position_attribute_location != 0xff && (in.position_attribute_location >= 16 ||
         !(attribute_mask & (1U << in.position_attribute_location)))) ||
        (in.texcoord0_attribute_location != 0xff && (in.texcoord0_attribute_location >= 16 ||
         !(attribute_mask & (1U << in.texcoord0_attribute_location)))))
        return invalid("draw.semantic_attribute: location is not bound");

    uint32_t texture_mask = 0;
    for (size_t i = 0; i < in.textures.size; ++i) {
        const auto& src = in.textures.data[i];
        auto& dst = candidate.textures[i];
        if (src.slot >= 3 || (texture_mask & (1U << src.slot))) return invalid("draw.texture: duplicate/invalid slot");
        texture_mask |= 1U << src.slot;
        // These are raw PICA hardware format tags (not host enum ordinals).
        if (src.native_format > 13) return unsupported("draw.texture.native_format: supported hardware formats are 0..13");
        if (src.native_type == 2) return unsupported("draw.texture.native_type: Shadow2D consumers are not implemented");
        if (src.native_type != 0 && !(src.slot == 0 && src.native_type == 3))
            return unsupported("draw.texture.native_type: only 2D and slot-0 projected 2D are supported");
        if (!WrapSupported(src.native_wrap_s) || !WrapSupported(src.native_wrap_t) || src.border_rgba != 0)
            return unsupported("draw.texture.wrap/border: fork cannot represent border/asymmetric wrapping or BorderRGBA");
        if (src.min_linear > 1 || src.mag_linear > 1 || src.mip_linear > 1 ||
            src.native_content_hash_available > 1 || src.native_base_level_content_hash_available > 1 ||
            !src.width || !src.height || src.width > 16384 || src.height > 16384 ||
            src.min_mip_level > src.max_mip_level || src.max_mip_level > 14 || !SpanValid(src.native_bytes, max_bytes))
            return invalid("draw.texture: invalid flags, dimensions, mip range or bytes");
        const auto levels = Fast::Oot3d::PicaTextureMipCount(src.width, src.height, src.max_mip_level);
        if (src.min_mip_level >= levels || src.max_mip_level >= levels)
            return invalid("draw.texture: mip level exceeds physical mip chain");
        uint64_t required = 0;
        for (uint32_t level = 0; level < levels; ++level) {
            const auto size = Fast::Oot3d::PicaTextureEncodedMipSize(src.native_format,
                std::max(1U, uint32_t(src.width) >> level), std::max(1U, uint32_t(src.height) >> level));
            if (!size) return invalid("draw.texture: invalid encoded mip size");
            required += *size;
        }
        if (required > src.native_bytes.size) return invalid("draw.texture.native_bytes: truncated tiled mip chain");
        dst.Slot = src.slot; dst.Width = src.width; dst.Height = src.height;
        dst.NativeFormat = src.native_format; dst.NativeType = src.native_type;
        dst.NativeWrapS = src.native_wrap_s; dst.NativeWrapT = src.native_wrap_t;
        dst.MinLinear = src.min_linear != 0; dst.MagLinear = src.mag_linear != 0; dst.MipLinear = src.mip_linear != 0;
        dst.LodBiasRaw = src.lod_bias_raw; dst.MinMipLevel = src.min_mip_level; dst.MaxMipLevel = src.max_mip_level;
        dst.PhysicalAddress = src.physical_address; dst.NativeBytes = Bytes(src.native_bytes);
        dst.NativeContentHash = src.native_content_hash; dst.NativeContentHashAvailable = src.native_content_hash_available != 0;
        dst.NativeBaseLevelContentHash = src.native_base_level_content_hash;
        dst.NativeBaseLevelContentHashAvailable = src.native_base_level_content_hash_available != 0;
    }
    if (!SpanValid(in.lighting_lut, NEBBY_PICA_LIGHTING_LUT_WORDS) ||
        (in.lighting_lut.size && (in.lighting_lut.size != NEBBY_PICA_LIGHTING_LUT_WORDS ||
         !in.lighting_lut_hash_available || !in.lighting_lut_hash ||
         uintptr_t(in.lighting_lut.data) % alignof(uint32_t))) ||
        (!in.lighting_lut.size && (in.lighting_lut_hash_available || in.lighting_lut_hash)))
        return invalid("draw.lighting_lut: expected absent LUT or 6144 aligned words with a nonzero valid hash");

#define COPY(destination, source) view.destination = in.source
    COPY(SubmissionId, submission_id); COPY(RenderTargetNamespace, render_target_namespace);
    COPY(CommandListAddress, command_list_address); COPY(CommandListOffsetWords, command_list_offset_words);
    COPY(Composition.SourcePc, composition_source_pc); COPY(Composition.NativeValue, composition_native_value);
    COPY(CanonicalDescriptorSchemaVersion, canonical_descriptor_schema_version);
    COPY(CanonicalVertexProgramId, canonical_vertex_program_id); COPY(CanonicalFragmentProgramId, canonical_fragment_program_id);
    COPY(CanonicalRasterStateId, canonical_raster_state_id); COPY(CanonicalPipelineId, canonical_pipeline_id);
    COPY(CanonicalDynamicStateId, canonical_dynamic_state_id); COPY(CanonicalFullRegisterStateId, canonical_full_register_state_id);
    COPY(VertexShaderKey, vertex_shader_key); COPY(FragmentShaderKey, fragment_shader_key);
    COPY(GeometryIdentity, geometry_identity); COPY(GeometryContentVersion, geometry_content_version);
    COPY(GeometryIdentityAvailable, geometry_identity_available); COPY(PositionAttributeLocation, position_attribute_location);
    COPY(TexCoord0AttributeLocation, texcoord0_attribute_location); COPY(Indexed, indexed); COPY(IndicesAre16Bit, indices_are_16bit);
    COPY(BaseVertex, base_vertex); COPY(VertexCount, vertex_count);
    COPY(ViewportX, viewport_x); COPY(ViewportY, viewport_y); COPY(ViewportWidth, viewport_width); COPY(ViewportHeight, viewport_height);
    COPY(DepthRange, depth_range); COPY(NearPlane, near_plane); COPY(WBuffering, w_buffering); COPY(FramebufferFlipped, framebuffer_flipped);
    COPY(FramebufferWidth, framebuffer_width); COPY(FramebufferHeight, framebuffer_height);
    COPY(FramebufferColorPhysicalAddress, framebuffer_color_address); COPY(FramebufferDepthPhysicalAddress, framebuffer_depth_address);
    COPY(FramebufferColorFormat, framebuffer_color_format); COPY(FramebufferDepthFormat, framebuffer_depth_format);
    COPY(ScissorMode, scissor_mode); COPY(ScissorX1, scissor_x1); COPY(ScissorY1, scissor_y1); COPY(ScissorX2, scissor_x2); COPY(ScissorY2, scissor_y2);
    COPY(ColorWriteMask, color_write_mask); COPY(FragmentOperationMode, fragment_operation_mode);
    COPY(Blend.Enabled, blend.enabled); COPY(AlphaTestEnabled, alpha_test_enabled); COPY(AlphaReference, alpha_reference);
    COPY(DepthTestEnabled, depth_test_enabled); COPY(DepthWriteEnabled, depth_write_enabled);
    COPY(Stencil.Enabled, stencil.enabled); COPY(Stencil.Reference, stencil.reference);
    COPY(Stencil.CompareMask, stencil.compare_mask); COPY(Stencil.WriteMask, stencil.write_mask);
    COPY(LightingLut.ContentHash, lighting_lut_hash); COPY(LightingLut.ContentHashAvailable, lighting_lut_hash_available);
#undef COPY
    std::copy_n(in.blend.constant_color, 4, view.Blend.ConstantColor);
    view.VertexShaderSource = {in.vertex_shader_source.data, static_cast<size_t>(in.vertex_shader_source.size)};
    view.FragmentShaderSource = {in.fragment_shader_source.data, static_cast<size_t>(in.fragment_shader_source.size)};
    view.VertexUniformBytes = Bytes(in.vertex_uniforms); view.FragmentUniformBytes = Bytes(in.fragment_uniforms);
    view.IndexBytes = Bytes(in.indices);
    view.LightingLut.PackedEntries = {in.lighting_lut.data, static_cast<size_t>(in.lighting_lut.size)};
    // Publish only after every check; rebind spans to output-owned metadata.
    output.bindings = candidate.bindings; output.attributes = candidate.attributes; output.textures = candidate.textures;
    output.view = view;
    output.view.VertexBindings = {output.bindings.data(), static_cast<size_t>(in.vertex_bindings.size)};
    output.view.VertexAttributes = {output.attributes.data(), static_cast<size_t>(in.vertex_attributes.size)};
    output.view.Textures = {output.textures.data(), static_cast<size_t>(in.textures.size)};
    error.clear();
    return NEBBY_PICA_OK;
}
}

extern "C" int nebby_pica_validate_draw(const nebby_pica_draw_v1* input, char* error, uint64_t capacity) {
    if ((capacity != 0 && error == nullptr) || capacity > std::numeric_limits<size_t>::max())
        return NEBBY_PICA_INVALID_ARGUMENT;
    try {
        Nebby::SwitchPica::ConvertedDraw output;
        std::string diagnostic;
        const int status = Nebby::SwitchPica::ConvertDraw(input, output, diagnostic);
        if (capacity) std::snprintf(error, static_cast<size_t>(capacity), "%s", diagnostic.c_str());
        return status;
    } catch (...) {
        if (capacity) std::snprintf(error, static_cast<size_t>(capacity), "%s", "draw validation exception");
        return NEBBY_PICA_BACKEND_ERROR;
    }
}
