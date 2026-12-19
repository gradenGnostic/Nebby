#pragma once
#include "fast/renderer3ds/screen_composition.h"
#include "fast/renderer3ds/single_screen_layout.h"
#include "moon_battle_root.h"
#include "battle_canvas.h"
#include "battle_command_layout.h"
#include "moon_single_screen_recipes.h"
#include "moon_battle_test_input.h"
#include "moon_native_xmenu.h"
#include <SDL2/SDL.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <filesystem>
#include <fstream>

namespace MoonSingleScreen {
extern "C" void moon_triaevum_toggle_fullscreen() noexcept;
inline bool Enabled(){static bool enabled=[](){const char*v=std::getenv("NEBBY_MOD_SINGLE_SCREEN");return v&&std::strcmp(v,"1")==0;}();return enabled;}
inline std::atomic<uint32_t> Context{NormalSingleScreen};
inline std::atomic<bool> DebugDual{false},ManualPanel{false};
inline std::atomic<uint32_t> Held{0};
// Retain short host presses even when down/up happen between guest frames.
inline std::atomic<uint32_t> PendingButtons{0},PendingCircle{0};
inline std::atomic<uint64_t> SamplePressEdges{0};
inline std::atomic<int> MouseX{0},MouseY{0};
inline std::atomic<bool> MouseDown{false};
inline std::atomic<bool> BattleRootActive{false};
// The title routes native battle layout primitives into the top render target.
// This is NOT a bottom-framebuffer overlay. Retail owns selection/actions.
inline std::atomic<bool> NativeBattlePass{false};
inline std::atomic<uint32_t> NativeBattlePage{0};
// Native Z-move cards overlap the compatible move cells. The mask is only a
// draw/touch follow of retail-owned entries, never a synthetic option list.
inline std::atomic<bool> NativeBattleZMode{false};
inline std::atomic<uint32_t> NativeBattleZMask{0};
inline std::array<std::atomic<uint32_t>,4> NativeCommandTouches{};
inline unsigned BattleUiLanguage(){
 static const unsigned language=[](){
  // Read-only SM MyStatus language: block 0x1200, field +0x35.
  // PKHeX SaveBlockAccessor7SM/MyStatus7 document these format facts.
  const char*root=std::getenv("POKEMOON_NATIVE_FS_ROOT");unsigned value=2;
  if(root){auto path=std::filesystem::path(root)/"savedata/0004000000175E00/main";
   std::error_code error;if(std::filesystem::file_size(path,error)==0x6be00&&!error){
    std::ifstream file(path,std::ios::binary);file.seekg(0x1235);char byte=0;
    if(file.get(byte))value=static_cast<unsigned char>(byte);
   }
  }
  std::fprintf(stderr,"MOON_BATTLE_UI_LANGUAGE=%u source=read-only-profile-or-default\n",value);return value;
 }();return language;
}
inline bool CompactCommands(){
 const char*original=std::getenv("NEBBY_BATTLE_ORIGINAL_ART");
 const unsigned language=BattleUiLanguage();
 return Enabled()&&!(original&&!std::strcmp(original,"1"))&&
     (language==2||language==3||language==4||language==5||language==7);
}
inline bool CompactCommandsReady(){
 if(!CompactCommands()||NativeBattlePage!=1||DebugDual||ManualPanel)return false;
 unsigned points[4]={};unsigned count=0;
 for(const auto&touch:NativeCommandTouches){const auto value=touch.load();if(!(value&(1u<<25)))return false;
  const unsigned point=(value>>8)&0x1ffff;
  for(unsigned i=0;i<count;i++)if(points[i]==point)return false;
  points[count++]=point;
 }
 return true;
}
inline std::array<std::atomic<int>,4> BattleCommands{{-1,-1,-1,-1}};
inline std::atomic<int> BattleClick{-1};
inline std::atomic<uint32_t> WindowWidth{1280},WindowHeight{720},WindowId{0};
// Host fullscreen toggle is installed by the TriAevum frontend. Keep a no-op
// default so header-only fixtures and non-frontend hosts compile without the
// renderer binary.
inline void (*ToggleFullscreen)() = []() {};
inline void RefreshWindowSize(){
  SDL_Window* window=SDL_GetWindowFromID(WindowId.load());
  if(!window)return;
  int width=0,height=0;SDL_GetWindowSize(window,&width,&height);
  if(width>0&&height>0&&(uint32_t(width)!=WindowWidth.load()||uint32_t(height)!=WindowHeight.load())){
    WindowWidth.store(uint32_t(width));WindowHeight.store(uint32_t(height));
    std::fprintf(stderr,"NATIVE_INPUT_WINDOW_RESIZE=%dx%d\n",width,height);
  }
}
inline bool Detached(){static bool enabled=[](){const char*v=std::getenv("NEBBY_DETACHED_SCREENS");return v&&!std::strcmp(v,"1");}();return enabled;}
inline std::atomic<uint32_t> DetachedWindowId{0},DetachedWidth{640},DetachedHeight{480};
inline std::atomic<uint32_t> MouseWindow{0};
inline bool InputWindow(uint32_t id){return id==WindowId||(Detached()&&DetachedWindowId.load()!=0&&id==DetachedWindowId);}
inline bool ManualOnly(){static const bool value=[](){const char*v=std::getenv("NEBBY_SINGLE_SCREEN_MANUAL");return v&&!std::strcmp(v,"1");}();return value;}
inline Mode Current(){if(!Enabled()||DebugDual)return DualScreen;if(ManualPanel)return BottomPanel;if(ManualOnly())return NormalSingleScreen;return static_cast<Mode>(Context.load());}
inline float WantedSceneAspect(){
 static const bool wide=[](){const char*v=std::getenv("NEBBY_SCENE_ASPECT");return v&&!std::strcmp(v,"16:9");}();
 if(!wide||(Enabled()&&DebugDual.load()))return 5.f/3.f;
 const auto width=WindowWidth.load(),height=WindowHeight.load();
 if(!width||!height)return 5.f/3.f;
 return std::clamp(float(width)/float(height),5.f/3.f,32.f/9.f);
}
inline Fast::Renderer3ds::ScreenRegion BottomRegion(){
  return PresentationRecipe(Current()).Lower.Destination;
}
struct KeyboardMap {
 SDL_Scancode keys[16]={SDL_SCANCODE_X,SDL_SCANCODE_Z,SDL_SCANCODE_BACKSPACE,SDL_SCANCODE_RETURN,SDL_SCANCODE_RIGHT,SDL_SCANCODE_LEFT,SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_E,SDL_SCANCODE_Q,SDL_SCANCODE_S,SDL_SCANCODE_A,SDL_SCANCODE_I,SDL_SCANCODE_K,SDL_SCANCODE_J,SDL_SCANCODE_L};
 KeyboardMap(){
  const char* names[16]={"a","b","select","start","dpad_right","dpad_left","dpad_up","dpad_down","r","l","x","y","circle_up","circle_down","circle_left","circle_right"};
  const char* value=std::getenv("NEBBY_KEYBINDS");if(!value)return;
  std::string config(value);size_t start=0;
  while(start<config.size()){size_t end=config.find(';',start);if(end==std::string::npos)end=config.size();const auto entry=config.substr(start,end-start);const auto equals=entry.find('=');
   if(equals!=std::string::npos){const auto name=entry.substr(0,equals),key=entry.substr(equals+1);const auto code=SDL_GetScancodeFromName(key.c_str());
    if(code!=SDL_SCANCODE_UNKNOWN){for(size_t i=0;i<16;++i)if(name==names[i])keys[i]=code;}else std::fprintf(stderr,"NEBBY_KEYBIND_REJECT key=%s\n",key.c_str());
   }start=end+1;
  }
  std::fprintf(stderr,"NEBBY_KEYBINDS_ACTIVE=%s\n",value);
 }
};
inline const KeyboardMap& Keymap(){static KeyboardMap map;return map;}
inline uint32_t Button(SDL_Scancode code){uint32_t bits=0;for(unsigned i=0;i<12;++i)if(Keymap().keys[i]==code)bits|=1u<<i;return bits;}
inline std::atomic<uint32_t> Circle{0};
inline uint32_t Direction(SDL_Scancode code){uint32_t bits=0;for(unsigned i=0;i<4;++i)if(Keymap().keys[i+12]==code)bits|=1u<<i;return bits;}
inline int Event(void*,SDL_Event*e){
  MoonBattleTestInput::Event(*e,WindowId.load());
  if(e->type==SDL_WINDOWEVENT && e->window.windowID==WindowId.load() &&
     (e->window.event==SDL_WINDOWEVENT_SIZE_CHANGED || e->window.event==SDL_WINDOWEVENT_RESIZED)){
    SDL_Window* window=SDL_GetWindowFromID(e->window.windowID);
    int width=0,height=0;
    if(window){ SDL_GetWindowSize(window,&width,&height); }
    if(width>0 && height>0){
      WindowWidth.store(static_cast<uint32_t>(width));
      WindowHeight.store(static_cast<uint32_t>(height));
      std::fprintf(stderr,"NATIVE_INPUT_WINDOW_RESIZE=%dx%d\n",width,height);
    }
  }
 if(e->type==SDL_KEYDOWN&&!e->key.repeat&&
    (e->key.keysym.scancode==SDL_SCANCODE_F11 ||
     (e->key.keysym.scancode==SDL_SCANCODE_RETURN&&(e->key.keysym.mod&KMOD_ALT)))){
   ToggleFullscreen();
 }
 if(e->type==SDL_WINDOWEVENT&&e->window.windowID==WindowId&&e->window.event==SDL_WINDOWEVENT_FOCUS_LOST)BattleClick=-1;
 if(e->type==SDL_KEYDOWN||e->type==SDL_KEYUP){if(!InputWindow(e->key.windowID))return 1;const bool down=e->type==SDL_KEYDOWN;const auto code=e->key.keysym.scancode;
  if(Detached()&&code==SDL_SCANCODE_RETURN&&(e->key.keysym.mod&KMOD_ALT))return 1;
  if(Enabled()&&down&&!e->key.repeat&&code==SDL_SCANCODE_F9){DebugDual=!DebugDual.load();std::fprintf(stderr,"MOON_SINGLE_SCREEN mode=%s\n",DebugDual?"Dual-Screen Debug":"Single Screen");}
  if(Enabled()&&down&&!e->key.repeat&&code==SDL_SCANCODE_F10){ManualPanel=!ManualPanel.load();}
  if(MoonNativeXMenu::Active&&!DebugDual&&!ManualPanel&&Current()==XMenu){
   if(down&&!e->key.repeat){const auto button=Button(code);if(button)MoonNativeXMenu::Press(button);}
   return 1;
  }
  if(MoonNativeXMenu::MoonNativeParty::Active&&!DebugDual&&!ManualPanel&&Current()==BottomPanel){
   if(down&&!e->key.repeat){const auto button=Button(code);if(button)MoonNativeXMenu::MoonNativeParty::Press(button);}
   return 1;
  }
  const auto button=Button(code),direction=Direction(code);if(down){if(!e->key.repeat){PendingButtons.fetch_or(button&~Held.load());PendingCircle.fetch_or(direction&~Circle.load());}Held.fetch_or(button);Circle.fetch_or(direction);}else{Held.fetch_and(~button);Circle.fetch_and(~direction);}
 }else if(e->type==SDL_MOUSEMOTION&&InputWindow(e->motion.windowID)){MouseWindow=e->motion.windowID;MouseX=e->motion.x;MouseY=e->motion.y;}
 else if((e->type==SDL_MOUSEBUTTONDOWN||e->type==SDL_MOUSEBUTTONUP)&&InputWindow(e->button.windowID)&&e->button.button==SDL_BUTTON_LEFT){MouseWindow=e->button.windowID;MouseX=e->button.x;MouseY=e->button.y;MouseDown=e->type==SDL_MOUSEBUTTONDOWN;
  if(e->type==SDL_MOUSEBUTTONDOWN&&!Detached()&&BattleRootActive&&!DebugDual&&!ManualPanel){
   auto hit=MoonBattleRoot::Hit(float(WindowWidth.load()),float(WindowHeight.load()),float(e->button.x),float(e->button.y));
   if(hit){const int id=BattleCommands[unsigned(*hit)].load();if(id>=0&&id<4)BattleClick=id;}
  }
 }
 else if(e->type==SDL_WINDOWEVENT&&InputWindow(e->window.windowID)){if(e->window.event==SDL_WINDOWEVENT_FOCUS_LOST){Held=0;Circle=0;PendingButtons=0;PendingCircle=0;MouseDown=false;}if(e->window.event==SDL_WINDOWEVENT_SIZE_CHANGED){if(e->window.windowID==WindowId){WindowWidth=e->window.data1;WindowHeight=e->window.data2;}else{DetachedWidth=e->window.data1;DetachedHeight=e->window.data2;}}}
 return 1;
}
inline void Attach(SDL_Window*w){WindowId=SDL_GetWindowID(w);MoonBattleTestInput::Focused=(SDL_GetWindowFlags(w)&SDL_WINDOW_INPUT_FOCUS)!=0;int width,height;SDL_GetWindowSize(w,&width,&height);WindowWidth=width;WindowHeight=height;SDL_AddEventWatch(Event,nullptr);ToggleFullscreen=moon_triaevum_toggle_fullscreen;std::fprintf(stderr,"NATIVE_INPUT_WINDOW=TriAevum size=%dx%d single_screen=%d\n",width,height,Enabled());}
struct HostInput{uint32_t Buttons;float CircleX,CircleY;int32_t TouchX,TouchY;uint32_t TouchDown;};
static_assert(sizeof(HostInput)==24,"Keep the original input snapshot ABI; edges use the optional export");
inline HostInput Input(){
 {uint16_t x=0,y=0;if(MoonNativeXMenu::ConsumeTouch(x,y)){
   if(std::getenv("MOON_NATIVE_XMENU_TRACE"))std::fprintf(stderr,"MOON_XMENU_TOUCH x=%u y=%u\n",x,y);
   return HostInput{0,0,0,int32_t(x),int32_t(y),1};
 }}
 if(MoonNativeXMenu::Active&&!DebugDual&&!ManualPanel&&Current()==XMenu)return HostInput{};
 if(MoonNativeXMenu::MoonNativeParty::Active&&!DebugDual&&!ManualPanel&&Current()==BottomPanel)return HostInput{};
 const auto pressedCircle=PendingCircle.exchange(0),pressedButtons=PendingButtons.exchange(0);SamplePressEdges=uint64_t(pressedButtons)|(uint64_t(pressedCircle)<<32);const auto c=Circle.load()|pressedCircle;HostInput i{Held.load()|pressedButtons,float(bool(c&8))-float(bool(c&4)),float(bool(c&1))-float(bool(c&2)),0,0,0};
 if(NativeBattlePass&&!Detached()){
  if(MouseDown&&MouseWindow==WindowId){
   using namespace Fast::Renderer3ds;
   auto top=FitScreenSurface(WindowWidth,WindowHeight,400,240,{});
    if(CompactCommandsReady()){
    const int id=battle_command_hit((MouseX-top.X)/top.Width,(MouseY-top.Y)/top.Height);
    if(id>=0){const auto native=NativeCommandTouches[unsigned(id)].load();
     i.TouchX=(native>>8)&511;i.TouchY=(native>>17)&255;i.TouchDown=1;
     }return i;
    }
    if(NativeBattlePage==2&&CompactCommands()){
     float nx=0,ny=0;const float x=(MouseX-top.X)/top.Width,y=(MouseY-top.Y)/top.Height;
     const bool hit=NativeBattleZMode?battle_z_hit(x,y,NativeBattleZMask.load(),&nx,&ny):
         battle_moves_hit(x,y,&nx,&ny);
     if(hit){i.TouchX=int(nx);i.TouchY=int(ny);i.TouchDown=1;}
     return i;
    }
    const auto recipe=NativeBattleRecipe(NativeBattlePage);
    const SingleScreenPage page{std::span<const SingleScreenElement>(&recipe.Controls,1)};
   auto hit=page.HitTest(MouseX-top.X,MouseY-top.Y,top.Width,top.Height);
   if(hit){i.TouchX=int(hit->NativePoint.X);i.TouchY=int(hit->NativePoint.Y);i.TouchDown=1;}
  }return i;
 }
 if(Detached()){
  if(MouseDown&&MouseWindow==DetachedWindowId&&DetachedWindowId!=0){
   auto r=Fast::Renderer3ds::FitScreenSurface(DetachedWidth,DetachedHeight,320,240,{});
   auto p=Fast::Renderer3ds::WindowToSurface(MouseX,MouseY,r,320,240);
   if(p){i.TouchX=static_cast<int32_t>(p->X);i.TouchY=static_cast<int32_t>(p->Y);i.TouchDown=1;}
  }return i;
 }
  const auto recipe=PresentationRecipe(Current());
  if(MouseDown&&(!BattleRootActive||DebugDual||ManualPanel)&&recipe.Lower.Visible&&recipe.Lower.Interactive){
   const Fast::Renderer3ds::SingleScreenPage page{std::span<const Fast::Renderer3ds::SingleScreenElement>(&recipe.Lower,1)};
   auto hit=page.HitTest(MouseX,MouseY,WindowWidth,WindowHeight);
   if(hit){i.TouchX=static_cast<int32_t>(hit->NativePoint.X);i.TouchY=static_cast<int32_t>(hit->NativePoint.Y);i.TouchDown=1;}
 }return i;
}
}
