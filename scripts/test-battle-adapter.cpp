#include "battle_adapter.h"
#include "battle_hud_layout.h"
#include "battle_touch_adapter.h"
#include "moon_battle_adapter.h"
#include "battle_hud_choices.h"
#include <cassert>
int main() {
    using namespace BattleHUD;
    MoonPageObservation observation;
    observation.Observe(1u|(3u<<8));
    assert(observation.State().page==Page::Commands);
    assert(observation.State().selected==3);
    assert(observation.State().choices.empty());
    observation.ObserveTouch(1u|(3u<<4)|(240u<<8)|(70u<<17)|(1u<<25));
    auto touch=observation.AuthenticTouch(1,3);
    assert(touch && touch->x==240 && touch->y==70);
    observation.ObserveTouch(1u|(3u<<4));
    assert(!observation.AuthenticTouch(1,3));
    observation.ObserveTouch(1u|(3u<<4)|(240u<<8)|(70u<<17)|(1u<<25));
    auto generation=observation.State().generation;
    observation.Observe(1u|(3u<<8));
    assert(observation.State().generation==generation);
    observation.Observe(2u|0xffffff00u);
    assert(observation.State().page==Page::Moves);
    assert(!observation.State().selected);
    assert(observation.State().generation>generation);
    observation.Observe(0);
    assert(observation.State().page==Page::Hidden);
    assert(!observation.AuthenticTouch(1,3));
    Snapshot s;
    s.generation = 42;
    s.page = Page::Commands;
    s.choices.push_back({Action::Fight, 3, "Fight", {}, {}, true, Touch{300,120}});
    assert(FindChoice(s,42,Action::Fight,3));
    assert(!FindChoice(s,41,Action::Fight,3));
    assert(!FindChoice(s,42,Action::Bag,3));
    s.animating = true;
    assert(!FindChoice(s,42,Action::Fight,3));
    s.animating = false;
    s.choices[0].enabled = false;
    assert(!FindChoice(s,42,Action::Fight,3));
    s.choices[0].enabled = true;
    s.page = Page::Unsupported;
    assert(!FindChoice(s,42,Action::Fight,3));
    s.page = Page::Hidden;
    assert(!Interactive(s));
    s.page=Page::Party;
    s.choices.clear();
    for(unsigned n=0;n<6;++n)s.choices.push_back({Action::Party,n,"Fixture",{},{},true,{}});
    auto partyLayout=ChoiceLayout(1280,720,6);
    assert(partyLayout.size()==6);
    for(unsigned n=0;n<6;++n){
        const auto r=partyLayout[n];
        auto hit=HitChoice(s,1280,720,r.x+r.w/2,r.y+r.h/2);
        assert(hit && hit->id==n);
    }
    assert(ChoiceLayout(1280,720,7).empty());
    s.choices.clear();
    s.choices.push_back({Action::Fight,3,"Fight",{},{},true,Touch{300,120}});
    s.page=Page::Commands;
    for (auto title : {Title::Moon,Title::AlphaSapphire}) {
        TouchAdapter adapter(title,[&]{return s;});
        assert(adapter.GetTitle()==title);
        assert(adapter.Activate(42,Action::Fight,3));
        assert(!adapter.Activate(42,Action::Fight,3));
        auto down=adapter.Tick();
        assert(down.overrideTouch && down.down && down.point.x==300);
        s.animating=true;
        auto up=adapter.Tick();
        assert(up.overrideTouch && !up.down);
        assert(!adapter.Tick().overrideTouch);
        assert(!adapter.Activate(42,Action::Fight,3));
        s.animating=false;
        assert(adapter.Activate(42,Action::Fight,3));
        assert(!adapter.Tick(true).overrideTouch);
        assert(adapter.Activate(42,Action::Fight,3));
        ++s.generation;
        assert(!adapter.Tick().overrideTouch);
        --s.generation;
        s.choices[0].authenticTouch=Touch{320,120};
        assert(!adapter.Activate(42,Action::Fight,3));
        s.choices[0].authenticTouch=Touch{300,120};
    }
    for (auto size : {std::array<float,2>{1280,720}, {800,480}, {1920,1080}}) {
        auto regions = BattleHudLayout::Layout(size[0],size[1]);
        for (unsigned i=0;i<4;i++) {
            auto r=regions[i];
            auto hit=BattleHudLayout::Hit(size[0],size[1],r.x+r.w/2,r.y+r.h/2);
            assert(hit && unsigned(*hit)==i);
        }
    }
}
