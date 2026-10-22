#pragma once
#include <switch.h>
#include <stddef.h>
/* 0: complete; 1: closing; -1: failed. The game has not started at this point. */
int ico_nx_gpu_warmup(PadState *pad,const char *profile,char *why,size_t why_size);
