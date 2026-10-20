#include "oot3d_native_pica_frontend.h"
#include "oot3d_ctr_pica_backend.h"
#include "oot3d_native_pica_submission.h"
#include "oot3d_native_pica_vulkan_plan.h"
#include "oot3d_native_pica_vulkan_bridge.h"
#include "fast/renderer3ds/pica_render_backend.h"
#include "fast/backends/gfx_sdl.h"
#include "fast/backends/gfx_vulkan.h"
#include "fast/oot3d/graphics_settings_runtime.h"
#include "moon_single_screen.h"
#include "moon_battle_root_draw.h"
#include "moon_battle_command_cards.h"
#include "moon_battle_adapter.h"
#include "moon_detached_screens.h"
#include "moon_host_text.h"
#include "ship/Context.h"
#include "oot3d/renderer/azahar_texture_pack.h"

#include <cstdint>
#include <cstring>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>
#include <memory>
#include <optional>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <unordered_set>
#include <chrono>
#include <array>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#include <fstream>

namespace {
std::filesystem::path RendererModulePath(const void* address){
#ifdef _WIN32
    HMODULE module=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(address),&module))return {};
    std::vector<wchar_t> name(32768);
    const DWORD length=GetModuleFileNameW(module,name.data(),static_cast<DWORD>(name.size()));
    if(!length||length>=name.size())return {};
    return std::filesystem::path(std::wstring(name.data(),length));
#else
    Dl_info info{};
    return dladdr(address,&info)&&info.dli_fname?std::filesystem::path(info.dli_fname):std::filesystem::path{};
#endif
}
struct PerfSpan {
    using Clock=std::chrono::steady_clock;
    static inline const bool enabled=std::getenv("NEBBY_PROFILE_RUNTIME")!=nullptr;
    static inline std::array<double,4> milliseconds{};
    static inline auto since=Clock::now();
    unsigned phase;Clock::time_point start;
    explicit PerfSpan(unsigned p):phase(p),start(enabled?Clock::now():Clock::time_point{}){}
    ~PerfSpan(){if(!enabled)return;auto now=Clock::now();milliseconds[phase]+=std::chrono::duration<double,std::milli>(now-start).count();
        if(now-since>std::chrono::seconds(2)){
            std::fprintf(stderr,"MOON_GPU_PERF resolve_ms=%.1f plan_ms=%.1f submit_ms=%.1f transfer_ms=%.1f\n",milliseconds[0],milliseconds[1],milliseconds[2],milliseconds[3]);
            milliseconds={};since=now;
        }
    }
};
struct MoonSink final : Oot3dNativeGame::Oot3dPicaPacketSink {
    bool ReadCommandList(uint32_t address, uint32_t size, std::vector<uint32_t>& words) override;
    uint64_t draws = 0;
    uint64_t rejected = 0;
    Oot3dNativeGame::Oot3dNativePicaSubmissionQueue* queue = nullptr;
    bool SubmitHardwareRegisterWrite(
        const Oot3dNativeGame::Oot3dPicaHardwareRegisterWrite&,
        std::string*) override { return true; }
    bool SubmitDrawPacket(const Oot3dNativeGame::Oot3dPicaDrawPacket& packet,
                          std::string*) override {
        ++draws;
        std::string error;
        if (queue != nullptr && !queue->SubmitDrawPacket(packet, &error))
            ++rejected;
        return true;
    }
};
using GuestRead = bool (*)(void*, uint32_t, uint8_t*, size_t);
struct MoonRuntime {
    MoonSink sink;
    void* memoryContext = nullptr;
    GuestRead guestRead = nullptr;
    std::vector<std::vector<uint8_t>> borrowedReads;
    Oot3dNativeGame::Oot3dNativePicaSubmissionQueue queue;
    Oot3dNativeGame::Oot3dNativePicaFrontend frontend;
    Oot3dSourceRuntime::CtrPicaBackend ctrBackend;
    uint64_t resolvedDraws = 0;
    uint64_t plannedDraws = 0;
    uint64_t rejectedPlans = 0;
    uint64_t picaViews = 0;
    uint64_t vertexBuffers = 0;
    uint64_t indexBuffers = 0;
    uint64_t textures = 0;
    Oot3dNativeGame::Oot3dPicaVulkanShaderSourceCache shaderCache;
    std::unique_ptr<Fast::GfxWindowBackendSDL2> nativeWindow;
    std::unique_ptr<Fast::GfxRenderingAPIVulkan> nativeBackend;
    MoonDetachedScreens detachedScreens;
    uint32_t detachedBottomAddress=0,detachedBottomFlags=0;
    bool backendReady = false;
    std::vector<Fast::GfxNativePicaRenderTargetColorSnapshot> savedColorTargets;
    std::vector<Fast::GfxNativePicaTextureCacheEntrySnapshot> savedTextures;
    Fast::GfxNativePicaPresentationStateSnapshot savedPresentation;
    bool vramSaved = false;
    bool frameStarted = false;
    bool framePresented = false;
    float sceneProjectionAspect=0.f;
    std::optional<Fast::Renderer3ds::PicaDisplayTransferView> pendingTopScanout;
    std::optional<Fast::Renderer3ds::PicaDisplayTransferView> pendingBottomScanout;
    uint64_t submitAttempts = 0;
    uint64_t submitSuccess = 0;
    uint64_t submitRejected = 0;
    std::string lastBridgeError;
    std::atomic<uint64_t> bridgeErrors{0};
    uint64_t transferCount = 0;
    uint64_t framesStarted = 0;
    uint64_t framesCompleted = 0;
    uint64_t framesPresented = 0;
    std::vector<Fast::Renderer3ds::PicaMemoryFillView> pendingFills;
    std::unordered_set<uint64_t> dumpedPrograms;
    ImGuiContext* battleOverlayContext = nullptr;
    ImFont* battleFont=nullptr;
    std::vector<char> battleFontBytes;
    MoonBattleRoot::CommandMap battleCommandMap;
    int battleSelected = -1;
    bool battleRootActive = false;
    BattleHUD::MoonPageObservation battlePage;

    void DrawBattleRoot() {
        if(!MoonSingleScreen::NativeBattlePass||!MoonSingleScreen::CompactCommandsReady())return;
        if (!battleRootActive || !battleCommandMap.Verified() ||
            (!MoonSingleScreen::NativeBattlePass&&!MoonSingleScreen::Enabled()) || MoonSingleScreen::DebugDual ||
            MoonSingleScreen::ManualPanel) return;
        const auto previous = ImGui::GetCurrentContext();
        if (!battleOverlayContext) {
            battleOverlayContext = ImGui::CreateContext();
            ImGui::SetCurrentContext(battleOverlayContext);
            ImGui::GetIO().IniFilename = nullptr;
            ImGui::GetIO().LogFilename = nullptr;
            // Bundle-owned font, found relative to this renderer library;
            // no developer home paths or game assets are required.
            const auto library=RendererModulePath(this);
            if(!library.empty()){
                for(auto folder=library.parent_path();!folder.empty();){
                    const auto font=folder/"assets/fonts/DejaVuSans-Bold.ttf";
                    if(std::filesystem::is_regular_file(font)){
                        // std::ifstream(path) handles Windows Unicode names;
                        // ImGui's narrow fopen path does not. Retain backing
                        // until the renderer's ImGui context is destroyed.
                        std::ifstream file(font,std::ios::binary|std::ios::ate);
                        const auto size=file.tellg();
                        if(size>0&&size<(16<<20)){
                            battleFontBytes.resize(static_cast<size_t>(size));file.seekg(0);
                            file.read(battleFontBytes.data(),static_cast<std::streamsize>(size));
                            if(file){ImFontConfig config;config.FontDataOwnedByAtlas=false;
                                battleFont=ImGui::GetIO().Fonts->AddFontFromMemoryTTF(battleFontBytes.data(),int(size),32.f,&config);}
                        }
                        break;
                    }
                    const auto parent=folder.parent_path();if(parent==folder)break;folder=parent;
                }
            }
            if(!battleFont){ImFontConfig config;config.SizePixels=28.f;battleFont=ImGui::GetIO().Fonts->AddFontDefault(&config);}
        }
        ImGui::SetCurrentContext(battleOverlayContext);
        if (!nativeBackend->InitImGuiBackend()) {
            ImGui::SetCurrentContext(previous);
            return;
        }
        auto& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(float(MoonSingleScreen::WindowWidth.load()),
                               float(MoonSingleScreen::WindowHeight.load()));
        io.DeltaTime = 1.f / 60.f;
        nativeBackend->NewImGuiFrame();
        ImGui::NewFrame();
        const auto top=Fast::Renderer3ds::FitScreenSurface(uint32_t(io.DisplaySize.x),uint32_t(io.DisplaySize.y),400,240,{});
        const int hover=battle_command_hit((MoonSingleScreen::MouseX-top.X)/top.Width,(MoonSingleScreen::MouseY-top.Y)/top.Height);
        std::array<std::string,4> labels;
        switch(MoonSingleScreen::BattleUiLanguage()){
            case 5:labels={"Kampf","Pokémon","Beutel","Flucht"};break;
            case 3:labels={"Attaque","Pokémon","Sac","Fuite"};break;
            case 4:labels={"Lotta","Pokémon","Borsa","Fuga"};break;
            case 7:labels={"Luchar","Pokémon","Bolsa","Huir"};break;
            default:labels={"Fight","Pokémon","Bag","Run"};break;
        }
        MoonCommandCards::Draw(*ImGui::GetForegroundDrawList(),battleFont,top.X,top.Y,top.Width,top.Height,labels,battleSelected,hover);
        ImGui::Render();
        nativeBackend->RenderImGuiDrawData(ImGui::GetDrawData());
        ImGui::SetCurrentContext(previous);
    }

    MoonRuntime()
        : queue(Oot3dNativeGame::Oot3dPicaPhysicalMemoryView(
              {{0, 0, uint64_t{1} << 32}},
              [this](uint32_t address, size_t size) -> std::span<const uint8_t> {
                  if (!guestRead || size == 0 || size > (64U << 20)) return {};
                  auto& bytes = borrowedReads.emplace_back(size);
                  if (!guestRead(memoryContext, address, bytes.data(), size)) {
                      borrowedReads.pop_back();
                      return {};
                  }
                  return bytes;
              })),
          frontend(&sink), ctrBackend(frontend) {
        sink.queue = &queue;
        // Production rendering consumes packets synchronously. Retaining every
        // register write and full shader/uniform snapshot grows to gigabytes.
        frontend.SetDiagnosticHistoryEnabled(false);
    }

    bool EnsureBackend() {
        if (backendReady) return true;
        const char* mode = std::getenv("POKEMOON_RENDERER");
        if (mode == nullptr || std::string(mode) != "triaevum") return false;
        Ship::Context::CreateUninitializedInstance("MoonTriAevum", "moontriaevum", "moontriaevum.json");
        nativeWindow = std::make_unique<Fast::GfxWindowBackendSDL2>();
        auto dimension=[](const char* name,int fallback,int minimum,int maximum){
            const char* value=std::getenv(name);if(!value)return fallback;
            char* end=nullptr;const long parsed=std::strtol(value,&end,10);
            return end!=value&&*end=='\0'&&parsed>=minimum&&parsed<=maximum?int(parsed):fallback;
        };
        int width=dimension("POKEMOON_WINDOW_WIDTH",400,320,3840);
        int height=dimension("POKEMOON_WINDOW_HEIGHT",480,240,2160);
#ifdef __ANDROID__
        SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE,"0");
        SDL_InitSubSystem(SDL_INIT_VIDEO);
        SDL_DisplayMode surfaceMode{};
        if(SDL_GetCurrentDisplayMode(0,&surfaceMode)==0){width=surfaceMode.w;height=surfaceMode.h;}
#endif
        // The production renderer owns a presentation-settings transaction;
        // seed it too, otherwise its first frame restores 1280x720 over SDL.
        if(std::getenv("POKEMOON_WINDOW_WIDTH")||std::getenv("POKEMOON_WINDOW_HEIGHT")
#ifdef __ANDROID__
           || true
#endif
        ){
            auto& settingsRuntime=Fast::Oot3d::GraphicsSettingsRuntime::Instance();
            auto settings=settingsRuntime.Snapshot();
            settings.OutputWidth=width;settings.OutputHeight=height;
            const auto result=settingsRuntime.Apply(settings,false);
            if(!result.Accepted())throw std::runtime_error("Native window resolution rejected");
        }
        const auto windowTitle=MoonHost::WindowTitle();
        nativeWindow->Init(windowTitle.c_str(), "Vulkan", false,width,height,50,50);
        SDL_SetWindowTitle(static_cast<SDL_Window*>(nativeWindow->GetNativeWindow()),windowTitle.c_str());
        MoonSingleScreen::Attach(static_cast<SDL_Window*>(nativeWindow->GetNativeWindow()));
        detachedScreens.Open();
        nativeBackend = std::make_unique<Fast::GfxRenderingAPIVulkan>(nativeWindow.get());
        nativeBackend->Init();
        nativeBackend->SetPicaPhysicalMemoryAccess(
            [this](uint32_t address, std::span<uint8_t> output) {
                return guestRead && guestRead(memoryContext, address, output.data(), output.size());
            }, {});
        backendReady = true;
        std::fprintf(stderr, "FIRST_TRIAEVUM_BACKEND_CREATED\n");
        return true;
    }
};
MoonRuntime runtime;
std::mutex mutex;
extern "C" uint32_t moon_native_battle_enabled() noexcept {
    if(MoonSingleScreen::Detached()||
        (MoonSingleScreen::Enabled()&&(MoonSingleScreen::DebugDual||MoonSingleScreen::ManualPanel)))return 0;
    return 1u|(MoonSingleScreen::CompactCommandsReady()?2u:0u)|(MoonSingleScreen::CompactCommands()?4u:0u);
}
extern "C" void moon_native_battle_route(uint32_t active) noexcept {
    MoonSingleScreen::NativeBattlePass=active!=0&&moon_native_battle_enabled();
    if(!active)for(auto&touch:MoonSingleScreen::NativeCommandTouches)touch=0;
}
extern "C" float moon_triaevum_wanted_scene_aspect() noexcept {
    return MoonSingleScreen::WantedSceneAspect();
}
extern "C" void moon_triaevum_observe_scene_projection(float aspect) noexcept {
    if(!std::isfinite(aspect)||aspect<=0.f) return;
    // Native aspect must use the exact legacy scanout dimensions, avoiding
    // floating-point fitting changes when the widescreen policy is disabled.
    try{std::lock_guard guard(mutex);runtime.sceneProjectionAspect=
        std::abs(aspect-5.f/3.f)<1.e-5f?0.f:aspect;}catch(...){}
}
extern "C" uint32_t pokemon3ds_host_window_running() noexcept {
    try {
        std::lock_guard guard(mutex);
        // Guest menus can wait for input without submitting another GPU frame.
        // Keep platform events independent of draw/transfer activity; otherwise
        // key presses and quit remain queued forever on an unchanged screen.
        if(runtime.nativeWindow)runtime.nativeWindow->HandleEvents();
        return !runtime.nativeWindow || runtime.nativeWindow->IsRunning();
    } catch (...) {
        std::fprintf(stderr,"NATIVE_HOST_EVENT_PUMP_FAILED\n");return 0;
    }
}
// Applets preserve real GPU-resident targets/textures, not a reference frame.
static void FinishFrameForVramSnapshot() {
    if (!runtime.frameStarted) return;
    runtime.nativeBackend->EndFrame();
    runtime.nativeBackend->FinishRender();
    ++runtime.framesCompleted;
    if (runtime.framePresented) ++runtime.framesPresented;
    runtime.frameStarted = false;
    runtime.framePresented = false;
}
extern "C" bool pokemon3ds_pica_save_vram() noexcept {
    try {
        std::lock_guard guard(mutex);
        if (!runtime.backendReady || !runtime.nativeBackend) return false;
        FinishFrameForVramSnapshot();
        std::string error;
        std::vector<Fast::GfxNativePicaRenderTargetColorSnapshot> colors;
        std::vector<Fast::GfxNativePicaTextureCacheEntrySnapshot> textures;
        Fast::GfxNativePicaPresentationStateSnapshot presentation;
        if (!runtime.nativeBackend->CapturePicaColorTargets(colors, &error) ||
            !runtime.nativeBackend->CapturePicaTextureCache(textures, &error) ||
            !runtime.nativeBackend->CapturePicaPresentationState(presentation, &error)) {
            std::fprintf(stderr, "NATIVE_VRAM_CAPTURE_REJECTED %s\n", error.c_str());
            return false;
        }
        runtime.savedColorTargets = std::move(colors);
        runtime.savedTextures = std::move(textures);
        runtime.savedPresentation = std::move(presentation);
        runtime.vramSaved = true;
        std::fprintf(stderr, "NATIVE_VRAM_CAPTURE targets=%zu textures=%zu\n",
            runtime.savedColorTargets.size(), runtime.savedTextures.size());
        return true;
    } catch (...) { return false; }
}
extern "C" bool pokemon3ds_pica_restore_vram() noexcept {
    try {
        std::lock_guard guard(mutex);
        if (!runtime.vramSaved) return true;
        if (!runtime.backendReady || !runtime.nativeBackend) return false;
        FinishFrameForVramSnapshot();
        std::string error;
        if (!runtime.nativeBackend->ResetPicaState(&error) ||
            !runtime.nativeBackend->RestorePicaColorTargets(runtime.savedColorTargets, &error) ||
            !runtime.nativeBackend->RestorePicaTextureCache(runtime.savedTextures, &error) ||
            !runtime.nativeBackend->RestorePicaPresentationState(runtime.savedPresentation, &error)) {
            std::fprintf(stderr, "NATIVE_VRAM_RESTORE_REJECTED %s\n", error.c_str());
            return false;
        }
        std::fprintf(stderr, "NATIVE_VRAM_RESTORE complete\n");
        return true;
    } catch (...) { return false; }
}
// Host-owned teardown runs before cross-library static logger destruction.
extern "C" uint32_t pokemon3ds_host_shutdown() noexcept {
    try {
        std::lock_guard guard(mutex);
        runtime.detachedScreens.Close();
        runtime.nativeBackend.reset();
        // The shared texture-pack singleton starts a worker even in canonical
        // mode. Join before FreeLibrary: worker exit itself needs loader lock.
        Oot3d::Renderer::AzaharTexturePackRuntime::Instance().Shutdown();
        if (runtime.nativeWindow) {
            SDL_DelEventWatch(MoonSingleScreen::Event, nullptr);
            SDL_DestroyWindow(static_cast<SDL_Window*>(runtime.nativeWindow->GetNativeWindow()));
            runtime.nativeWindow.reset();
        }
        runtime.memoryContext = nullptr;
        runtime.guestRead = nullptr;
        runtime.backendReady = false;
        runtime.frameStarted = false;
        runtime.framePresented = false;
        std::fprintf(stderr, "NATIVE_HOST_RENDERER_SHUTDOWN=complete\n");
        return 1;
    } catch (...) {
        std::fprintf(stderr, "NATIVE_HOST_RENDERER_SHUTDOWN=failed\n");
        return 0;
    }
}
// Semantic snapshots only; caller must runtime-verify the mapping and root
// lifecycle before enabling. No numeric command ordering is assumed here.
extern "C" void moon_battle_root_state(uint32_t active,int selected,
                                       int fight,int bag,int pokemon,int run) noexcept {
    std::lock_guard<std::mutex> lock(mutex);
    runtime.battleCommandMap.ids={fight,bag,pokemon,run};
    runtime.battleSelected=selected;
    runtime.battleRootActive=active&&runtime.battleCommandMap.Verified();
    if(!runtime.battleRootActive)MoonSingleScreen::BattleClick=-1;
    for(unsigned i=0;i<4;i++)MoonSingleScreen::BattleCommands[i]=runtime.battleCommandMap.ids[i];
    MoonSingleScreen::BattleRootActive=runtime.battleRootActive;
}
// Guest-thread adapter consumes a native command request once. This does not
// itself dispatch a guest function from the renderer/event-loop thread.
extern "C" int moon_battle_root_click() noexcept {
    return MoonSingleScreen::BattleClick.exchange(-1);
}
extern "C" void moon_battle_page_observed(uint32_t packed) noexcept {
    std::lock_guard<std::mutex> lock(mutex);
    MoonSingleScreen::NativeBattlePage=packed&255;
    runtime.battlePage.Observe(packed);
    if((packed&255)==1){
        // IDs verified from the native command Parts; selection is retail's.
        runtime.battleCommandMap.ids={0,2,1,3};
        const uint32_t selection=packed>>8;
        runtime.battleSelected=selection<4?int(selection):-1;
        runtime.battleRootActive=true;
    }
    // Do not leave a stale root interactive when the real game enters a
    // move/party/target page or unloads Battle.cro.
    if(runtime.battlePage.State().page!=BattleHUD::Page::Commands){
        runtime.battleRootActive=false;
        MoonSingleScreen::BattleRootActive=false;
        MoonSingleScreen::BattleClick=-1;
    }
}
extern "C" void moon_battle_touch_observed(uint32_t packed) noexcept {
    std::lock_guard<std::mutex> lock(mutex);
    runtime.battlePage.ObserveTouch(packed);
    static uint16_t seen[5]={};
    const unsigned role=packed&15,id=(packed>>4)&15;
    if(role==1&&id<4)MoonSingleScreen::NativeCommandTouches[id]=packed;
    if(role>=1&&role<=5&&(packed&(1u<<25))&&!(seen[role-1]&(1u<<id))){
        seen[role-1]|=uint16_t(1u<<id);
        std::fprintf(stderr,"MOON_BATTLE_NATIVE_TOUCH role=%u id=%u x=%u y=%u\n",
            role,id,(packed>>8)&511,(packed>>17)&255);
    }
}
extern "C" void moon_single_screen_context(uint32_t context) noexcept {
    if(MoonSingleScreen::Enabled()&&(context==1||context==2)) {
        if(MoonSingleScreen::Context.exchange(context)!=context)
            std::fprintf(stderr,"MOON_HUD_POLICY=%s\n",context==1?"scene":"modal-menu");
    }
}
extern "C" void moon_single_screen_command(uint32_t command) noexcept {
    if(!MoonSingleScreen::Enabled())return;
    if(command==9)MoonSingleScreen::DebugDual=!MoonSingleScreen::DebugDual.load();
    if(command==10)MoonSingleScreen::ManualPanel=!MoonSingleScreen::ManualPanel.load();
}
extern "C" void moon_single_screen_input(MoonSingleScreen::HostInput* input) noexcept {
    if(input)*input=MoonSingleScreen::Input();
}
// Optional additive ABI: the original 24-byte input snapshot stays unchanged.
extern "C" uint64_t moon_single_screen_press_edges() noexcept {
    return MoonSingleScreen::SamplePressEdges.load();
}
extern "C" uint32_t moon_single_screen_layout_enabled() noexcept {
    return MoonSingleScreen::Enabled() && !MoonSingleScreen::DebugDual.load() &&
        !MoonSingleScreen::ManualPanel.load();
}
bool MoonSink::ReadCommandList(uint32_t address, uint32_t size, std::vector<uint32_t>& words) {
    if (!runtime.guestRead || size > (1U << 20) || size % 4) return false;
    words.resize(size / 4);
    return runtime.guestRead(runtime.memoryContext, address, reinterpret_cast<uint8_t*>(words.data()), size);
}
// Callback context belongs to the Rust caller's stack, not the renderer.
// Invalidate it on every return, including exception paths.
struct GuestMemoryScope {
    GuestMemoryScope(void* context, GuestRead read) {
        runtime.memoryContext = context;
        runtime.guestRead = read;
    }
    ~GuestMemoryScope() {
        runtime.memoryContext = nullptr;
        runtime.guestRead = nullptr;
    }
};
} // namespace

extern "C" uint64_t moon_triaevum_submit_pica(
    uint32_t paddr, const uint8_t* bytes, uint32_t size,
    void* memoryContext, GuestRead guestRead) noexcept {
    if (bytes == nullptr || size == 0 || size % 4 != 0 || size > 1024 * 1024)
        return UINT64_MAX;
    try {
        std::lock_guard guard(mutex);
        GuestMemoryScope memoryScope(memoryContext, guestRead);
        runtime.borrowedReads.clear();
        std::vector<uint32_t> words(size / 4);
        std::memcpy(words.data(), bytes, size);
        Oot3dNativeGame::Oot3dGspCommandPacket command{};
        command.Control = 1;
        command.Parameters[0] = paddr;
        command.Parameters[1] = size;
        std::string error;
        Oot3dSourceRuntime::CtrGspCommand ctrCommand{command.Control, command.Parameters};
        {PerfSpan sample(0);
            if (!runtime.ctrBackend.SubmitCommand(ctrCommand, words)) return UINT64_MAX;
        }
        auto resolved = runtime.queue.TakePendingDraws();
        runtime.resolvedDraws += resolved.size();
        for (const auto& submission : resolved) {
            Oot3dNativeGame::Oot3dPicaVulkanDrawPlan plan;
            const bool planned=[&](){PerfSpan sample(1);return Oot3dNativeGame::BuildOot3dPicaVulkanDrawPlan(
                    submission, plan, &error, &runtime.shaderCache);}();
            if (!planned) {
                ++runtime.rejectedPlans;
                continue;
            }
            ++runtime.plannedDraws;
            if (const char* dump = std::getenv("POKEMOON_TRIAEVUM_SHADER_DUMP")) {
                if (runtime.dumpedPrograms.size() < 128 &&
                    runtime.dumpedPrograms.insert(plan.FragmentShader.StateKey).second) {
                    std::filesystem::create_directories(dump);
                    const auto base = std::string(dump) + "/draw-" + std::to_string(plan.SubmissionId);
                    const auto write = [&](const char* suffix, const void* data, size_t size) {
                        if (auto* file = std::fopen((base + suffix).c_str(), "wb")) {
                            std::fwrite(data, 1, size, file);
                            std::fclose(file);
                        }
                    };
                    const auto vertex = plan.ResolvedVertexShaderSource();
                    const auto fragment = plan.ResolvedFragmentShaderSource();
                    write(".vert", vertex.data(), vertex.size());
                    write(".frag", fragment.data(), fragment.size());
                    write(".regs", submission.Packet.Registers.data(), sizeof(submission.Packet.Registers));
                    write(".fragment-uniforms", &plan.FragmentShader.Uniforms, sizeof(plan.FragmentShader.Uniforms));
                    write(".vertex-uniforms", &plan.VertexShader.Uniforms, sizeof(plan.VertexShader.Uniforms));
                    for (const auto& texture : plan.Textures) {
                        const auto bytes = texture.ResolvedNativeBytes();
                        if (bytes.size() > (8U << 20)) continue;
                        const auto suffix = ".texture-" + std::to_string(texture.Slot);
                        write(suffix.c_str(), bytes.data(), bytes.size());
                        const auto stateSuffix = suffix + ".state";
                        write(stateSuffix.c_str(), &texture.State, sizeof(texture.State));
                    }
                }
            }
            runtime.vertexBuffers += plan.VertexBindings.size();
            runtime.indexBuffers += plan.Indexed && !plan.ResolvedIndexBytes().empty();
            runtime.textures += plan.Textures.size();
            std::vector<Fast::Renderer3ds::PicaVertexBindingView> bindings;
            std::vector<Fast::Renderer3ds::PicaVertexAttributeView> attributes;
            std::vector<Fast::Renderer3ds::PicaTextureView> textures;
            for (const auto& source : plan.VertexBindings)
                bindings.push_back({source.Binding, source.ByteStride,
                    source.InputRate == Oot3dNativeGame::Oot3dPicaVertexInputRate::PerInstance,
                    source.ResolvedBytes()});
            for (const auto& source : plan.VertexAttributes)
                attributes.push_back({source.Location, source.Binding,
                    static_cast<Fast::Renderer3ds::PicaVertexFormat>(source.Format),
                    source.ComponentCount, source.ByteOffset});
            for (const auto& source : plan.Textures) {
                const auto& texture = source.State;
                Fast::Renderer3ds::PicaTextureView view{};
                view.Slot = source.Slot;
                view.Width = texture.Width;
                view.Height = texture.Height;
                view.NativeFormat = texture.Format;
                view.NativeType = texture.Type;
                view.NativeWrapS = texture.WrapS;
                view.NativeWrapT = texture.WrapT;
                view.BorderRGBA = texture.BorderRGBA;
                view.MinLinear = texture.MinLinear;
                view.MagLinear = texture.MagLinear;
                view.MipLinear = texture.MipLinear;
                view.LodBiasRaw = texture.LodBiasRaw;
                view.MinMipLevel = texture.MinMipLevel;
                view.MaxMipLevel = texture.MaxMipLevel;
                view.PhysicalAddress = texture.PhysicalAddress;
                view.NativeBytes = source.ResolvedNativeBytes();
                textures.push_back(view);
            }
            Fast::Renderer3ds::PicaDrawView view{};
            view.CommandListAddress = plan.CommandListAddress;
            view.CommandListOffsetWords = plan.CommandListOffsetWords;
            view.VertexShaderSource = plan.ResolvedVertexShaderSource();
            view.FragmentShaderSource = plan.ResolvedFragmentShaderSource();
            view.VertexBindings = bindings;
            view.VertexAttributes = attributes;
            view.Textures = textures;
            view.IndexBytes = plan.ResolvedIndexBytes();
            view.Indexed = plan.Indexed;
            view.IndicesAre16Bit = plan.IndicesAre16Bit;
            view.BaseVertex = plan.BaseVertex;
            view.VertexCount = plan.VertexCount;
            view.FramebufferWidth = plan.State.Framebuffer.Width;
            view.FramebufferHeight = plan.State.Framebuffer.Height;
            // Bounded diagnostic: prove where native UI draws actually land.
            // A routed source queue/pass is not proof of render-target pixels.
            static unsigned uiTargetTraceCount=0;
            if(std::getenv("MOON_SINGLE_SCREEN_TRACE")&&
               MoonSingleScreen::Current()==MoonSingleScreen::NativePage&&
               uiTargetTraceCount++<192)
                std::fprintf(stderr,"MOON_UI_PICA_TARGET draw=%llu frame=%llu color=%08x size=%ux%u vertices=%u\n",
                    (unsigned long long)plan.SubmissionId,(unsigned long long)runtime.framesStarted,
                    plan.State.Framebuffer.ColorPhysicalAddress,plan.State.Framebuffer.Width,
                    plan.State.Framebuffer.Height,plan.VertexCount);
            view.FramebufferColorPhysicalAddress = plan.State.Framebuffer.ColorPhysicalAddress;
            view.FramebufferDepthPhysicalAddress = plan.State.Framebuffer.DepthPhysicalAddress;
            view.FramebufferColorFormat = plan.State.Framebuffer.ColorFormat;
            view.FramebufferDepthFormat = plan.State.Framebuffer.DepthFormat;
            if (!view.VertexShaderSource.empty() && !view.FragmentShaderSource.empty() &&
                !view.VertexBindings.empty() && !view.VertexAttributes.empty() &&
                view.VertexCount != 0) ++runtime.picaViews;
            if (runtime.EnsureBackend()) {
                ++runtime.submitAttempts;
                if (runtime.submitAttempts <= 4) std::fprintf(stderr, "MOON_DRAW id=%llu count=%u color=%08x depth=%08x size=%ux%u viewport=%.0fx%.0f\n", (unsigned long long)plan.SubmissionId, plan.VertexCount, plan.State.Framebuffer.ColorPhysicalAddress, plan.State.Framebuffer.DepthPhysicalAddress, plan.State.Framebuffer.Width, plan.State.Framebuffer.Height, plan.State.Viewport.HalfWidth * 2, plan.State.Viewport.HalfHeight * 2);
                std::string submitError;
                if (!runtime.frameStarted) {
                    runtime.nativeWindow->HandleEvents();
                    runtime.detachedScreens.Controls(*runtime.nativeWindow);
                    runtime.nativeBackend->StartFrame();
                    runtime.frameStarted = runtime.nativeBackend->HasActiveFrame();
                    if (!runtime.frameStarted) continue;
                    ++runtime.framesStarted;
                    for (const auto& fill : runtime.pendingFills) {
                        std::string fillError;
                        if (!runtime.nativeBackend->SubmitPicaMemoryFill(fill, &fillError))
                            std::fprintf(stderr, "TRIAEVUM_FILL_REJECTED: %s\n", fillError.c_str());
                    }
                    runtime.pendingFills.clear();
                }
                const bool submitted=[&](){PerfSpan sample(2);return Oot3dNativeGame::SubmitOot3dPicaVulkanDrawPlan(*runtime.nativeBackend, plan, &submitError);}();
                if (submitted) {
                    ++runtime.submitSuccess;
                    if (runtime.submitSuccess == 1) std::fprintf(stderr, "FIRST_TRIAEVUM_DRAW_SUBMITTED\n");
                } else {
                    ++runtime.submitRejected;
                    if (runtime.submitRejected == 1 || runtime.submitRejected % 1000 == 0)
                        std::fprintf(stderr, "TRIAEVUM_DRAW_REJECTED: %s\n", submitError.c_str());
                }
                if (runtime.submitAttempts == 1 || runtime.submitAttempts % 1000 == 0)
                    std::fprintf(stderr, "triaevum_submit_attempts=%llu success=%llu rejected=%llu\n", (unsigned long long)runtime.submitAttempts, (unsigned long long)runtime.submitSuccess, (unsigned long long)runtime.submitRejected);
            }
        }
        runtime.borrowedReads.clear();
        return runtime.sink.draws;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "TRIAEVUM_BRIDGE_ERROR: %s\n", error.what());
        // No mutex here: this catch runs with the submit-path lock held.
        runtime.lastBridgeError = error.what();
        runtime.bridgeErrors.fetch_add(1, std::memory_order_relaxed);
        return UINT64_MAX;
    } catch (...) {
        return UINT64_MAX;
    }
}

extern "C" uint64_t moon_triaevum_resolved_draws() noexcept {
    return runtime.resolvedDraws;
}

extern "C" uint64_t moon_triaevum_rejected_draws() noexcept {
    return runtime.sink.rejected;
}

extern "C" uint64_t moon_triaevum_pica_views() noexcept {
    return runtime.picaViews;
}

extern "C" uint64_t moon_triaevum_rejected_plans() noexcept {
    return runtime.rejectedPlans;
}

extern "C" uint64_t moon_triaevum_vertex_buffers() noexcept { return runtime.vertexBuffers; }
extern "C" uint64_t moon_triaevum_index_buffers() noexcept { return runtime.indexBuffers; }
extern "C" uint64_t moon_triaevum_textures() noexcept { return runtime.textures; }
extern "C" uint64_t moon_triaevum_frames_started() noexcept { return runtime.framesStarted; }
extern "C" uint64_t moon_triaevum_frames_completed() noexcept { return runtime.framesCompleted; }
extern "C" uint64_t moon_triaevum_frames_presented() noexcept { return runtime.framesPresented; }
extern "C" uint64_t moon_triaevum_transfer_count() noexcept { return runtime.transferCount; }
extern "C" uint64_t moon_triaevum_bridge_errors() noexcept {
    return runtime.bridgeErrors.load(std::memory_order_relaxed);
}
extern "C" const char* moon_triaevum_bridge_error() noexcept {
    return runtime.lastBridgeError.c_str();
}
static uint64_t moon_frame_debug_pack(bool a, bool b, bool c, bool d) noexcept {
    return (a ? 1ULL : 0ULL) | (b ? 2ULL : 0ULL) | (c ? 4ULL : 0ULL) | (d ? 8ULL : 0ULL);
}
extern "C" uint64_t moon_triaevum_frame_gating() noexcept {
    // Bit0 initialized, bit1 frameActive, bit2 frameSubmitted,
    // bit3 swapchainDirty. Zero backend (never created) yields all zero.
    if (!runtime.nativeBackend) return 0;
    try {
        const auto snapshot = runtime.nativeBackend->DebugFrameStart();
        return moon_frame_debug_pack(snapshot.initialized, snapshot.frameActive,
            snapshot.frameSubmitted, snapshot.swapchainDirty);
    } catch (...) { return 0; }
}
extern "C" uint64_t moon_triaevum_swapchain_extent() noexcept {
    if (!runtime.nativeBackend) return 0;
    try {
        const auto snapshot = runtime.nativeBackend->DebugFrameStart();
        return (uint64_t(snapshot.swapchainWidth) << 32) | snapshot.swapchainHeight;
    } catch (...) { return 0; }
}
extern "C" uint64_t moon_triaevum_window_extent() noexcept {
    if (!runtime.nativeBackend) return 0;
    try {
        const auto snapshot = runtime.nativeBackend->DebugFrameStart();
        return (uint64_t(snapshot.windowWidth) << 32) | snapshot.windowHeight;
    } catch (...) { return 0; }
}
extern "C" uint64_t moon_triaevum_nri_active() noexcept {
    if (!runtime.nativeBackend) return 0;
    try {
        return runtime.nativeBackend->DebugFrameStart().nriSwapchainActive ? 1 : 0;
    } catch (...) { return 0; }
}

extern "C" bool moon_triaevum_display_transfer(uint32_t input, uint32_t output, uint32_t inputSize, uint32_t outputSize, uint32_t flags, void* memoryContext, GuestRead guestRead) noexcept {
    try {
        std::lock_guard guard(mutex);
        PerfSpan transferSample(3);
        GuestMemoryScope memoryScope(memoryContext, guestRead);
        if (!runtime.backendReady || !runtime.frameStarted) return false;
        Fast::Renderer3ds::PicaDisplayTransferView transfer{};
        transfer.CompletionId = ++runtime.transferCount;
        if (runtime.transferCount <= 4) std::fprintf(stderr, "MOON_TRANSFER src=%08x dst=%08x in=%08x out=%08x flags=%08x\n", input, output, inputSize, outputSize, flags);
        transfer.AfterDrawSubmissionId = runtime.resolvedDraws;
        // GX submits mapped VRAM addresses; PICA registers contain physical VRAM.
        transfer.InputPhysicalAddress = (input >= 0x1f000000 && input < 0x1f600000) ? input - 0x07000000 : input;
        transfer.OutputPhysicalAddress = (output >= 0x1f000000 && output < 0x1f600000)
            ? output - 0x07000000 : output;
        transfer.InputWidth = inputSize & 0xffff;
        transfer.InputHeight = inputSize >> 16;
        transfer.OutputWidth = outputSize & 0xffff;
        transfer.OutputHeight = outputSize >> 16;
        if(transfer.OutputWidth==240 && transfer.OutputHeight==400)
            transfer.PresentationAspect=runtime.sceneProjectionAspect;
        transfer.Flags = flags;
        transfer.Present = false;
        std::string error;
        // Production API separates transfer recording from snapshot scanout.
        bool accepted = runtime.nativeBackend->SubmitPicaDisplayTransfer(transfer, &error);
        if(MoonSingleScreen::Enabled()) {
            static unsigned firstTransfers=0;
            if(firstTransfers++<8)std::fprintf(stderr,"MOON_HUD_TRANSFER output=%ux%u accepted=%d error=%s\n",
                transfer.OutputWidth,transfer.OutputHeight,accepted,error.c_str());
        }
        const bool pairedDual = MoonSingleScreen::Enabled() || MoonSingleScreen::NativeBattlePass || MoonSingleScreen::Detached() ||
            (MoonSingleScreen::Enabled()&&MoonSingleScreen::DebugDual) ||
            (MoonSingleScreen::Enabled() && MoonSingleScreen::ManualOnly()) || (!MoonSingleScreen::Enabled() &&
            std::getenv("TRIAEVUM_DUAL_SCREEN_SCANOUT") &&
            !std::getenv("POKEMOON_TRIAEVUM_CAPTURE_TOP_ONLY"));
        if (pairedDual && (!accepted || transfer.OutputWidth != 240 ||
            (transfer.OutputHeight != 400 && transfer.OutputHeight != 320)))
            return accepted; // Offscreen/rejected copies never finalize scanout.
        // GX also copies offscreen resources. Only a complete screen pair may
        // scan out in dual-screen mode; otherwise a cleared/stale half flashes.
        if (accepted && pairedDual) {
            if (transfer.OutputHeight == 400) runtime.pendingTopScanout=transfer;
            else runtime.pendingBottomScanout=transfer;
            if (!runtime.pendingTopScanout || !runtime.pendingBottomScanout) return true;
            auto top=*runtime.pendingTopScanout;
            auto bottom=*runtime.pendingBottomScanout;
            if(MoonSingleScreen::NativeBattlePass){
                // The native bottom layout pass follows the game's original
                // top transfer. Refresh that transfer AFTER the relocated real
                // primitives, then scan out only the updated top target.
                top.AfterDrawSubmissionId=runtime.resolvedDraws;
                top.Present=false;
                accepted=runtime.nativeBackend->SubmitPicaDisplayTransfer(top,&error);
                if(!accepted)return false;
            }
            top.Present=bottom.Present=true;
            top.PresentationRegion=Fast::Renderer3ds::ScreenRegion{0,0,1,.5f};
            bottom.PresentationRegion=Fast::Renderer3ds::ScreenRegion{0,.5f,1,.5f};
            bottom.PresentationMode=Fast::Renderer3ds::PicaPresentationMode::AlphaOverlay;
            bottom.PresentationOpaque=true;
            if(MoonSingleScreen::Enabled()){
                const auto mode=MoonSingleScreen::Current();
                top.PresentationRegion=mode==MoonSingleScreen::DualScreen
                    ?Fast::Renderer3ds::ScreenRegion{0,0,1,.5f}:Fast::Renderer3ds::ScreenRegion{};
                bottom.PresentationRegion=MoonSingleScreen::BottomRegion();
                bottom.Present=mode!=MoonSingleScreen::NormalSingleScreen;
                bottom.PresentationOpaque=mode!=MoonSingleScreen::DualScreen;
            }
            if(MoonSingleScreen::Detached()||MoonSingleScreen::NativeBattlePass){
                top.PresentationRegion=Fast::Renderer3ds::ScreenRegion{};
                bottom.Present=false;
                if(MoonSingleScreen::NativeBattlePass)top.PresentationAspect=0;
                else {
                    runtime.detachedBottomAddress=bottom.OutputPhysicalAddress;
                    runtime.detachedBottomFlags=bottom.Flags;
                }
            }
            accepted=runtime.nativeBackend->SubmitPicaDisplayTransfer(top,&error);
            // The guest's bottom transfer was already recorded above. Calling
            // it again with Present=false repeats the GPU copy, not a no-op.
            if(accepted&&bottom.Present) accepted=runtime.nativeBackend->SubmitPicaDisplayTransfer(bottom,&error);
            runtime.pendingTopScanout.reset();runtime.pendingBottomScanout.reset();
            runtime.framePresented=accepted;
            transfer.Present=false; // Already composited, in stable top/bottom order.
        }
        else if (accepted) {
            if (!std::getenv("POKEMOON_TRIAEVUM_CAPTURE_TOP_ONLY") || transfer.OutputHeight == 400) {
                transfer.Present = true;
#ifdef __ANDROID__
                // Original screen semantics on Android, not the shelved desktop overlay.
                const bool top=transfer.OutputHeight==400;
                transfer.PresentationRegion=top?Fast::Renderer3ds::ScreenRegion{0,0,1,.5f}
                    :Fast::Renderer3ds::ScreenRegion{0,.5f,1,.5f};
                if(!top)transfer.PresentationMode=Fast::Renderer3ds::PicaPresentationMode::AlphaOverlay;
#else
                if (std::getenv("TRIAEVUM_DUAL_SCREEN_SCANOUT") && transfer.OutputHeight == 320)
                    transfer.PresentationMode = Fast::Renderer3ds::PicaPresentationMode::AlphaOverlay;
#endif
            }
        }
        if (accepted && transfer.Present)
            accepted = runtime.nativeBackend->SubmitPicaDisplayTransfer(transfer, &error);
        runtime.framePresented |= accepted && transfer.Present;
        if (accepted && transfer.Present && (MoonSingleScreen::Enabled() || std::getenv("TRIAEVUM_DUAL_SCREEN_SCANOUT")) && transfer.OutputHeight == 400)
            return true;
        if(!MoonSingleScreen::Detached())runtime.DrawBattleRoot();
        runtime.nativeBackend->EndFrame();
        ++runtime.framesCompleted;
        runtime.nativeBackend->FinishRender();
        if(MoonSingleScreen::Detached())runtime.detachedScreens.Update(*runtime.nativeBackend,runtime.detachedBottomAddress,runtime.detachedBottomFlags);
        if (runtime.framePresented) ++runtime.framesPresented;
        if(PerfSpan::enabled){
            static auto since=PerfSpan::Clock::now();static uint64_t frames=0;
            const auto now=PerfSpan::Clock::now();const double seconds=std::chrono::duration<double>(now-since).count();
            if(seconds>=2.){std::fprintf(stderr,"MOON_PRESENT_PERF fps=%.2f\n",(runtime.framesPresented-frames)/seconds);frames=runtime.framesPresented;since=now;}
        }
        runtime.framePresented = false;
        runtime.sceneProjectionAspect=0.f;
        if (runtime.transferCount == 1 || runtime.transferCount % 600 == 0)
            std::fprintf(stderr, "triaevum_frames_started=%llu completed=%llu presented=%llu submit_success=%llu\n", (unsigned long long)runtime.framesStarted, (unsigned long long)runtime.framesCompleted, (unsigned long long)runtime.framesPresented, (unsigned long long)runtime.submitSuccess);
        runtime.frameStarted = false;
        if (std::getenv("POKEMOON_TRIAEVUM_DUMP") && runtime.transferCount == 60) {
            Fast::Renderer3ds::PicaPresentationStateSnapshot presentation;
            if (runtime.nativeBackend->CapturePicaPresentationState(presentation, &error)) {
                for (const auto& snapshot : presentation.DisplayImages) {
                    char path[128];
                    std::snprintf(path, sizeof(path), "/tmp/moon-triaevum-display-%08x.ppm", snapshot.OutputPhysicalAddress);
                    if (auto* file = std::fopen(path, "wb")) {
                        std::fprintf(file, "P6\n%u %u\n255\n", snapshot.ImageWidth, snapshot.ImageHeight);
                        for (size_t pixel = 0; pixel + 3 < snapshot.ColorRgba8.size(); pixel += 4)
                            std::fwrite(snapshot.ColorRgba8.data() + pixel, 1, 3, file);
                        std::fclose(file);
                    }
                }
            }
            std::vector<Fast::Renderer3ds::PicaRenderTargetColorSnapshot> snapshots;
            if (runtime.nativeBackend->CapturePicaColorTargets(snapshots, &error)) {
                for (const auto& snapshot : snapshots) {
                    char path[128];
                    std::snprintf(path, sizeof(path), "/tmp/moon-triaevum-target-%08x.ppm", snapshot.ColorPhysicalAddress);
                    if (auto* file = std::fopen(path, "wb")) {
                        std::fprintf(file, "P6\n%u %u\n255\n", snapshot.ImageWidth, snapshot.ImageHeight);
                        for (size_t pixel = 0; pixel + 3 < snapshot.ColorRgba8.size(); pixel += 4)
                            std::fwrite(snapshot.ColorRgba8.data() + pixel, 1, 3, file);
                        std::fclose(file);
                    }
                }
            } else std::fprintf(stderr, "TRIAEVUM_CAPTURE_ERROR: %s\n", error.c_str());
        }
        if (!accepted) std::fprintf(stderr, "TRIAEVUM_TRANSFER_REJECTED: %s\n", error.c_str());
        return accepted;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "TRIAEVUM_PRESENT_ERROR: %s\n", error.what());
        runtime.frameStarted = runtime.nativeBackend && runtime.nativeBackend->HasActiveFrame();
        return false;
    } catch (...) { return false; }
}

extern "C" void moon_triaevum_memory_fill(uint32_t start, uint32_t end, uint32_t value, uint32_t width) noexcept {
    try {
        std::lock_guard guard(mutex);
        Fast::Renderer3ds::PicaMemoryFillView fill{};
        // GX fill commands use the same mapped VRAM range as transfers.
        // Render-target identities are physical; otherwise depth is never cleared.
        fill.StartPhysicalAddress = (start >= 0x1f000000 && start < 0x1f600000)
            ? start - 0x07000000 : start;
        fill.EndPhysicalAddress = (end >= 0x1f000000 && end <= 0x1f600000)
            ? end - 0x07000000 : end;
        fill.Value = value;
        fill.Control = 1 | (width == 3 ? 1 << 8 : width == 2 ? 0 : 1 << 9);
        if (runtime.frameStarted) {
            std::string error;
            runtime.nativeBackend->SubmitPicaMemoryFill(fill, &error);
        } else if (runtime.pendingFills.size() < 128) {
            runtime.pendingFills.push_back(fill);
        }
    } catch (...) {}
}

#ifdef __ANDROID__
extern "C" uint32_t moon_triaevum_android_map_touch(float x,float y,float width,float height) noexcept {
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(width)||!std::isfinite(height))return 0;
    const auto rectangle=Fast::Renderer3ds::FitScreenSurface(width,height,320,240,{0,.5f,1,.5f});
    const auto point=Fast::Renderer3ds::WindowToSurface(x,y,rectangle,320,240);
    if(!point)return 0;
    return 0x80000000u|(std::min(239u,static_cast<uint32_t>(point->Y))<<16)
        |std::min(319u,static_cast<uint32_t>(point->X));
}
extern "C" void moon_triaevum_android_release_surface() noexcept {
    try {
        std::lock_guard guard(mutex);
        runtime.nativeBackend.reset();
        if(runtime.nativeWindow){
            SDL_DelEventWatch(MoonSingleScreen::Event,nullptr);
            SDL_DestroyWindow(static_cast<SDL_Window*>(runtime.nativeWindow->GetNativeWindow()));
            runtime.nativeWindow.reset();
        }
        runtime.backendReady=false;runtime.frameStarted=false;runtime.framePresented=false;
        runtime.pendingTopScanout.reset();runtime.pendingBottomScanout.reset();
        runtime.sceneProjectionAspect=0.f;
        std::fprintf(stderr,"TRIAEVUM_ANDROID_SURFACE_RELEASED\n");
    } catch (...) {std::fprintf(stderr,"TRIAEVUM_ANDROID_SURFACE_RELEASE_FAILED\n");}
}
// SDLActivity can launch another title session in the same process. Guest
// execution has stopped before this call; no borrowed memory survives it.
extern "C" void moon_triaevum_android_shutdown() noexcept {
    try {
        std::lock_guard guard(mutex);
        SDL_DelEventWatch(MoonSingleScreen::Event,nullptr);
        std::destroy_at(&runtime);
        std::construct_at(&runtime);
    } catch (...) { std::fprintf(stderr,"TRIAEVUM_ANDROID_SHUTDOWN_FAILED\n"); }
}
#endif
