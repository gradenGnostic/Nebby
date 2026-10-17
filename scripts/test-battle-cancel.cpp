#include "battle_hud_navigation.h"
#include "battle_touch_adapter.h"
#include <cassert>
int main(){
    using namespace BattleHUD;
    Snapshot s;s.generation=1;s.page=Page::Confirm;
    // Synthetic fixture, not a claimed Moon button/touch mapping.
    s.cancel=Choice{Action::No,77,"Fixture cancel",{},{},true,Touch{200,200}};
    Navigation nav;
    TouchAdapter adapter(Title::Moon,[&]{return s;});
    assert(!nav.Tick(s,Cancel).request); // held while page opens
    assert(!nav.Tick(s,Cancel).request);
    nav.Tick(s,0);
    auto request=nav.Tick(s,Cancel|Confirm);
    assert(request.request&&request.request->action==Action::No);
    assert((request.consumed&Cancel)!=0);
    assert((request.consumed&Confirm)!=0); // no simultaneous native confirm leak
    assert(Dispatch(adapter,*request.request));
    assert(adapter.Tick().down);
    s.animating=true;
    assert(!adapter.Tick().down); // release even after transition
    assert(!nav.Tick(s,Cancel).request);
    s.animating=false;
    ++s.generation;
    assert(!Dispatch(adapter,*request.request));
    assert(!nav.Tick(s,Cancel).request);
    nav.Tick(s,0);
    s.cancel->enabled=false;
    assert(!nav.Tick(s,Cancel).request);
    assert((nav.Tick(s,Cancel).consumed&Cancel)==0);
    s.cancel.reset();
    assert(!FindChoice(s,s.generation,Action::No,77));
    assert(!nav.Tick(s,Cancel).request);
    s.cancel=Choice{Action::Back,99,"Fixture back",{},{},true,Touch{100,100}};
    nav.Tick(s,0);
    nav.Tick(s,0);
    auto back=nav.Tick(s,Cancel);
    assert(back.request&&back.request->action==Action::Back);
    assert(Dispatch(adapter,*back.request));
    assert(!adapter.Tick(true).overrideTouch); // original-layout fallback cancels press
}
