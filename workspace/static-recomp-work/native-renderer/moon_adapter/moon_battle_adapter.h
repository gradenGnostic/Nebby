#pragma once
#include "battle_adapter.h"
namespace BattleHUD {
// Moon EUR1.0 Battle.cro RTTI/queue observation. Raw command IDs are NOT
// semantic actions. Until title bounds/identity are verified, expose no choices.
class MoonPageObservation {
public:
    void Observe(uint32_t packed) {
        if((packed&255)==0)touches_={};
        Page page;
        switch(packed&255) {
            case 0: page=Page::Hidden; break;
            case 1: page=Page::Commands; break;
            case 2: page=Page::Moves; break;
            case 3: page=Page::Party; break;
            case 4: page=Page::Target; break;
            // Shared YesNo/ItemConfirm role does not identify which operation.
            case 5: page=Page::Confirm; break;
            default: page=Page::Unsupported; break;
        }
        std::optional<uint32_t> selected;
        if(page==Page::Commands && (packed>>8)!=0xffffff)selected=packed>>8;
        if(state_.page!=page || state_.selected!=selected) {
            ++state_.generation;
            state_.page=page;
            state_.selected=selected;
            state_.choices.clear();
            state_.prompt.clear();
            state_.cancel.reset();
        }
    }
    const Snapshot& State() const { return state_; }
    void ObserveTouch(uint32_t packed) {
        const unsigned role=packed&15,id=(packed>>4)&15;
        const unsigned x=(packed>>8)&511,y=(packed>>17)&255;
        if(role<1||role>5)return;
        auto& touch=touches_[role-1][id];
        touch.reset();
        if((packed&(1u<<25))&&x<320&&y<240)touch=Touch{uint16_t(x),uint16_t(y)};
    }
    std::optional<Touch> AuthenticTouch(unsigned role,unsigned nativeId) const {
        if(role<1||role>5||nativeId>=16)return {};
        return touches_[role-1][nativeId];
    }
private:
    Snapshot state_;
    std::array<std::array<std::optional<Touch>,16>,5> touches_{};
};
}
