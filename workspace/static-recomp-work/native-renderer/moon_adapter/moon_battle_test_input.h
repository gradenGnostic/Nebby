#pragma once
#include <SDL2/SDL.h>
#include <atomic>
#include <cstdlib>
#include <cstring>

// Separate from the Single Screen toggle: usable when testing original UI too.
namespace MoonBattleTestInput {
inline bool Enabled(){
    const char* value=std::getenv("NEBBY_BATTLE_TEST");
    return value&&!std::strcmp(value,"1");
}
inline std::atomic<bool> Pending{false}, Held{false}, Focused{false};
inline void Event(const SDL_Event& event,uint32_t window){
    if(!window)return;
    if(event.type==SDL_WINDOWEVENT&&event.window.windowID==window){
        if(event.window.event==SDL_WINDOWEVENT_FOCUS_LOST||
           event.window.event==SDL_WINDOWEVENT_CLOSE){
            Focused=false;Pending=false;Held=false;
        }else if(event.window.event==SDL_WINDOWEVENT_FOCUS_GAINED)Focused=true;
    }
    if(event.type!=SDL_KEYDOWN&&event.type!=SDL_KEYUP)return;
    if(event.key.windowID!=window||event.key.keysym.scancode!=SDL_SCANCODE_F8)return;
    if(event.type==SDL_KEYUP){Held=false;return;}
    if(!Enabled()||!Focused||event.key.repeat)return;
    if(!Held.exchange(true))Pending=true;
}
inline uint32_t Consume(){
    const bool pending=Pending.exchange(false);
    return pending&&Enabled()&&Focused;
}
} // namespace MoonBattleTestInput
