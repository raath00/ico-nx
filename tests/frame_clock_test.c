#include <assert.h>
#include <stdio.h>
#include "frame_clock.h"

int main(void)
{
    /* Millisecond units here: no Switch clock or driver needed. */
    assert(ico_nx_frame_deadline(0,2,17)==17);
    assert(ico_nx_frame_deadline(17,20,17)==34);
    /* A replay takes 80 ms, followed by a 2 ms blank field: neither adds
     * sleep, but there is never unbounded catch-up after a long stall. */
    uint64_t due=ico_nx_frame_deadline(0,80,17);
    assert(due==63&&due<=80&&80-due==17);
    due=ico_nx_frame_deadline(due,82,17);assert(due==80&&due<=82);
    due=ico_nx_frame_deadline(due,162,17);assert(due==145);
    assert(ico_nx_frame_deadline(0,10000,17)==9983);
    assert(ico_nx_frame_deadline(0,17,17)==17);
    assert(ico_nx_frame_deadline(0,34,17)==17);
    IcoNxFrameMeter m={0};
    assert(!ico_nx_frame_meter(&m,0,123)); /* exclude warm-up presents */
    assert(!ico_nx_frame_meter(&m,500000000,138));
    assert(ico_nx_frame_meter(&m,1000000000,153)&&m.fps==30.0f);
    assert(ico_nx_frame_meter(&m,2000000000,163)&&m.fps==10.0f);
    assert(ico_nx_frame_meter(&m,4000000000,193)&&m.fps==15.0f);
    assert(ico_nx_frame_meter(&m,5000000000,253)&&m.fps==60.0f);
    assert(ico_nx_frame_meter(&m,6000000000,253)&&m.fps==0.0f);
    assert(!ico_nx_frame_meter(&m,7000000000,0)&&!m.valid);
    assert(!ico_nx_frame_meter(&m,1,0)&&!m.valid);
    puts("PASS: bounded pacing debt and actual present-rate FPS meter");
    return 0;
}
