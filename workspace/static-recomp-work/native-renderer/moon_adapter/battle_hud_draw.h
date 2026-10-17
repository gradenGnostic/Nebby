#pragma once
#include "battle_adapter.h"
#include "battle_hud_layout.h"
#include "imgui.h"

namespace BattleHUD {
// Shared rendering only. All dynamic text/state is supplied by the title
// adapter; this layer never reads guest memory or executes gameplay.
inline void Draw(ImDrawList& draw, float width, float height,
                 const Snapshot& state, std::optional<uint32_t> hover = {}) {
    if (!Interactive(state) || width <= 0 || height <= 0) return;
    if (!state.prompt.empty()) {
        draw.AddText(ImVec2(width*.04f,height*.75f),IM_COL32_WHITE,state.prompt.c_str());
    }
    const auto rects = BattleHudLayout::Layout(width,height);
    // The initial shared grid has four slots. Unsupported larger pages must
    // remain on the authentic layout rather than truncate party/target lists.
    if (state.choices.size() > rects.size()) return;
    for (size_t n=0;n<state.choices.size();++n) {
        const auto& choice=state.choices[n];
        const auto r=rects[n];
        auto rgba=BattleHudLayout::Colors[n];
        const auto color=choice.enabled ?
            IM_COL32((rgba>>24)&255,(rgba>>16)&255,(rgba>>8)&255,235) :
            IM_COL32(70,70,70,235);
        const ImVec2 start(r.x,r.y),end(r.x+r.w,r.y+r.h);
        draw.AddRectFilled(start,end,color,5.f);
        if (state.selected==choice.id)
            draw.AddRect(start,end,IM_COL32(255,245,190,255),5.f,0,3.f);
        else if (hover==choice.id && choice.enabled)
            draw.AddRect(start,end,IM_COL32(235,235,235,255),5.f,0,1.f);
        std::string text=choice.label;
        if (choice.pp && choice.maxPp)
            text+="  "+std::to_string(*choice.pp)+"/"+std::to_string(*choice.maxPp);
        const auto size=ImGui::CalcTextSize(text.c_str());
        draw.PushClipRect(start,end,true);
        draw.AddText(ImVec2(r.x+(r.w-size.x)/2,r.y+(r.h-size.y)/2),
                     IM_COL32_WHITE,text.c_str());
        draw.PopClipRect();
    }
}
}
