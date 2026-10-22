#ifndef ICONX_FRAME_CLOCK_H
#define ICONX_FRAME_CLOCK_H
#include <stdint.h>

/* Keep at most one field of debt. A slow present already spent that time;
 * resetting to now would add another idle field after every slow frame. */
static inline uint64_t ico_nx_frame_deadline(uint64_t previous,uint64_t now,uint64_t period)
{
    uint64_t due=previous+period;
    return now>due && now-due>period ? now-period : due;
}

typedef struct IcoNxFrameMeter {
    uint64_t since_ns,presents;
    float fps;
    int started,valid;
} IcoNxFrameMeter;

/* Count submitted pictures, independent of simulation ticks and display Hz. */
static inline int ico_nx_frame_meter(IcoNxFrameMeter *m,uint64_t now_ns,uint64_t presents)
{
    if(!m->started||now_ns<m->since_ns||presents<m->presents){
        m->since_ns=now_ns;m->presents=presents;m->started=1;m->valid=0;
        return 0;
    }
    uint64_t elapsed=now_ns-m->since_ns;
    if(elapsed<UINT64_C(1000000000))return 0;
    m->fps=(float)((double)(presents-m->presents)*1e9/(double)elapsed);
    m->since_ns=now_ns;m->presents=presents;m->valid=1;
    return 1;
}
#endif
