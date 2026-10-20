// Moon ABI over the existing native command decoder and PICA OpenGL backend.
#include "oot3d_native_pica_frontend.h"
#include "oot3d_ctr_pica_backend.h"
#include "oot3d_native_pica_submission.h"
#include "oot3d_native_pica_vulkan_plan.h"
#include "oot3d_native_pica_vulkan_bridge.h"
#include "fast/backends/gfx_opengl.h"
#include <android/log.h>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <functional>

namespace {
using Read = bool(*)(void*,uint32_t,uint8_t*,size_t);
struct Sink : Oot3dNativeGame::Oot3dPicaPacketSink {
    Oot3dNativeGame::Oot3dNativePicaSubmissionQueue* queue=nullptr;
    std::function<bool(uint32_t,uint32_t,std::vector<uint32_t>&)> readList;
    bool ReadCommandList(uint32_t address,uint32_t size,std::vector<uint32_t>& words) override { return readList(address,size,words); }
    bool SubmitHardwareRegisterWrite(const Oot3dNativeGame::Oot3dPicaHardwareRegisterWrite&,std::string*) override { return true; }
    bool SubmitDrawPacket(const Oot3dNativeGame::Oot3dPicaDrawPacket& packet,std::string* error) override {
        return queue->SubmitDrawPacket(packet,error);
    }
};
struct Runtime {
    Sink sink;
    void* memory=nullptr;
    Read read=nullptr;
    std::vector<std::vector<uint8_t>> borrowed;
    Oot3dNativeGame::Oot3dNativePicaSubmissionQueue queue;
    Oot3dNativeGame::Oot3dNativePicaFrontend frontend;
    Oot3dSourceRuntime::CtrPicaBackend ctr;
    Oot3dNativeGame::Oot3dPicaVulkanShaderSourceCache shaders;
    Fast::GfxRenderingAPIOGL backend;
    uint64_t draws=0,transfers=0,rejected=0,frames=0;
    Runtime():queue(Oot3dNativeGame::Oot3dPicaPhysicalMemoryView({{0,0,0x80000000u},{0x80000000u,0x80000000u,0x80000000u}},
        [this](uint32_t address,size_t size)->std::span<const uint8_t> {
            if(!read||!size||size>(64u<<20)) return {};
            auto& data=borrowed.emplace_back(size);
            if(!read(memory,address,data.data(),size)){borrowed.pop_back();return {};}
            return data;
        })),frontend(&sink),ctr(frontend) { sink.queue=&queue;frontend.SetDiagnosticHistoryEnabled(false);
        sink.readList=[this](uint32_t address,uint32_t size,std::vector<uint32_t>& words){
            if(!read||!size||size%4||size>(1u<<20))return false;
            words.resize(size/4);return read(memory,address,reinterpret_cast<uint8_t*>(words.data()),size);
        }; }
};
std::unique_ptr<Runtime> runtime;
std::atomic<bool> running{false};
std::atomic<uint32_t> selectedScreen{0};
bool(*present)()=nullptr;
std::string lastError;
void report(const std::string& error) {
    lastError=error;
    __android_log_print(ANDROID_LOG_ERROR,"NebbyK01E","PICA: %s",error.c_str());
}
struct Scope {
    Scope(void* memory,Read read){runtime->memory=memory;runtime->read=read;runtime->borrowed.clear();}
    ~Scope(){runtime->memory=nullptr;runtime->read=nullptr;runtime->borrowed.clear();}
};
uint32_t physical(uint32_t address){return address>=0x1f000000&&address<0x1f600000?address-0x07000000:address;}
}
extern "C" bool moon_gles_attach(int width,int height,bool(*swap)()) {
    try {
        runtime=std::make_unique<Runtime>();
        runtime->backend.SetPicaPresentationExtent(width,height);
        runtime->backend.Init();present=swap;running=true;
        __android_log_print(ANDROID_LOG_INFO,"NebbyK01E","PICA GLES backend ready %dx%d",width,height);
        return true;
    } catch(const std::exception& e){report(e.what());runtime.reset();return false;}
}
extern "C" uint32_t pokemon3ds_host_window_running(){return running?1:0;}
extern "C" uint32_t pokemon3ds_host_shutdown(){running=false;return 1;}
struct HostInput { uint32_t buttons;float x,y;int32_t tx,ty;uint32_t touch,pressed,circle; };
namespace { HostInput input{};std::mutex inputMutex; }
extern "C" void moon_gles_input(uint32_t buttons,float x,float y) {
    std::lock_guard lock(inputMutex);
    input.pressed|=buttons&~input.buttons;input.buttons=buttons;input.x=x;input.y=y;
}
extern "C" void moon_single_screen_input(HostInput* out){
    std::lock_guard lock(inputMutex);if(out)*out=input;
}
extern "C" uint64_t moon_single_screen_press_edges(){
    std::lock_guard lock(inputMutex);
    const uint64_t edges=uint64_t{input.pressed}|(uint64_t{input.circle}<<32);
    input.pressed=0;input.circle=0;return edges;
}
extern "C" const char* moon_triaevum_bridge_error(){return lastError.c_str();}
extern "C" uint64_t moon_triaevum_resolved_draws(){return runtime?runtime->draws:0;}
extern "C" uint64_t moon_triaevum_rejected_draws(){return runtime?runtime->rejected:0;}
extern "C" uint64_t moon_triaevum_frames_presented(){return runtime?runtime->frames:0;}
extern "C" uint64_t moon_triaevum_submit_pica(uint32_t address,const uint8_t* bytes,uint32_t size,void* memory,Read read) {
    if(!runtime||!bytes||!size||size%4||size>(1u<<20))return UINT64_MAX;
    try {
        Scope scope(memory,read);
        std::vector<uint32_t> words(size/4);std::memcpy(words.data(),bytes,size);
        Oot3dSourceRuntime::CtrGspCommand command{};command.Control=1;
        command.Parameters[0]=address;command.Parameters[1]=size;
        if(!runtime->ctr.SubmitCommand(command,words))return UINT64_MAX;
        auto pending=runtime->queue.TakePendingDraws();
        for(const auto& draw:pending) {
            Oot3dNativeGame::Oot3dPicaVulkanDrawPlan plan;
            std::string error;
            const bool planned=Oot3dNativeGame::BuildOot3dPicaVulkanDrawPlan(draw,plan,&error,&runtime->shaders);
            if(runtime->draws<8&&planned)
                __android_log_print(ANDROID_LOG_INFO,"NebbyK01E","MOON_TARGET address=%08x depth=%08x size=%ux%u",plan.State.Framebuffer.ColorPhysicalAddress,plan.State.Framebuffer.DepthPhysicalAddress,plan.State.Framebuffer.Width,plan.State.Framebuffer.Height);
            if(!planned||!Oot3dNativeGame::SubmitOot3dPicaVulkanDrawPlan(runtime->backend,plan,&error)) {
                ++runtime->rejected;report(error);return UINT64_MAX;
            }
            ++runtime->draws;
            if(runtime->draws<=512) {
                const auto glError=glGetError();
                if(runtime->draws<=8||glError!=GL_NO_ERROR)__android_log_print(ANDROID_LOG_INFO,"NebbyK01E","MOON_DRAW accepted=%llu gl_error=0x%x",runtime->draws,glError);
                if(glError!=GL_NO_ERROR){++runtime->rejected;report("GL error after genuine PICA draw");return UINT64_MAX;}
            }
        }
        return pending.size();
    } catch(const std::exception& e){report(e.what());return UINT64_MAX;}
}
extern "C" bool moon_triaevum_display_transfer(uint32_t input,uint32_t output,uint32_t inputSize,uint32_t outputSize,uint32_t flags,void* memory,Read read) {
    if(!runtime)return false;
    try {
        Scope scope(memory,read);
        Fast::Renderer3ds::PicaDisplayTransferView transfer{};
        transfer.CompletionId=++runtime->transfers;transfer.AfterDrawSubmissionId=runtime->draws;
        transfer.InputPhysicalAddress=physical(input);transfer.OutputPhysicalAddress=physical(output);
        transfer.InputWidth=inputSize&0xffff;transfer.InputHeight=inputSize>>16;
        transfer.OutputWidth=outputSize&0xffff;transfer.OutputHeight=outputSize>>16;
        transfer.Flags=flags;
        transfer.Present=transfer.OutputWidth==240&&transfer.OutputHeight==(selectedScreen.load()?320u:400u);
        if(runtime->transfers<12)
            __android_log_print(ANDROID_LOG_INFO,"NebbyK01E","MOON_TRANSFER src=%08x dst=%08x in=%08x out=%08x flags=%08x",transfer.InputPhysicalAddress,transfer.OutputPhysicalAddress,inputSize,outputSize,flags);
        std::string error;
        if(!runtime->backend.SubmitPicaDisplayTransfer(transfer,&error)){report(error);return false;}
        if(transfer.Present&&present) {
            if(!present())return false;
            ++runtime->frames;
            if(runtime->transfers<10||runtime->transfers%300==0)
                __android_log_print(ANDROID_LOG_INFO,"NebbyK01E","MOON_PRESENT transfers=%llu draws=%llu rejected=%llu",runtime->transfers,runtime->draws,runtime->rejected);
        }
        return true;
    } catch(const std::exception& e){report(e.what());return false;}
}
extern "C" void moon_triaevum_memory_fill(uint32_t start,uint32_t end,uint32_t value,uint32_t width) {
    if(!runtime)return;
    Fast::Renderer3ds::PicaMemoryFillView fill{};
    fill.StartPhysicalAddress=physical(start);fill.EndPhysicalAddress=physical(end);
    fill.Value=value;fill.Control=1 | (width==3?0x100:width==2?0:0x200);
    std::string error;if(!runtime->backend.SubmitPicaMemoryFill(fill,&error))report(error);
}

extern "C" void moon_gles_detach(){running=false;runtime.reset();}

extern "C" uint32_t moon_gles_draws(){return runtime?static_cast<uint32_t>(runtime->draws):0;}
extern "C" uint32_t moon_gles_frames(){return runtime?static_cast<uint32_t>(runtime->frames):0;}

extern "C" uint32_t moon_gles_toggle_screen(){return selectedScreen.fetch_xor(1)^1;}
