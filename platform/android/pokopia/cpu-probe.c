// Tests real ARM64 host helpers and the fiber switch used by Pokopia.
#include "cpu.h"
#include "simd.h"
#include "platform/platform.h"
#include <assert.h>
#include <stdio.h>
static PlatFiber *parent;
static volatile int progress;
static void child(void *arg) {
 assert(arg==(void*)0x1234);progress=1;plat_fiber_switch(parent);
 progress=2;plat_fiber_switch(parent);__builtin_trap();
}
int main(void) {
 Cpu c={0};
 c.fpcr=1u<<22; rt_fpcr_sync(&c);
 assert(fb_s(slow_s(&c,FOP_ADD,1.0f,0x1p-24f,0))==0x3f800001u);
 c.fpcr=2u<<22;rt_fpcr_sync(&c);
 assert(fb_s(slow_s(&c,FOP_ADD,-1.0f,-0x1p-24f,0))==0xbf800001u);
 c.fpcr=FPCR_FZ;rt_fpcr_sync(&c);assert(rt_get_fpcr()&FPCR_FZ);
 assert(fb_s(flush_s(fv_s(1)))==0);c.fpcr=0;rt_fpcr_sync(&c);
 assert(!(rt_get_fpcr()&FPCR_FZ));
 printf("ARM64_FP_ROUNDING_FZ=PASS\n");
 parent=plat_fiber_self();PlatFiber *f=plat_fiber_new(1<<20,child,(void*)0x1234);assert(f);
 plat_fiber_switch(f);assert(progress==1);plat_fiber_switch(f);assert(progress==2);
 plat_fiber_free(f);plat_fiber_unself();printf("ARM64_FIBER_ROUNDTRIP=PASS\n");
 return 0;
}
