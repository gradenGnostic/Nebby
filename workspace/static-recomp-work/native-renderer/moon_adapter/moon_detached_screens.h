#pragma once
#include "moon_single_screen.h"
#include "fast/oot3d/pica_surface_coordinates.h"
#include <chrono>

// Experimental host presentation only. No extra game process or GPU renderer.
// The secondary window uses bounded-rate readback of the real bottom scanout;
// minimizing it eliminates readback cost. Default dual-screen path is unchanged.
class MoonDetachedScreens {
    SDL_Window* window=nullptr;
    SDL_Renderer* renderer=nullptr;
    SDL_Texture* texture=nullptr;
    uint32_t width=0,height=0;
    std::vector<uint8_t> pixels;
    std::atomic<bool> fullscreen{false},restore{false};
    std::chrono::steady_clock::time_point last{};
    static int Event(void* context,SDL_Event* event){
        auto& self=*static_cast<MoonDetachedScreens*>(context);
        if(event->type==SDL_KEYDOWN&&!event->key.repeat&&
           (event->key.windowID==MoonSingleScreen::WindowId||event->key.windowID==MoonSingleScreen::DetachedWindowId)){
            if(event->key.keysym.scancode==SDL_SCANCODE_RETURN&&(event->key.keysym.mod&KMOD_ALT))self.fullscreen=true;
            if(event->key.keysym.scancode==SDL_SCANCODE_F8)self.restore=true;
        }
        if(event->type==SDL_WINDOWEVENT&&event->window.windowID==MoonSingleScreen::DetachedWindowId&&event->window.event==SDL_WINDOWEVENT_CLOSE)
            SDL_MinimizeWindow(self.window);
        return 1;
    }
public:
    ~MoonDetachedScreens(){Close();}
    void Open(){
        if(!MoonSingleScreen::Detached()||window)return;
        // Do not let SDL emulate its software window surface using GL on the
        // same weak driver/device used by the primary Vulkan swapchain. Skip it
        // on Wayland: there the hint makes the software render driver refuse to
        // match ("no matching driver"), and this renderer never touches GL.
        const char* driver=SDL_GetCurrentVideoDriver();
        if(!driver||std::strcmp(driver,"wayland")!=0)SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION,"0");
        const char* title=std::getenv("POKEMON3DS_WINDOW_TITLE");
        const std::string touchTitle=std::string(title&&*title?title:"Pokémon Moon")+" — Touch Screen";
        window=SDL_CreateWindow(touchTitle.c_str(),SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,640,480,SDL_WINDOW_RESIZABLE);
        if(!window){std::fprintf(stderr,"MOON_DETACHED_DISABLED reason=window %s\n",SDL_GetError());return;}
        renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
        if(!renderer)renderer=SDL_CreateRenderer(window,-1,0);
        if(!renderer){
            std::fprintf(stderr,"MOON_DETACHED_DISABLED reason=renderer %s\n",SDL_GetError());
            SDL_DestroyWindow(window);window=nullptr;return;
        }
        MoonSingleScreen::DetachedWindowId=SDL_GetWindowID(window);
        SDL_AddEventWatch(Event,this);
        std::fprintf(stderr,"MOON_DETACHED_SCREENS=1 bottom_refresh_hz=10 Alt+Enter=fullscreen F8=restore_touch_window\n");
    }
    void Controls(Fast::GfxWindowBackendSDL2& main){
        if(fullscreen.exchange(false)){main.SetWindowedFullscreen(true);main.SetFullscreen(!main.IsFullscreen());}
        if(restore.exchange(false)&&window){SDL_RestoreWindow(window);SDL_ShowWindow(window);SDL_RaiseWindow(window);}
    }
    void Update(Fast::GfxRenderingAPIVulkan& backend,uint32_t address,uint32_t flags){
        if(!window||(SDL_GetWindowFlags(window)&SDL_WINDOW_MINIMIZED))return;
        const auto now=std::chrono::steady_clock::now();
        if(now-last<std::chrono::milliseconds(100))return;
        last=now;
        Fast::Renderer3ds::PicaPresentationStateSnapshot state;std::string error;
        if(!backend.CapturePicaPresentationState(state,&error)){
            static bool reported=false;if(!reported){reported=true;std::fprintf(stderr,"MOON_DETACHED_CAPTURE_ERROR %s\n",error.c_str());}return;
        }
        for(const auto& image:state.DisplayImages){
            if(image.OutputPhysicalAddress!=address||!image.Initialized||image.ColorRgba8.size()!=uint64_t(image.ImageWidth)*image.ImageHeight*4)continue;
            const uint32_t w=image.ImageHeight,h=image.ImageWidth;
            if(!w||!h)return;
            if(width!=w||height!=h){
                if(texture)SDL_DestroyTexture(texture);
                texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,w,h);
                if(!texture)return;
                width=w;height=h;pixels.resize(size_t(w)*h*4);
            }
            const bool flip=Fast::Oot3d::PicaSurfaceCoordinates::FromTransferFlags(flags).FlipY;
            for(uint32_t y=0;y<h;++y)for(uint32_t x=0;x<w;++x){
                const size_t source=(size_t(flip?w-1-x:x)*h+(h-1-y))*4;
                std::memcpy(pixels.data()+(size_t(y)*w+x)*4,image.ColorRgba8.data()+source,4);
            }
            SDL_UpdateTexture(texture,nullptr,pixels.data(),w*4);
            int windowW,windowH;SDL_GetWindowSize(window,&windowW,&windowH);
            const auto fit=Fast::Renderer3ds::FitScreenSurface(windowW,windowH,w,h,{});
            SDL_Rect dest{int(fit.X),int(fit.Y),int(fit.Width),int(fit.Height)};
            SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer,texture,nullptr,&dest);SDL_RenderPresent(renderer);return;
        }
    }
    void Close(){
        if(window)SDL_DelEventWatch(Event,this);
        if(texture)SDL_DestroyTexture(texture);if(renderer)SDL_DestroyRenderer(renderer);if(window)SDL_DestroyWindow(window);
        texture=nullptr;renderer=nullptr;window=nullptr;MoonSingleScreen::DetachedWindowId=0;
    }
};
