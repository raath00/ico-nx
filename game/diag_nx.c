/* HOS logging/time adapter. Game and scheduler sources remain upstream's. */
#include <switch.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "diag_host.h"
#include "diag_nx.h"
#include "end_watch.h"
#include "report.h"

static int log_fd = -1;
static char log_path[1024], activity[256], disc[128], version[128];
static unsigned long long started;
static unsigned progress_count, float_faults;
static int movie_active, watchdog_live;
static u64 last_progress;
static Thread watchdog;
static unsigned watchdog_timeout = 30;
static void (*exit_hook)(const char *);

unsigned long long ico_diag_now_ns(void) { return armTicksToNs(armGetSystemTick()); }
double ico_diag_uptime(void) { return (double)(ico_diag_now_ns() - started) / 1e9; }
void ico_nx_diag_pet(void) { __atomic_store_n(&last_progress, armGetSystemTick(), __ATOMIC_RELAXED); }
int ico_nx_diag_movie(void) { return movie_active; }

static void emit(const char *tag, const char *fmt, va_list args)
{
    char message[1536];
    int prefix = snprintf(message, sizeof(message), "[%7.2f] %s", ico_diag_uptime(), tag);
    if (prefix < 0 || prefix >= (int)sizeof(message) - 2) { return; }
    vsnprintf(message + prefix, sizeof(message) - (size_t)prefix - 1, fmt, args);
    size_t n = strlen(message);
    message[n++] = '\n';
    if (log_fd >= 0) { (void)write(log_fd, message, n); }
    else { (void)write(STDERR_FILENO, message, n); }
}

void ico_diag_init(const char *path)
{
    started = ico_diag_now_ns();
    if (path) { snprintf(log_path, sizeof(log_path), "%s", path); log_fd = open(path, O_WRONLY|O_CREAT|O_APPEND, 0666); }
    ico_nx_diag_pet();
}
const char *ico_diag_log_path(void) { return log_path; }
void ico_diag_log(const char *fmt, ...)
{ va_list args; va_start(args, fmt); emit("", fmt, args); va_end(args); }
void ico_diag_milestone(const char *fmt, ...)
{ va_list args; va_start(args, fmt); emit("MILESTONE: ", fmt, args); va_end(args); }
void ico_diag_set_failure(const char *fmt, ...)
{ va_list args; va_start(args, fmt); emit("FAILURE: ", fmt, args); va_end(args); }
void ico_diag_set_activity(const char *fmt, ...)
{ va_list args; va_start(args, fmt); vsnprintf(activity, sizeof(activity), fmt, args); va_end(args); }
void ico_diag_clear_activity(void) { activity[0] = 0; }
const char *ico_diag_activity(void) { return activity; }
void ico_diag_note_progress(void) { progress_count++; ico_nx_diag_pet(); }
void ico_diag_set_pipelines(unsigned int done,unsigned int total,unsigned int longest_ms)
{
    static unsigned last_percent=~0u;
    unsigned percent=total?(unsigned)((unsigned long long)done*100/total):100;
    ico_nx_diag_pet();
    if(done==0||percent==100||last_percent==~0u||percent/5!=last_percent/5){
        ico_diag_log("SHADER PREPARATION: %u/%u (%u%%), longest_ms=%u",done,total,percent,longest_ms);
        last_percent=percent;
    }
}
unsigned int ico_diag_progress(void) { return progress_count; }
void ico_diag_set_movie(int on) { movie_active = on; ico_nx_diag_pet(); }
void ico_diag_name_func(void *fn, const char *name) { (void)fn; (void)name; }
void ico_host_milestone(const char *what) { ico_diag_milestone("%s", what); }
void ico_host_name_func(void *fn, const char *name) { ico_diag_name_func(fn, name); }
void ico_host_thread_func(int id, void *fn, int priority)
{
    if (id > 0 && id < 32) { ico_diag_log("thread #%d: function=%p priority=%d", id, fn, priority); }
}
void ico_host_kanban_step(int boot_step, int mc_step)
{
    static int last_boot=-1, last_mc=-1;
    if (boot_step != last_boot || mc_step != last_mc) {
        ico_diag_milestone("kanbanBoot: bootStep=%d mcCheckStep=%d",boot_step,mc_step);
        last_boot=boot_step; last_mc=mc_step;
    }
}
void ico_diag_set_sources(IcoDiagStatusFn status, unsigned int (*ticks)(void), unsigned int (*vsyncs)(void))
{ (void)status; (void)ticks; (void)vsyncs; }
void ico_diag_set_exit_hook(void (*fn)(const char *)) { exit_hook = fn; }
void ico_diag_set_version(const char *v) { snprintf(version, sizeof(version), "%s", v); }
const char *ico_diag_version(void) { return version; }
void ico_diag_set_disc(const char *v) { snprintf(disc, sizeof(disc), "%s", v); }
const char *ico_diag_disc(void) { return disc; }
void ico_diag_memory_text(char *out, size_t size) { if (size) { out[0] = 0; } }
int ico_diag_process_memory(long *rss, long *peak) { *rss = *peak = -1; return -1; }
int ico_diag_device_memory(long *avail, long *total) { *avail = *total = -1; return -1; }
int ico_diag_float_fault(const char *site, const void *caller)
{
    float_faults++;
    if (float_faults > 32) { return 0; }
    ico_diag_log("float fault: %s at %p", site, caller);
    return 1;
}
unsigned int ico_diag_float_faults(void) { return float_faults; }
static void watchdog_main(void *arg)
{
    (void)arg;
    u64 previous = armGetSystemTick();
    while (__atomic_load_n(&watchdog_live, __ATOMIC_RELAXED)) {
        svcSleepThread(250000000);
        u64 now=armGetSystemTick();
        if (armTicksToNs(now-previous) > UINT64_C(5000000000)) {
            ico_nx_diag_pet(); previous=now; continue; /* Resume after OS suspension. */
        }
        previous=now;
        u64 last = __atomic_load_n(&last_progress, __ATOMIC_RELAXED);
        unsigned timeout = __atomic_load_n(&watchdog_timeout, __ATOMIC_RELAXED);
        if (armTicksToNs(armGetSystemTick() - last) > (u64)timeout * UINT64_C(1000000000)) {
            ico_diag_log("WATCHDOG: no progress for %u seconds; activity=%s", timeout, activity);
            if (exit_hook) { exit_hook("HOS watchdog"); }
            diagAbortWithResult(MAKERESULT(Module_Libnx, LibnxError_Timeout));
        }
    }
}
void ico_nx_diag_set_timeout(unsigned seconds)
{
    __atomic_store_n(&watchdog_timeout, seconds ? seconds : 30, __ATOMIC_RELAXED);
    ico_nx_diag_pet();
}
void ico_diag_start(unsigned int first_s, unsigned int later_s)
{
    (void)first_s; (void)later_s;
    if (watchdog_live) { return; }
    ico_nx_diag_pet();
    Result rc = threadCreate(&watchdog, watchdog_main, NULL, NULL, 64*1024, 0x30, -2);
    if (R_SUCCEEDED(rc)) {
        __atomic_store_n(&watchdog_live, 1, __ATOMIC_RELAXED);
        rc = threadStart(&watchdog);
        if (R_FAILED(rc)) { watchdog_live = 0; threadClose(&watchdog); }
    }
    if (R_FAILED(rc)) { ico_diag_log("watchdog unavailable: %08x", rc); }
}
void ico_nx_diag_stop(void)
{
    if (watchdog_live) {
        __atomic_store_n(&watchdog_live, 0, __ATOMIC_RELAXED);
        threadWaitForExit(&watchdog);
        threadClose(&watchdog);
    }
    if (log_fd >= 0) {
        ico_log_limit_log_summary();
        close(log_fd);
        log_fd = -1;
    }
}


void ico_diag_exit_known(const char *why)
{
    end_watch_exit_known(why);
}

/* The desktop report archive writer is not used on HOS.
 * Journal collection itself remains upstream's. */
void ico_report_set_journal(size_t (*fn)(char *out, size_t cap))
{
    (void)fn;
}

void ico_host_gflag_range(int id, int write, int count, void *caller)
{
    static const char *const what[] = {"read", "set", "cleared"};

    ico_log_limited("gflag: flag id past the disc's flags",
        "gflag: flag %d %s past the disc's %d flags (from %p)",
        id, what[write >= 0 && write <= 2 ? write : 0], count, caller);
}

void ico_host_item_held(int kind, int motion, int girl)
{
    ico_log_limited("item: an item taken",
        "item: %s takes an item of kind %d (motion %d)",
        girl ? "Yorda" : "Ico", kind, motion);
}

void ico_host_item_watch_null(int motion, float frame, float anim_frame)
{
    ico_log_limited("item watch: null item skipped",
        "item watch: motion %d at frame %g (item frame %g), no item held",
        motion, (double)anim_frame, (double)frame);
}

void ico_host_torch_out(int burn_time, int life, int flags)
{
    ico_log_limited("torch: a torch went out",
        "torch: went out after %d frames (life %d, type %d)",
        burn_time, life, flags);
}

void ico_host_torch_caught(int flags)
{
    ico_log_limited("torch: a torch caught fire",
        "torch: caught fire from a nearby torch (type %d)", flags);
}

void ico_host_candle_flames(int asked, int placed)
{
    ico_log_limited("candle: flames placed",
        "candle: %d of %d flames placed", placed, asked);
}

void ico_host_env_wall_reach(int field_case, int motion)
{
    static int seen[3];
    const int i = field_case < 0 ? 0 : field_case > 0 ? 2 : 1;

    if (!__atomic_exchange_n(&seen[i], 1, __ATOMIC_RELAXED)) {
        ico_diag_log("env: wall-reach case %d first at motion %d",
            field_case, motion);
    }
}

void ico_host_stage_switch(int stage, float fade_in, float fade_out, int cmd,
                           int queued, int queued_stage)
{
    ico_log_limited_n("stage switch request", 200u, 10u,
        "stage switch: stage %d, fade in %g out %g, cmd %d",
        stage, (double)fade_in, (double)fade_out, cmd);

    if (queued > 0) {
        ico_log_limited("stage switch request while one is queued",
            "stage switch: stage %d then %d (%d queued)",
            queued_stage, stage, queued);
    }
}
