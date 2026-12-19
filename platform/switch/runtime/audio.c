/* Native Switch output for already-mixed native CTR DSP PCM. No GPU calls,
 * blocking producer playback waits, guest timing changes or borrowed spans.
 * A dedicated output worker keeps audout serviced during synchronous graphics. */
#include <switch.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdatomic.h>
#include "audio.h"
#include "audio_queue.h"
#ifndef NEBBY_MOON_BATTLE_AUDIO_FIX
#include "audio_stretch.h"
#endif

#define SLOT_COUNT 4u
#define OUTPUT_FRAMES 960u /* 20 ms at 48 kHz; 80 ms of owned output */
static unsigned char storage[SLOT_COUNT][0x1000] __attribute__((aligned(0x1000)));
static AudioOutBuffer buffers[SLOT_COUNT];
static unsigned char busy[SLOT_COUNT];
static MoonAudioQueue queue;
#ifndef NEBBY_MOON_BATTLE_AUDIO_FIX
static MoonAudioStretch stretch;
#endif
static int initialized,failed,nonzero_logged;
static atomic_int ready,stopping;
static Mutex queue_mutex;
static Thread output_thread;
static int thread_created,thread_started;
static uint64_t submitted,released,errors,last_report;
static uint64_t last_poll,max_poll_gap_ns;
static uint64_t max_render_ns;
extern void nebby_switch_log(const char*,size_t);
static void audio_log(const char* fmt,...) {
    char text[640];va_list a;va_start(a,fmt);int n=vsnprintf(text,sizeof(text),fmt,a);va_end(a);
    if(n>0)nebby_switch_log(text,(size_t)n<sizeof(text)?(size_t)n:sizeof(text)-1);
}
static void report(void) {
    struct {uint64_t produced,nonzero,output,silence,underruns,dropped;uint32_t peak;size_t count;} stats;
    mutexLock(&queue_mutex);
    stats.produced=queue.produced;stats.nonzero=queue.nonzero;stats.peak=queue.peak;stats.count=queue.count;
    stats.output=queue.output;stats.silence=queue.silence;stats.underruns=queue.underruns;stats.dropped=queue.dropped;
    mutexUnlock(&queue_mutex);
#ifdef NEBBY_MOON_BATTLE_AUDIO_FIX
    const unsigned ratio=1000;
    const uint64_t grains=0,restarts=0;
#else
    const unsigned ratio=stretch.speed_milli;
    const uint64_t grains=stretch.grains,restarts=stretch.restarts;
#endif
    audio_log("SWITCH_MOON_AUDIO pcm_frames=%llu nonzero_frames=%llu peak=%u queued_native=%zu output_frames=%llu silence_frames=%llu underruns=%llu dropped_native=%llu submitted=%llu released=%llu errors=%llu ready=%d worker_max_gap_us=%llu stretch_ratio_milli=%u stretch_grains=%llu stretch_restarts=%llu stretch_render_max_us=%llu",
        (unsigned long long)stats.produced,(unsigned long long)stats.nonzero,stats.peak,stats.count,
        (unsigned long long)stats.output,(unsigned long long)stats.silence,
        (unsigned long long)stats.underruns,(unsigned long long)stats.dropped,
        (unsigned long long)submitted,(unsigned long long)released,(unsigned long long)errors,ready,
        (unsigned long long)(max_poll_gap_ns/1000),ratio,
        (unsigned long long)grains,(unsigned long long)restarts,
        (unsigned long long)(max_render_ns/1000));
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
        uint64_t render_begin=armGetSystemTick();
        mutexLock(&queue_mutex);
#ifdef NEBBY_MOON_BATTLE_AUDIO_FIX
        moon_audio_queue_render(&queue,(int16_t*)storage[n],OUTPUT_FRAMES);
#else
        moon_audio_stretch_render(&stretch,&queue,(int16_t*)storage[n],OUTPUT_FRAMES);
#endif
        uint64_t produced=queue.produced,nonzero=queue.nonzero;
        uint32_t peak=queue.peak;
        mutexUnlock(&queue_mutex);
        uint64_t render_ns=armTicksToNs(armGetSystemTick()-render_begin);
        if(render_ns>max_render_ns)max_render_ns=render_ns;
        if(nonzero && !nonzero_logged){nonzero_logged=1;audio_log("SWITCH_MOON_AUDIO_FIRST_NONZERO pcm_frames=%llu peak=%u",(unsigned long long)produced,peak);}
        armDCacheFlush(storage[n],sizeof(storage[n]));
        Result rc=audoutAppendAudioOutBuffer(&buffers[n]);
        if(R_FAILED(rc)){fail("append",rc);return;}
        busy[n]=1;++submitted;
    }
}
static void output_iteration(void) {
    uint64_t tick=armGetSystemTick();
    if(last_poll){uint64_t gap=armTicksToNs(tick-last_poll);if(gap>max_poll_gap_ns)max_poll_gap_ns=gap;}
    last_poll=tick;
#ifndef NEBBY_MOON_BATTLE_AUDIO_FIX
    mutexLock(&queue_mutex);
    uint64_t produced=queue.produced;
    mutexUnlock(&queue_mutex);
    moon_audio_stretch_delivery(&stretch,produced,armTicksToNs(tick));
#endif
    pump();
    if(armTicksToNs(tick-last_report)>=5000000000ULL){report();last_report=tick;}
}
static void output_worker(void* arg) {
    (void)arg;
    while(!atomic_load(&stopping) && atomic_load(&ready)) {
        output_iteration();
        svcSleepThread(2000000); /* output worker only; guest CPU never waits */
    }
}
#ifdef NEBBY_AUDIO_TEST
void nebby_audio_test_poll(void) {output_iteration();}
#endif
int nebby_switch_audio_init(void) {
    if(initialized)return ready?0:-1;
    moon_audio_queue_init(&queue);
#ifndef NEBBY_MOON_BATTLE_AUDIO_FIX
    moon_audio_stretch_init(&stretch);
#endif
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
#ifdef NEBBY_MOON_BATTLE_AUDIO_FIX
    audio_log("SWITCH_MOON_AUDIO_INIT backend=audout source_rate=32728.498046875 output_rate=48000 channels=2 format=s16 slots=4 block_frames=960 prebuffer_native=2048 capacity_native=16384 blocking_waits=0 output_worker=1 poll_ms=2 stretch=off conversion=fixed_rate guest_timing=unchanged");
#else
    audio_log("SWITCH_MOON_AUDIO_INIT backend=audout source_rate=32728.498046875 output_rate=48000 channels=2 format=s16 slots=4 block_frames=960 prebuffer_native=4096 capacity_native=16384 blocking_waits=0 output_worker=1 poll_ms=2 stretch=wsola pitch=preserve guest_timing=unchanged");
#endif
    pump();
    if(!ready)return -1;
    atomic_store(&stopping,0);
    rc=threadCreate(&output_thread,output_worker,NULL,NULL,0x10000,0x2b,-2);
    if(R_FAILED(rc)){fail("thread-create",rc);return -1;}
    thread_created=1;
    rc=threadStart(&output_thread);
    if(R_FAILED(rc)){fail("thread-start",rc);return -1;}
    thread_started=1;
    return 0;
}
void nebby_switch_audio_push(const int16_t* pcm,size_t frames) {
    if(!ready)return;
    if((frames && !pcm) || frames>4096)return;
    mutexLock(&queue_mutex);
    moon_audio_queue_push(&queue,pcm,frames);
    mutexUnlock(&queue_mutex);
}
void nebby_switch_audio_exit(void) {
    atomic_store(&stopping,1);
    if(thread_started){threadWaitForExit(&output_thread);thread_started=0;}
    if(thread_created){threadClose(&output_thread);thread_created=0;}
    if(initialized) {
        ready=0;
        Result rc=audoutStopAudioOut();if(R_FAILED(rc) && !failed)fail("stop",rc);
        audoutExit();initialized=0;
        memset(busy,0,sizeof(busy));
    }
    report();
}
