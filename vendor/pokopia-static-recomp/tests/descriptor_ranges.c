#include <assert.h>
#include <stdio.h>
#include "vk.h"
int main(void) {
    VkPipeBinding bindings[3]={{.set=0,.count=2},{.set=0,.count=0},{.set=1,.count=4}};
    VkPipeInfo info={.bindings=bindings,.n_bindings=2};
    uint32_t lo[2],hi[2],d0[2];
    vk_pipe_descriptor_ranges(&info,2,lo,hi,d0);
    assert(lo[0]==0 && hi[0]==2 && lo[1]==2 && hi[1]==2 && d0[1]==3); // shadow pass
    info.n_bindings=3;
    vk_pipe_descriptor_ranges(&info,2,lo,hi,d0);
    assert(hi[0]==2 && hi[1]==3 && d0[1]==3); // both stages, descriptor array
    info.bindings=bindings+2;info.n_bindings=1;
    vk_pipe_descriptor_ranges(&info,2,lo,hi,d0);
    assert(lo[0]==hi[0] && d0[1]==0 && lo[1]==0 && hi[1]==1); // fragment only
    info.bindings=bindings;info.n_bindings=2;
    vk_pipe_descriptor_ranges(&info,1,lo,hi,d0);
    assert(lo[0]==0 && hi[0]==2 && d0[0]==0); // compute
    info.n_bindings=0;
    vk_pipe_descriptor_ranges(&info,2,lo,hi,d0);
    assert(lo[0]==0 && hi[0]==0 && lo[1]==0 && hi[1]==0 && d0[1]==0);
    puts("Descriptor ranges: vertex-only, mixed, fragment-only, compute and empty passed");
}
