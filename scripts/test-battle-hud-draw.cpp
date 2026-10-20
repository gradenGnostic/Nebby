#include "battle_hud_draw.h"
#include <cassert>
int main() {
    ImGui::CreateContext();
    auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;
    io.DisplaySize={1280,720};
    unsigned char* pixels; int w,h;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);
    ImGui::NewFrame();
    auto& draw=*ImGui::GetForegroundDrawList();
    BattleHUD::Snapshot state;
    BattleHUD::Draw(draw,1280,720,state);
    assert(draw.VtxBuffer.empty());
    // Synthetic fixture tests the renderer only, not live retail move data.
    state.page=BattleHUD::Page::Moves;
    state.choices.push_back({BattleHUD::Action::Move,7,"Fixture move",0,15,true,{}});
    state.animating=true;
    BattleHUD::Draw(draw,1280,720,state);
    assert(draw.VtxBuffer.empty());
    state.animating=false;
    state.selected=7;
    BattleHUD::Draw(draw,1280,720,state);
    assert(!draw.VtxBuffer.empty());
    const int vertices=draw.VtxBuffer.Size;
    state.page=BattleHUD::Page::Unsupported;
    BattleHUD::Draw(draw,1280,720,state);
    assert(draw.VtxBuffer.Size==vertices);
    state.page=BattleHUD::Page::Party;
    state.choices.clear();
    for(unsigned i=0;i<6;++i)
        state.choices.push_back({BattleHUD::Action::Party,i,"Fixture",{},{},true,{}});
    BattleHUD::Draw(draw,1280,720,state);
    assert(draw.VtxBuffer.Size>vertices);
    ImGui::Render();
    ImGui::DestroyContext();
}
