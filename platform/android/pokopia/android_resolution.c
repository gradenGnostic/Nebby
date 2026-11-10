// SPDX-License-Identifier: GPL-3.0-or-later
// Android adaptation of Pokopia2.0.1 resolution-site analysis in
// drakolordx7/pokopia-recomp/runtime/games/pkp/pkp_play.cpp.
// The generated original getters still run; only their dimensions are scaled.
#include "cpu.h"
#include "host.h"
#include "cfg.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
static pthread_once_t once=PTHREAD_ONCE_INIT;
static int native_ui;
static float factor=0.5f;
static uint32_t width=960,height=540;
static void init(void){native_ui=cfg_bool("TOTK_NATIVE_UI");const char *s=getenv("POKOPIA_RENDER_SCALE");if(s){char *end;float f=strtof(s,&end);if(end!=s&&!*end&&f>=.25f&&f<=1.f)factor=f;}width=(uint32_t)lroundf(1920*factor)&~1u;height=(uint32_t)lroundf(1080*factor)&~1u;rt_log("Android Pokopia render scale %.2fx: target %ux%u (verified2.0.1 getters)",factor,width,height);}
static uint32_t scaled(uint32_t n){pthread_once(&once,init);return (uint32_t)lroundf(n*factor)&~1u;}
#define GETTER(addr) extern void pokopia_original_##addr(Cpu*); void f_700##addr(Cpu*c){pokopia_original_##addr(c);pthread_once(&once,init);if(!native_ui)c->x[0]=scaled((uint32_t)c->x[0]);}
// Full-size fallback getters stay authored. Native-UI mode retains output
// allocations and uses the game's existing dynamic scene viewport instead.
extern void pokopia_original_1129980(Cpu*);
extern void pokopia_original_11299c0(Cpu*);
void f_7001129980(Cpu*c){pokopia_original_1129980(c);}
void f_70011299c0(Cpu*c){pokopia_original_11299c0(c);}
GETTER(1129990) GETTER(11299d0)
static int match(float w,float h,int tw,int th){return tw>0&&th>0&&fabsf(w-(float)tw*1920/width)<=1&&fabsf(h-(float)th*1080/height)<=1;}
static void rect(Cpu*c,uint64_t r){uint64_t ctx=c->x[0];if(!ctx||!r)return;int32_t idx=(int32_t)LD32(ctx+0x24);if(idx<0)return;uint64_t pass=LD64(ctx+0x18)+616ull*(uint32_t)idx,tgt=LD64(pass+0x50);if(!tgt)return;int tw=(int32_t)LD32(tgt+0x58),th=(int32_t)LD32(tgt+0x5c);if(LD32(r+8)||LD32(r+12))return;if(match((float)(int32_t)LD32(r),(float)(int32_t)LD32(r+4),tw,th)){ST32(r,tw);ST32(r+4,th);}}
void pokopia_resolution_context(Cpu*c,int multi){pthread_once(&once,init);if(factor==1||native_ui)return;if(!multi)rect(c,c->x[1]);else for(unsigned i=0;i<(uint32_t)c->x[1]&&i<16;i++)rect(c,c->x[2]+24ull*i);}
void pokopia_resolution_replay(Cpu*c){pthread_once(&once,init);if(factor==1||native_ui)return;unsigned n=(uint32_t)c->x[23];if(!n||n>16)return;for(unsigned i=0;i<n;i++){uint64_t v=c->sp+216+16ull*i,s=c->sp+24+16ull*i;float xywh[4];memcpy(xywh,(void*)(uintptr_t)v,16);int32_t sc[4];memcpy(sc,(void*)(uintptr_t)s,16);if(xywh[0]||xywh[1]||sc[0]||sc[1])continue;if(match(xywh[2],xywh[3],sc[2],sc[3])){xywh[2]=(float)sc[2];xywh[3]=(float)sc[3];memcpy((void*)(uintptr_t)v,xywh,16);}}}
void pokopia_resolution_copy(Cpu*c){pthread_once(&once,init);uint64_t src=c->x[3],r=c->x[5];if(factor==1||native_ui||!src||!r||LD32(r)||LD32(r+4))return;int tw=LD16(src+48),th=LD16(src+50);if(match((float)(int32_t)LD32(r+8),(float)(int32_t)LD32(r+12),tw,th)){ST32(r+8,tw);ST32(r+12,th);}}
void pokopia_resolution_params(Cpu*c){pthread_once(&once,init);if(factor==1||!c->x[0])return;uint64_t views=LD64(0x7003561880ull);unsigned n=views&&LD8(views+562)?2:1;for(unsigned i=0;i<n;i++){uint64_t v=c->x[0]+28ull*i;ST32(v+32,native_ui?width:LD32(v+24));ST32(v+36,native_ui?height:LD32(v+28));ST8(v+42,LD8(v+41));}}
// Direction and register sites verified against pkp_quality.cpp (GPL3): the
// game's placed-object switches compare squared camera distance to this value.
// Low uses half the original switch distance, hence a quarter of its square.
void pokopia_quality_lod(Cpu*c,int reg){
    if(!cfg_bool("TOTK_LOW_END"))return;
    uint32_t bits=(uint32_t)c->v[reg];float value;memcpy(&value,&bits,4);
    if(!isfinite(value)||value<=0)return;
    value*=0.25f;memcpy(&bits,&value,4);c->v[reg]=bits;
    static unsigned logged[2];unsigned site=reg==11?0:1;
    if(__atomic_fetch_add(&logged[site],1,__ATOMIC_RELAXED)==0)
        rt_log("Android Low graphics: %s object LOD switch distance 0.5x",site?"batched":"placed");
}

// Scene-camera projection site and camera layout audited against
// pkp_quality.cpp. Remember each camera's authored far plane so repeated
// projection builds never multiply the reduction again. UI/cubemap/shadow
// cameras retain their own clip ranges.
void pokopia_quality_view(Cpu*c){
    if(!cfg_bool("TOTK_LOW_END"))return;
    uint64_t cam=c->x[0];if(!cam || (LD8(cam+0x158)&1))return;
    float near_v,far_v,aspect;uint32_t bits;
    bits=LD32(cam+0x140);memcpy(&near_v,&bits,4);
    bits=LD32(cam+0x144);memcpy(&far_v,&bits,4);
    bits=LD32(cam+0x14c);memcpy(&aspect,&bits,4);
    if(!isfinite(near_v)||!isfinite(far_v)||!isfinite(aspect)||
       near_v<=0 || far_v<=near_v || far_v>1e7f || aspect<=1.2f||aspect>=6.f)return;
    static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
    static struct{uint64_t cam;float authored,written;} cameras[64];
    static unsigned next,logged;
    pthread_mutex_lock(&lock);
    unsigned i;for(i=0;i<64;i++)if(cameras[i].cam==cam)break;
    if(i==64){if(next==64){pthread_mutex_unlock(&lock);return;}i=next++;cameras[i].cam=cam;cameras[i].authored=far_v;cameras[i].written=far_v;}
    if(far_v!=cameras[i].written)cameras[i].authored=far_v;
    float reduced=fmaxf(near_v*2.f,cameras[i].authored*0.5f);
    memcpy(&bits,&reduced,4);ST32(cam+0x144,bits);cameras[i].written=reduced;
    if(logged++<8)rt_log("Android Low graphics: scene camera far %.1f -> %.1f (0.5x distance)",cameras[i].authored,reduced);
    pthread_mutex_unlock(&lock);
}

// The placement grid compares sqrt(dx*dx+dz*dz) with the type's signed
// distance limit here. Negative/special limits have already branched away.
// Reduce the transient float threshold, leaving type data and save state alone.
void pokopia_quality_cell(Cpu*c){
    if(!cfg_bool("TOTK_LOW_END"))return;
    uint32_t bits=(uint32_t)c->v[3];float limit;memcpy(&limit,&bits,4);
    if(!isfinite(limit)||limit<=0)return;
    float reduced=limit*0.5f;memcpy(&bits,&reduced,4);c->v[3]=bits;
    static unsigned calls;
    if(__atomic_fetch_add(&calls,1,__ATOMIC_RELAXED)<8)
        rt_log("Android Low graphics: placement cell draw distance %.1f -> %.1f",limit,reduced);
}
