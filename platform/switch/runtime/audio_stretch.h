#pragma once
/* Output-only stereo WSOLA. Guest DSP/clock and the exact 48k resampler ratio
 * remain untouched. Fixed synthesis hop preserves pitch; analysis hop follows
 * delivered PCM. Both channels always share one alignment/overlap decision. */
#include "audio_queue.h"
#include <math.h>
#include <limits.h>
#define MOON_STRETCH_HOP 256u
#define MOON_STRETCH_SEARCH 48u
#define MOON_STRETCH_PREBUFFER 4096u
typedef struct {
    int16_t tail[MOON_STRETCH_HOP][2];
    int16_t synth[1024][2];
    size_t head,count;
    uint64_t ideal,phase,dropped_seen;
    int starved,have_tail;
    unsigned gain;
    int16_t last[2];
    double delivery_ratio;
    uint64_t grains,restarts;
    uint64_t rate_tick,rate_produced;
    uint32_t speed_milli;
    unsigned rate_updates;
} MoonAudioStretch;
static inline void moon_audio_stretch_init(MoonAudioStretch* s) {
    memset(s,0,sizeof(*s));s->starved=1;s->delivery_ratio=.5;
}
static inline void moon_audio_stretch_delivery(MoonAudioStretch* s,uint64_t produced,uint64_t now_ns) {
    if(!s->rate_tick){s->rate_tick=now_ns;s->rate_produced=produced;return;}
    uint64_t elapsed=now_ns-s->rate_tick;
    if(elapsed<250000000ULL)return;
    double ratio=(double)(produced-s->rate_produced)*1000000000.0/
        ((double)elapsed*(MOON_AUDIO_RATE_NUM/1024.0));
    ratio=fmax(.10,fmin(1.05,ratio));
    double weight=ratio<s->delivery_ratio?.8:.35;
    s->delivery_ratio=s->rate_updates?(1-weight)*s->delivery_ratio+weight*ratio:ratio;
    ++s->rate_updates;s->rate_tick=now_ns;s->rate_produced=produced;
}
static inline int16_t moon_stretch_at(const MoonAudioQueue* q,size_t offset,unsigned ch) {
    return q->samples[(q->head+offset)%MOON_AUDIO_CAPACITY][ch];
}
static inline int moon_stretch_grain(MoonAudioStretch* s,MoonAudioQueue* q,uint32_t speed) {
    const size_t center=s->ideal>>16;
    const size_t low=center>MOON_STRETCH_SEARCH?center-MOON_STRETCH_SEARCH:0;
    const size_t high=s->have_tail?center+MOON_STRETCH_SEARCH:0;
    if(q->count<high+2*MOON_STRETCH_HOP)return 0;
    size_t best=center;
    if(s->have_tail) {
        uint64_t best_error=UINT64_MAX;
        for(size_t candidate=low;candidate<=high;++candidate) {
            uint64_t error=0;
            for(unsigned i=0;i<MOON_STRETCH_HOP;i+=4)for(unsigned ch=0;ch<2;++ch) {
                int64_t delta=(int64_t)s->tail[i][ch]-moon_stretch_at(q,candidate+i,ch);
                error+=(uint64_t)(delta*delta);
            }
            size_t distance=candidate>center?candidate-center:center-candidate;
            size_t old_distance=best>center?best-center:center-best;
            if(error<best_error || (error==best_error && distance<old_distance)) {
                best_error=error;best=candidate;
            }
        }
    } else best=0;
    for(unsigned i=0;i<MOON_STRETCH_HOP;++i)for(unsigned ch=0;ch<2;++ch) {
        int32_t fresh=moon_stretch_at(q,best+i,ch);
        int32_t value=s->have_tail?
            ((int32_t)s->tail[i][ch]*(int32_t)(MOON_STRETCH_HOP-i)+fresh*(int32_t)i)/(int32_t)MOON_STRETCH_HOP:fresh;
        s->synth[(s->head+s->count+i)%1024][ch]=(int16_t)value;
        s->tail[i][ch]=moon_stretch_at(q,best+MOON_STRETCH_HOP+i,ch);
    }
    s->count+=MOON_STRETCH_HOP;s->have_tail=1;++s->grains;
    // Discard by IDEAL analysis advance, not best-match advance: correlation
    // cannot accumulate tempo drift on periodic/quiet signals.
    s->ideal+=(uint64_t)speed*MOON_STRETCH_HOP;
    size_t advance=s->ideal>>16;
    advance=advance>MOON_STRETCH_SEARCH?advance-MOON_STRETCH_SEARCH:0;
    q->head=(q->head+advance)%MOON_AUDIO_CAPACITY;q->count-=advance;
    s->ideal-=(uint64_t)advance<<16;
    return 1;
}
static inline void moon_audio_stretch_render(MoonAudioStretch* s,MoonAudioQueue* q,int16_t* out,size_t frames) {
    double ratio=s->delivery_ratio;
    double fill=(double)q->count/MOON_STRETCH_PREBUFFER;
    // Drain conservatively when the reserve shrinks: a downward speed change
    // must not empty the queue while the delivery-rate estimator catches up.
    ratio*=fill<1?fmax(.4,.4+.6*fill):fmin(1.25,1.0+.15*(fill-1.0));
    ratio=fmax(.10,fmin(1.05,ratio));
    uint32_t speed=(uint32_t)(ratio*65536.0+.5);
    s->speed_milli=(uint32_t)(ratio*1000.0+.5);
    if(s->dropped_seen!=q->dropped) {
        s->dropped_seen=q->dropped;s->have_tail=0;s->ideal=0;s->count=0;s->phase=0;s->starved=1;
    }
    for(size_t i=0;i<frames;++i) {
        if(s->starved && q->count>=MOON_STRETCH_PREBUFFER) {
            s->starved=0;s->have_tail=0;s->ideal=0;s->phase=0;s->count=0;++s->restarts;
        }
        if(!s->starved && s->count<2 && !moon_stretch_grain(s,q,speed)) {
            s->starved=1;++q->underruns;
        }
        if(s->starved) {
            // Ramp the last emitted sample to zero instead of clicking at the
            // PCM/silence boundary. Never loop/hold old music indefinitely.
            if(s->gain)--s->gain;
            for(unsigned ch=0;ch<2;++ch)out[2*i+ch]=(int16_t)((int32_t)s->last[ch]*(int32_t)s->gain/128);
            ++q->silence;continue;
        }
        if(s->gain<128)++s->gain;
        size_t next=(s->head+1)%1024;
        for(unsigned ch=0;ch<2;++ch) {
            int64_t a=s->synth[s->head][ch],b=s->synth[next][ch];
            int16_t value=(int16_t)(a+(b-a)*(int64_t)s->phase/MOON_AUDIO_RATE_DEN);
            s->last[ch]=value;out[2*i+ch]=(int16_t)((int32_t)value*(int32_t)s->gain/128);
        }
        ++q->output;s->phase+=MOON_AUDIO_RATE_NUM;
        if(s->phase>=MOON_AUDIO_RATE_DEN) {
            s->phase-=MOON_AUDIO_RATE_DEN;s->head=(s->head+1)%1024;--s->count;
        }
    }
}
