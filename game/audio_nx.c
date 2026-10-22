/* Submit copies of S16 stereo blocks to audout. The caller owns the clock.
 * A buffer is never
 * changed until audout releases it, and the service closes before free. */
#include <switch.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "audio_host.h"
#include "audio_nx.h"
#include "diag_host.h"

#define SLOTS 6
#define PAGE 4096
#define MAX_FRAMES (PAGE / (2 * sizeof(int16_t)))
typedef struct { AudioOutBuffer buffer; int queued; } Slot;
static Slot slots[SLOTS];
static IcoNxAudioStats stats;
static int service_open;
static unsigned pending;

void ico_nx_audio_stats(IcoNxAudioStats *out) { *out=stats; }

void ico_nx_audio_close(void)
{
    if (service_open) {
        (void)audoutStopAudioOut();
        /* Closing IAudioOut relinquishes every buffer, including ones
         * not yet reported by GetReleasedAudioOutBuffer. */
        audoutExit();
        service_open=0;
        ico_diag_log("AUDOUT close: frames=%llu nonzero=%llu peak=%u submitted=%u released=%u dropped=%u underruns=%u cushion=%u blocks",
            (unsigned long long)stats.frames,(unsigned long long)stats.nonzero_samples,
            stats.peak,stats.submitted,stats.released,stats.dropped,stats.underruns,stats.cushion_blocks);
    }
    stats.active=0;
    pending=0;
    for (unsigned i=0;i<SLOTS;i++) {
        free(slots[i].buffer.buffer);
        memset(&slots[i],0,sizeof(slots[i]));
    }
}

static void failed(const char *operation, Result rc)
{
    ico_diag_log("AUDOUT failure: %s result=%08x; game continues without device output",operation,rc);
    ico_nx_audio_close();
}

int ico_nx_audio_open(void)
{
    if (stats.active) { return 0; }
    memset(&stats,0,sizeof(stats));
    stats.cushion_blocks=2;
    Result rc=audoutInitialize();
    if (R_FAILED(rc)) { failed("initialize",rc); return -1; }
    service_open=1;
    if (audoutGetSampleRate()!=48000 || audoutGetChannelCount()!=2 || audoutGetPcmFormat()!=PcmFormat_Int16) {
        ico_diag_log("AUDOUT unsupported format: %u Hz, %u channels, format=%d",
            audoutGetSampleRate(),audoutGetChannelCount(),audoutGetPcmFormat());
        ico_nx_audio_close(); return -1;
    }
    for (unsigned i=0;i<SLOTS;i++) {
        slots[i].buffer.buffer=memalign(PAGE,PAGE);
        if (!slots[i].buffer.buffer) { failed("allocate",MAKERESULT(Module_Libnx,LibnxError_OutOfMemory)); return -1; }
        memset(slots[i].buffer.buffer,0,PAGE);
        slots[i].buffer.buffer_size=PAGE;
    }
    rc=audoutStartAudioOut();
    if (R_FAILED(rc)) { failed("start",rc); return -1; }
    stats.active=1;
    ico_diag_log("AUDOUT opened: 48000 Hz stereo S16, %u page-aligned buffers",SLOTS);
    return 0;
}

static int reclaim(void)
{
    for (unsigned tries=0;tries<SLOTS;tries++) {
        AudioOutBuffer *released=NULL;
        u32 count=0;
        Result rc=audoutGetReleasedAudioOutBuffer(&released,&count);
        if (R_FAILED(rc)) { failed("release",rc); return -1; }
        if (!count) { return 0; }
        int found=0;
        for (unsigned i=0;i<SLOTS;i++) {
            if (released==&slots[i].buffer && slots[i].queued) {
                slots[i].queued=0; pending--; stats.released++; found=1; break;
            }
        }
        if (!found) { failed("unknown released buffer",MAKERESULT(Module_Libnx,LibnxError_BadInput)); return -1; }
    }
    return 0;
}

static Slot *available(void)
{
    for (unsigned i=0;i<SLOTS;i++) { if (!slots[i].queued) { return &slots[i]; } }
    return NULL;
}

int ico_nx_audio_queue_depth(void)
{
    if (!stats.active || reclaim() != 0) { return -1; }
    return (int)pending;
}

static int submit(Slot *slot, int frames)
{
    slot->buffer.data_size=(u64)frames*2*sizeof(int16_t);
    armDCacheFlush(slot->buffer.buffer,PAGE);
    Result rc=audoutAppendAudioOutBuffer(&slot->buffer);
    if (R_FAILED(rc)) { failed("append",rc); return -1; }
    slot->queued=1; pending++; stats.submitted++;
    return 0;
}

void ico_nx_audio_push(const int16_t *samples, int frames)
{
    if (!stats.active || !samples || frames<=0 || (size_t)frames>MAX_FRAMES) { return; }
    if (reclaim()!=0) { return; }
    /* Grow the cushion after starvation, capped so at least one slot
     * remains available for the game block. Keep the game thread bounded. */
    if (!pending) {
        if (stats.submitted) {
            stats.underruns++;
            if (stats.cushion_blocks<4) { stats.cushion_blocks++; }
        }
        for (unsigned i=0;i<stats.cushion_blocks;i++) {
            Slot *slot=available();
            memset(slot->buffer.buffer,0,PAGE);
            if (submit(slot,frames)!=0) { return; }
        }
    }
    Slot *slot=available();
    if (!slot) { stats.dropped++; return; }
    int16_t *output=slot->buffer.buffer;
    ico_audio_scale(output,samples,frames*2,ico_audio_volume_q8());
    unsigned peak=0;
    uint64_t nonzero=0;
    for (int i=0;i<frames*2;i++) {
        unsigned a=output[i]<0 ? (unsigned)-(int)output[i] : (unsigned)output[i];
        if (a>peak) { peak=a; }
        if (a) { nonzero++; }
    }
    if (submit(slot,frames)==0) {
        stats.frames+=(unsigned)frames; stats.nonzero_samples+=nonzero;
        if (peak>stats.peak) { stats.peak=peak; }
    }
}
