/* Isolated continuation/ABI checks; no retail game code is linked. */
#include "presence.c"
#include <assert.h>
static uint8_t memory[0x40000];
static uint8_t *pages[0x40];
static unsigned calls;
static void yield_service(Context*c){
    ++calls;
    assert(c->r[0]==11&&c->r[3]==44);
    uint32_t stack_arg=0;assert(word(c,c->r[13],&stack_arg)&&stack_arg==55);
    c->r[0]=123;c->r[15]=0x123404;c->exit=EXIT_SVC;c->svc=0x22;
    c->vfp[0]=0xbeef;
}
static void finish(Context*c){++calls;c->r[0]=89;c->r[15]=c->r[14];}
int main(void){
    for(unsigned i=0;i<0x40;++i)pages[i]=memory+i*4096;
    uint32_t vfp[32]={0xabcdef},fpscr=7;
    Context c={0};c.read_pages=pages;c.write_pages=pages;c.vfp=vfp;c.fpscr=&fpscr;c.r[13]=0x18000;c.r[15]=0x0040D2F8;c.r[14]=0x87654;c.r[5]=987;c.tls=0x200;c.budget=500;
    appearance_block=0x20000;task_allowed=1;
    uint32_t args[6]={11,22,33,44,55,66},out=0;
    assert(!invoke_args(&c,yield_service,0x123400,args,&out));
    assert(task_active&&c.exit==EXIT_SVC&&c.svc==0x22&&c.r[15]==0x123404&&c.vfp[0]==0xbeef);
    c.r[15]=0x0040D2F8;c.r[0]=77;c.tls=0x400;
    moon_presence_resume(&c);assert(task_active&&c.r[0]==77);
    c.tls=0x200;c.budget=999;moon_presence_resume(&c);
    assert(!task_active&&task_complete&&c.r[13]==0x18000&&c.r[14]==0x87654&&c.r[5]==987&&c.exit==0&&c.budget==999&&vfp[0]==0xabcdef&&fpscr==7);
    assert(invoke_args(&c,yield_service,0x123400,args,&out)&&out==77&&calls==1&&!task_complete);
    task_allowed=0;
    assert(invoke_args(&c,finish,0x123500,args,&out)&&out==89&&c.r[5]==987&&c.r[15]==0x0040D2F8&&calls==2);
    puts("presence guest continuation checks passed");
}
