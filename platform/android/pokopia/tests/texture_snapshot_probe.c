// Exact equality is essential: dirty-page hints are never permission to ignore
// changed image bytes. Exercise changed/padded bytes, allocation and lifetime.
#include "texture_snapshot.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    uint8_t source[8192]={0};uint64_t live=0;TextureSnapshot a={0},b={0};
    assert(!texture_snapshot_equal(&a,source,sizeof source));
    const void *captured=texture_snapshot_capture(&a,source,sizeof source,&live,sizeof source);
    assert(captured!=source&&live==sizeof source);
    assert(texture_snapshot_equal(&a,source,sizeof source));
    for(size_t i=0;i<sizeof source;i++){
        source[i]^=1;
        assert(!texture_snapshot_equal(&a,source,sizeof source));
        source[i]^=1;
    }
    source[4096]=7;
    captured=texture_snapshot_capture(&a,source,sizeof source,&live,sizeof source);
    assert(((const uint8_t*)captured)[4096]==7);
    source[4096]=9;assert(((const uint8_t*)captured)[4096]==7);
    assert(!texture_snapshot_equal(&a,source,sizeof source));
    assert(texture_snapshot_capture(&b,source,sizeof source,&live,sizeof source)==source);
    assert(!b.bytes&&live==sizeof source);
    texture_snapshot_release(&a,&live);assert(live==0);
    assert(texture_snapshot_capture(&b,source,sizeof source,&live,sizeof source)!=source);
    assert(texture_snapshot_equal(&b,source,sizeof source));
    texture_snapshot_release(&b,&live);texture_snapshot_release(&b,&live);assert(live==0);
    puts("TEXTURE_SNAPSHOT: PASS (every byte mutation detected; stable captured bytes; budget/lifetime)");
}
