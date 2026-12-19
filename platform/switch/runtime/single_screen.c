#include "single_screen.h"
#include "single_screen_layout.h"
#include <stdlib.h>
#include <string.h>

extern void moon_log(const char*,...);
extern void moon_battle_module(uint32_t,uint32_t) __attribute__((weak));
extern void moon_battle_observer(void(*)(uint32_t)) __attribute__((weak));
extern void moon_battle_policy_query(uint32_t(*)(void)) __attribute__((weak));
extern void moon_battle_page_observer(void(*)(uint32_t)) __attribute__((weak));
static uint32_t context=1,manual,debug_dual,native_battle,battle_page,battle_loaded;
/* Scoped by the frontend's serialized presentation call. Never persists a
   guest pointer or bypasses the normal producer transfer. */
static int snapshot_present;
void nebby_single_screen_snapshot_present(int active) {snapshot_present=active!=0;}
int nebby_single_screen_snapshot_presenting(void) {return snapshot_present;}

int nebby_single_screen_enabled(void) {
    const char* value=getenv("NEBBY_MOD_SINGLE_SCREEN");
    return value && !strcmp(value,"1");
}
uint32_t nebby_single_screen_mode(void) {
    if(!nebby_single_screen_enabled() || debug_dual)return 0;
    return manual || (battle_loaded&&!native_battle)?2:context;
}
uint32_t nebby_single_screen_native_battle(void) {
    return native_battle && nebby_single_screen_mode()==1;
}
static uint32_t battle_policy(void) {
    /* Original-art mod path; no custom label/card replacement. Bit 4 enables
       the existing native message/HP separation policy, not a scene override. */
    return nebby_single_screen_enabled()&&!debug_dual&&!manual?5:0;
}
static void battle_route(uint32_t active) {
    native_battle=active!=0;
}
static void battle_observed(uint32_t packed) {battle_page=packed&255;}
void nebby_single_screen_init(void) {
    if(!nebby_single_screen_enabled())return;
    if(moon_battle_observer)moon_battle_observer(battle_route);
    if(moon_battle_policy_query)moon_battle_policy_query(battle_policy);
    if(moon_battle_page_observer)moon_battle_page_observer(battle_observed);
    moon_log("SWITCH_MOON_SINGLE_SCREEN enabled=1 field=full-top menus=semantic-modal battle=native-retail-art ZL=lower-panel ZR=dual-debug touch=shared-inverse-layout camera=right-stick-R3");
}
void nebby_single_screen_context(uint32_t value) {
    if(!nebby_single_screen_enabled() || (value!=1 && value!=2))return;
    if(value!=context)moon_log("SWITCH_MOON_SINGLE_SCREEN_CONTEXT mode=%s",value==1?"scene":"modal");
    context=value;
}
void nebby_single_screen_battle_module(uint32_t base,uint32_t size) {
    battle_loaded=base!=0 && size!=0;
    if(nebby_single_screen_enabled()&&moon_battle_module)moon_battle_module(base,size);
}
void nebby_single_screen_command(uint32_t command) {
    if(!nebby_single_screen_enabled())return;
    if(command==9)debug_dual=!debug_dual;
    else if(command==10)manual=!manual;
    else return;
    moon_log("SWITCH_MOON_SINGLE_SCREEN_COMMAND command=%u mode=%u manual=%u debug_dual=%u",command,nebby_single_screen_mode(),manual,debug_dual);
}
int nebby_single_screen_touch(float x,float y,uint16_t* out_x,uint16_t* out_y) {
    if(!nebby_single_screen_enabled()||!out_x||!out_y)return 0;
    uint32_t mode=nebby_single_screen_mode();
    if(mode!=1)return moon_screen_touch(moon_screen_bottom(mode==0),x,y,out_x,out_y);
    if(!nebby_single_screen_native_battle())return 0;
    MoonScreenRect r=moon_screen_top(0);
    /* Same normalized canvases as the existing native battle projection. */
    float cx=0,cy=0,cw=1,ch=1;
    if(battle_page==2){cx=.54f;cy=.41f;cw=.44f;ch=.55f;}
    else if(battle_page==1||battle_page==7){cx=.50f;cy=.35f;cw=.44f;ch=.55f;}
    r.x+=r.width*cx;r.y+=r.height*cy;r.width*=cw;r.height*=ch;
    return moon_screen_touch(r,x,y,out_x,out_y);
}
/* ui_projection's non-battle branch must keep the accepted retail HUD/frustum.
   Battle-owned canvas changes still run through the original battle adapter. */
int moon_hud_projection_resolve(unsigned display,float projection[16]) {
    (void)display;(void)projection;return 0;
}
