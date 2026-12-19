#pragma once
#include <stddef.h>
#include <stdint.h>
typedef uint32_t Result;
typedef uint32_t u32;
#define R_FAILED(rc) ((rc)!=0)
typedef enum {PcmFormat_Int16=2,PcmFormat_Float=5} PcmFormat;
typedef struct AudioOutBuffer {
    struct AudioOutBuffer* next;void* buffer;uint64_t buffer_size,data_size,data_offset;
} AudioOutBuffer;
Result audoutInitialize(void);
void audoutExit(void);
u32 audoutGetSampleRate(void);
u32 audoutGetChannelCount(void);
PcmFormat audoutGetPcmFormat(void);
Result audoutStartAudioOut(void);
Result audoutStopAudioOut(void);
Result audoutGetReleasedAudioOutBuffer(AudioOutBuffer**,u32*);
Result audoutAppendAudioOutBuffer(AudioOutBuffer*);
void armDCacheFlush(void*,size_t);
uint64_t armGetSystemTick(void);
uint64_t armTicksToNs(uint64_t);
typedef int Mutex;
typedef struct {void (*entry)(void*);void* arg;} Thread;
void mutexLock(Mutex*);
void mutexUnlock(Mutex*);
Result threadCreate(Thread*,void(*)(void*),void*,void*,size_t,int,int);
Result threadStart(Thread*);
Result threadWaitForExit(Thread*);
Result threadClose(Thread*);
void svcSleepThread(int64_t);
