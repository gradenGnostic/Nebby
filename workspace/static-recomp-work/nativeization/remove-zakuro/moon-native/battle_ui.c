/* Moon EUR v1.0: intercept native battle layout passes, not scanout pixels.
 * Retail ABI/layout provenance: local Moon reconstruction and disassembly.
 * Design references (no donor code copied): OOT3DHud native layout routing,
 * gen1recomp-ds-mod layer composition; retail retains all input ownership.
 */
#include "recomp.h"
#include "battle_ui.h"
#include "battle_pane.h"
#include "../../../native-renderer/moon_adapter/battle_canvas.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static uint32_t base,size,manager;
static void (*publish)(uint32_t);
static void (*publish_page)(uint32_t);
static void (*publish_touch)(uint32_t);
static uint32_t (*policy_query)(void);
static struct {uint32_t owner,tag,work,core,role,selected,n;
    struct{uint32_t id,bound,part;} buttons[16];} pages[32];
static unsigned count;
static struct {uint32_t core,top,role;} queued_layouts[128];
static unsigned queued_count;
static uint32_t active_page;
static struct {uint32_t tls,role,bottom,hud;} draw_scope[16];
static int setting(const char*name){const char*v=getenv(name);return v&&!strcmp(v,"1");}
static int enabled(void){return (setting("NEBBY_BATTLE_HUD")||setting("NEBBY_MOD_SINGLE_SCREEN"))&&
    !setting("NEBBY_DETACHED_SCREENS")&&(!policy_query||policy_query());}
static int readword(Context*c,uint32_t a,uint32_t*out){
    if(a>UINT32_MAX-3)return 0;
    uint8_t b[4];for(unsigned i=0;i<4;i++){
        const uint8_t*p=c->read_pages[(a+i)>>12];if(!p)return 0;b[i]=p[(a+i)&4095];
    }memcpy(out,b,4);return 1;
}
/* UIView::GetLayoutWork 48d384 -> G2DUtil48ee3c: owner+60 owns
 * the array at g2d+14, count at+18, eight bytes per LytWk entry.
 * A page owns background/shadow layouts as well as its button layout. */
static int view_owns_core(Context*c,uint32_t owner,uint32_t core){
    uint32_t g2d,entries,n;
    if(owner>UINT32_MAX-0x60||!readword(c,owner+0x60,&g2d)||
       !g2d||g2d>UINT32_MAX-0x18||!readword(c,g2d+0x14,&entries)||
       !readword(c,g2d+0x18,&n)||n>64||(uint64_t)entries+n*8>UINT32_MAX)return 0;
    for(unsigned i=0;i<n;i++){
        uint32_t work,base_core;
        if(readword(c,entries+i*8,&work)&&work&&work<=UINT32_MAX-4&&
           readword(c,work+4,&base_core)&&base_core==core)return 1;
    }return 0;
}
static int owns_core(Context*c,unsigned page,uint32_t core){
    return pages[page].core==core||view_owns_core(c,pages[page].owner,core);
}
static int battle_hud_core(Context*c,uint32_t core){
    uint32_t literal,registry;
    if(!readword(c,0x00357644,&literal)||!readword(c,literal,&registry)||registry>UINT32_MAX-0x80)return 0;
    for(unsigned slot=0;slot<=32;slot++){
        uint32_t view,tag;
        if(readword(c,registry+slot*4,&view)&&view&&readword(c,view,&tag)&&
           tag==base+0x104ff8&&view_owns_core(c,view,core))return 1;
    }return 0;
}
/* The verified Battle HUD owns HP plates AND the message. Only descendants
 * of its Plt_Msg Parts (not arbitrary Window_00/TextBox names) may move. */
static int message_descendant(Context*c,uint32_t pane){
    for(unsigned depth=0;depth<32&&pane;depth++){
        uint32_t tag,parent;if(pane>UINT32_MAX-0x9b||!readword(c,pane,&tag))return 0;
        if(tag==0x00615fc8){
            char name[29]={0};
            for(unsigned j=0;j<7;j++){uint32_t v;if(!readword(c,pane+0x80+j*4,&v))return 0;memcpy(name+4*j,&v,4);}
            if(!strcmp(name,"Plt_Msg"))return 1;
        }
        if(!readword(c,pane+12,&parent)||parent==pane)return 0;
        pane=parent;
    }return 0;
}
static void publish_pane_center(Context*c,uint32_t pane,uint32_t role,uint32_t id){
    if(!publish_touch||pane>UINT32_MAX-0x77)return;
    BattlePane geometry={0};uint32_t word;int valid=1;
    if(readword(c,pane+0x3c,&word))memcpy(&geometry.width,&word,4);else valid=0;
    if(readword(c,pane+0x40,&word))memcpy(&geometry.height,&word,4);else valid=0;
    if(readword(c,pane+0x44,&word))geometry.origin=word>>24;else valid=0;
    for(unsigned k=0;k<12&&valid;k++){
        if(readword(c,pane+0x48+k*4,&word))memcpy(geometry.matrix+k,&word,4);else valid=0;
    }
    uint16_t x=0,y=0;valid=valid&&battle_pane_touch(&geometry,&x,&y);
    publish_touch(role|(id<<4)|((uint32_t)x<<8)|((uint32_t)y<<17)|((uint32_t)valid<<25));
}
int moon_battle_projection(Context*c,uint32_t core,float p[16]){
    if(!c->tls)return 0;
    unsigned at=0;for(;at<16;at++)if(!draw_scope[at].tls||draw_scope[at].tls==c->tls)break;
    if(at==16)return 0;
    draw_scope[at].tls=c->tls;draw_scope[at].role=0;
    draw_scope[at].bottom=0;draw_scope[at].hud=0;
    if(!enabled()||!base)return 0;
    if(policy_query&&(policy_query()&4)&&p[1]==2.f/240&&p[4]==-2.f/400&&p[15]==1.f)
        draw_scope[at].hud=battle_hud_core(c,core);
    /* The shared weather/background UIView has no button manager. Identify
     * its native bottom camera, never the top scene's 400-wide camera. */
    draw_scope[at].bottom=p[1]==2.f/240&&p[4]==-2.f/320&&p[15]==1.f;
    for(unsigned i=0;i<count;i++){
        uint32_t tag;
        if(readword(c,pages[i].owner,&tag)&&tag==pages[i].tag&&owns_core(c,i,core)&&battle_canvas_projection(p)){
            draw_scope[at].role=pages[i].role;
            static unsigned logged;if(logged++<4)fprintf(stderr,"BATTLE_CANVAS core=%08x role=%u\n",core,pages[i].role);
            return 1;
        }
    }
    for(unsigned i=0;i<queued_count;i++)if(queued_layouts[i].core==core&&!queued_layouts[i].top&&
        draw_scope[at].bottom&&battle_canvas_projection_rect(p,queued_layouts[i].role==2?battle_moves_canvas():battle_canvas())){
        draw_scope[at].role=queued_layouts[i].role;return 1;
    }
    return 0;
}
int moon_battle_picture(Context*c){
    if(!enabled()||!base||c->thumb||c->r[15]!=0x002A79B8)return 0;
    static uint32_t seen[256];static unsigned used;
    const uint32_t pane=c->r[0];if(pane>UINT32_MAX-0xa4)return 0;
    char name[29]={0};uint32_t bits,tag=0;float w=0,h=0;
    for(unsigned i=0;i<7;i++)if(readword(c,pane+0x80+i*4,&bits))memcpy(name+i*4,&bits,4);
    if(readword(c,pane+0x3c,&bits))memcpy(&w,&bits,4);
    if(readword(c,pane+0x40,&bits))memcpy(&h,&bits,4);
    readword(c,pane,&tag);
    uint32_t table=0,draw=0,active_role=0,bottom=0;
    for(unsigned i=0;i<16;i++)if(draw_scope[i].tls==c->tls){active_role=draw_scope[i].role;bottom=draw_scope[i].bottom;}
    if((active_role||bottom)&&tag==0x00616108&&readword(c,c->r[1],&table)&&table<=UINT32_MAX-8&&
       readword(c,table+8,&draw)&&draw==0x002A08A8){
        const int battle_background=!strcmp(name,"Battle_BG_01")||!strcmp(name,"BG_White4x4")||
            !strcmp(name,"BG_Wether_normal_00")||!strcmp(name,"BG_Wether_normal_01")||
            !strcmp(name,"Battle_Care_a")||!strcmp(name,"Battle_Care_a_00")||
            (active_role==6&&!strcmp(name,"Btn_00")&&w==16&&h==16);
        const int background=battle_background||(active_role&&(!strcmp(name,"BG_Shadow_01")||!strcmp(name,"BG_1of2_Bottom")||
            !strcmp(name,"BG_Patern_00")||(!strcmp(name,"BG_01")&&w==320&&h==240)||
            (active_role==1&&(!strcmp(name,"poke_icon")||(!strcmp(name,"BG_00")&&w==68&&h==44)))));
        if(background){
            static unsigned dropped;if(dropped++<12)fprintf(stderr,"BATTLE_BACKGROUND_DROP name=%s role=%u\n",name,active_role);
            c->r[15]=c->r[14];return 1;
        }
    }
    if(setting("NEBBY_BATTLE_PANE_TRACE")){
        for(unsigned i=0;i<used;i++)if(seen[i]==pane)return 0;
        if(used==256)return 0;seen[used++]=pane;
        fprintf(stderr,"BATTLE_PICTURE pane=%08x tag=%08x name=%s size=%g,%g lr=%08x role=%u\n",pane,tag,name,w,h,c->r[14],active_role);
    }return 0;
}
/* Draw-only affine relocation. Native pane tree, animation, bounds and input
 * state are never edited. Restore the computed matrix after each visitor. */
int moon_battle_pane_begin(Context*c,uint32_t pane,uint32_t saved[12]){
    if(!enabled()||!base||pane>UINT32_MAX-0xa0)return 0;
    uint32_t scope=0,bottom=0,hud=0;
    for(unsigned i=0;i<16;i++)if(draw_scope[i].tls==c->tls){scope=draw_scope[i].role;bottom=draw_scope[i].bottom;hud=draw_scope[i].hud;}
    char name[29]={0};for(unsigned i=0;i<7;i++){uint32_t v;if(!readword(c,pane+0x80+i*4,&v))return 0;memcpy(name+4*i,&v,4);}
    const int message=hud&&message_descendant(c,pane);
    const int cursor=bottom&&!strcmp(name,"Common_Cursor_L");
    /* Bounding panes are not drawn and may retain an identity world matrix.
     * Use the verified button Part's drawn BG_Thick child AFTER native matrix
     * calculation, never its stale hidden bounding-pane transform. */
    if(scope==1&&!strcmp(name,"BG_Thick")){
        uint32_t parent,tag;
        if(readword(c,pane,&tag)&&tag==0x00616108&&readword(c,pane+12,&parent))
            for(unsigned i=0;i<count;i++)if(pages[i].role==1)
                for(unsigned j=0;j<pages[i].n;j++)if(pages[i].buttons[j].id<4&&pages[i].buttons[j].part==parent)
                    publish_pane_center(c,pane,1,pages[i].buttons[j].id);
    }
    const int compact=active_page==1&&policy_query&&(policy_query()&2);
    if(compact&&(scope==1||scope==6||cursor))return -1;
    if(!message){
        if(scope!=1&&!cursor)return 0;
        // Original-art fallback and other pages retain the real native draw path.
        if(scope==1)return active_page==1?0:-1;
        if(!cursor||(active_page!=1&&active_page!=2))return 0;
    }
    const BattleCanvas message_canvas={0.f,.17f,.78f,.78f};
    BattleCanvas dest=message?message_canvas:active_page==1?battle_canvas():battle_moves_canvas();
    float matrix[12];
    for(unsigned i=0;i<12;i++){
        const uint32_t a=pane+0x48+i*4;
        if(!readword(c,a,saved+i))return 0;
        for(unsigned b=0;b<4;b++)if(!c->write_pages[(a+b)>>12])return 0;
        memcpy(matrix+i,saved+i,4);if(!isfinite(matrix[i]))return 0;
    }
    for(unsigned i=0;i<4;i++)matrix[i]*=dest.width;
    for(unsigned i=4;i<8;i++)matrix[i]*=dest.height;
    matrix[3]+=(dest.x+dest.width*.5f-.5f)*(message?400.f:320.f);
    matrix[7]+=(.5f-dest.y-dest.height*.5f)*240.f;
    for(unsigned i=0;i<12;i++){uint32_t v;memcpy(&v,matrix+i,4);mem_write32(c,pane+0x48+i*4,v);}
    if(message){static unsigned logged;if(logged++<3)fprintf(stderr,"MOON_BATTLE_MESSAGE_SEPARATED pane=%08x name=%s\n",pane,name);}
    return 1;
}
void moon_battle_pane_end(Context*c,uint32_t pane,const uint32_t saved[12]){
    for(unsigned i=0;i<12;i++)mem_write32(c,pane+0x48+i*4,saved[i]);
}
void moon_battle_observer(void(*observer)(uint32_t)){publish=observer;}
void moon_battle_policy_query(uint32_t(*query)(void)){policy_query=query;}
void moon_battle_page_observer(void(*observer)(uint32_t)){publish_page=observer;}
void moon_battle_touch_observer(void(*observer)(uint32_t)){publish_touch=observer;}
void moon_battle_module(uint32_t b,uint32_t s){
    if(!enabled()){
        manager=0;memset(draw_scope,0,sizeof draw_scope);
        if(publish)publish(0);if(publish_page)publish_page(0);
    }
    if(base!=b||size!=s){base=b;size=s;count=0;manager=0;queued_count=0;active_page=0;memset(draw_scope,0,sizeof draw_scope);if(publish)publish(0);
        if(publish_page)publish_page(0);
        if(enabled())fprintf(stderr,"MOON_BATTLE_MODULE base=%08x size=%08x\n",b,s);}
}
static uint32_t role(uint32_t tag){
    if(tag<base)return 0;
    switch(tag-base){case 0x105318:return 1;case 0x10548c:return 2;
        case 0x1052a4:return 3;case 0x1055b0:return 4;
        case 0x105130:case 0x1053bc:return 5;default:return 0;}
}
static void capture_page(Context*c){
    if(enabled()&&!c->thumb&&(c->r[15]==0x002E6C68||c->r[15]==0x002E6D24)&&base&&
       c->r[14]>=base&&(uint64_t)c->r[14]<(uint64_t)base+size){
        uint32_t tag,n,core;
        if(readword(c,c->r[0],&tag)&&role(tag)&&
           readword(c,c->r[13],&n)&&n&&n<=16&&
           c->r[2]<=UINT32_MAX-4&&readword(c,c->r[2]+4,&core)&&core){
            unsigned i;for(i=0;i<count;i++)if(pages[i].owner==c->r[0])break;
            if(i<32){if(i==count)count++;pages[i].owner=c->r[0];pages[i].tag=tag;
                pages[i].work=c->r[2];pages[i].core=core;pages[i].role=role(tag);
                pages[i].selected=UINT32_MAX;
                pages[i].n=0;
                if(c->r[3]&&c->r[3]<=UINT32_MAX-n*36){
                    for(unsigned row=0;row<n;row++){
                        uint32_t id,bound,part;
                        if(readword(c,c->r[3]+row*36,&id)&&id<16&&
                           readword(c,c->r[3]+row*36+8,&bound)&&bound){
                            unsigned at=pages[i].n++;
                            pages[i].buttons[at].id=id;
                            pages[i].buttons[at].bound=bound;
                            pages[i].buttons[at].part=readword(c,c->r[3]+row*36+4,&part)?part:0;
                        }
                    }
                }
                fprintf(stderr,"MOON_BATTLE_PAGE role=%u owner=%08x work=%08x buttons=%u\n",role(tag),c->r[0],c->r[2],n);
                // Observe native Parts identities, not guessed command IDs.
                if(role(tag)==1&&c->r[3]&&c->r[3]<=UINT32_MAX-n*36){
                    for(unsigned row=0;row<n;row++){
                        uint32_t id,part,bound;const uint32_t a=c->r[3]+row*36;
                        if(!readword(c,a,&id)||!readword(c,a+4,&part)||!readword(c,a+8,&bound)||
                           !part||part>UINT32_MAX-0x98)continue;
                        char name[25]={0};
                        for(unsigned j=0;j<6;j++){uint32_t bits;if(!readword(c,part+0x80+j*4,&bits))break;memcpy(name+j*4,&bits,4);}
                        fprintf(stderr,"MOON_BATTLE_PART id=%u part=%08x bound=%08x native_name=%s\n",id,part,bound,name);
                    }
                }
            }
        }
    }
}
extern void __real_f_002E6C68(Context*);
extern void __real_f_002E6D24(Context*);
void __wrap_f_002E6C68(Context*c){capture_page(c);__real_f_002E6C68(c);}
void __wrap_f_002E6D24(Context*c){capture_page(c);__real_f_002E6D24(c);}
void moon_battle_queue(Context*c){
    if(!enabled()||c->thumb||c->r[15]!=0x003113F4)return;
    /* Verified per-battle-frame top-HUD queue precedes lower pages. Clear
     * visibility there, so party/animations cannot retain a stale root. */
    if(base&&c->r[2]==0&&c->r[14]==base+0x98304){
        active_page=0;if(publish_page)publish_page(0);
    }
    uint32_t entries,work,flags;
    if(c->r[0]>UINT32_MAX-0x14||!readword(c,c->r[0]+0x14,&entries)||
       c->r[3]>1023||(uint64_t)entries+c->r[3]*8>UINT32_MAX-7||
       !readword(c,entries+c->r[3]*8,&work)||
       !readword(c,entries+c->r[3]*8+4,&flags)||
       (flags&255)!=1||!(flags&0xff00))return;
    /* Battle-owned G2D submissions also contain move/PP and shared cursor
     * layouts without a CreateButtonManager call. Never move a layout also
     * queued on top: that is the genuine HP/message HUD. */
    if(base&&c->r[14]>=base&&(uint64_t)c->r[14]<(uint64_t)base+size&&
       (c->r[2]==0||c->r[2]==2)&&work<=UINT32_MAX-4){
        uint32_t core;
        if(readword(c,work+4,&core)&&core){
            unsigned at=0;for(;at<queued_count;at++)if(queued_layouts[at].core==core)break;
            if(at<128){if(at==queued_count){queued_count++;queued_layouts[at].core=core;queued_layouts[at].top=0;queued_layouts[at].role=c->r[14]==base+0xa13c0?2:6;}
                if(c->r[2]==0)queued_layouts[at].top=1;}
        }
    }
    if(c->r[2]!=2)return;
    /* Verified live MoveSelect lower-layout queue caller: Battle+a13c0.
     * It follows the command layout in the actual draw queue. */
    if(base&&c->r[14]==base+0xa13c0){active_page=2;if(publish_page)publish_page(2|(0xffffffu<<8));}
    for(unsigned i=0;i<count;i++){
        uint32_t tag;
        if(work==pages[i].work&&readword(c,pages[i].owner,&tag)&&tag==pages[i].tag){
            active_page=pages[i].role;
            if(pages[i].role==1&&pages[i].owner<=UINT32_MAX-0x278){
                uint32_t selected;
                if(readword(c,pages[i].owner+0x278,&selected)&&selected!=pages[i].selected){
                    static unsigned transitions;
                    if(transitions++<64)fprintf(stderr,"MOON_BATTLE_NATIVE_SELECTION owner=%08x id=%u\n",pages[i].owner,selected);
                    pages[i].selected=selected;
                }
            }
            if(publish_page){
                uint32_t selection=pages[i].role==1?pages[i].selected:UINT32_MAX;
                if(selection>0xfffffe)selection=0xffffff;
                publish_page(pages[i].role|(selection<<8));
            }
            if(publish_touch)for(unsigned j=0;j<pages[i].n;j++){
                if(pages[i].role==1&&pages[i].buttons[j].id<4)continue;
                uint32_t pane=pages[i].buttons[j].bound,word;
                BattlePane geometry={0};int valid=pane<=UINT32_MAX-0x77;
                if(valid&&readword(c,pane+0x3c,&word))memcpy(&geometry.width,&word,4);else valid=0;
                if(valid&&readword(c,pane+0x40,&word))memcpy(&geometry.height,&word,4);else valid=0;
                if(valid&&readword(c,pane+0x44,&word))geometry.origin=word>>24;else valid=0;
                for(unsigned k=0;k<12&&valid;k++){
                    if(readword(c,pane+0x48+k*4,&word))memcpy(geometry.matrix+k,&word,4);else valid=0;
                }
                uint16_t x=0,y=0;
                valid=valid&&battle_pane_touch(&geometry,&x,&y);
                publish_touch(pages[i].role|(pages[i].buttons[j].id<<4)|
                    ((uint32_t)x<<8)|((uint32_t)y<<17)|((uint32_t)valid<<25));
            }
            manager=c->r[1];return;
        }
    }
}
extern void __real_f_0030B5D0(Context*);
void __wrap_f_0030B5D0(Context*c){
    if(enabled()&&publish&&!c->thumb&&c->r[15]==0x0030A210&&manager&&c->r[0]==manager){
        uint32_t top,bottom,path,tag,color,depth;
        if(readword(c,0x00673C28,&top)&&readword(c,0x00673C30,&bottom)&&
           bottom&&top&&c->r[2]==bottom){
            manager=0;
            if(c->r[1]<=UINT32_MAX-0x88&&readword(c,c->r[1]+0x88,&path)&&
               path<=UINT32_MAX-0x10&&readword(c,path,&tag)&&tag==0x0061A254&&
               readword(c,path+12,&color)&&readword(c,path+16,&depth)&&!color&&!depth){
                c->r[2]=top;if(publish)publish(1);
                static unsigned routed;if(routed++<4)fprintf(stderr,"MOON_BATTLE_NATIVE_PASS manager=%08x target=%08x\n",c->r[0],top);
            }else {static unsigned rejected;if(rejected++<8)
                fprintf(stderr,"MOON_BATTLE_ROUTE_REJECT explicit_or_invalid_target\n");}
        }
    }__real_f_0030B5D0(c);
}
