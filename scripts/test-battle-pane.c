#include "battle_pane.h"
#include <assert.h>
int main(void){
    BattlePane p={.width=100,.height=40,.matrix={1,0,0,0,0,1,0,0,0,0,1,0}};
    uint16_t x,y;
    assert(battle_pane_touch(&p,&x,&y)&&x==160&&y==120);
    p.matrix[3]=80;p.matrix[7]=50;
    assert(battle_pane_touch(&p,&x,&y)&&x==240&&y==70);
    p.origin=1|(1<<2);
    assert(battle_pane_touch(&p,&x,&y)&&x==290&&y==90);
    p.origin=0;p.matrix[0]=0;p.matrix[1]=-1;p.matrix[4]=1;p.matrix[5]=0;
    assert(battle_pane_touch(&p,&x,&y)&&x==240&&y==70);
    p.matrix[3]=500;assert(!battle_pane_touch(&p,&x,&y));
    p.matrix[3]=0;p.width=NAN;assert(!battle_pane_touch(&p,&x,&y));
    p.width=100;p.matrix[0]=p.matrix[1]=0;assert(!battle_pane_touch(&p,&x,&y));
    p.matrix[0]=1;p.matrix[5]=1;p.origin=3;assert(!battle_pane_touch(&p,&x,&y));
}
