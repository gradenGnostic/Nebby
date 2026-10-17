#include "battle_adapter.h"
#include "battle_hud_layout.h"
#include "battle_touch_adapter.h"
#include <cassert>
int main() {
    using namespace BattleHUD;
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
