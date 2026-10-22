#undef NDEBUG
#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <switch.h>
#include "audio_nx.h"
#include "audio_host.h"

static struct { AudioOutBuffer *buffer; int16_t snapshot[2048]; } queue[6];
static int queued,release_budget,opened,fail_append,bad_format;
static unsigned flushes;
void ico_diag_log(const char *fmt,...) { (void)fmt; }
void armDCacheFlush(void *p,size_t n) { assert(p && n==4096); flushes++; }
Result audoutInitialize(void) { assert(!opened); opened=1; return 0; }
static void check_ownership(void)
{
    for (int i=0;i<queued;i++) {
        assert(memcmp(queue[i].buffer->buffer,queue[i].snapshot,(size_t)queue[i].buffer->data_size)==0);
    }
}
void audoutExit(void) { check_ownership(); assert(opened); opened=0; queued=0; }
Result audoutStartAudioOut(void) { assert(opened); return 0; }
Result audoutStopAudioOut(void) { assert(opened); check_ownership(); return 0; }
u32 audoutGetSampleRate(void) { return bad_format?44100:48000; }
u32 audoutGetChannelCount(void) { return 2; }
PcmFormat audoutGetPcmFormat(void) { return PcmFormat_Int16; }
Result audoutAppendAudioOutBuffer(AudioOutBuffer *b)
{
    check_ownership();
    if (fail_append) { return 42; }
    assert(queued<6 && flushes>0);
    assert((uintptr_t)b->buffer%4096==0 && b->buffer_size==4096 && b->data_size<=4096);
    for (int i=0;i<queued;i++) { assert(queue[i].buffer!=b); }
    queue[queued].buffer=b;
    memcpy(queue[queued].snapshot,b->buffer,(size_t)b->data_size);
    queued++; return 0;
}
Result audoutGetReleasedAudioOutBuffer(AudioOutBuffer **b,u32 *count)
{
    check_ownership(); *b=NULL; *count=0;
    if (release_budget && queued) {
        *b=queue[0].buffer; *count=1;
        memmove(queue,queue+1,(size_t)(--queued)*sizeof(queue[0]));
        release_budget--;
    }
    return 0;
}

int main(void)
{
    int16_t pcm[2048];
    for (int i=0;i<2048;i++) { pcm[i]=(int16_t)(i%2 ? -12000 : 16000); }
    assert(ico_nx_audio_open()==0);
    ico_nx_audio_push(pcm,800);
    assert(queued==3); /* two silence blocks and a copied game block */
    assert(queue[2].snapshot[0]==16000 && queue[2].snapshot[1]==-12000);
    for (int i=0;i<3;i++) { ico_nx_audio_push(pcm,960); }
    assert(queued==6);
    ico_nx_audio_push(pcm,800); /* Full service queue: bounded drop, no reuse. */
    IcoNxAudioStats st; ico_nx_audio_stats(&st);
    assert(st.dropped==1 && st.frames==3680 && st.nonzero_samples==7360);
    release_budget=2;
    ico_audio_set_volume(0.5);
    ico_nx_audio_push(pcm,801);
    assert(queue[queued-1].snapshot[0]==8000 && queue[queued-1].snapshot[1]==-6000);
    ico_nx_audio_stats(&st); assert(st.released==2 && st.active);
    release_budget=6;
    ico_nx_audio_push(pcm,800); /* Starvation re-primes after releasing all. */
    ico_nx_audio_stats(&st); assert(st.underruns==1 && st.cushion_blocks==3 && queued==4);
    release_budget=6;
    ico_nx_audio_push(pcm,800);
    ico_nx_audio_stats(&st); assert(st.underruns==2 && st.cushion_blocks==4 && queued==5);
    release_budget=6;
    ico_nx_audio_push(pcm,800);
    ico_nx_audio_stats(&st); assert(st.underruns==3 && st.cushion_blocks==4 && queued==5);
    release_budget=0;
    ico_nx_audio_push(pcm,800); /* The capped cushion still leaves a free slot. */
    assert(queued==6);
    ico_nx_audio_close(); assert(!opened && queued==0);
    ico_nx_audio_close(); /* Idempotent shutdown. */
    bad_format=1; assert(ico_nx_audio_open()==-1 && !opened);
    bad_format=0; assert(ico_nx_audio_open()==0);
    fail_append=1; ico_nx_audio_push(pcm,800);
    ico_nx_audio_stats(&st); assert(!st.active && !opened && queued==0);
    fail_append=0;
    assert(ico_nx_audio_open()==0);
    ico_nx_audio_push(pcm,1025); ico_nx_audio_push(NULL,800);
    assert(queued==0);
    ico_nx_audio_close();
    puts("nx_audio: ownership, stereo/volume, bounded saturation, adaptive cushion and failure cleanup passed");
    return 0;
}
