/* Moon EUR 1.0: enqueue the native Lusamine trainer battle from an idle field.
 * Runtime must route the entire session to a private copied save profile.
 * Only guest stack arguments/frame are written. No encounter or ROM patch. */
#include "recomp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint32_t m040_base;
extern void __real_m040_f_00021E80(Context*);
static unsigned pending_frames, field_ready, in_flight, saw_battle;
static uint32_t field_generation;
static int enabled(void){
    const char* value=getenv("NEBBY_BATTLE_TEST");
    return value&&!strcmp(value,"1");
}
/* Called on the cooperative guest execution thread, once per 60 Hz host frame.
 * Never carry a request through focus loss, a modal page or a CRO transition. */
void moon_battle_test_frame(uint32_t request,uint32_t allowed,uint32_t field,uint32_t battle){
    if(battle){in_flight=1;saw_battle=1;}
    else if(saw_battle){in_flight=0;saw_battle=0;}
    if(field_generation!=field){pending_frames=0;field_generation=field;}
    field_ready=enabled()&&allowed&&field!=0&&!in_flight;
    if(!field_ready){pending_frames=0;return;}
    if(pending_frames&&!--pending_frames)
        fprintf(stderr,"MOON_BATTLE_TEST expired: field did not become idle\n");
    if(request){
        pending_frames=300;
        fprintf(stderr,"MOON_BATTLE_TEST requested: Lusamine (trainer 131), no movement required\n");
    }
}
static int read_word(Context* c,uint32_t address,uint32_t* out){
    if(!c->read_pages||address>UINT32_MAX-3)return 0;
    uint8_t bytes[4];
    for(unsigned i=0;i<4;i++){
        const uint8_t* page=c->read_pages[(address+i)>>12];
        if(!page)return 0;
        bytes[i]=page[(address+i)&4095];
    }
    memcpy(out,bytes,4);return 1;
}
static int word(Context* c,uint32_t address,uint32_t expected){
    uint32_t value;return read_word(c,address,&value)&&value==expected;
}
static int field_word(Context* c,uint32_t object,uint32_t offset,uint32_t* value){
    return object&&object<=UINT32_MAX-offset-3&&read_word(c,object+offset,value);
}
static void stack_word(Context* c,uint32_t address,uint32_t value){
    const uint8_t* bytes=(const uint8_t*)&value;
    for(unsigned i=0;i<4;i++)c->write_pages[(address+i)>>12][(address+i)&4095]=bytes[i];
}
void __wrap_m040_f_00021E80(Context* c){
    /* Native field-event idle branch, not a cached actor pointer or frame-side
     * guest call. Continuations/budget retries always run the original body. */
    if(enabled()&&field_ready&&pending_frames&&m040_base&&
       m040_base<=UINT32_MAX-0x225a3&&!c->thumb&&c->exit==EXIT_NONE&&
       c->budget>=13&&c->r[15]==m040_base+0x21e80&&
       c->r[14]==m040_base+0x21c70){
        if(!word(c,m040_base+0x21e80,0xE92D41F0)||
           !word(c,m040_base+0x22598,0xE28DD030)||
           !word(c,m040_base+0x2259c,0xE3A00001)||
           !word(c,m040_base+0x225a0,0xE8BD81F0)||
           !word(c,0x0038a440,0xE92D41F0)||
           !word(c,0x001048b4,0xE59F0004)){
            pending_frames=0;
            fprintf(stderr,"MOON_BATTLE_TEST rejected: native signature mismatch\n");
        }else{
            uint32_t game,global,singleton,player,events,actions,state;
            const uint32_t object=c->r[0],sp=c->r[13];
            /* r0 is the live field-event work; +4 GameManager, +14 player.
             * Player event/action guards are shared facts with modern-camera's
             * verified free-roam gate. Validate GameManager against retail's
             * singleton getter, never a fabricated instance. */
            if(object>=4&&field_word(c,object,4,&game)&&
               read_word(c,0x001048c0,&global)&&read_word(c,global,&singleton)&&game==singleton&&game&&
               field_word(c,object,0x14,&player)&&
               field_word(c,player,0xd8,&events)&&!events&&
               field_word(c,player,0xe0,&actions)&&!actions&&
               read_word(c,object-4,&state)&&!(state&255)&&
               sp>=72&&!(sp&7)&&c->write_pages){
                const uint32_t frame=sp-72;
                for(unsigned i=0;i<72;i++)if(!c->write_pages[(frame+i)>>12])goto original;
                /* Exact native prologue: push r4-r8,lr; sub sp,#0x30.
                 * TrainerBattleParam occupies 0x14 bytes of its local space.
                 * Single trainer at +4, no partner/secondary trainer/flags,
                 * default native battle effect/background/BGM.
                 * Return through the real handled-event epilogue. Everything
                 * remains on the guest stack across yields/SVCs; no saved host
                 * Context or host-side loop drives the guest asynchronously. */
                for(unsigned i=0;i<0x30;i+=4)stack_word(c,frame+i,0);
                stack_word(c,frame+4,131); // verified first Lusamine team.
                for(unsigned i=0;i<5;i++)stack_word(c,frame+0x30+i*4,c->r[4+i]);
                stack_word(c,frame+0x44,c->r[14]);
                pending_frames=0;in_flight=1;field_ready=0;c->budget-=13;
                c->r[13]=frame;c->r[0]=game;c->r[1]=frame;c->r[2]=0;
                c->r[4]=object;c->r[14]=m040_base+0x22598;
                c->r[15]=0x0038a440; // EventBattleCall::CallTrainer.
                fprintf(stderr,"MOON_BATTLE_TEST dispatch: Lusamine trainer=131 (sandbox session)\n");
                return;
            }
        }
    }
original:
    __real_m040_f_00021E80(c);
}
