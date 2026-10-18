#include "recomp.h"
#include <assert.h>
#include <math.h>
#include <string.h>
extern void alpha_mod_host_frame(float);
extern void __wrap_f_0030A700(Context*);
static unsigned calls;
void __real_f_0030A700(Context*c){calls++;c->r[15]=c->r[14];}
void __real_f_00393740(Context*c){(void)c;}
void __real_f_001483A4(Context*c){(void)c;}
void __real_f_00315DD4(Context*c){(void)c;}
int main(void){
    unsigned char page[4096]={0};unsigned char *pages[2]={0,page};
    Context c={0};c.read_pages=pages;c.write_pages=pages;
    const unsigned parameters=0x1200;memcpy(page+0x11c,&parameters,4);
    float p[4]={32,100000,5.f/3,.659734f};memcpy(page+0x204,p,sizeof(p));
    c.r[0]=0x1100;c.r[1]=0x1300;c.r[14]=0x12345678;c.r[15]=0x30a700;
    Context before=c;
    alpha_mod_host_frame(16.f/9);__wrap_f_0030A700(&c);
    float aspect;memcpy(&aspect,page+0x20c,4);assert(fabsf(aspect-16.f/9)<1e-6f);
    assert(calls==1&&c.r[15]==before.r[14]);
    c.r[15]=before.r[15];assert(!memcmp(&c,&before,sizeof(c)));
    alpha_mod_host_frame(5.f/3);__wrap_f_0030A700(&c);
    memcpy(&aspect,page+0x20c,4);assert(fabsf(aspect-5.f/3)<1e-6f);
    p[2]=4.f/3;memcpy(page+0x204,p,sizeof(p));c.r[15]=before.r[15];
    alpha_mod_host_frame(16.f/9);__wrap_f_0030A700(&c);
    assert(!memcmp(page+0x204,p,sizeof(p))); // Bottom4:3 never touched.
    p[2]=5.f/3;memcpy(page+0x204,p,sizeof(p));c.r[15]=before.r[15];
    unsigned char *readonly[2]={0,0};c.write_pages=readonly;
    __wrap_f_0030A700(&c);assert(!memcmp(page+0x204,p,sizeof(p)));
    c.r[15]=before.r[15];c.r[0]=0xfffffff0;__wrap_f_0030A700(&c);
    assert(calls==5); // Invalid spans still delegate unchanged to retail.
}
