#include "nebby_screen_pair.h"
#include <cassert>
#include <cstdio>
struct Transfer{unsigned OutputWidth,OutputHeight,serial;};
int main(){
    Nebby::SwitchPica::ScreenPair<Transfer> pair;
    for(unsigned i=1;i<=10000;++i){
        auto top=Transfer{240,400,i},bottom=Transfer{240,320,i};
        assert(!pair.Observe({128,128,0}));
        if(i&1){assert(!pair.Observe(top));assert(pair.Observe(bottom));}
        else{assert(!pair.Observe(bottom));assert(pair.Observe(top));}
        assert(pair.top->serial==i&&pair.bottom->serial==i);
        pair.Clear();assert(!pair.top&&!pair.bottom);
    }
    puts("screen-pair: 10000 alternating-order native frames, no offscreen flush/stale pair passed");
}
