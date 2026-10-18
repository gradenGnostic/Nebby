/* Probe contract: observing native UI must never change guest execution. */
#include "recomp.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
extern void __wrap_f_003113F4(Context*);
extern void __wrap_f_00350018(Context*);
static Context before;
static unsigned called;
void __real_f_003113F4(Context *ctx) {
    assert(!memcmp(ctx,&before,sizeof(*ctx)));++called;
}
void __real_f_00350018(Context *ctx) {
    assert(!memcmp(ctx,&before,sizeof(*ctx)));++called;
}
void __real_f_001091B0(Context *ctx) {(void)ctx;}
void __real_f_002A79B8(Context *ctx) {(void)ctx;}
void __real_f_002A0850(Context *ctx) {(void)ctx;}
void __real_f_002A0900(Context *ctx) {(void)ctx;}
int main(void) {
    Context *ctx=calloc(1,sizeof(*ctx));assert(ctx);
    const uint32_t entries[]={0x003113F4,0x003113F8,0x00350018,0x00350048};
    setenv("NEBBY_UI_PROJECTION_TRACE","1",1);
    for(unsigned i=0;i<4;++i)for(unsigned thumb=0;thumb<2;++thumb) {
        ctx->r[15]=entries[i];ctx->r[0]=0xfffffff0;
        ctx->r[1]=0x12345678;ctx->r[14]=0x33333333;ctx->thumb=thumb;
        memcpy(&before,ctx,sizeof(before));
        if(i<2)__wrap_f_003113F4(ctx);else __wrap_f_00350018(ctx);
        assert(!memcmp(ctx,&before,sizeof(*ctx)));
    }
    unsetenv("NEBBY_UI_PROJECTION_TRACE");
    memcpy(&before,ctx,sizeof(before));__wrap_f_00350018(ctx);
    assert(called==9);free(ctx);return 0;
}
