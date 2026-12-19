#include "single_screen.h"
#include "single_screen_layout.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static void(*route)(uint32_t),(*page)(uint32_t);
static uint32_t(*policy)(void);
static unsigned module_calls;
void moon_log(const char* text,...){(void)text;}
void moon_battle_observer(void(*fn)(uint32_t)){route=fn;}
void moon_battle_policy_query(uint32_t(*fn)(void)){policy=fn;}
void moon_battle_page_observer(void(*fn)(uint32_t)){page=fn;}
void moon_battle_module(uint32_t base,uint32_t size){++module_calls;if(!base||!size){route(0);page(0);}}
int main(void) {
    assert(!nebby_single_screen_snapshot_presenting());
    nebby_single_screen_snapshot_present(1);assert(nebby_single_screen_snapshot_presenting());
    nebby_single_screen_snapshot_present(0);assert(!nebby_single_screen_snapshot_presenting());
    uint16_t x=999,y=999;
    assert(!nebby_single_screen_enabled() && !nebby_single_screen_touch(640,360,&x,&y));
    setenv("NEBBY_MOD_SINGLE_SCREEN","1",1);nebby_single_screen_init();
    assert(nebby_single_screen_mode()==1 && policy()==5);
    assert(!nebby_single_screen_touch(640,360,&x,&y)); // field is not a touch overlay
    MoonScreenRect top=moon_screen_top(0),bottom=moon_screen_bottom(0);
    assert(top.x==40 && top.y==0 && top.width==1200 && top.height==720);
    assert(bottom.x==256 && bottom.y==72 && bottom.width==768 && bottom.height==576);
    nebby_single_screen_context(2);assert(nebby_single_screen_mode()==2);
    assert(nebby_single_screen_touch(640,360,&x,&y)&&x==160&&y==120);
    assert(!nebby_single_screen_touch(255,360,&x,&y));
    assert(!nebby_single_screen_touch(1024,360,&x,&y));
    assert(!nebby_single_screen_touch(640,648,&x,&y));
    assert(!nebby_single_screen_touch(NAN,360,&x,&y));
    assert(!nebby_single_screen_touch(640,360,NULL,&y));
    nebby_single_screen_context(1);nebby_single_screen_context(999);assert(nebby_single_screen_mode()==1);
    nebby_single_screen_command(10);assert(nebby_single_screen_mode()==2&&policy()==0);
    nebby_single_screen_command(10);assert(nebby_single_screen_mode()==1&&policy()==5);
    nebby_single_screen_command(9);assert(nebby_single_screen_mode()==0&&policy()==0);
    assert(nebby_single_screen_touch(640,540,&x,&y)&&x==160&&y==120);
    assert(!nebby_single_screen_touch(640,100,&x,&y));
    nebby_single_screen_command(9);
    nebby_single_screen_battle_module(0x08000000,0x200000);assert(module_calls==1);
    assert(nebby_single_screen_mode()==2); // unknown native route must keep lower controls accessible
    route(1);page(1);assert(nebby_single_screen_mode()==1&&nebby_single_screen_native_battle());
    assert(nebby_single_screen_touch(904,450,&x,&y)&&x==160&&y==120);
    assert(!nebby_single_screen_touch(100,100,&x,&y));
    page(2);assert(nebby_single_screen_touch(952,493.2f,&x,&y)&&x==160&&y==120);
    nebby_single_screen_command(10);assert(!nebby_single_screen_native_battle());
    assert(nebby_single_screen_touch(640,360,&x,&y)&&x==160&&y==120);
    nebby_single_screen_command(10);
    nebby_single_screen_battle_module(0,0);assert(!nebby_single_screen_native_battle()&&nebby_single_screen_mode()==1);
    puts("single-screen: shared fit/inverse touch, scene/modal/manual/dual, battle fallback and native canvases passed");
}
