// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NEBBY_PICA_DRAW_H
#define NEBBY_PICA_DRAW_H
#include <stdint.h>

// Process-local C ABI, not a disk/network encoding. All spans are borrowed,
// immutable and accessible for the duration of the synchronous submission only.
typedef struct { const uint8_t* data; uint64_t size; } nebby_pica_bytes;
typedef struct { const char* data; uint64_t size; } nebby_pica_text;
typedef struct { const uint32_t* data; uint64_t size; } nebby_pica_words;
typedef struct { uint64_t id, secondary_hash, size; } nebby_pica_source_identity;

enum {
    NEBBY_PICA_VERTEX_UNIFORM_BYTES = 1616,
    NEBBY_PICA_FRAGMENT_UNIFORM_BYTES = 6112,
    NEBBY_PICA_LIGHTING_LUT_WORDS = 6144,
    NEBBY_PICA_MAX_BINDINGS = 15, // slot 15 is reserved by deko3d
    NEBBY_PICA_MAX_ATTRIBUTES = 16,
    NEBBY_PICA_MAX_TEXTURES = 3
};
// Numbers are ABI-owned, explicitly mapped to fork enums; never C++ enum casts.
enum nebby_pica_vertex_format { NEBBY_PICA_S8=0, NEBBY_PICA_U8=1, NEBBY_PICA_S16=2, NEBBY_PICA_F32=3 };
enum nebby_pica_topology { NEBBY_PICA_TRIANGLES=0, NEBBY_PICA_STRIP=1, NEBBY_PICA_FAN=2, NEBBY_PICA_GEOMETRY_SHADER=3 };
// Cull: 0 all, 1 clockwise, 2 counterclockwise.
// Compare: 0 never, 1 always, 2 equal, 3 unequal, 4 less, 5 <=, 6 greater, 7 >=.
// Stencil: 0 keep, 1 zero, 2 replace, 3 increment, 4 decrement, 5 invert, 6/7 wrap.
// Blend equation: 0 add, 1 subtract, 2 reverse subtract, 3 min, 4 max.
// Blend factor: 0 zero, 1 one, 2 source color, 3 inverse source color,
// 4 destination color, 5 inverse destination color, 6 source alpha,
// 7 inverse source alpha, 8 destination alpha, 9 inverse destination alpha,
// 10 constant color, 11 inverse constant color, 12 constant alpha,
// 13 inverse constant alpha, 14 source alpha saturate.
// Logic: 0 clear,1 and,2 and reverse,3 copy,4 set,5 copy inverted,6 noop,
// 7 invert,8 nand,9 or,10 nor,11 xor,12 equivalent,13 and inverted,
// 14 or reverse,15 or inverted.

typedef struct {
    uint8_t binding, per_instance;
    uint16_t byte_stride;
    nebby_pica_bytes bytes;
} nebby_pica_vertex_binding;
typedef struct {
    uint8_t location, binding, format, component_count;
    uint16_t byte_offset;
} nebby_pica_vertex_attribute;
typedef struct {
    uint8_t slot, native_format, native_type, native_wrap_s, native_wrap_t;
    uint8_t min_linear, mag_linear, mip_linear, min_mip_level, max_mip_level;
    uint16_t width, height;
    int16_t lod_bias_raw;
    uint32_t physical_address, border_rgba;
    nebby_pica_bytes native_bytes;
    uint64_t native_content_hash, native_base_level_content_hash;
    uint8_t native_content_hash_available, native_base_level_content_hash_available;
} nebby_pica_texture;
typedef struct { const nebby_pica_vertex_binding* data; uint64_t size; } nebby_pica_bindings;
typedef struct { const nebby_pica_vertex_attribute* data; uint64_t size; } nebby_pica_attributes;
typedef struct { const nebby_pica_texture* data; uint64_t size; } nebby_pica_textures;
typedef struct {
    uint8_t enabled, equation_rgb, equation_alpha, source_rgb, dest_rgb, source_alpha, dest_alpha;
    float constant_color[4];
} nebby_pica_blend;
typedef struct {
    uint8_t enabled, compare, reference, compare_mask, write_mask, fail, depth_fail, pass;
} nebby_pica_stencil;

// Set bits for requested execution features not already lowered into shader /
// packed uniform bytes. Every nonzero bit is explicitly rejected in v1.
enum nebby_pica_draw_requirement {
    NEBBY_PICA_REQUIRE_TEMPORAL = 1u << 0,
    NEBBY_PICA_REQUIRE_SHADER_HOOKS = 1u << 1,
    NEBBY_PICA_REQUIRE_VERTEX_ARTIFACTS = 1u << 2,
    NEBBY_PICA_REQUIRE_PERSISTENT_GEOMETRY = 1u << 3,
    NEBBY_PICA_REQUIRE_GPU_TEXTURE_COPY = 1u << 4,
    NEBBY_PICA_REQUIRE_SHADOW = 1u << 5
};

// Lowered native Moon snapshot. Sources must already implement alpha/fog/
// lighting semantics; this API does not inject shader hooks or pack uniforms.
typedef struct nebby_pica_draw_v1 {
    uint32_t struct_size, abi_version, required_features;
    uint64_t submission_id, render_target_namespace;
    uint32_t command_list_address, command_list_offset_words;
    uint8_t composition_domain, composition_layer, composition_provenance;
    uint32_t composition_source_pc, composition_native_value;
    uint32_t canonical_descriptor_schema_version;
    uint64_t canonical_vertex_program_id, canonical_fragment_program_id;
    uint64_t canonical_raster_state_id, canonical_pipeline_id;
    uint64_t canonical_dynamic_state_id, canonical_full_register_state_id;
    uint64_t vertex_shader_key, fragment_shader_key;
    nebby_pica_text vertex_shader_source, fragment_shader_source;
    nebby_pica_source_identity vertex_source_identity, fragment_source_identity;
    nebby_pica_bytes vertex_uniforms, fragment_uniforms;
    nebby_pica_bindings vertex_bindings;
    nebby_pica_attributes vertex_attributes;
    nebby_pica_textures textures;
    uint64_t geometry_identity, geometry_content_version;
    uint8_t geometry_identity_available;
    // Use 0xff when unavailable, as the Moon PicaDrawView defaults do.
    uint8_t position_attribute_location, texcoord0_attribute_location;
    nebby_pica_bytes indices;
    uint8_t indexed, indices_are_16bit;
    int32_t base_vertex;
    uint32_t vertex_count;
    nebby_pica_words lighting_lut;
    uint64_t lighting_lut_hash;
    uint8_t lighting_lut_hash_available;
    uint8_t topology, cull_mode;
    float viewport_x, viewport_y, viewport_width, viewport_height, depth_range, near_plane;
    uint8_t w_buffering, framebuffer_flipped;
    uint16_t framebuffer_width, framebuffer_height;
    uint32_t framebuffer_color_address, framebuffer_depth_address;
    uint8_t framebuffer_color_format, framebuffer_depth_format;
    uint8_t scissor_mode;
    uint16_t scissor_x1, scissor_y1, scissor_x2, scissor_y2;
    uint8_t color_write_mask, fragment_operation_mode, logic_operation;
    nebby_pica_blend blend;
    uint8_t alpha_test_enabled, alpha_compare, alpha_reference;
    uint8_t depth_test_enabled, depth_write_enabled, depth_compare;
    nebby_pica_stencil stencil;
} nebby_pica_draw_v1;
#endif
