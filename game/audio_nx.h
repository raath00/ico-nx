#pragma once
#include <stdint.h>

typedef struct {
    uint64_t frames, nonzero_samples;
    unsigned submitted, released, dropped, underruns, peak, cushion_blocks;
    int active;
} IcoNxAudioStats;

int ico_nx_audio_open(void);
void ico_nx_audio_push(const int16_t *samples, int frames);
void ico_nx_audio_stats(IcoNxAudioStats *out);
void ico_nx_audio_close(void);
/* Sole audio-output owner calls this before producing the next block. */
int ico_nx_audio_queue_depth(void);
