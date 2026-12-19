#include "moon_single_screen.h"
#include <cassert>
#include <cstdio>

int main(){
    using namespace MoonSingleScreen;
    using namespace Fast::Renderer3ds;
    assert(Enabled());
    SDL_setenv("NEBBY_SCENE_ASPECT","16:9",1);
    WindowWidth=3440;WindowHeight=1440;
    assert(WantedSceneAspect()==3440.f/1440);
    DebugDual=true;assert(WantedSceneAspect()==5.f/3);DebugDual=false;
    WindowHeight=0;assert(WantedSceneAspect()==5.f/3);
    WindowWidth=3840;WindowHeight=2160;
    assert(WantedSceneAspect()==16.f/9);
    for(auto mode:{BottomPanel,PartySummary,BagItems}){
        Context=mode;MouseWindow=WindowId=7;MouseDown=true;
        MouseX=479;MouseY=1080;assert(!Input().TouchDown);
        MouseX=480;assert(Input().TouchDown&&Input().TouchX==0);
        MouseX=3359;MouseY=2159;auto hit=Input();
        assert(hit.TouchDown&&hit.TouchX==319&&hit.TouchY==239);
        MouseX=3360;assert(!Input().TouchDown);
    }
    WindowWidth=1280;WindowHeight=720;WindowId=7;MouseWindow=7;
    MouseDown=true;Context=NormalSingleScreen;NativeBattlePass=false;
    MouseX=640;MouseY=360;
    assert(Input().TouchDown==0); // Passive lower screen cannot intercept field input.
    for(auto mode:{DualScreen,BottomPanel,PartySummary,BagItems,FieldRotom,BattleOverlay}){
        Context=mode;
        const auto recipe=PresentationRecipe(mode);
        const auto rect=ElementRectangle(recipe.Lower,1280,720);
        MouseX=int(rect.X+rect.Width/2);MouseY=int(rect.Y+rect.Height/2);
        auto input=Input();assert(input.TouchDown);
        assert(std::abs(input.TouchX-160)<=1&&std::abs(input.TouchY-120)<=1);
        MouseDown=false;assert(!Input().TouchDown);MouseDown=true;
    }
    Context=PartySummary;assert(Current()==PartySummary);
    Context=BagItems;assert(Current()==BagItems);
    Context=NormalSingleScreen;DebugDual=true;assert(Current()==DualScreen);
    ManualPanel=true;assert(Current()==DualScreen); // F9 retains precedence over F10.
    DebugDual=false;assert(Current()==BottomPanel);
    ManualPanel=false;assert(Current()==NormalSingleScreen);
    NativeBattlePass=true;
    for(uint32_t page:{1u,3u,4u,5u,7u,8u,9u,10u,255u}){
        NativeBattlePage=page;
        const auto recipe=NativeBattleRecipe(page);
        const auto top=FitScreenSurface(1280,720,400,240,{});
        const auto rect=ElementRectangle(recipe.Controls,top.Width,top.Height);
        // No authentic command touches => original-art recipe, not fake cards.
        assert(!CompactCommandsReady());
        MouseX=int(top.X+rect.X+rect.Width/2);MouseY=int(top.Y+rect.Y+rect.Height/2);
        const auto input=Input();assert(input.TouchDown);
        assert(std::abs(input.TouchX-160)<=1&&std::abs(input.TouchY-120)<=1);
    }
    NativeBattlePage=2;
    const auto top=FitScreenSurface(1280,720,400,240,{});
    for(unsigned n=0;n<4;n++){
        auto r=battle_move_piece(n);
        MouseX=int(top.X+(r.destination.x+r.destination.width*.5f)*top.Width);
        MouseY=int(top.Y+(r.destination.y+r.destination.height*.5f)*top.Height);
        auto i=Input();assert(i.TouchDown);
        assert(std::abs(i.TouchX-int(r.source.x+r.source.w*.5f))<=1);
        assert(std::abs(i.TouchY-int(r.source.y+r.source.h*.5f))<=1);
    }
    MouseX=640;MouseY=200;assert(!Input().TouchDown);
    NativeBattleZMode=true;NativeBattleZMask=0b0110;
    for(unsigned n=0;n<4;n++){
        const auto z=battle_z_card_piece(n);
        MouseX=int(top.X+(z.destination.x+z.destination.width*.5f)*top.Width);
        MouseY=int(top.Y+(z.destination.y+z.destination.height*.5f)*top.Height);
        const auto i=Input();
        if(NativeBattleZMask&(1u<<n)){
            assert(i.TouchDown);
            assert(std::abs(i.TouchX-int(z.source.x+z.source.w*.5f))<=1);
            assert(std::abs(i.TouchY-int(z.source.y+z.source.h*.5f))<=1);
        }else assert(!i.TouchDown); // Absent retail Z entries stay non-interactive.
    }
    NativeBattleZMode=false;NativeBattleZMask=0;
    const auto move=battle_move_piece(0);
    MouseX=int(top.X+(move.destination.x+move.destination.width*.5f)*top.Width);
    MouseY=int(top.Y+(move.destination.y+move.destination.height*.5f)*top.Height);
    assert(Input().TouchDown);
    MouseDown=false;assert(!Input().TouchDown);
    puts("Moon input: field/menu/native page recipe routing and recovery precedence pass");
}
