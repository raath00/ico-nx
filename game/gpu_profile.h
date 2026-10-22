#pragma once
#include "rd.h"

/* Both profiles are 16:9. Missing or invalid settings select 540p. */
typedef enum { ICO_NX_GPU_540P, ICO_NX_GPU_720P } IcoNxGpuProfile;
IcoNxGpuProfile ico_nx_gpu_profile_load(const char *path);
void ico_nx_gpu_profile_apply(IcoNxGpuProfile profile, RdSettings *settings);
const char *ico_nx_gpu_profile_name(IcoNxGpuProfile profile);
