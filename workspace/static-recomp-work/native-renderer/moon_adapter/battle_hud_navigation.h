#pragma once
#include "battle_hud_choices.h"

namespace BattleHUD {
// Logical controls only; platform bindings remain outside title/game logic.
enum NavButton : uint32_t { Left=1,Right=2,Up=4,Down=8,Confirm=16,Cancel=32 };
struct HudRequest { uint64_t generation; Action action; uint32_t id; };
struct NavigationResult {
    std::optional<uint32_t> focus;
    std::optional<HudRequest> request;
    uint32_t consumed=0;
};
inline std::optional<HudRequest> ClickRequest(const Snapshot& state,float width,float height,
                                             float x,float y,bool fallback=false){
    if(fallback)return {};
    const auto* choice=HitChoice(state,width,height,x,y);
    if(!choice)return {};
    return HudRequest{state.generation,choice->action,choice->id};
}
class Navigation {
public:
    // Once per input tick. Repeats come from released/repressed controls, not
    // OS key-repeat events. Existing guest controls are not modified here.
    NavigationResult Tick(const Snapshot& state,uint32_t held,bool fallback=false,
                          bool focused=true) {
        const uint32_t pressed=held&~previous_;
        previous_=held;
        NavigationResult result;
        const bool canCancel=state.cancel&&state.cancel->enabled;
        const bool usable=Interactive(state)&&!fallback&&focused&&
            state.choices.size()<=6&&(!state.choices.empty()||canCancel);
        if(!usable){selection_.reset();generation_.reset();return result;}
        const bool changed=!generation_||*generation_!=state.generation||page_!=state.page;
        if(changed){
            generation_=state.generation;page_=state.page;selection_.reset();
            for(size_t i=0;i<state.choices.size();++i)
                if(state.choices[i].enabled&&state.selected==state.choices[i].id){selection_=i;break;}
        }
        if(!selection_||*selection_>=state.choices.size()||!state.choices[*selection_].enabled){
            selection_.reset();
            for(size_t i=0;i<state.choices.size();++i)if(state.choices[i].enabled){selection_=i;break;}
        }
        // Ownership lasts through releases, not only the first pressed edge;
        // otherwise guest key-repeat could move a second, hidden selection.
        result.consumed=(selection_?(held&(Left|Right|Up|Down|Confirm)):0)|
            (canCancel?(held&Cancel):0);
        // Do not fire a control held while a new page takes ownership.
        if(changed){if(selection_)result.focus=state.choices[*selection_].id;return result;}
        if(canCancel&&(pressed&Cancel)){
            const auto& choice=*state.cancel;
            result.request=HudRequest{state.generation,choice.action,choice.id};
            // Prevent the same tick also forwarding a native confirm while
            // the adapter dispatches cancellation (including cancel-only pages).
            result.consumed|=held&Confirm;
            if(selection_)result.focus=state.choices[*selection_].id;
            return result; // Back wins if confirm/back arrive simultaneously.
        }
        if(!selection_)return result;
        int dx=bool(pressed&Right)-bool(pressed&Left);
        int dy=bool(pressed&Down)-bool(pressed&Up);
        // Opposite directions and diagonals are not arbitrarily reordered.
        if((dx!=0) != (dy!=0)){
            const int from=int(*selection_),row=from/2,col=from%2;
            const int step=dx?dx:dy*2;
            for(int next=from+step;next>=0&&next<int(state.choices.size());next+=step){
                if(dx&&next/2!=row)break;
                if(dy&&next%2!=col)break;
                if(state.choices[size_t(next)].enabled){selection_=size_t(next);break;}
            }
        }
        result.focus=state.choices[*selection_].id;
        if(pressed&Confirm){
            const auto& choice=state.choices[*selection_];
            result.request=HudRequest{state.generation,choice.action,choice.id};
        }
        return result;
    }
private:
    uint32_t previous_=0;
    std::optional<uint64_t> generation_;
    Page page_=Page::Hidden;
    std::optional<size_t> selection_;
};
inline bool Dispatch(BattleAdapter& adapter,const HudRequest& request){
    return adapter.Activate(request.generation,request.action,request.id);
}
}
