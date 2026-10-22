/* Feed audout on its own clock, even while the game waits for the GPU.
 * The original audio_lock API protects every SPU2/driver access. */
#include <switch.h>
#include "audio_pull_nx.h"
#include "audio_lock.h"
#include "audio_nx.h"
#include "diag_host.h"

#define FRAMES 480                 /* 10 ms at 48 kHz */
#define QUEUED_BLOCKS 3             /* about 30 ms of device lead */

static RMutex audio_mutex;
static Thread audio_thread;
static IcoAudioRender render_block;
static int running, thread_created, thread_started;

static void lock_audio(void *user)
{
    (void)user;
    rmutexLock(&audio_mutex);
}

static void unlock_audio(void *user)
{
    (void)user;
    rmutexUnlock(&audio_mutex);
}

static void audio_main(void *user)
{
    (void)user;
    int16_t samples[FRAMES * 2];
    while (__atomic_load_n(&running, __ATOMIC_ACQUIRE)) {
        int queued = ico_nx_audio_queue_depth();
        if (queued < 0) {
            break;
        }
        if (queued >= QUEUED_BLOCKS) {
            svcSleepThread(2000000);
            continue;
        }
        ico_audio_lock();
        render_block(samples, FRAMES);
        ico_audio_unlock();
        ico_nx_audio_push(samples, FRAMES);
    }
    __atomic_store_n(&running, 0, __ATOMIC_RELEASE);
}

int ico_nx_audio_pull_active(void)
{
    return __atomic_load_n(&running, __ATOMIC_ACQUIRE);
}

void ico_nx_audio_pull_close(void)
{
    __atomic_store_n(&running, 0, __ATOMIC_RELEASE);
    if (thread_created) {
        if (thread_started) {
            threadWaitForExit(&audio_thread);
            thread_started = 0;
        }
        threadClose(&audio_thread);
        thread_created = 0;
    }
    ico_audio_lock_install(NULL, NULL, NULL);
    render_block = NULL;
    ico_nx_audio_close();
}

int ico_nx_audio_pull_open(IcoAudioRender render)
{
    if (thread_created || !render || ico_nx_audio_open() != 0) {
        return -1;
    }
    rmutexInit(&audio_mutex);
    ico_audio_lock_install(lock_audio, unlock_audio, NULL);
    render_block = render;
    /* The default core also runs the game and Vulkan submission. Prefer
     * another permitted application core; core 3 is reserved for the OS. */
    u64 allowed = 0;
    const u32 main_core = svcGetCurrentProcessorNumber();
    int core = -2; /* libnx process default, also the safe query fallback. */
    if (R_SUCCEEDED(svcGetInfo(&allowed, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0))) {
        for (int candidate = 2; candidate >= 0; candidate--) {
            if ((u32)candidate != main_core && (allowed & (UINT64_C(1) << candidate))) {
                core = candidate;
                break;
            }
        }
    }
    Result rc = threadCreate(&audio_thread, audio_main, NULL, NULL, 64 * 1024, 0x25, core);
    if (R_FAILED(rc) && core != -2) {
        core = -2; /* A restricted host may still reject the queried core. */
        rc = threadCreate(&audio_thread, audio_main, NULL, NULL, 64 * 1024, 0x25, core);
    }
    if (R_SUCCEEDED(rc)) {
        thread_created = 1;
        __atomic_store_n(&running, 1, __ATOMIC_RELEASE);
        rc = threadStart(&audio_thread);
        thread_started = R_SUCCEEDED(rc);
    }
    if (R_FAILED(rc)) {
        ico_diag_log("Audio device-clock thread unavailable: %08x; falling back to game clock", rc);
        ico_nx_audio_pull_close();
        ico_audio_lock_install(NULL, NULL, NULL);
        return -1;
    }
    ico_diag_log("Audio output: independent 48 kHz device clock, 10 ms blocks, shared SPU2 lock; core=%d main=%u allowed=%llx",
                 core, main_core, (unsigned long long)allowed);
    return 0;
}
