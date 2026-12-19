#pragma once
/* Compact command layout, normalized to the real top-screen presentation.
 * IDs come from Moon's verified Parts: Fight=0, Pokemon=1, Bag=2, Run=3.
 * Shared by rendering and native touch routing, never screenshot hitboxes. */
typedef struct {float x,y,w,h;} BattleCommandRect;
static inline BattleCommandRect battle_command_rect(unsigned native_id){
    BattleCommandRect r={.808f,.568f+native_id*.102f,.174f,.084f};return r;
}
static inline int battle_command_hit(float x,float y){
    for(unsigned id=0;id<4;id++){BattleCommandRect r=battle_command_rect(id);
        if(x>=r.x&&x<r.x+r.w&&y>=r.y&&y<r.y+r.h)return (int)id;
    }return -1;
}
