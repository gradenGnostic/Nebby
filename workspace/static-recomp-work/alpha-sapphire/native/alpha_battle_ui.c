/* Alpha Sapphire EUR Rev2, native-layout experimental battle presentation.
 * Original code, MIT. No Moon addresses or pane/object layouts are imported.
 * Static provenance: b7f9ce60 decoded code, 33b840 reads LytWk+4 and
 * creates a28-byte button table;14d060 owns the14d78c draw entry;
 * 14d78c uses core r4/display r6/camera index r8;14d800 copies projection
 * through15eb30 to core+18. Runtime visual validation remains outstanding.
 * Reuses Moon's title-neutral canvas/inverse-touch presentation contract.
 */
#include "recomp.h"
#include "../../native-renderer/moon_adapter/battle_canvas.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static uint32_t module_base,module_size;
static struct {uint32_t work,core,owner,tag;} layouts[64];
static unsigned layout_count;
static uint32_t redirected_core,redirected_tls;
static void (*route)(uint32_t),(*page)(uint32_t);
static uint32_t (*policy)(void);
static int setting(const char*key){const char*v=getenv(key);return v&&!strcmp(v,"1");}
static int enabled(void){return module_base&&setting("NEBBY_ALPHA_BATTLE_UI")&&
    setting("NEBBY_MOD_SINGLE_SCREEN")&&!setting("NEBBY_DETACHED_SCREENS")&&(!policy||policy());}
static int read_span(Context*c,uint32_t a,void*out,unsigned n){
    if(!c->read_pages||a>UINT32_MAX-n)return 0;
    for(unsigned i=0;i<n;i++){const uint8_t*p=c->read_pages[(a+i)>>12];if(!p)return 0;((uint8_t*)out)[i]=p[(a+i)&4095];}return 1;
}
static int word(Context*c,uint32_t a,uint32_t*out){return read_span(c,a,out,4);}
static int in_module(uint32_t p){return p>=module_base&&(uint64_t)p<(uint64_t)module_base+module_size;}
static int live(Context*c,unsigned i){uint32_t core,tag;return word(c,layouts[i].work+4,&core)&&
    core==layouts[i].core&&word(c,layouts[i].owner,&tag)&&tag==layouts[i].tag;}
static int known(Context*c,uint32_t value,int core){
    for(unsigned i=0;i<layout_count;i++)if((core?layouts[i].core:layouts[i].work)==value&&live(c,i))return 1;
    return 0;
}
static int bottom_projection(Context*c,uint32_t core,uint32_t camera,float p[16]){
    uint32_t bottom;
    if(core>UINT32_MAX-0xa8||camera>2||!word(c,core+0xa4,&bottom)||!bottom)return 0;
    const uint32_t offset=0x78+(camera==2?0:camera*112);
    return bottom<=UINT32_MAX-offset-64&&read_span(c,bottom+offset,p,64)&&
        fabsf(p[1]-2.f/240)<1e-6f&&fabsf(p[4]+2.f/320)<1e-6f&&battle_canvas_projection(p);
}
void alpha_battle_observers(void(*r)(uint32_t),void(*p)(uint32_t),uint32_t(*q)(void)){route=r;page=p;policy=q;}
void alpha_battle_module(uint32_t base,uint32_t size){
    if(base!=module_base||size!=module_size){module_base=base;module_size=size;layout_count=0;redirected_core=0;if(route)route(0);if(page)page(0);}
    if(!enabled()){if(route)route(0);if(page)page(0);}
}
extern void __real_f_0033B840(Context*);
void __wrap_f_0033B840(Context*c){
    if(enabled()&&!c->thumb&&c->r[15]==0x33b840){
        uint32_t tag,core,n;const uint32_t work=c->r[1],owner=c->r[0];
        if(owner&&work<=UINT32_MAX-4&&word(c,owner,&tag)&&
           (in_module(tag)||in_module(c->r[14]))&&word(c,work+4,&core)&&core&&
           word(c,c->r[13],&n)&&n&&n<=16){
            unsigned i=0;for(;i<layout_count;i++)if(layouts[i].work==work)break;
            if(i<64){if(i==layout_count)++layout_count;
                layouts[i].work=work;layouts[i].core=core;layouts[i].owner=owner;layouts[i].tag=tag;
                fprintf(stderr,"ALPHA_BATTLE_LAYOUT work=%08x core=%08x buttons=%u\n",work,core,n);
            }
        }
    }
    __real_f_0033B840(c);
}
extern void __real_f_0014D060(Context*);
void __wrap_f_0014D060(Context*c){
    if(!c->thumb&&c->r[15]==0x14d78c){
        redirected_core=0;float p[16];
        if(enabled()&&c->r[1]==1&&known(c,c->r[0],1)&&bottom_projection(c,c->r[0],c->r[2],p)){
        /* Retail performs the same draw on the top display. Input hitboxes
         * and the native pane tree are untouched. Unknown layouts stay put. */
        redirected_core=c->r[0];redirected_tls=c->tls;c->r[1]=0;
        if(route)route(1);
        if(page)page(7); // Original-art canvas; no guessed command IDs.
        }
    }
    __real_f_0014D060(c);
}
extern void __real_f_0015EB30(Context*);
void __wrap_f_0015EB30(Context*c){
    const uint32_t core=c->r[4],info=c->r[0],caller=c->r[14];
    const int selected=enabled()&&!c->thumb&&c->r[15]==0x15eb30&&
        caller==0x14d804&&core<=UINT32_MAX-0xa8&&info==core+0x14&&
        c->r[6]==0&&redirected_core==core&&redirected_tls==c->tls&&known(c,core,1);
    float p[16];const int valid=selected&&bottom_projection(c,core,c->r[8],p);
    __real_f_0015EB30(c);
    if(!valid||c->exit||c->r[15]!=caller)return;
    /* Write only the refreshed draw-copy, never a retained camera matrix. */
    for(unsigned i=0;i<64;i++)if(!c->write_pages||!c->write_pages[(info+4+i)>>12])return;
    for(unsigned i=0;i<64;i++)c->write_pages[(info+4+i)>>12][(info+4+i)&4095]=((uint8_t*)p)[i];
}
