/* Synthetic native ABI fixtures; no game execution or retail assets. */
#include "../workspace/static-recomp-work/alpha-sapphire/native/alpha_battle_ui.c"
#include <assert.h>
static unsigned allowed=1,routed,observed,calls;
static uint32_t query(void){return allowed;}
static void set_route(uint32_t value){routed=value;}
static void set_page(uint32_t value){observed=value;}
void __real_f_0033B840(Context*c){(void)c;calls++;}
void __real_f_0014D060(Context*c){(void)c;calls++;}
void __real_f_0015EB30(Context*c){c->r[15]=c->r[14];calls++;}
static void put(Context*c,uint32_t a,uint32_t v){memcpy(c->write_pages[a>>12]+(a&4095),&v,4);}
int main(void){
    uint8_t memory[9][4096]={0};uint8_t*pages[9];for(unsigned i=0;i<9;i++)pages[i]=memory[i];
    Context c={0};c.read_pages=pages;c.write_pages=pages;c.tls=0x8000;
    setenv("NEBBY_ALPHA_BATTLE_UI","1",1);setenv("NEBBY_MOD_SINGLE_SCREEN","1",1);
    alpha_battle_observers(set_route,set_page,query);alpha_battle_module(0x100000,0x10000);
    put(&c,0x2000,0x100100);put(&c,0x3004,0x4000);put(&c,0x7000,4);put(&c,0x40a4,0x5000);
    float projection[16]={0};projection[1]=2.f/240;projection[4]=-2.f/320;projection[15]=1;
    memcpy(memory[5]+0x78+112,projection,64);
    c.r[0]=0x2000;c.r[1]=0x3000;c.r[13]=0x7000;c.r[15]=0x33b840;
    __wrap_f_0033B840(&c);assert(layout_count==1&&calls==1);
    c.r[0]=0x4000;c.r[1]=1;c.r[2]=1;c.r[15]=0x14d78c;
    __wrap_f_0014D060(&c);assert(c.r[1]==0&&routed==1&&observed==7);
    c.r[0]=0x4014;c.r[4]=0x4000;c.r[6]=0;c.r[8]=1;c.r[15]=0x15eb30;c.r[14]=0x14d804;
    __wrap_f_0015EB30(&c);
    float result[16];assert(read_span(&c,0x4018,result,64));
    assert(fabsf(result[1]-projection[1]*battle_canvas().height)<1e-6f);
    assert(fabsf(result[4]-projection[4]*battle_canvas().width)<1e-6f);
    assert(!memcmp(memory[5]+0x78+112,projection,64));
    // Native top UI and unknown layouts are never redirected.
    for(unsigned i=0;i<3;i++){
        allowed=i!=2;c.r[0]=i==1?0x4100:0x4000;c.r[1]=i?1:0;c.r[2]=1;c.r[15]=0x14d78c;
        __wrap_f_0014D060(&c);assert(c.r[1]==(i?1u:0u));
    }
    allowed=1;alpha_battle_module(0,0);assert(!routed&&!observed&&!layout_count);
    puts("Alpha battle layout ownership, projection, opt-out and ABI: PASS (synthetic)");
}
