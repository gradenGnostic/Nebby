#include "moon_single_screen.h"
#include <cassert>
int main(){
    setenv("NEBBY_MOD_SINGLE_SCREEN","1",1);
    setenv("NEBBY_SINGLE_SCREEN_MANUAL","1",1);
    using namespace MoonSingleScreen;
    WindowWidth=1280;WindowHeight=720;WindowId=123;MouseWindow=123;
    NativeBattlePass=true;NativeBattlePage=7;MouseDown=true;
    const auto top=Fast::Renderer3ds::FitScreenSurface(1280,720,400,240,{});
    const auto canvas=battle_canvas();
    MouseX=int(top.X+top.Width*(canvas.x+canvas.width*.5f));
    MouseY=int(top.Y+top.Height*(canvas.y+canvas.height*.5f));
    const auto touch=Input();assert(touch.TouchDown);
    assert(std::abs(int(touch.TouchX)-160)<=1&&std::abs(int(touch.TouchY)-120)<=1);
    MouseX=0;MouseY=0;assert(!Input().TouchDown);
    assert(!CompactCommandsReady()); // Alpha never inherits Moon command IDs.
}
