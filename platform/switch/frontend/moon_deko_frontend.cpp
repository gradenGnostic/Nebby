// Moon's deko3d graphics frontend: the three C entry points the existing
// runtime resolves. It reuses Nebby's real PICA command parser, draw-plan
// resolver and Vulkan-free submission bridge, then feeds the Switch deko3d
// backend through its validated C ABI. No draw counts are fabricated: the
// returned value is the sink's actual submitted packet count.
#include "oot3d_ctr_pica_backend.h"
#include "oot3d_native_pica_frontend.h"
#include "oot3d_native_pica_submission.h"
#include "oot3d_native_pica_vulkan_plan.h"
#include "oot3d_native_pica_vulkan_bridge.h"
#include "fast/oot3d/pica_uniform_layout.h"
#include "nebby_pica.h"
#include "nebby_pica_profile.h"
#include "fast/backends/gfx_deko3d.h"
#include "nebby_command_cache.h"
#include "nebby_render_probe.h"
#include "nebby_frame_stats.h"
#include "nebby_conversion_stats.h"
#ifdef NEBBY_MOON_CAPTURE_FAST
#include "nebby_scoped_guest_view.h"
#endif

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>
#include <chrono>
#include <functional>
#include <sys/stat.h>
#include <array>
#ifdef NEBBY_MOON_PARALLEL_PICA
#include "moon_render_worker.h"
#endif
#ifdef NEBBY_MOON_SINGLE_SCREEN
#include "single_screen.h"
#include "nebby_screen_pair.h"
#endif

extern "C" void moon_input_frame_end(void) __attribute__((weak));
extern "C" void moon_queue_cache_stats(uint64_t*, size_t);
extern "C" void moon_queue_begin_command(void);

namespace {
using GuestRead = bool (*)(void*, uint32_t, uint8_t*, size_t);

struct Sink final : Oot3dNativeGame::Oot3dPicaPacketSink {
    Oot3dNativeGame::Oot3dNativePicaSubmissionQueue* queue = nullptr;
    void* context = nullptr;
    GuestRead read = nullptr;
    uint64_t packets = 0, rejected = 0;
    std::function<void()> drain;
    bool ReadCommandList(uint32_t address, uint32_t size, std::vector<uint32_t>& words) override {
        if (!read || size == 0 || size % 4 || size > (1U << 20)) return false;
        words.resize(size / 4);
        return read(context, address, reinterpret_cast<uint8_t*>(words.data()), size);
    }
    bool SubmitHardwareRegisterWrite(const Oot3dNativeGame::Oot3dPicaHardwareRegisterWrite&,
                                     std::string*) override { return true; }
    bool SubmitDrawPacket(const Oot3dNativeGame::Oot3dPicaDrawPacket& packet,
                          std::string* error) override {
        ++packets;
        if (queue && !queue->SubmitDrawPacket(packet, error)) { ++rejected; return false; }
        if (drain) drain(); // Capture on guest thread; bounded owned work may run off-thread.
        return true;
    }
};

void flog(const char* format, ...);

// Bounded one-run diagnostics: capture every 60th presented frame with every
// draw/fill/transfer event. Twelve captures cover ~90 s at 8 FPS; enough to
// include both the interior and outdoor states without unbounded SD writes.
uint64_t gTraceFrame = 0;
unsigned gTraceCaptured = 0;
unsigned gTopTraceDraws = 0;
unsigned gTopTraceFills = 0;
unsigned gTopTraceTransfers = 0;
Nebby::SwitchPica::FrameStats gFrameStats;
std::chrono::steady_clock::time_point gLastPresentation;
bool DeepTraceFrame() { return (gTraceFrame % 60U) == 0U && gTraceCaptured < 12U; }
bool DeepTraceEnabled() { static const bool enabled = Nebby::SwitchPica::RenderFlag("MOON_DEEP_TRACE"); return enabled; }

struct Adapter final : Oot3d::Renderer::PicaRenderBackend {
    struct Target { uint32_t address, width, height, format; };
    std::vector<Target> targets;
    nebby_pica_backend* backend = nullptr;
    std::string lastError;
    uint64_t draws = 0, transfers = 0, presented = 0, fills = 0;
    uint64_t lastCovering = 0;
    bool reachedIndexedScene = false;
    Nebby::SwitchPica::RenderProbeBudget probeBudget;
    Nebby::SwitchPica::RenderProbeSnapshots probeSnapshots;
    unsigned probeNumber = 0;
    char probeDirectory[160]{};
    void probeDraw(const Oot3d::Renderer::PicaDrawView& v) {
        static const bool enabled=Nebby::SwitchPica::RenderFlag("NEBBY_MOON_RENDER_PROBE");
        static const bool output=Nebby::SwitchPica::RenderFlag("NEBBY_MOON_RENDER_PROBE_OUTPUT");
        if (!enabled) return;
        reachedIndexedScene |= v.Indexed && v.VertexCount>24 &&
            v.FragmentShaderSource.find("pica_diffuse_sum")!=std::string_view::npos;
        if (!reachedIndexedScene) return;
        uint64_t key=v.VertexShaderKey;
        auto mix=[&](uint64_t x) { key^=x+0x9e3779b97f4a7c15ULL+(key<<6)+(key>>2); };
        mix(v.FragmentShaderKey); mix(v.FramebufferColorPhysicalAddress);
        mix(v.FramebufferDepthPhysicalAddress); mix(v.Blend.Enabled);
        mix(uint8_t(v.Blend.SourceRgb)); mix(uint8_t(v.Blend.DestRgb));
        mix(v.ColorWriteMask); mix(v.Stencil.Enabled); mix(v.Stencil.Reference);
        uint64_t bytes=v.VertexUniformBytes.size()+v.FragmentUniformBytes.size()+
                       v.VertexShaderSource.size()+v.FragmentShaderSource.size();
        for (const auto& t:v.Textures) bytes+=t.NativeBytes.size();
        for (const auto& b:v.VertexBindings)
            bytes+=std::min(b.Bytes.size(),size_t(b.ByteStride)*4);
        if (!probeBudget.Claim(key,bytes)) return;
        if (output && !probeDirectory[0]) {
            const auto tick=std::chrono::steady_clock::now().time_since_epoch().count();
            std::snprintf(probeDirectory,sizeof(probeDirectory),
                "sdmc:/switch/nebby/logs/rendering-v1-%016llx",(unsigned long long)tick);
            // Never overwrite a previous run's evidence, even on a tick collision.
            if (mkdir(probeDirectory,0777)!=0) {
                flog("MOON_RENDER_PROBE_DIRECTORY_FAILED path=%s",probeDirectory);
                probeDirectory[0]=0; return;
            }
            flog("MOON_RENDER_PROBE_DIRECTORY path=%s",probeDirectory);
        }
        const unsigned number=++probeNumber;
        const char* directory=probeDirectory;
        auto probeLog=[&](const char* format, auto... args) {
            if (output) flog(format,args...);
        };
        auto write=[&](const char* suffix,const void* data,size_t size) {
            if (!output) {
                if (!probeSnapshots.Copy(data,size))
                    flog("MOON_RENDER_PROBE_COPY_FAILED draw=%u bytes=%zu",number,size);
                return;
            }
            char path[240]; std::snprintf(path,sizeof(path),"%s/draw-%03u.%s",directory,number,suffix);
            bool ok=false;
            if (FILE* f=std::fopen(path,"wb")) {
                const bool wrote=std::fwrite(data,1,size,f)==size;
                const bool closed=std::fclose(f)==0;
                ok=wrote && closed;
            }
            if (!ok) flog("MOON_RENDER_PROBE_WRITE_FAILED draw=%u suffix=%s bytes=%zu",number,suffix,size);
        };
        write("vertex-packed",v.VertexUniformBytes.data(),v.VertexUniformBytes.size());
        write("fragment-packed",v.FragmentUniformBytes.data(),v.FragmentUniformBytes.size());
        write("vert",v.VertexShaderSource.data(),v.VertexShaderSource.size());
        write("frag",v.FragmentShaderSource.data(),v.FragmentShaderSource.size());
        for (const auto& b:v.VertexBindings) {
            char suffix[40]; std::snprintf(suffix,sizeof(suffix),"binding-%u",b.Binding);
            write(suffix,b.Bytes.data(),std::min(b.Bytes.size(),size_t(b.ByteStride)*4));
            probeLog("MOON_RENDER_PROBE_BINDING draw=%u binding=%u stride=%u instance=%d bytes=%zu",
                number,b.Binding,b.ByteStride,b.PerInstance?1:0,b.Bytes.size());
        }
        for (const auto& a:v.VertexAttributes)
            probeLog("MOON_RENDER_PROBE_ATTRIBUTE draw=%u location=%u binding=%u format=%u components=%u offset=%u",
                number,a.Location,a.Binding,unsigned(a.Format),a.ComponentCount,a.ByteOffset);
        auto vec=[&](size_t offset) {
            std::array<float,4> out{};
            if (offset+sizeof(out)<=v.FragmentUniformBytes.size())
                std::memcpy(out.data(),v.FragmentUniformBytes.data()+offset,sizeof(out));
            return out;
        };
        const auto ambient=vec(2080),diffuse=vec(1440),position=vec(1696);
        probeLog("MOON_RENDER_PROBE draw=%u submission=%llu vkey=%016llx fkey=%016llx target=%08x depth=%08x size=%ux%u fmt=%u/%u indexed=%d vertices=%u mask=%u blend=%d factors=%u/%u/%u/%u depth_test=%d depth_write=%d depth_cmp=%u stencil=%d ref=%u stencil_cmp=%u stencil_fail=%u stencil_zfail=%u stencil_pass=%u stencil_masks=%u/%u cull=%u flipped=%d viewport=%.1f,%.1f,%.1fx%.1f scissor=%u:%u,%u-%u,%u ambient=%.6g,%.6g,%.6g diffuse=%.6g,%.6g,%.6g light=%.6g,%.6g,%.6g lut_words=%zu lut_hash=%016llx",
            number,(unsigned long long)v.SubmissionId,(unsigned long long)v.VertexShaderKey,
            (unsigned long long)v.FragmentShaderKey,v.FramebufferColorPhysicalAddress,v.FramebufferDepthPhysicalAddress,
            v.FramebufferWidth,v.FramebufferHeight,v.FramebufferColorFormat,v.FramebufferDepthFormat,
            v.Indexed?1:0,v.VertexCount,v.ColorWriteMask,v.Blend.Enabled?1:0,
            unsigned(v.Blend.SourceRgb),unsigned(v.Blend.DestRgb),unsigned(v.Blend.SourceAlpha),unsigned(v.Blend.DestAlpha),
            v.DepthTestEnabled?1:0,v.DepthWriteEnabled?1:0,unsigned(v.DepthCompare),v.Stencil.Enabled?1:0,v.Stencil.Reference,
            unsigned(v.Stencil.Compare),unsigned(v.Stencil.Fail),unsigned(v.Stencil.DepthFail),unsigned(v.Stencil.Pass),
            unsigned(v.Stencil.CompareMask),unsigned(v.Stencil.WriteMask),unsigned(v.CullMode),v.FramebufferFlipped?1:0,
            v.ViewportX,v.ViewportY,v.ViewportWidth,v.ViewportHeight,
            v.ScissorMode,v.ScissorX1,v.ScissorY1,v.ScissorX2,v.ScissorY2,
            ambient[0],ambient[1],ambient[2],diffuse[0],diffuse[1],diffuse[2],position[0],position[1],position[2],
            v.LightingLut.PackedEntries.size(),(unsigned long long)v.LightingLut.ContentHash);
        for (const auto& t:v.Textures) {
            char suffix[40]; std::snprintf(suffix,sizeof(suffix),"texture-%u",t.Slot);
            write(suffix,t.NativeBytes.data(),t.NativeBytes.size());
            probeLog("MOON_RENDER_PROBE_TEX draw=%u slot=%u address=%08x size=%ux%u format=%u type=%u bytes=%zu hash=%016llx hash_valid=%d",
                number,t.Slot,t.PhysicalAddress,t.Width,t.Height,t.NativeFormat,t.NativeType,t.NativeBytes.size(),
                 (unsigned long long)t.NativeContentHash,t.NativeContentHashAvailable?1:0);
        }
        if (number==1 || number%12==0)
            flog("MOON_RENDER_PROBE_SUMMARY captures=%u snapshots=%zu bytes=%zu output=%d GPU_operations=0",
                 number,probeSnapshots.Count(),probeSnapshots.Bytes(),output?1:0);
    }
    bool fail(const char* what, const std::string& error) {
        lastError = std::string(what) + ": " + error; return false;
    }
    bool SubmitPicaDraw(const Oot3d::Renderer::PicaDrawView& v, std::string* error) override {
        probeDraw(v);
        nebby_pica_draw_v1 d{};
        d.struct_size = sizeof(d); d.abi_version = 1;
        d.submission_id = v.SubmissionId; d.render_target_namespace = v.RenderTargetNamespace;
        d.command_list_address = v.CommandListAddress; d.command_list_offset_words = v.CommandListOffsetWords;
        d.composition_domain = static_cast<uint8_t>(v.CompositionDomain);
        d.composition_layer = static_cast<uint8_t>(v.Composition.Layer);
        d.composition_provenance = static_cast<uint8_t>(v.Composition.Provenance);
        d.composition_source_pc = v.Composition.SourcePc; d.composition_native_value = v.Composition.NativeValue;
        d.canonical_descriptor_schema_version = v.CanonicalDescriptorSchemaVersion;
        d.canonical_vertex_program_id = v.CanonicalVertexProgramId;
        d.canonical_fragment_program_id = v.CanonicalFragmentProgramId;
        d.canonical_raster_state_id = v.CanonicalRasterStateId;
        d.canonical_pipeline_id = v.CanonicalPipelineId;
        d.canonical_dynamic_state_id = v.CanonicalDynamicStateId;
        d.canonical_full_register_state_id = v.CanonicalFullRegisterStateId;
        d.vertex_shader_key = v.VertexShaderKey; d.fragment_shader_key = v.FragmentShaderKey;
        d.vertex_shader_source = {v.VertexShaderSource.data(), v.VertexShaderSource.size()};
        d.fragment_shader_source = {v.FragmentShaderSource.data(), v.FragmentShaderSource.size()};
        d.vertex_source_identity = {v.VertexShaderSourceIdentity.Id, v.VertexShaderSourceIdentity.SecondaryHash,
                                    v.VertexShaderSourceIdentity.Size};
        d.fragment_source_identity = {v.FragmentShaderSourceIdentity.Id, v.FragmentShaderSourceIdentity.SecondaryHash,
                                      v.FragmentShaderSourceIdentity.Size};
        d.vertex_uniforms = {v.VertexUniformBytes.data(), v.VertexUniformBytes.size()};
        d.fragment_uniforms = {v.FragmentUniformBytes.data(), v.FragmentUniformBytes.size()};
        std::vector<nebby_pica_vertex_binding> bindings(v.VertexBindings.size());
        for (size_t i = 0; i < bindings.size(); ++i) {
            const auto& b = v.VertexBindings[i];
            bindings[i] = {b.Binding, static_cast<uint8_t>(b.PerInstance ? 1 : 0), b.ByteStride,
                           {b.Bytes.data(), b.Bytes.size()}};
        }
        std::vector<nebby_pica_vertex_attribute> attributes(v.VertexAttributes.size());
        for (size_t i = 0; i < attributes.size(); ++i) {
            const auto& a = v.VertexAttributes[i];
            attributes[i] = {a.Location, a.Binding, static_cast<uint8_t>(a.Format),
                             a.ComponentCount, a.ByteOffset};
        }
        std::vector<nebby_pica_texture> textures(v.Textures.size());
        for (size_t i = 0; i < textures.size(); ++i) {
            const auto& t = v.Textures[i];
            textures[i] = {};
            textures[i].slot = t.Slot;
            textures[i].width = t.Width; textures[i].height = t.Height;
            textures[i].physical_address = t.PhysicalAddress;
            textures[i].native_format = t.NativeFormat; textures[i].native_type = t.NativeType;
            // Allowed fork modes are 0,2,3,6,7. Border/unknown modes approximate
            // to clamp so a draw is not dropped entirely (documented approximation).
            auto wrap = [](uint8_t mode) {
                return (mode == 0 || mode == 2 || mode == 3 || mode == 6 || mode == 7) ? mode : 0;
            };
            textures[i].native_wrap_s = wrap(t.NativeWrapS);
            textures[i].native_wrap_t = wrap(t.NativeWrapT);
            // The fork's draw ABI cannot carry a nonzero border color; PICA
            // textures sampled in range do not depend on it. Documented approximation.
            textures[i].border_rgba = 0;
            textures[i].min_linear = t.MinLinear ? 1 : 0; textures[i].mag_linear = t.MagLinear ? 1 : 0;
            textures[i].mip_linear = t.MipLinear ? 1 : 0;
            textures[i].lod_bias_raw = t.LodBiasRaw;
            textures[i].min_mip_level = t.MinMipLevel; textures[i].max_mip_level = t.MaxMipLevel;
            textures[i].native_bytes = {t.NativeBytes.data(), t.NativeBytes.size()};
            textures[i].native_content_hash = t.NativeContentHash;
            textures[i].native_content_hash_available = t.NativeContentHashAvailable ? 1 : 0;
            textures[i].native_base_level_content_hash = t.NativeBaseLevelContentHash;
            textures[i].native_base_level_content_hash_available = t.NativeBaseLevelContentHashAvailable ? 1 : 0;
        }
        d.vertex_bindings = {bindings.data(), bindings.size()};
        d.vertex_attributes = {attributes.data(), attributes.size()};
        d.textures = {textures.data(), textures.size()};
        d.geometry_identity = v.GeometryIdentity; d.geometry_content_version = v.GeometryContentVersion;
        d.geometry_identity_available = v.GeometryIdentityAvailable ? 1 : 0;
        d.position_attribute_location = v.PositionAttributeLocation;
        d.texcoord0_attribute_location = v.TexCoord0AttributeLocation;
        d.indices = v.Indexed ? nebby_pica_bytes{v.IndexBytes.data(), v.IndexBytes.size()}
                              : nebby_pica_bytes{nullptr, 0};
        d.indexed = v.Indexed ? 1 : 0;
        d.indices_are_16bit = (v.Indexed && v.IndicesAre16Bit) ? 1 : 0;
        d.base_vertex = v.Indexed ? v.BaseVertex : 0;
        d.vertex_count = v.VertexCount;
        d.lighting_lut = {v.LightingLut.PackedEntries.data(), v.LightingLut.PackedEntries.size()};
        d.lighting_lut_hash = v.LightingLut.ContentHash;
        d.lighting_lut_hash_available = v.LightingLut.ContentHashAvailable ? 1 : 0;
        d.topology = static_cast<uint8_t>(v.Topology);
        d.cull_mode = static_cast<uint8_t>(v.CullMode);
        d.viewport_x = v.ViewportX; d.viewport_y = v.ViewportY;
        d.viewport_width = v.ViewportWidth; d.viewport_height = v.ViewportHeight;
        d.depth_range = v.DepthRange; d.near_plane = v.NearPlane;
        d.w_buffering = v.WBuffering ? 1 : 0; d.framebuffer_flipped = v.FramebufferFlipped ? 1 : 0;
        d.framebuffer_width = v.FramebufferWidth; d.framebuffer_height = v.FramebufferHeight;
        d.framebuffer_color_address = v.FramebufferColorPhysicalAddress;
        d.framebuffer_depth_address = v.FramebufferDepthPhysicalAddress;
        d.framebuffer_color_format = v.FramebufferColorFormat;
        d.framebuffer_depth_format = v.FramebufferDepthFormat;
        d.scissor_mode = v.ScissorMode;
        d.scissor_x1 = v.ScissorX1; d.scissor_y1 = v.ScissorY1;
        d.scissor_x2 = v.ScissorX2; d.scissor_y2 = v.ScissorY2;
        d.color_write_mask = v.ColorWriteMask;
        d.fragment_operation_mode = v.FragmentOperationMode;
        d.logic_operation = static_cast<uint8_t>(v.LogicOperation);
        d.blend = {static_cast<uint8_t>(v.Blend.Enabled ? 1 : 0),
                   static_cast<uint8_t>(v.Blend.EquationRgb), static_cast<uint8_t>(v.Blend.EquationAlpha),
                   static_cast<uint8_t>(v.Blend.SourceRgb), static_cast<uint8_t>(v.Blend.DestRgb),
                   static_cast<uint8_t>(v.Blend.SourceAlpha), static_cast<uint8_t>(v.Blend.DestAlpha),
                   {v.Blend.ConstantColor[0], v.Blend.ConstantColor[1],
                    v.Blend.ConstantColor[2], v.Blend.ConstantColor[3]}};
        d.alpha_test_enabled = v.AlphaTestEnabled ? 1 : 0;
        d.alpha_compare = static_cast<uint8_t>(v.AlphaCompare);
        d.alpha_reference = v.AlphaReference;
        d.depth_test_enabled = v.DepthTestEnabled ? 1 : 0;
        d.depth_write_enabled = v.DepthWriteEnabled ? 1 : 0;
        d.depth_compare = static_cast<uint8_t>(v.DepthCompare);
        d.stencil = {static_cast<uint8_t>(v.Stencil.Enabled ? 1 : 0),
                     static_cast<uint8_t>(v.Stencil.Compare), v.Stencil.Reference,
                     v.Stencil.CompareMask, v.Stencil.WriteMask,
                     static_cast<uint8_t>(v.Stencil.Fail), static_cast<uint8_t>(v.Stencil.DepthFail),
                     static_cast<uint8_t>(v.Stencil.Pass)};
        if (DeepTraceEnabled() && v.ViewportHeight >= 399.0F && gTopTraceDraws < 80000U) {
            ++gTopTraceDraws;
            const auto tex = [&](size_t i, uint32_t& a, uint32_t& w, uint32_t& h, uint8_t& f, uint8_t& ty) {
                if (i >= v.Textures.size()) { a=w=h=0; f=ty=0; return; }
                const auto& t=v.Textures[i]; a=t.PhysicalAddress; w=t.Width; h=t.Height;
                f=t.NativeFormat; ty=t.NativeType;
            };
            uint32_t a0,w0,h0,a1,w1,h1,a2,w2,h2; uint8_t f0,t0,f1,t1,f2,t2;
            tex(0,a0,w0,h0,f0,t0); tex(1,a1,w1,h1,f1,t1); tex(2,a2,w2,h2,f2,t2);
            flog("MOON_DEEP_DRAW frame=%llu sub=%llu vkey=%016llx fkey=%016llx target=%08X/%ux%u/%u depth=%08X/%u vp=%.1f,%.1f,%.1fx%.1f scissor=%u:%u,%u-%u,%u cull=%u flip=%d topo=%u idx=%u verts=%u bind=%zu attr=%zu blend=%u/%u/%u/%u/%u/%u/%u depth=%u/%u/%u stencil=%u/%u/%u/%u/%u/%u/%u/%u tex=%zu t0=%08X/%ux%u/f%u/t%u t1=%08X/%ux%u/f%u/t%u t2=%08X/%ux%u/f%u/t%u",
                 (unsigned long long)gTraceFrame,(unsigned long long)v.SubmissionId,
                 (unsigned long long)v.VertexShaderKey,(unsigned long long)v.FragmentShaderKey,
                 v.FramebufferColorPhysicalAddress,v.FramebufferWidth,v.FramebufferHeight,v.FramebufferColorFormat,
                 v.FramebufferDepthPhysicalAddress,v.FramebufferDepthFormat,
                 v.ViewportX,v.ViewportY,v.ViewportWidth,v.ViewportHeight,
                 v.ScissorMode,v.ScissorX1,v.ScissorY1,v.ScissorX2,v.ScissorY2,
                 unsigned(v.CullMode),v.FramebufferFlipped?1:0,unsigned(v.Topology),v.Indexed?1:0,v.VertexCount,
                 v.VertexBindings.size(),v.VertexAttributes.size(),
                 v.Blend.Enabled?1:0,unsigned(v.Blend.EquationRgb),unsigned(v.Blend.EquationAlpha),
                 unsigned(v.Blend.SourceRgb),unsigned(v.Blend.DestRgb),unsigned(v.Blend.SourceAlpha),unsigned(v.Blend.DestAlpha),
                 v.DepthTestEnabled?1:0,v.DepthWriteEnabled?1:0,unsigned(v.DepthCompare),
                 v.Stencil.Enabled?1:0,unsigned(v.Stencil.Compare),v.Stencil.Reference,
                 v.Stencil.CompareMask,v.Stencil.WriteMask,unsigned(v.Stencil.Fail),unsigned(v.Stencil.DepthFail),unsigned(v.Stencil.Pass),
                 v.Textures.size(),a0,w0,h0,f0,t0,a1,w1,h1,f1,t1,a2,w2,h2,f2,t2);
        }
        if (DeepTraceEnabled() && (draws < 3 || (draws < 4096 && draws % 128 == 0))) {
            uint64_t uniform_nonzero = 0;
            for (size_t i = 0; i < d.fragment_uniforms.size; ++i)
                uniform_nonzero += d.fragment_uniforms.data[i] != 0;
            flog("MOON_DEKO_DRAWCTX n=%llu tex=%llu vb=%llu attrs=%llu idx=%llu verts=%u uniforms_nonzero=%llu/%llu vsh=%zu fsh=%zu",
                 (unsigned long long)draws, (unsigned long long)d.textures.size,
                 (unsigned long long)d.vertex_bindings.size, (unsigned long long)d.vertex_attributes.size,
                 (unsigned long long)d.indices.size, d.vertex_count, (unsigned long long)uniform_nonzero,
                 (unsigned long long)d.fragment_uniforms.size, (size_t)d.vertex_shader_source.size,
                 (size_t)d.fragment_shader_source.size);
            for (uint64_t t = 0; t < d.textures.size && t < 3; ++t) {
                const auto& tex = d.textures.data[t];
                uint64_t nonzero = 0;
                for (uint64_t i = 0; i < tex.native_bytes.size; ++i) nonzero += tex.native_bytes.data[i] != 0;
                flog("MOON_DEKO_TEX slot=%u addr=%08X %ux%u fmt=%u type=%u bytes=%llu nonzero=%llu hash=%llu wrap=%u/%u",
                     tex.slot, tex.physical_address, tex.width, tex.height, tex.native_format, tex.native_type,
                     (unsigned long long)tex.native_bytes.size, (unsigned long long)nonzero,
                     (unsigned long long)tex.native_content_hash_available, tex.native_wrap_s, tex.native_wrap_t);
            }
        }
        bool known = false;
        for (const auto& target : targets) known = known || target.address == d.framebuffer_color_address;
        if (!known) {
            targets.push_back({d.framebuffer_color_address, d.framebuffer_width,
                               d.framebuffer_height, d.framebuffer_color_format});
            flog("MOON_DEKO_TARGET new=%08X size=%ux%u fmt=%u depth=%08X",
                 d.framebuffer_color_address, d.framebuffer_width, d.framebuffer_height,
                 d.framebuffer_color_format, d.framebuffer_depth_address);
        }
        const int status = nebby_pica_submit_draw(backend, &d);
        if (status == NEBBY_PICA_OK) { ++draws; return true; }
        if (error) *error = nebby_pica_last_error(backend);
        return false;
    }
    bool SubmitPicaDisplayTransfer(const Oot3d::Renderer::PicaDisplayTransferView& t,
                                   std::string* error) override {
        nebby_pica_transfer_v1 pod{};
        pod.struct_size = sizeof(pod); pod.abi_version = 1;
        pod.completion_id = t.CompletionId; pod.render_target_namespace = t.RenderTargetNamespace;
        pod.after_draw_submission_id = t.AfterDrawSubmissionId;
        pod.input_physical_address = t.InputPhysicalAddress;
        pod.output_physical_address = t.OutputPhysicalAddress;
        pod.flags = t.Flags; pod.texture_copy_bytes = t.TextureCopyBytes;
        pod.input_width = t.InputWidth; pod.input_height = t.InputHeight;
        pod.output_width = t.OutputWidth; pod.output_height = t.OutputHeight;
        pod.present = t.Present ? 1 : 0;
        pod.presentation_mode = static_cast<uint8_t>(t.PresentationMode);
        if (t.PresentationRegion) {
            pod.has_presentation_region = 1;
            pod.presentation_region[0] = t.PresentationRegion->X;
            pod.presentation_region[1] = t.PresentationRegion->Y;
            pod.presentation_region[2] = t.PresentationRegion->Width;
            pod.presentation_region[3] = t.PresentationRegion->Height;
        }
        pod.presentation_opaque = t.PresentationOpaque ? 1 : 0;
        pod.presentation_aspect = t.PresentationAspect;
        uint32_t covering = 0; uint64_t offset = 0;
        for (const auto& target : targets) {
            const uint64_t bytes = uint64_t(target.width) * target.height * 4;
            if (pod.input_physical_address >= target.address &&
                pod.input_physical_address < uint64_t(target.address) + bytes) {
                covering = target.address;
                offset = pod.input_physical_address - target.address;
                break;
            }
        }
        lastCovering = covering;
        if (transfers <= 12 || transfers % 200 == 0)
            flog("MOON_DEKO_XFER src=%08X dst=%08X in=%ux%u out=%ux%u flags=%08X present=%d covering=%08X offset=%llu targets=%zu",
                 pod.input_physical_address, pod.output_physical_address,
                 pod.input_width, pod.input_height, pod.output_width, pod.output_height,
                 pod.flags, pod.present, covering, (unsigned long long)offset, targets.size());
        if (DeepTraceEnabled() && gTopTraceDraws < 80000U && gTopTraceTransfers < 4000U) { ++gTopTraceTransfers;
            flog("MOON_DEEP_XFER frame=%llu src=%08X dst=%08X in=%ux%u out=%ux%u flags=%08X present=%d texture_copy=%u covering=%08X targets=%zu",
                 (unsigned long long)gTraceFrame, pod.input_physical_address, pod.output_physical_address,
                 pod.input_width, pod.input_height, pod.output_width, pod.output_height,
                 pod.flags, pod.present, pod.texture_copy_bytes, covering, targets.size()); }
        const int status = nebby_pica_submit_transfer(backend, &pod);
        if (status == NEBBY_PICA_OK) {
            ++transfers;
            if (pod.present) { ++presented; return true; }
            return true;
        }
        if (error) {
            const char* detail=nebby_pica_last_error(backend);
            *error="transfer status="+std::to_string(status)+" "+(detail?detail:"");
        }
        {
            static unsigned rejectedTransferLogs;
            if (rejectedTransferLogs < 64) {
                ++rejectedTransferLogs;
                flog("MOON_DEKO_XFER_REJECTED src=%08X dst=%08X in=%ux%u out=%ux%u flags=%08X present=%d texture_copy=%u covering=%08X targets=%zu err=%s",
                     pod.input_physical_address, pod.output_physical_address,
                     pod.input_width, pod.input_height, pod.output_width, pod.output_height,
                     pod.flags, pod.present, pod.texture_copy_bytes, covering, targets.size(),
                     error ? error->c_str() : "");
            }
        }
        return false;
    }
    bool ClearPicaRenderTarget(uint64_t, uint32_t, std::string* error) override {
        if (error) *error = "clear: deko3d C ABI has no standalone clear entry";
        return false;
    }
    bool SubmitPicaMemoryFill(const Oot3d::Renderer::PicaMemoryFillView& f,
                              std::string* error) override {
        nebby_pica_fill_v1 pod{};
        pod.struct_size = sizeof(pod); pod.abi_version = 1;
        pod.render_target_namespace = f.RenderTargetNamespace;
        pod.start_physical_address = f.StartPhysicalAddress;
        pod.end_physical_address = f.EndPhysicalAddress;
        pod.value = f.Value; pod.control = f.Control;
        const int status = nebby_pica_submit_fill(backend, &pod);
        if (status == NEBBY_PICA_OK) { ++fills; return true; }
        if (error) *error = nebby_pica_last_error(backend);
        return false;
    }
};

struct Runtime {
#ifdef NEBBY_MOON_PARALLEL_PICA
    Nebby::SwitchPica::MoonRenderWorker render;
    using Draws=std::vector<Oot3dNativeGame::Oot3dPicaDrawSubmission>;
    Draws captured;
    size_t capturedBytes=0;
    static constexpr size_t MaxSnapshotBytes=64U<<20;
#endif
    template<class Function> auto gpu(Function&& function) {
#ifdef NEBBY_MOON_PARALLEL_PICA
        return render.Run(std::forward<Function>(function));
#else
        return function();
#endif
    }
    void* context = nullptr;
    GuestRead read = nullptr;
    Nebby::SwitchPica::CommandReadCache borrowed;
    uint64_t parseNs=0, planNs=0, backendNs=0;
    uint64_t commandEpoch=1;
#ifdef NEBBY_MOON_CAPTURE_FAST
    uint64_t directViews=0,directBytes=0,viewFallbacks=0;
#endif
    std::vector<Oot3dNativeGame::Oot3dPicaDrawSubmission> batch;
    Sink sink;
    Oot3dNativeGame::Oot3dNativePicaSubmissionQueue queue;
    Oot3dNativeGame::Oot3dNativePicaFrontend frontend;
    Oot3dSourceRuntime::CtrPicaBackend ctr;
    Oot3dNativeGame::Oot3dPicaVulkanShaderSourceCache shaderCache;
    Adapter adapter;
    bool initialized = false;
    bool frameStarted = false;
#ifdef NEBBY_MOON_SINGLE_SCREEN
    Nebby::SwitchPica::ScreenPair<Oot3d::Renderer::PicaDisplayTransferView> screenPair;
#endif
    std::vector<Oot3d::Renderer::PicaMemoryFillView> pendingFills;
    uint64_t completionId = 0, fills = 0;
    uint64_t submissions = 0, resolved = 0, rejected = 0, frames = 0;
    uint64_t lastSubmitAddress = 0, lastSubmitSize = 0, lastTransferOut = 0;
    uint64_t lastTransferPresent = 0, lastCommandControl = 0, lastTransferFlags = 0;
    uint64_t lastCovering = 0;
    Runtime()
        : queue(Oot3dNativeGame::Oot3dPicaPhysicalMemoryView(
              {{0, 0, uint64_t{1} << 32}},
              [this](uint32_t address, size_t size) -> std::span<const uint8_t> {
                   if (!read || size == 0 || size > (64U << 20)) return {};
#ifdef NEBBY_MOON_CAPTURE_FAST
                   if(const auto* data=Nebby::SwitchPica::ScopedGuestView::Read(context,address,size)){
                       ++directViews;directBytes+=size;return {data,size};
                   }
                   ++viewFallbacks;
#endif
                   return borrowed.View(address, size, [this](uint32_t a, uint8_t* out, size_t n) {
                       return read(context, a, out, n);
                   });
               }, [this](uint32_t, size_t) -> std::optional<uint64_t> {
                   return commandEpoch; // No guest CPU writes within synchronous command capture.
               })),
           frontend(&sink), ctr(frontend) {
        sink.queue = &queue;
        // The synchronous sink consumes packets directly. Keeping every draw
        // and register write for diagnostics otherwise grows for the whole run.
        frontend.SetDiagnosticHistoryEnabled(false);
        sink.drain = [this] { drainDraws(); };
        queue.SetRuntimeProfilingEnabled(true);
    }
    void drainDraws() {
        queue.TakePendingDraws(batch);
        resolved += batch.size();
#ifdef NEBBY_MOON_PARALLEL_PICA
        for(auto& submission:batch) {
            const size_t bytes=snapshotBytes(submission);
            constexpr size_t metadata=8*sizeof(Oot3dNativeGame::Oot3dPicaDrawSubmission)+512;
            if(bytes>MaxSnapshotBytes-metadata)throw std::length_error("PICA draw exceeds owned snapshot budget");
            if(bytes>MaxSnapshotBytes-metadata-capturedBytes)flushCaptured();
            captured.push_back(std::move(submission));capturedBytes+=bytes;
            if(captured.size()==8)flushCaptured();
        }
#else
        processDraws(batch);
#endif
        batch.clear(); // moved payloads are owned by bounded jobs, never borrowed spans
    }
    void processDraws(const std::vector<Oot3dNativeGame::Oot3dPicaDrawSubmission>& draws) {
        using Clock=std::chrono::steady_clock;
        for (const auto& submission : draws) {
            Oot3dNativeGame::Oot3dPicaVulkanDrawPlan plan;
            std::string error;
            auto start=Clock::now();
            const bool planned=Oot3dNativeGame::BuildOot3dPicaVulkanDrawPlan(submission,plan,&error,&shaderCache);
            planNs+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
            if (!planned) { ++rejected; continue; }
            start=Clock::now();
            const bool submitted=Oot3dNativeGame::SubmitOot3dPicaVulkanDrawPlan(adapter,plan,&error);
            backendNs+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
            if (!submitted) {
                ++rejected;
                if (rejected<=3) flog("MOON_DEKO_DRAW_REJECTED n=%llu err=%s",(unsigned long long)rejected,error.c_str());
            }
        }
    }
#ifdef NEBBY_MOON_PARALLEL_PICA
    static size_t snapshotBytes(const Oot3dNativeGame::Oot3dPicaDrawSubmission& submission) {
        // Conservatively charge shared owners for EVERY reference, including
        // shader storage and LUTs. Duplicate owners are overcounted, not omitted.
        size_t bytes=sizeof(submission)+256+
            submission.Resources.capacity()*sizeof(Oot3dNativeGame::Oot3dPicaResourceSnapshot);
        const auto& p=submission.Packet;
        bytes+=(p.VertexShader.Program.size()+p.VertexShader.Swizzles.size()+
                p.GeometryShader.Program.size()+p.GeometryShader.Swizzles.size())*sizeof(uint32_t)+256;
        if(p.LightingLuts)bytes+=sizeof(*p.LightingLuts)+64;
        for(const auto& resource:submission.Resources) {
            bytes+=resource.Bytes.capacity();
            if(resource.SharedBytes)bytes+=resource.SharedBytes->capacity()+64;
        }
        return bytes;
    }
    void flushCaptured() {
        if(captured.empty())return;
        auto owned=std::make_shared<Draws>(std::move(captured));
        const size_t bytes=capturedBytes+
            (owned->capacity()-owned->size())*sizeof(Draws::value_type)+sizeof(Draws)+128;
        capturedBytes=0;
        render.Submit([this,owned]{processDraws(*owned);},bytes);
    }
    void shutdown() noexcept {
        captured.clear();capturedBytes=0;
        render.Stop([this]{
            if(adapter.backend) {
                if(frameStarted){nebby_pica_end_frame(adapter.backend);nebby_pica_finish_render(adapter.backend);}
                nebby_pica_destroy(adapter.backend);adapter.backend=nullptr;
            }
            frameStarted=false;initialized=false;
        });
    }
    ~Runtime(){shutdown();}
#endif
    bool ensure() {
        if (initialized) return true;
        return gpu([this] {
        adapter.backend = nebby_pica_create();
        if (!adapter.backend) return false;
        if (nebby_pica_initialize(adapter.backend) != NEBBY_PICA_OK) return false;
        initialized = true;
#ifdef NEBBY_MOON_PARALLEL_PICA
        const auto stats=render.Snapshot();
        flog("MOON_PARALLEL_PICA version=44 worker_core=%d priority=45 batch_draws=8 max_jobs=16 max_snapshot_bytes=67108864 transfer_barriers=1 gpu_owner=worker",stats.core);
#endif
        return true;
        });
    }
    bool startFrame() {
        if (frameStarted) return true;
        return gpu([this] {
        if (nebby_pica_begin_frame(adapter.backend) != NEBBY_PICA_OK) return false;
        frameStarted = nebby_pica_has_active_frame(adapter.backend) != 0;
        if (frameStarted) {
            for (const auto& fill : pendingFills) {
                std::string error;
                if (!adapter.SubmitPicaMemoryFill(fill, &error)) {
                    flog("MOON_DEKO_FILL_REJECTED %s", error.c_str());
                    ++rejected;
                }
            }
            pendingFills.clear();
        }
        return frameStarted;
        });
    }
};

FILE* gLog = nullptr;
void flog(const char* format, ...) {
    static std::mutex logMutex;
    std::lock_guard logGuard(logMutex);
    char buffer[512];
    va_list args; va_start(args, format);
    int length = std::vsnprintf(buffer, sizeof(buffer) - 2, format, args);
    va_end(args);
    if (length < 0) return;
    if (length > (int)sizeof(buffer) - 2) length = (int)sizeof(buffer) - 2;
    buffer[length++] = '\n';
    // Open once and buffer: reopening/closing this file for every draw-line was
    // itself a large SD-I/O cost. Flush periodically and at process exit.
    static FILE* file = [] {
        FILE* f = std::fopen("sdmc:/switch/nebby/logs/deko-frontend.log", "a");
        if (f) { static char storage[64 * 1024]; std::setvbuf(f, storage, _IOFBF, sizeof(storage)); }
        return f;
    }();
    static unsigned lines;
    if (file) {
        std::fwrite(buffer, 1, (size_t)length, file);
        if ((++lines & 255U) == 0U) std::fflush(file);
    }
}
Runtime gRuntime;
std::mutex gMutex;
} // namespace

// Uses the donor's existing asynchronous timestamp/fence accounting. This
// report does not submit commands, wait idle, or read GPU images back.
extern "C" void moon_triaevum_gpu_perf(char* out, size_t size, uint64_t hostFrames) {
    if (!out || !size) return;
    std::lock_guard guard(gMutex);
    try {gRuntime.gpu([&] {
        const auto report = Fast::Deko3dPerfReport(hostFrames);
        std::snprintf(out, size, "%s", report.empty() ? "unavailable" : report.c_str());
    });}catch(...){std::snprintf(out,size,"worker_failed");}
}

extern "C" void moon_triaevum_dispatch_perf(char* out, size_t size) {
    if (!out || !size) return;
    std::lock_guard guard(gMutex);
    try {gRuntime.gpu([&] {
    auto profile=gRuntime.queue.RuntimeProfile();
    static decltype(profile) previous{};
    static uint64_t prevParse=0, prevPlan=0, prevBackend=0, prevRead=0, prevCopied=0, prevHits=0;
    uint64_t caches[7]{}; moon_queue_cache_stats(caches,7);
    std::snprintf(out,size,
        "parse_wall_ms=%.3f capture_wall_ms=%.3f decode_ms=%.3f vertex_capture_ms=%.3f texture_capture_ms=%.3f plan_ms=%.3f backend_wall_ms=%.3f reads=%llu read_cache_hits=%llu copied_bytes=%llu command_peak_bytes=%llu texture_cache_bytes=%llu texture_cache_entries=%llu texture_cache_evictions=%llu geometry_cache_bytes=%llu geometry_cache_entries=%llu geometry_cache_evictions=%llu texture_compare_reuses_total=%llu geometry_version_hits=%llu geometry_compared_bytes=%llu",
        (gRuntime.parseNs-prevParse)/1e6, (profile.TotalNanoseconds-previous.TotalNanoseconds)/1e6,
        (profile.DecodeNanoseconds-previous.DecodeNanoseconds)/1e6,
        (profile.VertexCaptureNanoseconds-previous.VertexCaptureNanoseconds)/1e6,
        (profile.TextureCaptureNanoseconds-previous.TextureCaptureNanoseconds)/1e6,
        (gRuntime.planNs-prevPlan)/1e6,(gRuntime.backendNs-prevBackend)/1e6,
        (unsigned long long)(gRuntime.borrowed.reads-prevRead),
        (unsigned long long)(gRuntime.borrowed.hits-prevHits),
        (unsigned long long)(gRuntime.borrowed.copied-prevCopied),
        (unsigned long long)gRuntime.borrowed.peak,
        (unsigned long long)caches[0],(unsigned long long)caches[1],(unsigned long long)caches[2],
        (unsigned long long)caches[3],(unsigned long long)caches[4],(unsigned long long)caches[5],
        (unsigned long long)caches[6],
        (unsigned long long)(profile.GeometrySnapshotVersionHits-previous.GeometrySnapshotVersionHits),
        (unsigned long long)(profile.GeometrySnapshotComparedBytes-previous.GeometrySnapshotComparedBytes));
    {
        static uint64_t prevConvert = 0, prevPrepare = 0, prevRecord = 0;
        flog("MOON_PICA_PROFILE convert_ms=%.3f prepare_ms=%.3f record_ms=%.3f",
             (Fast::Deko3d::NebbyConvertNs - prevConvert) / 1.0e6,
             (Fast::Deko3d::NebbyPrepareNs - prevPrepare) / 1.0e6,
             (Fast::Deko3d::NebbyRecordNs - prevRecord) / 1.0e6);
        prevConvert = Fast::Deko3d::NebbyConvertNs;
        prevPrepare = Fast::Deko3d::NebbyPrepareNs;
        prevRecord = Fast::Deko3d::NebbyRecordNs;
    }
    previous=profile; prevParse=gRuntime.parseNs; prevPlan=gRuntime.planNs; prevBackend=gRuntime.backendNs;
    prevRead=gRuntime.borrowed.reads; prevCopied=gRuntime.borrowed.copied; prevHits=gRuntime.borrowed.hits;
#ifdef NEBBY_MOON_CAPTURE_FAST
    flog("MOON_CAPTURE_VIEW direct_views=%llu direct_bytes=%llu fallback_views=%llu scope=cumulative_sync_producer immutable_snapshots=unchanged",
        (unsigned long long)gRuntime.directViews,(unsigned long long)gRuntime.directBytes,
        (unsigned long long)gRuntime.viewFallbacks);
#endif
    });}catch(...){std::snprintf(out,size,"worker_failed");}
#ifdef NEBBY_MOON_PARALLEL_PICA
    const auto worker=gRuntime.render.Snapshot();
    flog("MOON_PARALLEL_PICA_STATS jobs=%zu bytes=%zu peak_jobs=%zu peak_bytes=%zu submitted=%llu completed=%llu cancelled=%llu producer_wait_ms=%.3f worker_busy_ms=%.3f worker_idle_ms=%.3f wakes=%llu core=%d",worker.jobs,worker.bytes,worker.peakJobs,worker.peakBytes,
        (unsigned long long)worker.submitted,(unsigned long long)worker.completed,(unsigned long long)worker.cancelled,
        worker.producerWaitNs/1e6,worker.busyNs/1e6,worker.idleNs/1e6,(unsigned long long)worker.wakes,worker.core);
#ifdef NEBBY_MOON_DETAIL_PROFILE
    flog("MOON_PICA_BARRIER wait_ms=%.3f calls=%llu scope=cumulative_caller_wait_includes_ordered_work_not_gpu_only",
         worker.barrierWaitNs/1e6,(unsigned long long)worker.barrierCalls);
#endif
#endif
}

namespace {
using PerfClock=std::chrono::steady_clock;
uint64_t elapsedNs(PerfClock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(PerfClock::now()-start).count();
}
struct BorrowScope {
    ~BorrowScope() { gRuntime.borrowed.Clear(); gRuntime.context=nullptr; gRuntime.read=nullptr;
                    gRuntime.sink.context=nullptr; gRuntime.sink.read=nullptr; }
};
}

extern "C" uint64_t moon_triaevum_submit_pica(uint32_t address, const uint8_t* bytes,
                                               uint32_t size, void* context, GuestRead read) {
    if (!bytes || !read || !size || size % 4 || size > (1U << 20)) return UINT64_MAX;
    try {
        std::lock_guard guard(gMutex);
        BorrowScope borrowedScope;
        ++gRuntime.commandEpoch;
        moon_queue_begin_command();
        gRuntime.context = context; gRuntime.read = read;
        gRuntime.sink.context = context; gRuntime.sink.read = read;
        if (!gRuntime.ensure()) { flog("MOON_DEKO_INIT_FAILED %s", nebby_pica_last_error(gRuntime.adapter.backend)); return UINT64_MAX; }
        if (!gRuntime.startFrame()) { flog("MOON_DEKO_FRAME_FAILED"); return UINT64_MAX; }
        gRuntime.lastSubmitAddress = address; gRuntime.lastSubmitSize = size;
        std::vector<uint32_t> words(size / 4);
        std::memcpy(words.data(), bytes, size);
        if (gRuntime.submissions < 3) {
            flog("MOON_DEKO_WORDS n=%llu addr=%08X size=%u words=%08X %08X %08X %08X %08X %08X %08X %08X",
                 (unsigned long long)gRuntime.submissions, address, size,
                 words.size() > 0 ? words[0] : 0, words.size() > 1 ? words[1] : 0,
                 words.size() > 2 ? words[2] : 0, words.size() > 3 ? words[3] : 0,
                 words.size() > 4 ? words[4] : 0, words.size() > 5 ? words[5] : 0,
                 words.size() > 6 ? words[6] : 0, words.size() > 7 ? words[7] : 0);
        }
        Oot3dSourceRuntime::CtrGspCommand command{}; command.Control = 1; command.Parameters[0] = address; command.Parameters[1] = size;
        const auto parseStart=PerfClock::now();
        const bool parsed=gRuntime.ctr.SubmitCommand(command, words);
        gRuntime.parseNs+=elapsedNs(parseStart);
        gRuntime.drainDraws();
#ifdef NEBBY_MOON_PARALLEL_PICA
        gRuntime.flushCaptured();
#endif
        if (!parsed) return UINT64_MAX;
        ++gRuntime.submissions;
        if (gRuntime.submissions == 1 || gRuntime.submissions % 200 == 0) gRuntime.gpu([&] {
            flog("MOON_DEKO_SUBMIT n=%llu packets=%llu resolved=%llu draws=%llu rejected=%llu",
                 (unsigned long long)gRuntime.submissions,
                 (unsigned long long)gRuntime.sink.packets,
                 (unsigned long long)gRuntime.resolved,
                  (unsigned long long)gRuntime.adapter.draws,
                  (unsigned long long)gRuntime.rejected);
        });
        gRuntime.borrowed.Clear();
        return gRuntime.sink.packets;
    } catch (const std::exception& error) {
        flog("MOON_DEKO_SUBMIT_EXCEPTION %s", error.what());
        return UINT64_MAX;
    } catch (...) { flog("MOON_DEKO_SUBMIT_EXCEPTION unknown"); return UINT64_MAX; }
}

#ifdef NEBBY_MOON_CAPTURE_FAST
extern "C" uint64_t moon_triaevum_submit_pica_view(uint32_t address,const uint8_t* bytes,
    uint32_t size,void* context,GuestRead read,Nebby::SwitchPica::GuestView view){
    // Borrow exists only until the ordinary synchronous capture call returns.
    // The unchanged capture queue copies/compares into immutable owned snapshots.
    Nebby::SwitchPica::ScopedGuestView borrow(context,view);
    return moon_triaevum_submit_pica(address,bytes,size,context,read);
}
#endif

extern "C" bool moon_triaevum_display_transfer(uint32_t input, uint32_t output, uint32_t inputSize,
                                               uint32_t outputSize, uint32_t flags, void* context,
                                               GuestRead read) {
    try {
        std::lock_guard guard(gMutex);
        BorrowScope borrowedScope;
        gRuntime.context = context; gRuntime.read = read;
        gRuntime.sink.context = context; gRuntime.sink.read = read;
        if (!gRuntime.ensure() || !gRuntime.startFrame()) return false;
        // A transfer is an ownership/dependency barrier, not a fire-and-forget
        // frame. Guest UI/input state stays stopped until scanout completes.
        return gRuntime.gpu([&] {
        Oot3d::Renderer::PicaDisplayTransferView view{};
        view.CompletionId = ++gRuntime.completionId;
        view.AfterDrawSubmissionId = gRuntime.resolved;
        view.InputPhysicalAddress = (input >= 0x1f000000 && input < 0x1f600000) ? input - 0x07000000 : input;
        view.OutputPhysicalAddress = (output >= 0x1f000000 && output < 0x1f600000) ? output - 0x07000000 : output;
        view.InputWidth = inputSize & 0xffff; view.InputHeight = inputSize >> 16;
        view.OutputWidth = outputSize & 0xffff; view.OutputHeight = outputSize >> 16;
        view.Flags = flags;
        gRuntime.lastTransferOut = (uint64_t(view.OutputWidth) << 32) | view.OutputHeight;
        gRuntime.lastTransferFlags = flags;
        view.Present = view.OutputWidth == 240 && view.OutputHeight == 400;
#ifdef NEBBY_MOON_SINGLE_SCREEN
        const bool singleScreen=nebby_single_screen_enabled()!=0;
        if(singleScreen)view.Present=false;
#endif
        gRuntime.lastTransferPresent = view.Present ? 1 : 0;
        std::string error;
        const bool accepted = gRuntime.adapter.SubmitPicaDisplayTransfer(view, &error);
        if (!accepted) {
            flog("MOON_DEKO_TRANSFER_REJECTED out=%ux%u err=%s", view.OutputWidth, view.OutputHeight, error.c_str());
            return false;
        }
        if (gRuntime.adapter.transfers <= 12 || gRuntime.adapter.transfers % 200 == 0)
            flog("MOON_DEKO_TRANSFER n=%llu src=%08X dst=%08X out=%ux%u present=%d frames=%llu",
                 (unsigned long long)gRuntime.adapter.transfers,
                 view.InputPhysicalAddress, view.OutputPhysicalAddress,
                 view.OutputWidth, view.OutputHeight, view.Present ? 1 : 0,
                 (unsigned long long)gRuntime.frames);
        bool composed=view.Present;
#ifdef NEBBY_MOON_SINGLE_SCREEN
        if(singleScreen && view.OutputWidth==240 && (view.OutputHeight==400||view.OutputHeight==320)) {
            if(gRuntime.screenPair.Observe(view)) {
                auto top=*gRuntime.screenPair.top;
                auto bottom=*gRuntime.screenPair.bottom;
                const uint32_t mode=nebby_single_screen_mode();
                const bool nativeBattle=nebby_single_screen_native_battle()!=0;
                // Native battle hooks can draw into top after its first GX
                // transfer. Those intentional late draws still need a recopy.
                if(nativeBattle)top.AfterDrawSubmissionId=gRuntime.resolved;
                top.Present=true;
                bottom.Present=mode!=1;
                bottom.PresentationMode=Oot3d::Renderer::PicaPresentationMode::AlphaOverlay;
                // Geometry/opaque policy is title-owned in the scanout object;
                // desktop-only fields MUST remain zero at the pinned C bridge.
                // Replay captured display images, not the now-reused source RT.
                auto presentSnapshot=[&](const auto& transfer,bool replay) {
                    struct SnapshotScope {
                        explicit SnapshotScope(bool replay){nebby_single_screen_snapshot_present(replay);}
                        ~SnapshotScope(){nebby_single_screen_snapshot_present(0);}
                    } snapshotScope(replay);
                    return gRuntime.adapter.SubmitPicaDisplayTransfer(transfer,&error);
                };
                const bool success=presentSnapshot(top,!nativeBattle) &&
                    (!bottom.Present||presentSnapshot(bottom,true));
                gRuntime.screenPair.Clear();
                if(!success) {
                    static unsigned failures=0;
                    if(++failures<=8 || failures%120==0)
                        flog("MOON_SINGLE_SCREEN_COMPOSE_REJECTED count=%u mode=%u err=%s",failures,mode,error.c_str());
                    // A failed modal overlay must not accumulate an unbounded
                    // GPU frame. Retire the recorded work before accepting more.
                    nebby_pica_end_frame(gRuntime.adapter.backend);
                    nebby_pica_finish_render(gRuntime.adapter.backend);
                    gRuntime.frameStarted=false;
                    gRuntime.borrowed.Clear();
                    return false;
                }
                composed=true;
            }
        }
#endif
        if (composed) {
            nebby_pica_end_frame(gRuntime.adapter.backend);
            nebby_pica_finish_render(gRuntime.adapter.backend);
            gRuntime.frameStarted = false;
            ++gRuntime.frames;
            if (Nebby::SwitchPica::RenderFlag("NEBBY_MOON_PERFORMANCE")) {
                const auto now=std::chrono::steady_clock::now();
                if (gLastPresentation.time_since_epoch().count()!=0 &&
                    gFrameStats.Add(std::chrono::duration<double,std::milli>(now-gLastPresentation).count())) {
                    const auto stats=gFrameStats.Take();
                    const auto& cache=Nebby::SwitchPica::conversionCacheStats;
                    flog("MOON_FRAME_STATS samples=%zu avg_fps=%.3f median_ms=%.3f p99_ms=%.3f low1_fps=%.3f max_ms=%.3f shader_hits=%llu shader_misses=%llu index_hits=%llu index_misses=%llu probe_captures=%u probe_bytes=%zu scope=frontend_present_intervals",
                         stats.samples,stats.fps,stats.medianMs,stats.p99Ms,stats.low1Fps,stats.maxMs,
                         (unsigned long long)cache.shaderHits,(unsigned long long)cache.shaderMisses,
                         (unsigned long long)cache.indexHits,(unsigned long long)cache.indexMisses,
                         gRuntime.adapter.probeNumber,gRuntime.adapter.probeSnapshots.Bytes());
                }
                gLastPresentation=now;
            }
            if (DeepTraceEnabled() && gTraceFrame % 60U == 0U && gTraceCaptured < 12U) {
                ++gTraceCaptured;
                flog("MOON_DEEP_FRAME n=%u frame=%llu draws=%llu fills=%llu transfers=%llu targets=%zu presented=%llu",
                     gTraceCaptured, (unsigned long long)gTraceFrame,
                     (unsigned long long)gRuntime.adapter.draws, (unsigned long long)gRuntime.adapter.fills,
                     (unsigned long long)gRuntime.adapter.transfers, gRuntime.adapter.targets.size(),
                     (unsigned long long)gRuntime.adapter.presented);
            }
            ++gTraceFrame;
            if (moon_input_frame_end) moon_input_frame_end();
        }
        gRuntime.borrowed.Clear();
        return true;
        });
    } catch (...) { return false; }
}

extern "C" void moon_triaevum_memory_fill(uint32_t start, uint32_t end, uint32_t value, uint32_t width) {
    try {
        std::lock_guard guard(gMutex);
        Oot3d::Renderer::PicaMemoryFillView fill{};
        fill.StartPhysicalAddress = (start >= 0x1f000000 && start < 0x1f600000) ? start - 0x07000000 : start;
        fill.EndPhysicalAddress = (end >= 0x1f000000 && end <= 0x1f600000) ? end - 0x07000000 : end;
        fill.Value = value;
        fill.Control = 1 | (width == 3 ? 1 << 8 : width == 2 ? 0 : 1 << 9);
        if (++gRuntime.fills <= 12)
            flog("MOON_DEKO_FILL start=%08X end=%08X value=%08X width=%u control=%08X", fill.StartPhysicalAddress,
                 fill.EndPhysicalAddress, value, width, fill.Control);
        {
            static unsigned largeFillLogs;
            const uint64_t bytes = fill.EndPhysicalAddress >= fill.StartPhysicalAddress
                ? uint64_t(fill.EndPhysicalAddress) - fill.StartPhysicalAddress : 0;
            if (largeFillLogs < 256 && (bytes >= 0x8000U || (fill.Value & 0x00FFFFFFU) == 0U)) {
                ++largeFillLogs;
                flog("MOON_DEKO_FILL_LARGE n=%llu frame=%llu start=%08X end=%08X bytes=%llu value=%08X width=%u",
                     (unsigned long long)gRuntime.fills, (unsigned long long)gRuntime.frames,
                     fill.StartPhysicalAddress, fill.EndPhysicalAddress,
                     (unsigned long long)bytes, fill.Value, width);
            }
        }
        if (DeepTraceEnabled()) gRuntime.gpu([&] {
          if (gTopTraceDraws < 80000U && gTopTraceFills < 4000U) { ++gTopTraceFills;
            flog("MOON_DEEP_FILL frame=%llu start=%08X end=%08X value=%08X width=%u",
                  (unsigned long long)gTraceFrame, fill.StartPhysicalAddress,
                  fill.EndPhysicalAddress, fill.Value, width); }
        });
        if (gRuntime.frameStarted) {
            auto apply=[fill] {
                std::string error;
                if (!gRuntime.adapter.SubmitPicaMemoryFill(fill, &error)) {
                    ++gRuntime.rejected;
                    flog("MOON_DEKO_FILL_REJECTED %s", error.c_str());
                }
            };
#ifdef NEBBY_MOON_PARALLEL_PICA
            gRuntime.render.Submit(std::move(apply),sizeof(fill));
#else
            apply();
#endif
        } else if (gRuntime.pendingFills.size() < 128) {
            gRuntime.pendingFills.push_back(fill);
        } else {
            gRuntime.gpu([]{++gRuntime.rejected;});
            flog("MOON_DEKO_FILL_QUEUE_OVERFLOW");
        }
    } catch (...) { flog("MOON_DEKO_FILL_EXCEPTION"); }
}

extern "C" void moon_triaevum_frontend_stats(uint64_t* out, uint64_t count) {
    if (!out) return;
    std::lock_guard guard(gMutex);
    try {gRuntime.gpu([&] {
    const uint64_t values[16] = {gRuntime.submissions, gRuntime.resolved, gRuntime.adapter.draws,
                                gRuntime.adapter.transfers, gRuntime.frames, gRuntime.rejected,
                                gRuntime.sink.packets, gRuntime.initialized ? 1u : 0u,
                                gRuntime.lastSubmitAddress, gRuntime.lastSubmitSize,
                                gRuntime.lastTransferOut, gRuntime.lastTransferPresent,
                                gRuntime.lastCommandControl, gRuntime.lastTransferFlags,
                                gRuntime.adapter.targets.size(), gRuntime.adapter.lastCovering};
    for (uint64_t i = 0; i < count && i < 16; ++i) out[i] = values[i];
    });}catch(...){for(uint64_t i=0;i<count&&i<16;++i)out[i]=0;}
}
extern "C" uint64_t moon_triaevum_frames_presented() { return gRuntime.frames; }
extern "C" uint64_t moon_triaevum_bridge_errors() {
    std::lock_guard guard(gMutex);
    try{return gRuntime.gpu([]{return gRuntime.rejected;});}catch(...){return UINT64_MAX;}
}
#ifdef NEBBY_MOON_PARALLEL_PICA
extern "C" void moon_triaevum_shutdown() {
    std::lock_guard guard(gMutex);gRuntime.shutdown();
}
#endif
extern "C" bool pokemon3ds_pica_save_vram() { return true; }
extern "C" bool pokemon3ds_pica_restore_vram() { return true; }
