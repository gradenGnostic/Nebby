#pragma once
/* Platform-independent, single-producer/consumer-thread PCM queue.
 * Guest DSP mixing/timing is unchanged. 3DS rate = 268111856 / 8192 Hz.
 * Ownership: inputs copied now; output buffers belong to the audout adapter.
 */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define MOON_AUDIO_CAPACITY 16384u
#define MOON_AUDIO_PREBUFFER 2048u
#define MOON_AUDIO_RATE_NUM 33513982u
#define MOON_AUDIO_RATE_DEN 49152000u /* 48000 * 1024 */
typedef struct {
    int16_t samples[MOON_AUDIO_CAPACITY][2];
    size_t head,count;
    uint64_t phase;
    int starved;
    uint64_t produced,nonzero,dropped,underruns,output,silence;
    uint32_t peak;
} MoonAudioQueue;
static inline void moon_audio_queue_init(MoonAudioQueue* q) {
    memset(q,0,sizeof(*q));q->starved=1;
}
static inline void moon_audio_queue_push(MoonAudioQueue* q,const int16_t* pcm,size_t frames) {
    if (!frames || !pcm) return;
    q->produced+=frames;
    for(size_t i=0;i<frames;++i) {
        int32_t a=pcm[2*i],b=pcm[2*i+1];
        if(a || b) ++q->nonzero;
        uint32_t peak=(uint32_t)(a<0?-a:a),other=(uint32_t)(b<0?-b:b);
        if(other>peak)peak=other;
        if(peak>q->peak)q->peak=peak;
    }
    if (frames>=MOON_AUDIO_CAPACITY) {
        size_t skip=frames-MOON_AUDIO_CAPACITY;
        q->dropped+=q->count+skip;pcm+=skip*2;frames=MOON_AUDIO_CAPACITY;
        q->head=0;q->count=0;q->phase=0;
    } else if(q->count+frames>MOON_AUDIO_CAPACITY) {
        size_t skip=q->count+frames-MOON_AUDIO_CAPACITY;
        q->head=(q->head+skip)%MOON_AUDIO_CAPACITY;q->count-=skip;
        q->dropped+=skip;q->phase=0;
    }
    for(size_t i=0;i<frames;++i) {
        size_t tail=(q->head+q->count)%MOON_AUDIO_CAPACITY;
        q->samples[tail][0]=pcm[i*2];q->samples[tail][1]=pcm[i*2+1];++q->count;
    }
}
static inline void moon_audio_queue_render(MoonAudioQueue* q,int16_t* out,size_t frames) {
    memset(out,0,frames*2*sizeof(*out));
    for(size_t i=0;i<frames;++i) {
        if(q->starved) {
            if(q->count<MOON_AUDIO_PREBUFFER) {q->silence+=frames-i;break;}
            q->starved=0;q->phase=0;
        }
        if(q->count<2) {
            q->starved=1;++q->underruns;q->silence+=frames-i;break;
        }
        size_t next=(q->head+1)%MOON_AUDIO_CAPACITY;
        for(unsigned ch=0;ch<2;++ch) {
            int64_t a=q->samples[q->head][ch],b=q->samples[next][ch];
            out[i*2+ch]=(int16_t)(a+(b-a)*(int64_t)q->phase/MOON_AUDIO_RATE_DEN);
        }
        ++q->output;
        q->phase+=MOON_AUDIO_RATE_NUM;
        while(q->phase>=MOON_AUDIO_RATE_DEN) {
            q->phase-=MOON_AUDIO_RATE_DEN;
            q->head=(q->head+1)%MOON_AUDIO_CAPACITY;--q->count;
        }
    }
}
