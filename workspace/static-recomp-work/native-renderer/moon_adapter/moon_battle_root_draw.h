#pragma once
#include "moon_battle_root.h"
#include "battle_hud_draw.h"
#include "imgui.h"
namespace MoonBattleRoot {
// Render only a verified semantic root snapshot. The caller owns guest
// lifecycle and dispatch; this function cannot open any game menu itself.
inline void Draw(ImDrawList& draw,float width,float height,const CommandMap& map,
                 int nativeSelected,std::optional<Action> hover={}){
    if(!map.Verified())return;
    BattleHUD::Snapshot state;
    state.page=BattleHUD::Page::Commands;
    if(map.ActionFor(nativeSelected))state.selected=uint32_t(nativeSelected);
    std::optional<uint32_t> hoveredId;
    for(unsigned i=0;i<4;i++){
        constexpr BattleHUD::Action actions[]={BattleHUD::Action::Fight,
            BattleHUD::Action::Bag,BattleHUD::Action::Pokemon,BattleHUD::Action::Run};
        state.choices.push_back({actions[i],uint32_t(map.ids[i]),Labels[i],{},{},true,{}});
        if(hover==static_cast<Action>(i))hoveredId=uint32_t(map.ids[i]);
    }
    BattleHUD::Draw(draw,width,height,state,hoveredId);
}
}
