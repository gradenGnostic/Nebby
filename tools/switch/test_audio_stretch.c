#include "audio_stretch.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static void run(double rate,int transitions) {
    MoonAudioQueue q,dry;MoonAudioStretch s;
    moon_audio_queue_init(&q);moon_audio_queue_init(&dry);moon_audio_stretch_init(&s);
    int16_t pcm[4096*2],out[960*2],plain[960*2];
    double pending=0;uint64_t source=0,crossings=0,measured=0,quiet=0;
    int previous=0,maxjump=0;uint64_t silence_before=0;
    for(unsigned block=0;block<1000;++block) { // 20 seconds, batched guest production
        double current=transitions?(block<300?.45:block<600?.8:.35):rate;
        pending+=MOON_AUDIO_RATE_NUM/1024.0*current*.02;
        if(block%3==2) {
            size_t count=(size_t)pending;pending-=count;assert(count<=4096);
            for(size_t i=0;i<count;++i) {
                int16_t v=(int16_t)(12000*sin(2*3.141592653589793*440*(source+i)/(MOON_AUDIO_RATE_NUM/1024.0)));
                pcm[2*i]=v;pcm[2*i+1]=-v;
            }
            source+=count;moon_audio_queue_push(&q,pcm,count);moon_audio_queue_push(&dry,pcm,count);
        }
        moon_audio_stretch_delivery(&s,q.produced,1+(uint64_t)block*20000000);
        moon_audio_stretch_render(&s,&q,out,960);moon_audio_queue_render(&dry,plain,960);
        if(block==100)silence_before=q.silence;
        if(block>100)for(unsigned i=0;i<960;++i) {
            int v=out[2*i];assert(out[2*i+1]==-v);
            if(previous<0 && v>=0)++crossings;
            int jump=abs(v-previous);if(jump>maxjump)maxjump=jump;
            previous=v;++measured;if(v==0)++quiet;
        }
        assert(q.count<=MOON_AUDIO_CAPACITY && s.count<=1024);
    }
    double pitch=(double)crossings*48000/measured;
    printf("stretch rate=%.2f transitions=%d pitch=%.2fHz added_silence=%llu dry_silence=%llu maxjump=%d queue=%zu underruns=%llu\n",
        rate,transitions,pitch,(unsigned long long)(q.silence-silence_before),
        (unsigned long long)dry.silence,maxjump,q.count,(unsigned long long)q.underruns);
    assert(pitch>430 && pitch<450); // rate changes must not transpose the 440Hz source
    assert(q.silence-silence_before<measured/100); // <1% artificial silence after warmup
    assert(quiet<measured/50);
    assert(q.dropped==0);
    if(!transitions && rate<.8)assert(dry.silence>measured/5); // reproduces old chopping
}
static void starvation(void) {
    MoonAudioQueue q;MoonAudioStretch s;moon_audio_queue_init(&q);moon_audio_stretch_init(&s);
    int16_t pcm[8192],out[1920];for(unsigned i=0;i<8192;i+=2){pcm[i]=12000;pcm[i+1]=-12000;}
    moon_audio_queue_push(&q,pcm,4096);
    int last=0;unsigned maxstep=0;
    for(unsigned b=0;b<80;++b){
        moon_audio_stretch_render(&s,&q,out,960);
        for(unsigned i=0;i<960;++i){unsigned step=(unsigned)abs(out[2*i]-last);if(step>maxstep)maxstep=step;last=out[2*i];}
    }
    assert(s.starved&&last==0&&maxstep<=100); // short click-free fade, then true silence
    moon_audio_queue_push(&q,pcm,4096);moon_audio_stretch_render(&s,&q,out,960);
    assert(s.restarts==2&&out[0]>0&&out[0]<12000);
    for(unsigned b=0;b<8;++b)moon_audio_queue_push(&q,pcm,4096); // overflow resets alignment safely
    moon_audio_stretch_render(&s,&q,out,960);assert(s.dropped_seen==q.dropped&&q.count<=MOON_AUDIO_CAPACITY);
}
int main(void){setbuf(stdout,NULL);run(.2,0);run(.45,0);run(1,0);run(.45,1);starvation();puts("WSOLA: sustained slow/batched delivery, pitch/stereo preservation, transitions, fades and overflow passed");}
