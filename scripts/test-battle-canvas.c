#include "battle_canvas.h"
#include <assert.h>
#include <string.h>
int main(void){
    BattleCanvas native_root=battle_canvas(),native_moves=battle_moves_canvas();
    assert(fabsf(native_root.width*400-native_root.height*320)<.001f);
    assert(fabsf(native_moves.width*400-native_moves.height*320)<.001f);
    float p[16]={0,2.f/240,0,0,-2.f/320,0,0,0,0,0,1,0,0,0,0,1};
    float before[16];memcpy(before,p,sizeof p);
    assert(battle_canvas_projection(p));
    BattleCanvas r=battle_canvas();
    /* Local layout origin -> center of the shared input rectangle. */
    assert(fabsf((1-p[7])/2-(r.x+r.width/2))<1e-6f);
    assert(fabsf((1-p[3])/2-(r.y+r.height/2))<1e-6f);
    /* Top-left native vertex -> top-left rectangle, preserving native aspect. */
    assert(fabsf((1-(p[4]*-160+p[7]))/2-r.x)<1e-6f);
    assert(fabsf((1-(p[1]*120+p[3]))/2-r.y)<1e-6f);
    for(unsigned i=8;i<16;++i)assert(p[i]==before[i]);
    memcpy(p,before,sizeof p);p[15]=0;
    memcpy(before,p,sizeof p);assert(!battle_canvas_projection(p));
    assert(!memcmp(p,before,sizeof p));
}
