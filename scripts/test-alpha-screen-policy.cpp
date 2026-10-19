#include "moon_single_screen.h"
#include <cassert>
#include <cstring>
int main(int argc,char**argv){
    assert(argc==2);
    const bool manual=!std::strcmp(argv[1],"manual");
    setenv("NEBBY_MOD_SINGLE_SCREEN","1",1);
    setenv("NEBBY_SINGLE_SCREEN_MANUAL",manual?"1":"0",1);
    unsetenv("NEBBY_DETACHED_SCREENS");unsetenv("NEBBY_KEYBINDS");
    using namespace MoonSingleScreen;
    Context=BattleOverlay;WindowId=123;
    assert(Current()==(manual?NormalSingleScreen:BattleOverlay));
    SDL_Event event{};event.type=SDL_KEYDOWN;event.key.windowID=123;
    event.key.keysym.scancode=SDL_SCANCODE_F10;
    Event(nullptr,&event);assert(Current()==BottomPanel);
    MouseWindow=123;MouseDown=true;MouseX=640;MouseY=360;
    const auto touch=Input();assert(touch.TouchDown&&touch.TouchX==160&&touch.TouchY==120);
    Event(nullptr,&event);assert(Current()==(manual?NormalSingleScreen:BattleOverlay));
    event.key.keysym.scancode=SDL_SCANCODE_F9;
    Event(nullptr,&event);assert(Current()==DualScreen);
    Event(nullptr,&event);assert(Current()==(manual?NormalSingleScreen:BattleOverlay));
    event.key.repeat=1;event.key.keysym.scancode=SDL_SCANCODE_F10;
    Event(nullptr,&event);assert(!ManualPanel); // OS repeat never retoggles.
}
