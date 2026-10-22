/* Exercise the real worker and buffer owner with a device clock and threads.
 * The main thread deliberately does no game stepping while sound continues. */
#undef NDEBUG
#include <assert.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdio.h>
#include <switch.h>
#include "audio_pull_nx.h"
#include "audio_lock.h"
#include "audio_nx.h"

typedef struct { pthread_t thread; ThreadFunc entry; void *arg; int started; } HostThread;
static int fail_create, fail_start, fail_append, device_open;
static int fail_explicit_core, core_query_failure, create_calls, tried_cores[4];
static u64 allowed_cores = 7;
static u32 main_core;
static unsigned render_calls;
static struct { AudioOutBuffer *buffer; int16_t snapshot[2048]; uint64_t end_ns; } queue[6];
static unsigned queued;

static uint64_t now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

void svcSleepThread(int64_t ns)
{
    struct timespec t = {ns / 1000000000, ns % 1000000000};
    nanosleep(&t, NULL);
}

void rmutexInit(RMutex *m)
{
    if (m->impl) {
        assert(pthread_mutex_destroy(m->impl) == 0);
        free(m->impl);
    }
    m->impl = malloc(sizeof(pthread_mutex_t));
    assert(m->impl);
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    assert(pthread_mutex_init(m->impl, &attr) == 0);
    pthread_mutexattr_destroy(&attr);
}
void rmutexLock(RMutex *m) { assert(pthread_mutex_lock(m->impl) == 0); }
void rmutexUnlock(RMutex *m) { assert(pthread_mutex_unlock(m->impl) == 0); }
static void *start_thread(void *arg)
{
    HostThread *t = arg;
    t->entry(t->arg);
    return NULL;
}
Result threadCreate(Thread *t, ThreadFunc entry, void *arg, void *stack, size_t size, int priority, int core)
{
    (void)stack; (void)size; (void)priority;
    /* Match libnx threadCreate's documented core argument, not a POSIX mask. */
    assert(core == -2 || (core >= 0 && core <= 3));
    if (create_calls < 4) tried_cores[create_calls] = core;
    create_calls++;
    if (core != -2) {
        assert(core < 3 && (u32)core != main_core && (allowed_cores & (UINT64_C(1) << core)));
    }
    if (fail_create || (fail_explicit_core && core != -2)) { return 42; }
    HostThread *h = calloc(1, sizeof(*h));
    assert(h); h->entry = entry; h->arg = arg; t->impl = h;
    return 0;
}
Result svcGetInfo(u64 *out, u32 id, Handle handle, u64 sub_id)
{
    assert(id == InfoType_CoreMask && handle == CUR_PROCESS_HANDLE && sub_id == 0);
    if (core_query_failure) return 44;
    *out = allowed_cores;
    return 0;
}
u32 svcGetCurrentProcessorNumber(void) { return main_core; }
Result threadStart(Thread *t)
{
    if (fail_start) { return 43; }
    HostThread *h = t->impl;
    assert(pthread_create(&h->thread, NULL, start_thread, h) == 0);
    h->started = 1;
    return 0;
}
Result threadWaitForExit(Thread *t)
{
    HostThread *h = t->impl;
    assert(h && h->started);
    assert(pthread_join(h->thread, NULL) == 0);
    h->started = 0;
    return 0;
}
Result threadClose(Thread *t)
{
    HostThread *h = t->impl;
    assert(h && !h->started); free(h); t->impl = NULL;
    return 0;
}

void ico_diag_log(const char *fmt, ...) { (void)fmt; }
void armDCacheFlush(void *p, size_t n) { assert(p && n == 4096); }
static void check_buffers(void)
{
    for (unsigned i = 0; i < queued; i++) {
        assert(!memcmp(queue[i].buffer->buffer, queue[i].snapshot,
                       (size_t)queue[i].buffer->data_size));
    }
}
Result audoutInitialize(void) { assert(!device_open); device_open = 1; return 0; }
void audoutExit(void) { assert(device_open); check_buffers(); device_open = 0; queued = 0; }
Result audoutStartAudioOut(void) { assert(device_open); return 0; }
Result audoutStopAudioOut(void) { check_buffers(); return 0; }
u32 audoutGetSampleRate(void) { return 48000; }
u32 audoutGetChannelCount(void) { return 2; }
PcmFormat audoutGetPcmFormat(void) { return PcmFormat_Int16; }
Result audoutAppendAudioOutBuffer(AudioOutBuffer *b)
{
    check_buffers();
    if (fail_append) { return 44; }
    assert(queued < 6 && b->data_size == 480 * 4);
    uint64_t end = now_ns();
    if (queued && queue[queued - 1].end_ns > end) { end = queue[queued - 1].end_ns; }
    queue[queued].buffer = b;
    queue[queued].end_ns = end + 10000000;
    memcpy(queue[queued].snapshot, b->buffer, (size_t)b->data_size);
    queued++;
    return 0;
}
Result audoutGetReleasedAudioOutBuffer(AudioOutBuffer **b, u32 *count)
{
    check_buffers(); *b = NULL; *count = 0;
    if (queued && queue[0].end_ns <= now_ns()) {
        *b = queue[0].buffer; *count = 1;
        memmove(queue, queue + 1, (--queued) * sizeof(queue[0]));
    }
    return 0;
}
static void render(int16_t *samples, int frames)
{
    ico_audio_lock(); /* Nested takes must be legal, as in the original driver. */
    assert(frames == 480);
    for (int i = 0; i < frames; i++) { samples[2 * i] = 12000; samples[2 * i + 1] = -9000; }
    __atomic_add_fetch(&render_calls, 1, __ATOMIC_RELAXED);
    ico_audio_unlock();
}
int main(void)
{
    assert(ico_nx_audio_pull_open(render) == 0);
    assert(create_calls == 1 && tried_cores[0] == 2);
    svcSleepThread(220000000); /* A blocked graphics/main thread cannot starve audio. */
    unsigned count = __atomic_load_n(&render_calls, __ATOMIC_RELAXED);
    assert(count >= 10 && count <= 35); /* Device-paced, not an unbounded producer. */
    ico_audio_lock(); svcSleepThread(40000000); ico_audio_unlock();
    svcSleepThread(60000000);
    assert(__atomic_load_n(&render_calls, __ATOMIC_RELAXED) > count);
    ico_nx_audio_pull_close();
    const struct { u64 mask; u32 main; int want; } core_cases[] = {
        {7,2,1}, {3,0,1}, {5,0,2}, {1,0,-2}, {4,2,-2}, {8,0,-2}, {0,0,-2}
    };
    for (unsigned i=0; i<sizeof(core_cases)/sizeof(core_cases[0]); i++) {
        allowed_cores = core_cases[i].mask; main_core = core_cases[i].main; create_calls = 0;
        assert(ico_nx_audio_pull_open(render) == 0);
        assert(create_calls == 1 && tried_cores[0] == core_cases[i].want);
        ico_nx_audio_pull_close();
    }
    allowed_cores = 7; main_core = 0; create_calls = 0; core_query_failure = 1;
    assert(ico_nx_audio_pull_open(render) == 0);
    assert(create_calls == 1 && tried_cores[0] == -2);
    ico_nx_audio_pull_close(); core_query_failure = 0;
    create_calls = 0; fail_explicit_core = 1;
    assert(ico_nx_audio_pull_open(render) == 0);
    assert(create_calls == 2 && tried_cores[0] == 2 && tried_cores[1] == -2);
    ico_nx_audio_pull_close(); fail_explicit_core = 0;
    count = __atomic_load_n(&render_calls, __ATOMIC_RELAXED);
    svcSleepThread(30000000);
    assert(!ico_nx_audio_pull_active() && !device_open && queued == 0);
    assert(__atomic_load_n(&render_calls, __ATOMIC_RELAXED) == count);
    ico_nx_audio_pull_close();
    fail_create = 1; assert(ico_nx_audio_pull_open(render) == -1 && !device_open); fail_create = 0;
    fail_start = 1; assert(ico_nx_audio_pull_open(render) == -1 && !device_open); fail_start = 0;
    fail_append = 1; assert(ico_nx_audio_pull_open(render) == 0);
    svcSleepThread(30000000);
    ico_nx_audio_pull_close(); fail_append = 0;
    assert(!device_open && !ico_nx_audio_pull_active());
    puts("PASS: audio selects another permitted application core, safely falls back, survives blocked main, preserves locks and buffer ownership");
    return 0;
}
