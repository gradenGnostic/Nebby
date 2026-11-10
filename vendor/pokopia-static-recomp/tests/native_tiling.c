// Independent byte-address fixtures for both console GOB layouts.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "tex.h"
#ifndef RT_NATIVE_TILING
#define RT_NATIVE_TILING 0
#endif
int main(void) {
    uint8_t storage[2048], linear[2048], actual[2048], output[2048], seen[2048]={0};
    for(unsigned y=0;y<16;y++) for(unsigned x=0;x<128;x++) {
        unsigned inner=(x&15)|((y&1)<<4)|((x&32)<<3)|((y&4)<<5);
        inner |= RT_NATIVE_TILING ? ((x&16)<<2)|((y&2)<<4) : ((x&16)<<1)|((y&2)<<5);
        unsigned expected=(x/64)*1024+(y/8)*512+inner;
        assert(nvn_bl_offset(x,y,0,128,16,1,0)==expected);
        assert(!seen[expected]++);
        linear[y*128+x]=(uint8_t)((x*17+y*43)^(x>>2));
        storage[expected]=linear[y*128+x];
    }
    tex_bl_copy(storage,actual,128,128,16,1,1,0,1);
    assert(!memcmp(linear,actual,sizeof actual));
    memset(output,0,sizeof output);
    tex_bl_copy(output,linear,128,128,16,1,1,0,0);
    assert(!memcmp(storage,output,sizeof output));
    printf("%s GOB layout: all 2048 addresses and both copy directions passed\n", RT_NATIVE_TILING ? "Switch 2" : "Switch 1");
}
