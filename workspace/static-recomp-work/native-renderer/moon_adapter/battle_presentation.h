#pragma once
#include "battle_canvas.h"
#include <stdint.h>
/* Draw-only recipes in native layout coordinates, shared with inverse touch.
 * The original PartsSkill names and row order are retail-owned. No move/party
 * data, visibility, PP, targeting or button state is synthesized here. */
typedef struct {float x,y,w,h;} BattleSource;
typedef struct {BattleSource source;BattleCanvas destination;} BattlePiece;
static inline BattlePiece battle_move_piece(unsigned index){
    BattlePiece r={{140.f,22.f+50.f*index,180.f,50.f},
        {.432f+.267f*(index%2),.548f+.138f*(index/2),.255f,.126f}};return r;
}
/* The Z artwork includes a large animated halo; only the diamond is a button.
 * The footer pairs the native diamond with a host-drawn label and hit area. */
static inline BattlePiece battle_z_piece(void){
    BattlePiece r={{0,25,130,165},{.438f,.824f,.105f,.120f}};return r;
}
static inline BattlePiece battle_z_touch_piece(void){
    BattlePiece r={{26,79,64,64},{.432f,.824f,.255f,.124f}};return r;
}
/* Z-move entries are native wide cards (272x52 at their source). Keep each
 * one in the same 2x2 cell as its base move so position still identifies the
 * move being powered; preserve the card's aspect instead of stretching it. */
static inline BattlePiece battle_z_card_piece(unsigned index){
    const BattlePiece cell=battle_move_piece(index);
    BattlePiece r={{139.f,21.f+51.f*index,272.f,52.f},
        {cell.destination.x,
         cell.destination.y+(cell.destination.height-.089f)*.5f,
         cell.destination.width,.089f}};
    return r;
}
static inline BattlePiece battle_back_piece(void){
    BattlePiece r={{0,200,48,40},{.782f,.828f,.090f,.110f}};return r;
}
static inline BattlePiece battle_back_touch_piece(void){
    BattlePiece r={{0,200,48,40},{.699f,.824f,.255f,.124f}};return r;
}
static inline int battle_piece_hit(BattlePiece r,float x,float y,float* nx,float* ny){
    BattleCanvas d=r.destination;
    if(x<d.x||y<d.y||x>=d.x+d.width||y>=d.y+d.height)return 0;
    *nx=r.source.x+(x-d.x)*r.source.w/d.width;
    *ny=r.source.y+(y-d.y)*r.source.h/d.height;return 1;
}
static inline int battle_moves_hit(float x,float y,float* nx,float* ny){
    for(unsigned i=0;i<4;i++)if(battle_piece_hit(battle_move_piece(i),x,y,nx,ny))return 1;
    return battle_piece_hit(battle_z_touch_piece(),x,y,nx,ny)||battle_piece_hit(battle_back_touch_piece(),x,y,nx,ny);
}
static inline int battle_z_hit(float x,float y,uint32_t mask,float* nx,float* ny){
    for(unsigned i=0;i<4;i++)if(mask&(1u<<i))
        if(battle_piece_hit(battle_z_card_piece(i),x,y,nx,ny))return 1;
    return 0;
}
/* Shared host frame around the four native cards and the larger Z-Power
 * footer. The cards remain retail-owned; only the surrounding frame and the
 * footer label are host presentation. */
static inline BattleCanvas battle_move_panel(void){
    BattleCanvas r={.420f,.532f,.546f,.428f};return r;
}
static inline void battle_piece_matrix(float m[12],BattlePiece r){
    const float sx=r.destination.width*320.f/r.source.w,sy=r.destination.height*240.f/r.source.h;
    for(unsigned i=0;i<4;i++)m[i]*=sx;
    for(unsigned i=4;i<8;i++)m[i]*=sy;
    m[3]+=(r.destination.x+r.destination.width*.5f-.5f)*320.f-(r.source.x+r.source.w*.5f-160.f)*sx;
    m[7]+=(.5f-r.destination.y-r.destination.height*.5f)*240.f-(120.f-r.source.y-r.source.h*.5f)*sy;
}
static inline BattleCanvas battle_info_canvas(void){BattleCanvas r={.565f,.60f,.315f,.394f};return r;}
static inline BattleCanvas battle_modal_canvas(void){BattleCanvas r={.22f,.13f,.64f,.76f};return r;}
static inline BattleCanvas battle_bag_canvas(void){BattleCanvas r={.22f,.16f,.56f,.70f};return r;}
/* Host masks must sit slightly outside the native page rectangle. Equal
 * bounds clip the last native row/column by a pixel at common window sizes.
 * The padding is host presentation only; draw projection and touch mapping
 * still use the exact page canvas. */
static inline BattleCanvas battle_task_frame(BattleCanvas page){
    BattleCanvas out={page.x-.012f,page.y-.012f,
        page.width+.024f,page.height+.024f};return out;
}
