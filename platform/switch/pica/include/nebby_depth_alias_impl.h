#pragma once
// Included only by the generated Switch draw TU. Donor sources stay untouched.
#include "gfx_deko3d_pica_targets.h"
#include "gfx_deko3d_shaders.h"
#include "nebby_gpu_alias.h"
#include "nebby_depth_alias_dksh.h"
#include "nebby_gpu_quarantine.h"
#include <map>
#include <span>
#include <cstdlib>

namespace Fast::Deko3d {
namespace {
struct NebbyAliasImage {
    DkMemBlock memory=nullptr;
    DkImage image{};
    DkImageView view{};
    uint32_t slot=PicaResources::kMaxImages;
    uint32_t width=0,height=0;
    uint64_t version=~0ULL,bytes=0;
};
std::map<std::pair<uint64_t,uint8_t>,NebbyAliasImage> nebbyAliases;
uint64_t nebbyAliasBytes=0,nebbyAliasCopies=0;
uint64_t nebbyAliasKindCopies[2]{};
uint64_t nebbyPreviewFrame=~0ULL;
DkResHandle nebbyPreviewScene=0,nebbyPreviewStencil=0;
bool NebbyStagePreviewsEnabled() {
    static const bool enabled=std::getenv("NEBBY_MOON_RENDER_STAGES")!=nullptr;
    return enabled;
}

bool NebbyAliasTexture(Device& device,PicaResources& resources,ShaderStore& shaders,
                      PicaTarget& source,bool depth,const Renderer3ds::PicaTextureView& texture,
                      DkResHandle& handle,std::string* error,uint8_t variant=0) {
    auto fail=[&](const char* text) { if(error)*error=text; return false; };
    if(depth && NebbyStagePreviewsEnabled() && nebbyPreviewFrame!=device.Frame()) {
        // Capture once, before the first depth-as-color effect in this frame.
        // All original draws still execute, including both captured effects.
        if(!NebbyAliasTexture(device,resources,shaders,source,false,texture,
                              nebbyPreviewScene,error,2)) return false;
        nebbyPreviewFrame=device.Frame();
    }
    const auto identity=std::make_pair(source.Id,variant?variant:uint8_t(depth?1:0));
    auto it=nebbyAliases.find(identity);
    if(it==nebbyAliases.end()) {
        if(nebbyAliases.size()>=16) return fail("GPU alias image-count budget exceeded");
        NebbyAliasImage alias;
        // Snapshot the target allocation, not the native PICA texture extent:
        // at 2x the allocation is 512x1024 while normalized guest UVs still
        // address the same content. The old native-size check rejected every
        // scaled alias and left effects sampling stale CPU bytes.
        alias.width=source.Alloc.Width; alias.height=source.Alloc.Height;
        DkImageLayoutMaker maker;
        dkImageLayoutMakerDefaults(&maker,device.Handle());
        maker.type=DkImageType_2D; maker.format=DkImageFormat_RGBA8_Unorm;
        maker.dimensions[0]=alias.width;maker.dimensions[1]=alias.height;
        maker.flags=DkImageFlags_UsageRender|DkImageFlags_Usage2DEngine;
        DkImageLayout layout;dkImageLayoutInitialize(&layout,&maker);
        alias.bytes=dkImageLayoutGetSize(&layout);
        if(alias.bytes>(2U<<20) || nebbyAliasBytes+alias.bytes>(16U<<20))
            return fail("GPU alias image-memory budget exceeded");
        alias.slot=resources.AllocateImageSlot();
        if(alias.slot>=PicaResources::kMaxImages) return fail("GPU alias image descriptor exhausted");
        alias.memory=device.MakeBlock(alias.bytes,DkMemBlockFlags_GpuCached|DkMemBlockFlags_Image,"Moon GPU texture alias");
        if(!alias.memory) { NebbyQuarantineFree(resources,alias.slot);return fail("GPU alias image allocation failed"); }
        dkImageInitialize(&alias.image,&layout,alias.memory,0);
        decltype(nebbyAliases)::iterator inserted;
        try { inserted=nebbyAliases.emplace(identity,alias).first; }
        catch(...) {
            NebbyQuarantineDestroy(alias.memory);NebbyQuarantineFree(resources,alias.slot);throw;
        }
        // View pointers must name map-owned image metadata, not the stack copy.
        dkImageViewDefaults(&inserted->second.view,&inserted->second.image);
        resources.WriteImageDescriptor(alias.slot,inserted->second.image);
        nebbyAliasBytes+=alias.bytes;it=inserted;
    }
    auto& alias=it->second;
    if(alias.width!=source.Alloc.Width || alias.height!=source.Alloc.Height)
        return fail("GPU alias dimensions changed unexpectedly");
    if(alias.version!=source.Version) {
        DkCmdBuf cmd=device.Cmd();
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image|DkInvalidateFlags_Descriptors|DkInvalidateFlags_Shader|DkInvalidateFlags_L2Cache);
        if(!depth) {
            const DkImageRect rect={0,0,0,alias.width,alias.height,1};
            dkCmdBufBlitImage(cmd,&source.ColorView,&rect,&alias.view,&rect,DkBlitFlag_FlipY,0);
        } else {
            const auto* vert=shaders.Embedded(0x4e42414c49565331ULL,Nebby::SwitchPica::depth_alias_vert);
            const auto* frag=shaders.Embedded(0x4e42414c49465331ULL,Nebby::SwitchPica::depth_alias_frag);
            if(!vert || !frag) return fail("GPU depth alias shader unavailable");
            const size_t imageBytes=sizeof(DkImageDescriptor)*2;
            const auto desc=device.Stream(imageBytes+sizeof(DkSamplerDescriptor),DK_UNIFORM_BUF_ALIGNMENT);
            if(!desc.Cpu) return fail("GPU depth alias descriptor stream failed");
            DkImageView depthView=source.DepthView,stencilView=source.DepthView;
            depthView.dsSource=DkDsSource_Depth;stencilView.dsSource=DkDsSource_Stencil;
            auto* images=static_cast<DkImageDescriptor*>(desc.Cpu);
            dkImageDescriptorInitialize(images,&depthView,false,false);
            dkImageDescriptorInitialize(images+1,&stencilView,false,false);
            DkSampler sampler;dkSamplerDefaults(&sampler);
            sampler.minFilter=DkFilter_Nearest;sampler.magFilter=DkFilter_Nearest;
            dkSamplerDescriptorInitialize(reinterpret_cast<DkSamplerDescriptor*>(static_cast<uint8_t*>(desc.Cpu)+imageBytes),&sampler);
            dkCmdBufBindImageDescriptorSet(cmd,desc.Gpu,2);
            dkCmdBufBindSamplerDescriptorSet(cmd,desc.Gpu+imageBytes,1);
            dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image|DkInvalidateFlags_Descriptors|DkInvalidateFlags_Shader|DkInvalidateFlags_L2Cache);
            const DkImageView* colors[]={&alias.view};
            dkCmdBufBindRenderTargets(cmd,colors,1,nullptr);
            const DkShader* program[]={vert,frag};
            dkCmdBufBindShaders(cmd,DkStageFlag_Vertex|DkStageFlag_Fragment,program,2);
            const DkResHandle textures[]={dkMakeTextureHandle(0,0),dkMakeTextureHandle(1,0)};
            dkCmdBufBindTextures(cmd,DkStage_Fragment,0,textures,2);
            DkRasterizerState raster;dkRasterizerStateDefaults(&raster);raster.cullMode=DkFace_None;
            dkCmdBufBindRasterizerState(cmd,&raster);
            DkDepthStencilState ds;dkDepthStencilStateDefaults(&ds);
            ds.depthTestEnable=0;ds.depthWriteEnable=0;ds.stencilTestEnable=0;
            dkCmdBufBindDepthStencilState(cmd,&ds);
            DkColorState color;dkColorStateDefaults(&color);dkCmdBufBindColorState(cmd,&color);
            DkColorWriteState writes;dkColorWriteStateDefaults(&writes);dkCmdBufBindColorWriteState(cmd,&writes);
            const DkViewport viewport={0,0,float(alias.width),float(alias.height),0,1};
            const DkScissor scissor={0,0,alias.width,alias.height};
            dkCmdBufSetViewports(cmd,0,&viewport,1);dkCmdBufSetScissors(cmd,0,&scissor,1);
            const DkViewportSwizzle swizzle={DkSwizzle_PositiveX,DkSwizzle_PositiveY,DkSwizzle_PositiveZ,DkSwizzle_PositiveW};
            dkCmdBufSetViewportSwizzles(cmd,0,&swizzle,1);
            dkCmdBufBindVtxAttribState(cmd,nullptr,0);
            dkCmdBufDraw(cmd,DkPrimitive_Triangles,3,1,0,0);
            // Restore the resource descriptor arrays. BeginFrame at the same
            // serial only rebinds/maintains residency; it does not advance time.
            resources.BeginFrame(device.Frame());
        }
        dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image|DkInvalidateFlags_Descriptors|DkInvalidateFlags_L2Cache);
        alias.version=source.Version;
        ++nebbyAliasCopies;
        if(++nebbyAliasKindCopies[depth?1:0]<=8 || nebbyAliasCopies%600==0)
            Log("MOON_GPU_ALIAS copies=%llu kind=%s address=%08x source=%llu version=%llu size=%ux%u live_bytes=%llu",
                (unsigned long long)nebbyAliasCopies,depth?"D24S8-as-RGBA8":"RGBA8",
                texture.PhysicalAddress,(unsigned long long)source.Id,(unsigned long long)source.Version,alias.width,alias.height,
                (unsigned long long)nebbyAliasBytes);
    }
    handle=dkMakeTextureHandle(alias.slot,resources.SamplerSlot(MakePicaSamplerKey(texture,1)));
    if(depth && nebbyPreviewFrame==device.Frame())nebbyPreviewStencil=handle;
    return true;
}
void NebbyDrawStagePreviews(Device& device,ShaderStore& shaders) {
    if(!NebbyStagePreviewsEnabled() || nebbyPreviewFrame!=device.Frame() ||
       !nebbyPreviewScene || !nebbyPreviewStencil)return;
    const auto* vert=shaders.Embedded(0x4e42414c49565331ULL,Nebby::SwitchPica::depth_alias_vert);
    const auto* frag=shaders.Embedded(0x4e42505245565331ULL,Nebby::SwitchPica::stage_preview_frag);
    if(!vert || !frag)return;
    DkCmdBuf cmd=device.Cmd();
    dkCmdBufBarrier(cmd,DkBarrier_Full,DkInvalidateFlags_Image|DkInvalidateFlags_Shader|DkInvalidateFlags_Descriptors);
    const DkShader* program[]={vert,frag};
    dkCmdBufBindShaders(cmd,DkStageFlag_Vertex|DkStageFlag_Fragment,program,2);
    const uint32_t width=device.Width()/3,height=device.Height()/3;
    const DkViewportSwizzle swizzle={DkSwizzle_PositiveX,DkSwizzle_PositiveY,DkSwizzle_PositiveZ,DkSwizzle_PositiveW};
    dkCmdBufSetViewportSwizzles(cmd,0,&swizzle,1);
    for(unsigned i=0;i<2;++i) {
        const uint32_t x=i?device.Width()-width:0,y=device.Height()-height;
        const auto uniforms=device.Stream(DK_UNIFORM_BUF_ALIGNMENT,DK_UNIFORM_BUF_ALIGNMENT);
        if(!uniforms.Cpu)return;
        const float params[]={float(x),float(y),float(width),float(height),float(i),i?0.f:1.f,i?1.f:0.f,0.f};
        std::memcpy(uniforms.Cpu,params,sizeof(params));
        const DkViewport viewport={float(x),float(y),float(width),float(height),0,1};
        const DkScissor scissor={x,y,width,height};
        dkCmdBufSetViewports(cmd,0,&viewport,1);dkCmdBufSetScissors(cmd,0,&scissor,1);
        dkCmdBufBindUniformBuffer(cmd,DkStage_Fragment,0,uniforms.Gpu,DK_UNIFORM_BUF_ALIGNMENT);
        dkCmdBufBindTexture(cmd,DkStage_Fragment,0,i?nebbyPreviewStencil:nebbyPreviewScene);
        dkCmdBufDraw(cmd,DkPrimitive_Triangles,3,1,0,0);
    }
    if(device.Frame()%120==0)
        Log("MOON_RENDER_STAGE_PREVIEWS frame=%llu red=scene-before-depth-effect green=stencil final=background",
            (unsigned long long)device.Frame());
}
}
void NebbyGpuAliasesShutdown(PicaResources& resources) {
    // Caller has performed its pre-existing reset/shutdown GPU-idle wait.
    for(auto& [key,alias]:nebbyAliases) {
        NebbyQuarantineFree(resources,alias.slot);
        if(alias.memory)NebbyQuarantineDestroy(alias.memory);
    }
    nebbyAliases.clear();nebbyAliasBytes=0;nebbyAliasCopies=0;
    nebbyAliasKindCopies[0]=0;nebbyAliasKindCopies[1]=0;
    nebbyPreviewFrame=~0ULL;nebbyPreviewScene=0;nebbyPreviewStencil=0;
}
}
