/* Run the real output worker concurrently with a producer and fake audout.
 * Playback is clocked at 48 kHz; in-flight ownership is checked on every IPC. */
#define _POSIX_C_SOURCE 200809L
#include <switch.h>
#include "audio.h"
#include <pthread.h>
#include <stdatomic.h>
#include <assert.h>
#include <string.h>
#include <time.h>
#include <stdio.h>
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_t worker;
static AudioOutBuffer* owned[4];
static unsigned char images[4][4096];
static uint64_t due[4],tail;
static atomic_uint appends;
static unsigned joined,closed;
static uint64_t now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000000000+t.tv_nsec;}
void svcSleepThread(int64_t ns){struct timespec t={ns/1000000000,ns%1000000000};nanosleep(&t,NULL);}
void mutexLock(Mutex* m){(void)m;assert(!pthread_mutex_lock(&lock));}
void mutexUnlock(Mutex* m){(void)m;assert(!pthread_mutex_unlock(&lock));}
static void* run(void* p){Thread* t=p;t->entry(t->arg);return NULL;}
Result threadCreate(Thread* t,void(*entry)(void*),void* arg,void* stack,size_t size,int priority,int cpu){
 assert(!stack&&size>=0x8000&&priority==0x2b&&cpu==-2);t->entry=entry;t->arg=arg;return 0;
}
Result threadStart(Thread* t){return pthread_create(&worker,NULL,run,t);}
Result threadWaitForExit(Thread* t){(void)t;++joined;return pthread_join(worker,NULL);}
Result threadClose(Thread* t){(void)t;++closed;return 0;}
static void unchanged(void){for(unsigned i=0;i<4;++i)if(owned[i])assert(!memcmp(images[i],owned[i]->buffer,4096));}
Result audoutInitialize(void){return 0;}
void audoutExit(void){assert(joined);unchanged();}
u32 audoutGetSampleRate(void){return 48000;}
u32 audoutGetChannelCount(void){return 2;}
PcmFormat audoutGetPcmFormat(void){return PcmFormat_Int16;}
Result audoutStartAudioOut(void){return 0;}
Result audoutStopAudioOut(void){assert(joined);unchanged();return 0;}
Result audoutGetReleasedAudioOutBuffer(AudioOutBuffer** out,u32* count){
 unchanged();*out=NULL;*count=0;unsigned first=4;
 for(unsigned i=0;i<4;++i)if(owned[i]&&(first==4||due[i]<due[first]))first=i;
 if(first!=4&&now()>=due[first]){*out=owned[first];*count=1;owned[first]=NULL;}
 return 0;
}
Result audoutAppendAudioOutBuffer(AudioOutBuffer* b){
 unchanged();assert(b->buffer_size==4096&&b->data_size==3840);
 unsigned slot=4;
 for(unsigned i=0;i<4;++i){assert(owned[i]!=b);if(!owned[i])slot=i;}
 assert(slot!=4);owned[slot]=b;memcpy(images[slot],b->buffer,4096);
 uint64_t tick=now();if(tail<tick)tail=tick;tail+=20000000;due[slot]=tail;
 atomic_fetch_add(&appends,1);return 0;
}
void armDCacheFlush(void* p,size_t n){assert(((uintptr_t)p&4095)==0&&n==4096);}
uint64_t armGetSystemTick(void){return now();}
uint64_t armTicksToNs(uint64_t n){return n;}
void nebby_switch_log(const char* s,size_t n){(void)n;assert(!strstr(s,"SWITCH_MOON_AUDIO_ERROR"));}
int main(void){
 assert(nebby_switch_audio_init()==0);
 int16_t pcm[320];for(unsigned i=0;i<320;++i)pcm[i]=(int16_t)(i*71);
 for(unsigned i=0;i<40;++i){nebby_switch_audio_push(pcm,160);svcSleepThread(1000000);}
 unsigned before=atomic_load(&appends);
 svcSleepThread(120000000); // model a synchronous graphics stall, no producer calls
 assert(atomic_load(&appends)>before); // device remains serviced independently
 for(unsigned i=0;i<4000;++i)nebby_switch_audio_push(pcm,160); // concurrent bounded overflow
 nebby_switch_audio_exit();assert(joined==1&&closed==1);
 puts("audio worker: concurrent producer, 120ms producer stall, bounded overflow, release-only reuse and join-before-close passed");
}
