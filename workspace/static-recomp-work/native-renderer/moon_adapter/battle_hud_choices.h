#pragma once
#include "battle_adapter.h"
#include "battle_hud_layout.h"
namespace BattleHUD {
inline std::vector<BattleHudLayout::Rect> ChoiceLayout(float width,float height,size_t count) {
    if(width<=0 || height<=0 || count==0 || count>6)return {};
    const auto root=BattleHudLayout::Layout(width,height);
    const float gap=width*.008f;
    const size_t rows=(count+1)/2;
    const float top=root[0].y-(rows>2 ? float(rows-2)*(root[0].h+gap) : 0);
    std::vector<BattleHudLayout::Rect> result;
    for(size_t i=0;i<count;++i)
        result.push_back({root[i%2].x,top+float(i/2)*(root[0].h+gap),root[0].w,root[0].h});
    return result;
}
inline const Choice* HitChoice(const Snapshot& state,float width,float height,float x,float y) {
    if(!Interactive(state))return nullptr;
    const auto rects=ChoiceLayout(width,height,state.choices.size());
    for(size_t i=0;i<rects.size();++i)
        if(state.choices[i].enabled && rects[i].Contains(x,y))return &state.choices[i];
    return nullptr;
}
}
