#ifndef ICONX_AUDIO_PULL_NX_H
#define ICONX_AUDIO_PULL_NX_H
#include "audio_host.h"
int ico_nx_audio_pull_open(IcoAudioRender render);
int ico_nx_audio_pull_active(void);
void ico_nx_audio_pull_close(void);
#endif
