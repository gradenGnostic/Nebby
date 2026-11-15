/* Native Switch output for already-mixed native CTR DSP PCM. No GPU calls,
 * blocking playback waits, guest timing changes, worker or borrowed spans. */
#include <switch.h>
#include <stdio.h>
#include <stdarg.h>
#include "audio.h"
#include "audio_queue.h"

#define SLOT_COUNT 4u
#define OUTPUT_FRAMES 480u /* 10 ms at 48 kHz */
static unsigned char storage[SLOT_COUNT][0x1000] __attribute__((aligned(0x1000)));
static AudioOutBuffer buffers[SLOT_COUNT];
static unsigned char busy[SLOT_COUNT];
static MoonAudioQueue queue;
static int initialized,ready,failed,nonzero_logged;
static uint64_t submitted,released,errors,last_report;
extern void nebby_switch_log(const char*,size_t);
static void audio_log(const char* fmt,...) {
    char text[640];va_list a;va_start(a,fmt);int n=vsnprintf(text,sizeof(text),fmt,a);va_end(a);
    if(n>0)nebby_switch_log(text,(size_t)n<sizeof(text)?(size_t)n:sizeof(text)-1);
}
static void report(void) {
    audio_log("SWITCH_MOON_AUDIO pcm_frames=%llu nonzero_frames=%llu peak=%u queued_native=%zu output_frames=%llu silence_frames=%llu underruns=%llu dropped_native=%llu submitted=%llu released=%llu errors=%llu ready=%d",
        (unsigned long long)queue.produced,(unsigned long long)queue.nonzero,queue.peak,queue.count,
        (unsigned long long)queue.output,(unsigned long long)queue.silence,
        (unsigned long long)queue.underruns,(unsigned long long)queue.dropped,
        (unsigned long long)submitted,(unsigned long long)released,(unsigned long long)errors,ready);
}
static void fail(const char* operation,Result rc) {
    ++errors;ready=0;failed=1;
    audio_log("SWITCH_MOON_AUDIO_ERROR operation=%s result=%08x graphics_continues=1",operation,rc);
    /* In-flight buffers remain static and untouched until audoutExit closes
       the session. Never recycle merely because a service operation failed. */
}
static void pump(void) {
    if(!ready)return;
    for(unsigned n=0;n<SLOT_COUNT;++n) {
        AudioOutBuffer* done=NULL;u32 count=0;
        Result rc=audoutGetReleasedAudioOutBuffer(&done,&count);
        if(R_FAILED(rc)){fail("get-released",rc);return;}
        if(!count)break;
        unsigned slot=0;while(slot<SLOT_COUNT && done!=&buffers[slot])++slot;
        if(count!=1 || slot==SLOT_COUNT || !busy[slot]){fail("released-buffer-ownership",0xffffffffu);return;}
        busy[slot]=0;++released;
    }
    for(unsigned n=0;n<SLOT_COUNT;++n) {
        if(busy[n])continue;
        moon_audio_queue_render(&queue,(int16_t*)storage[n],OUTPUT_FRAMES);
        armDCacheFlush(storage[n],sizeof(storage[n]));
        Result rc=audoutAppendAudioOutBuffer(&buffers[n]);
        if(R_FAILED(rc)){fail("append",rc);return;}
        busy[n]=1;++submitted;
    }
}
int nebby_switch_audio_init(void) {
    if(initialized)return ready?0:-1;
    moon_audio_queue_init(&queue);
    Result rc=audoutInitialize();
    if(R_FAILED(rc)){fail("initialize",rc);return -1;}
    initialized=1;
    if(audoutGetSampleRate()!=48000 || audoutGetChannelCount()!=2 || audoutGetPcmFormat()!=PcmFormat_Int16) {
        fail("unsupported-format",0xffffffffu);return -1;
    }
    for(unsigned n=0;n<SLOT_COUNT;++n) {
        buffers[n]=(AudioOutBuffer){.buffer=storage[n],.buffer_size=sizeof(storage[n]),.data_size=OUTPUT_FRAMES*2*sizeof(int16_t)};
    }
    rc=audoutStartAudioOut();
    if(R_FAILED(rc)){fail("start",rc);return -1;}
    ready=1;last_report=armGetSystemTick();
    audio_log("SWITCH_MOON_AUDIO_INIT backend=audout source_rate=32728.498046875 output_rate=48000 channels=2 format=s16 slots=4 block_frames=480 prebuffer_native=2048 capacity_native=16384 blocking_waits=0");
    pump();return ready?0:-1;
}
void nebby_switch_audio_push(const int16_t* pcm,size_t frames) {
    if(!ready)return;
    if((frames && !pcm) || frames>4096){fail("invalid-pcm-span",0xffffffffu);return;}
    moon_audio_queue_push(&queue,pcm,frames);
    if(queue.nonzero && !nonzero_logged){nonzero_logged=1;audio_log("SWITCH_MOON_AUDIO_FIRST_NONZERO pcm_frames=%llu peak=%u",(unsigned long long)queue.produced,queue.peak);}
    pump();
    uint64_t tick=armGetSystemTick();
    if(armTicksToNs(tick-last_report)>=5000000000ULL){report();last_report=tick;}
}
void nebby_switch_audio_exit(void) {
    if(initialized) {
        ready=0;
        Result rc=audoutStopAudioOut();if(R_FAILED(rc) && !failed)fail("stop",rc);
        audoutExit();initialized=0;
        memset(busy,0,sizeof(busy));
    }
    report();
}
