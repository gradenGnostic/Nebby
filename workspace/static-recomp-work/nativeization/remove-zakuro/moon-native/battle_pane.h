#pragma once
#include <math.h>
#include <stdint.h>

/* Moon EUR1.0 checked geometry adapter. Retail 0x002AAE08 inverses the
 * matrix at pane+0x48; 0x004854BC derives local bounds from width/height
 * (+0x3c/+0x40) and origin byte (+0x47). 0x00499578 converts touch to
 * centered coordinates (x-160,120-y). Independent affine math below. */
typedef struct { float width,height,matrix[12]; uint8_t origin; } BattlePane;
static int battle_pane_touch(const BattlePane*p,uint16_t*x,uint16_t*y){
    if(!isfinite(p->width)||!isfinite(p->height)||p->width<=0||p->height<=0)return 0;
    for(unsigned i=0;i<12;++i)if(!isfinite(p->matrix[i]))return 0;
    const unsigned ox=p->origin&3,oy=(p->origin>>2)&3;
    if(ox>2||oy>2)return 0;
    const double left=ox==0?-.5*p->width:ox==2?-p->width:0;
    const double top=oy==0?.5*p->height:oy==2?p->height:0;
    const double cx=left+p->width*.5,cy=top-p->height*.5;
    const float*m=p->matrix;
    double wx=m[0]*cx+m[1]*cy+m[3],wy=m[4]*cx+m[5]*cy+m[7];
    if(wx<-160||wx>=160||wy>120||wy<=-120)return 0;
    /* Integer touchscreen coordinates are the actual submitted sample. */
    const long tx=lround(wx+160),ty=lround(120-wy);
    if(tx<0||tx>=320||ty<0||ty>=240)return 0;
    wx=tx-160-m[3];wy=120-ty-m[7];
    const double wz=-m[11];
    const double det=m[0]*(double)(m[5]*m[10]-m[6]*m[9])-
        m[1]*(double)(m[4]*m[10]-m[6]*m[8])+m[2]*(double)(m[4]*m[9]-m[5]*m[8]);
    if(!isfinite(det)||fabs(det)<1e-12)return 0;
    const double lx=((m[5]*m[10]-m[6]*m[9])*wx+
        (m[2]*m[9]-m[1]*m[10])*wy+(m[1]*m[6]-m[2]*m[5])*wz)/det;
    const double ly=((m[6]*m[8]-m[4]*m[10])*wx+
        (m[0]*m[10]-m[2]*m[8])*wy+(m[2]*m[4]-m[0]*m[6])*wz)/det;
    if(!isfinite(lx)||!isfinite(ly)||lx<left||lx>left+p->width||ly>top||ly<top-p->height)return 0;
    *x=(uint16_t)tx;*y=(uint16_t)ty;return 1;
}
