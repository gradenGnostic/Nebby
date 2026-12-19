#include "moon_battle_test_input.h"
#include <cassert>
#include <cstdio>
using namespace MoonBattleTestInput;
static SDL_Event key(uint32_t window,uint32_t type=SDL_KEYDOWN,uint8_t repeat=0){
    SDL_Event event{};event.type=type;event.key.windowID=window;
    event.key.keysym.scancode=SDL_SCANCODE_F8;event.key.repeat=repeat;return event;
}
int main(){
    unsetenv("NEBBY_BATTLE_TEST");Focused=true;Event(key(7),7);assert(!Consume());
    setenv("NEBBY_BATTLE_TEST","1",1);
    Event(key(8),7);assert(!Consume());
    Event(key(7,SDL_KEYDOWN,1),7);assert(!Consume());
    auto other=key(7);other.key.keysym.scancode=SDL_SCANCODE_F9;
    Event(other,7);assert(!Consume());
    Event(key(7),7);assert(Consume());assert(!Consume());
    Event(key(7),7);assert(!Consume()); // held key cannot rearm.
    Event(key(7,SDL_KEYUP),7);Event(key(7),7);assert(Consume());
    Event(key(7,SDL_KEYUP),7);Event(key(7),7);
    SDL_Event focus{};focus.type=SDL_WINDOWEVENT;focus.window.windowID=7;
    focus.window.event=SDL_WINDOWEVENT_FOCUS_LOST;Event(focus,7);assert(!Consume());
    Event(key(7),7);assert(!Consume());
    focus.window.event=SDL_WINDOWEVENT_FOCUS_GAINED;Event(focus,7);
    assert(!Consume());Event(key(7),7);assert(Consume());
    Event(key(7,SDL_KEYUP),7);Event(key(7),7);
    unsetenv("NEBBY_BATTLE_TEST");assert(!Consume());
    puts("Battle-test F8: opt-in, window/focus, key edge, repeat and release guards pass");
}
