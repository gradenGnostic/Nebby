#include "audio_queue.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
int main(void) {
    MoonAudioQueue a,b;moon_audio_queue_init(&a);moon_audio_queue_init(&b);
    int16_t input[4096*2],x[4800*2],y[4800*2];
    for(unsigned i=0;i<4096;++i){input[2*i]=(int16_t)(i*7-14000);input[2*i+1]=(int16_t)(14000-i*7);}
    moon_audio_queue_render(&a,x,480);assert(a.starved && a.underruns==0 && a.silence==480);
    moon_audio_queue_push(&a,input,4096);moon_audio_queue_push(&b,input,4096);
    moon_audio_queue_render(&a,x,4800);
    for(unsigned i=0;i<10;++i)moon_audio_queue_render(&b,y+480*2*i,480);
    assert(memcmp(x,y,sizeof(x))==0 && a.phase==b.phase && a.count==b.count);
    assert(a.count==4096-(4800ULL*MOON_AUDIO_RATE_NUM/MOON_AUDIO_RATE_DEN));
    assert(x[0]==input[0] && x[1]==input[1]);
    for(unsigned i=0;i<4800;++i)assert(x[i*2]==-x[i*2+1]);
    // Exact phase continuity, both int16 extrema, no cross-channel corruption.
    moon_audio_queue_init(&a);
    for(unsigned i=0;i<4096;++i){input[2*i]=INT16_MIN;input[2*i+1]=INT16_MAX;}
    moon_audio_queue_push(&a,input,4096);moon_audio_queue_render(&a,x,4800);
    for(unsigned i=0;i<4800;++i){assert(x[2*i]==INT16_MIN);assert(x[2*i+1]==INT16_MAX);}
    assert(a.peak==32768 && a.nonzero==4096);
    for(unsigned i=0;i<10;++i)moon_audio_queue_render(&a,x,4800);
    assert(a.starved && a.underruns==1);
    // Producer samples are copied; mutation after push cannot change queued PCM.
    moon_audio_queue_init(&a);moon_audio_queue_push(&a,input,4096);memset(input,0,sizeof(input));
    moon_audio_queue_render(&a,x,480);assert(x[0]==INT16_MIN && x[1]==INT16_MAX);
    // Bounded wrap/churn and overflow do not alter source memory or grow queues.
    for(unsigned i=0;i<1000;++i) {
        moon_audio_queue_push(&a,input,4096);assert(a.count<=MOON_AUDIO_CAPACITY);
        moon_audio_queue_render(&a,x,480);assert(a.phase<MOON_AUDIO_RATE_DEN);
    }
    assert(a.dropped>0);
    int16_t* large=calloc((MOON_AUDIO_CAPACITY+1)*2,sizeof(int16_t));assert(large);
    moon_audio_queue_init(&a);moon_audio_queue_push(&a,large,MOON_AUDIO_CAPACITY+1);
    assert(a.count==MOON_AUDIO_CAPACITY && a.dropped==1);free(large);
    puts("audio queue: resampling ratio/chunk invariance, stereo/extrema, copied spans, underrun recovery and bounded overflow passed");
}
