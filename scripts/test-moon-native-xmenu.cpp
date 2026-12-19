#include "moon_single_screen.h"
#include <cassert>
#include <cstdio>
int main(){
    using namespace MoonNativeXMenu;
    SetActive(true);Reset();
    assert(Cursor==0);
    Move(0,1);assert(Cursor==2);
    Move(1,0);assert(Cursor==3);
    Move(0,-1);assert(Cursor==1);
    Move(0,1);Move(0,1);assert(Cursor==5);
    Move(1,0);assert(Cursor==5); // no wrap
    Cursor=0;
    Press(A);
    uint16_t x=0,y=0;assert(ConsumeTouch(x,y)&&x==88&&y==48);
    for(int i=0;i<3;i++)assert(ConsumeTouch(x,y)&&x==88&&y==48);
    assert(!ConsumeTouch(x,y));
    Press(B);assert(ConsumeTouch(x,y)&&x==16&&y==224);
    namespace Party=MoonNativeXMenu::MoonNativeParty;
    Party::Count=6;Party::Requested=true;Party::SetActive(true);Party::Cursor=0;
    Party::Press(Down);assert(Party::Cursor==2);
    Party::Press(A);assert(Party::Mode==Party::Actions);
    Party::Press(Down);assert(Party::Action==1);
    Party::Press(A);assert(ConsumeTouch(x,y)&&x==266&&y==162);
    Party::Press(B);assert(Party::Mode==Party::List);
    puts("Moon native X menu: cursor, tap, back and party action routes pass");
}
