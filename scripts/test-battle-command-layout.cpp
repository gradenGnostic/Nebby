#include "battle_command_layout.h"
#include "moon_single_screen.h"
#include <cassert>
#include <cstdio>
int main(){
    for(unsigned id=0;id<4;id++){
        auto r=battle_command_rect(id);
        assert(r.x>=0&&r.y>=0&&r.x+r.w<=1&&r.y+r.h<=1);
        assert(battle_command_hit(r.x+r.w/2,r.y+r.h/2)==int(id));
        assert(battle_command_hit(r.x-.01f,r.y+r.h/2)==-1);
        if(id<3){auto next=battle_command_rect(id+1);assert(r.y+r.h<next.y);}
    }
    assert(battle_command_hit(.4f,.8f)==-1);
    using namespace MoonSingleScreen;
    NativeBattlePass=true;NativeBattlePage=1;WindowWidth=1000;WindowHeight=720;
    WindowId=7;MouseWindow=7;MouseDown=true;
    for(unsigned id=0;id<4;id++){
        NativeCommandTouches[id]=(1u<<25)|(1u)|(id<<4)|((20u+id*30)<<8)|((30u+id*20)<<17);
    }
    assert(CompactCommandsReady());
    const auto saved=NativeCommandTouches[1].load();
    NativeCommandTouches[1]=NativeCommandTouches[0].load();
    assert(!CompactCommandsReady()); // Constructor-time identity matrices are not live targets.
    NativeCommandTouches[1]=saved;
    auto top=Fast::Renderer3ds::FitScreenSurface(1000,720,400,240,{});
    for(unsigned id=0;id<4;id++){
        auto r=battle_command_rect(id);MouseX=int(top.X+(r.x+r.w/2)*top.Width);MouseY=int(top.Y+(r.y+r.h/2)*top.Height);
        auto input=Input();assert(input.TouchDown==1);
        assert(input.TouchX==int(20+id*30)&&input.TouchY==int(30+id*20));
    }
    MouseDown=false;assert(Input().TouchDown==0);
    NativeBattlePage=2;assert(!CompactCommandsReady());
    DebugDual=true;assert(Current()==DualScreen);
    NativeBattlePage=1;assert(!CompactCommandsReady());
    puts("Compact battle cards: bounds, four native touch targets, release and page guards pass");
}
