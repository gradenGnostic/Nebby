#include "battle_hud_navigation.h"
#include "battle_touch_adapter.h"
#include <cassert>
int main(){
    using namespace BattleHUD;
    // Fixture data exercises shared code, not live retail state.
    Snapshot state;state.page=Page::Moves;state.generation=12;
    for(unsigned i=0;i<6;++i)
        state.choices.push_back({Action::Move,10+i,"Fixture",1,10,true,Touch{uint16_t(10+i),20}});
    state.selected=10;
    for(auto title:{Title::Moon,Title::AlphaSapphire}){
        Navigation nav;
        TouchAdapter adapter(title,[&]{return state;});
        auto tick=[&](uint32_t held){return nav.Tick(state,held);};
        auto initial=tick(Confirm);
        assert(initial.focus==10&&initial.consumed==Confirm);
        auto heldConfirm=tick(Confirm);
        assert(!heldConfirm.request&&heldConfirm.consumed==Confirm);
        tick(0);
        assert(tick(Right).focus==11);
        assert(tick(Right).focus==11); // no key-repeat
        tick(0);assert(tick(Down).focus==13);
        state.choices[5].enabled=false;
        tick(0);assert(tick(Down).focus==13); // disabled target
        tick(0);assert(tick(Left).focus==12);
        tick(0);assert(tick(Down).focus==14);
        tick(0);assert(tick(Right).focus==14); // no row wrapping
        tick(0);auto activate=tick(Confirm);
        assert(activate.request&&activate.request->id==14);
        assert(Dispatch(adapter,*activate.request));
        assert(adapter.Tick().down);
        assert(!adapter.Tick().down);
        assert(!tick(Confirm).request);
        ++state.generation;
        assert(!Dispatch(adapter,*activate.request)); // stale queued action
        assert(!tick(Confirm).request);
        tick(0);assert(!nav.Tick(state,Confirm,true).request);
        assert(!tick(Confirm).request); // held across fallback transition
        tick(0);assert(!nav.Tick(state,Confirm,false,false).request);
        assert(!tick(Confirm).request);
        state.animating=true;assert(!tick(0).focus);
        state.animating=false;assert(tick(0).focus==10);
        tick(0);assert(tick(Left|Right).focus==10);
        tick(0);assert(tick(Right|Down).focus==10);
        state.choices[0].enabled=false;assert(tick(0).focus==11);
        for(auto& choice:state.choices)choice.enabled=false;
        assert(!tick(Confirm).request);
        for(auto& choice:state.choices)choice.enabled=true;
    }
    // Mouse and keys share the exact choice identity and authentic-touch route.
    TouchAdapter mouseAdapter(Title::Moon,[&]{return state;});
    for(auto size:{std::array<float,2>{1280,720},{800,480},{1920,1080}}){
        const auto rects=ChoiceLayout(size[0],size[1],state.choices.size());
        const auto r=rects[4];
        auto click=ClickRequest(state,size[0],size[1],r.x+r.w/2,r.y+r.h/2);
        assert(click&&click->id==14);
        assert(Dispatch(mouseAdapter,*click));
        assert(mouseAdapter.Tick().down);assert(!mouseAdapter.Tick().down);
        assert(!ClickRequest(state,size[0],size[1],r.x+r.w/2,r.y+r.h/2,true));
    }
    state.animating=true;
    assert(!ClickRequest(state,1280,720,1200,680));
}
