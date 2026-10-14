#include "moon_single_screen.h"
#include <cassert>
int main(int argc,char**){
 if(argc>1){
  unsetenv("NEBBY_DETACHED_SCREENS");unsetenv("NEBBY_MOD_SINGLE_SCREEN");
  using namespace MoonSingleScreen;WindowId=1;
  assert(!Detached()&&!InputWindow(0)&&!InputWindow(2));
  MouseWindow=1;MouseDown=true;MouseX=640;MouseY=540;
  auto input=Input();assert(input.TouchDown&&input.TouchX==160&&input.TouchY==120);
  return 0;
 }
 setenv("NEBBY_DETACHED_SCREENS","1",1);
 using namespace MoonSingleScreen;
 WindowId=1;DetachedWindowId=2;DetachedWidth=640;DetachedHeight=480;
 MouseWindow=2;MouseDown=true;MouseX=320;MouseY=240;
 auto input=Input();assert(input.TouchDown&&input.TouchX==160&&input.TouchY==120);
 MouseWindow=1;assert(!Input().TouchDown);
 DetachedWidth=1600;DetachedHeight=600;MouseWindow=2;MouseX=100;MouseY=300;
 assert(!Input().TouchDown); // Letterbox margin is not a touchscreen.
 MouseX=800;input=Input();assert(input.TouchDown&&input.TouchX==160&&input.TouchY==120);
 SDL_Event event{};event.type=SDL_KEYDOWN;event.key.windowID=2;event.key.keysym.scancode=SDL_SCANCODE_X;
 Event(nullptr,&event);assert(Input().Buttons&1);
 event.type=SDL_KEYUP;Event(nullptr,&event);assert(!(Input().Buttons&1));
 event.type=SDL_KEYDOWN;event.key.keysym.scancode=SDL_SCANCODE_RETURN;event.key.keysym.mod=KMOD_ALT;
 Event(nullptr,&event);assert(!(Input().Buttons&8)); // Fullscreen must not press Start.
 event.type=SDL_WINDOWEVENT;event.window.windowID=2;event.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
 Event(nullptr,&event);assert(!Input().TouchDown);
 return 0;
}
