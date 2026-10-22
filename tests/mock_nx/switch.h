/* Only the audout API used by the production adapter, for its host test. */
#pragma once
#include <stddef.h>
#include <stdint.h>
typedef uint32_t u32;
typedef uint64_t u64;
typedef u32 Result;
typedef u32 Handle;
#define CUR_PROCESS_HANDLE 0xFFFF8001u
enum { InfoType_CoreMask = 0 };
Result svcGetInfo(u64 *out,u32 id,Handle handle,u64 sub_id);
u32 svcGetCurrentProcessorNumber(void);
#define R_FAILED(r) ((r)!=0)
#define R_SUCCEEDED(r) ((r)==0)
#define MAKERESULT(module,error) ((u32)(module)|((u32)(error)<<9))
enum { Module_Libnx=345, LibnxError_OutOfMemory=2, LibnxError_BadInput=3 };
typedef enum { PcmFormat_Invalid=0, PcmFormat_Int16=2 } PcmFormat;
typedef struct AudioOutBuffer AudioOutBuffer;
struct AudioOutBuffer { AudioOutBuffer *next; void *buffer; u64 buffer_size,data_size,data_offset; };
Result audoutInitialize(void);
void audoutExit(void);
Result audoutStartAudioOut(void);
Result audoutStopAudioOut(void);
u32 audoutGetSampleRate(void);
u32 audoutGetChannelCount(void);
PcmFormat audoutGetPcmFormat(void);
Result audoutAppendAudioOutBuffer(AudioOutBuffer *buffer);
Result audoutGetReleasedAudioOutBuffer(AudioOutBuffer **buffer,u32 *count);
void armDCacheFlush(void *memory,size_t bytes);
u64 armGetSystemTick(void);
u64 armTicksToNs(u64 ticks);
typedef struct { void *impl; } RMutex;
typedef struct { void *impl; } Thread;
typedef void (*ThreadFunc)(void *);
void rmutexInit(RMutex *mutex);
void rmutexLock(RMutex *mutex);
void rmutexUnlock(RMutex *mutex);
Result threadCreate(Thread *thread,ThreadFunc entry,void *arg,void *stack,size_t size,int priority,int core);
Result threadStart(Thread *thread);
Result threadWaitForExit(Thread *thread);
Result threadClose(Thread *thread);
void svcSleepThread(int64_t ns);
