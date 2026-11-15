#include <switch.h>
#include "audio.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char* mode="ok";
static AudioOutBuffer* owned[4];
static unsigned char snapshots[4][0x1000];
static unsigned appends,release_budget,closes,nonzero_buffers,errors,init_calls;
static uint64_t tick;
static void unchanged(void) {
    for(unsigned i=0;i<4;++i)if(owned[i])assert(!memcmp(owned[i]->buffer,snapshots[i],owned[i]->buffer_size));
}
Result audoutInitialize(void){++init_calls;return !strcmp(mode,"init-fail")?123:0;}
void audoutExit(void){unchanged();++closes;memset(owned,0,sizeof(owned));}
u32 audoutGetSampleRate(void){return 48000;}
u32 audoutGetChannelCount(void){return 2;}
PcmFormat audoutGetPcmFormat(void){return !strcmp(mode,"format-fail")?PcmFormat_Float:PcmFormat_Int16;}
Result audoutStartAudioOut(void){return !strcmp(mode,"start-fail")?123:0;}
Result audoutStopAudioOut(void){unchanged();return 0;}
Result audoutGetReleasedAudioOutBuffer(AudioOutBuffer** out,u32* count) {
    unchanged();*out=NULL;*count=0;
    if(!strcmp(mode,"release-fail"))return 123;
    if(release_budget)for(unsigned i=0;i<4;++i)if(owned[i]){
        *out=owned[i];*count=1;owned[i]=NULL;--release_budget;break;
    }
    return 0;
}
Result audoutAppendAudioOutBuffer(AudioOutBuffer* b) {
    unchanged();
    if(!strcmp(mode,"append-fail") && appends==1)return 123;
    assert(b->buffer_size==4096 && b->data_size==480*2*sizeof(int16_t));
    assert(((uintptr_t)b->buffer&4095)==0);
    for(unsigned i=0;i<4;++i)assert(owned[i]!=b);
    unsigned slot=0;while(slot<4 && owned[slot])++slot;assert(slot<4);
    owned[slot]=b;memcpy(snapshots[slot],b->buffer,b->buffer_size);++appends;
    const int16_t* samples=b->buffer;
    if(samples[0] || samples[1]){assert(samples[0]==1000 && samples[1]==-1000);++nonzero_buffers;}
    return 0;
}
void armDCacheFlush(void* b,size_t n){assert(((uintptr_t)b&4095)==0 && n==4096);}
uint64_t armGetSystemTick(void){tick+=5000000;return tick;}
uint64_t armTicksToNs(uint64_t v){return v;}
void nebby_switch_log(const char* s,size_t n){if(n>=23 && strstr(s,"SWITCH_MOON_AUDIO_ERROR"))++errors;}
int main(int argc,char** argv) {
    if(argc>1)mode=argv[1];
    // Disabled sink accepts calls without touching the service.
    nebby_switch_audio_push(NULL,0);assert(init_calls==0);
    int result=nebby_switch_audio_init();
    if(strcmp(mode,"ok")) {
        assert(result<0 && errors==1);
        unsigned before=appends;nebby_switch_audio_push(NULL,0);assert(appends==before);
        nebby_switch_audio_exit();assert(closes==(!strcmp(mode,"init-fail")?0u:1u));
        puts("audio output: failure stays silent, never reuses in-flight memory, cleans session");return 0;
    }
    assert(result==0 && appends==4);
    int16_t input[160*2];for(unsigned i=0;i<160;++i){input[i*2]=1000;input[i*2+1]=-1000;}
    for(unsigned i=0;i<30;++i)nebby_switch_audio_push(input,160);
    assert(appends==4); // no slot reused before the service releases it
    memset(input,0,sizeof(input));release_budget=4;nebby_switch_audio_push(NULL,0);
    assert(appends==8 && nonzero_buffers==4 && errors==0);
    for(unsigned i=0;i<20;++i){release_budget=1;nebby_switch_audio_push(NULL,0);}
    unchanged();nebby_switch_audio_exit();assert(closes==1);
    puts("audio output: real sink routes owned PCM, aligned buffers/cache flush, release-only reuse and nonblocking underrun passed");
}
