/* HOS entry point: video, game boot, input, frame pacing, shutdown. */
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "boot.h"
#include "diag_host.h"
#include "diag_nx.h"
#include "fpenv.h"
#include "frame_clock.h"
#include "gpu_hud_nx.h"
#include "gpu_profile.h"
#include "gpu_startup_nx.h"
#include "host_loop.h"
#include "input.h"
#include "input_nx.h"
#include "rd.h"
#include "rhi.h"
#include "sched.h"

#define ROOT "sdmc:/switch/ico-nx"
#define LOG ROOT "/ico-vulkan.log"
void ico_nx_gpu_ui_init(void);

static void show_error(PadState *pad, const char *message)
{
    consoleInit(NULL);
    (void)freopen("con:", "w", stdout);
    printf("ICO-NX " ICO_NX_VERSION "\n\n%s\n\nLog: " LOG "\nPress + to exit.\n", message);
    while (appletMainLoop()) {
        padUpdate(pad);
        if (padGetButtonsDown(pad) & HidNpadButton_Plus) {
            break;
        }
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
}

static void run_game(PadState *pad)
{
    /* Physical input from the first menu, even with an old script on SD. */
    ico_pad_script_clear();
    u64 deadline = armGetSystemTick();
    ico_nx_gpu_hud_init();

    while (appletMainLoop()) {
        ico_nx_input_update(pad);
        if (ico_nx_input_exit_held(pad)) {
            break;
        }
        ico_host_step();
        ico_nx_diag_pet();
        ico_fpenv_host_enter();
        if (rhi_device_lost()) {
            ico_diag_log("Vulkan device lost; closing game");
            break;
        }
        u64 field_ns = ico_host_vsync_hz() == 50 ? UINT64_C(20000000)
                                               : UINT64_C(1001000000000) / 60000;
        u64 now = armGetSystemTick();
        deadline = ico_nx_frame_deadline(deadline, now, armNsToTicks(field_ns));
        if (deadline > now) {
            svcSleepThread((s64)armTicksToNs(deadline - now));
        }
    }
    ico_nx_gpu_hud_shutdown();
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    PadState pad;
    ico_nx_input_init(&pad);
    (void)mkdir(ROOT, 0777);
    (void)chdir(ROOT);
    (void)freopen(LOG, "a", stderr);
    setvbuf(stderr, NULL, _IONBF, 0);
    ico_diag_init(LOG);
    ico_diag_set_version("ICO-NX " ICO_NX_VERSION);
    ico_diag_log("ICO-NX " ICO_NX_VERSION " start; applet_type=%d", (int)appletGetAppletType());
    /* Once the startup console is released, all printf diagnostics go to SD. */
    consoleInit(NULL);
    printf("ICO-NX " ICO_NX_VERSION "\n\nPreparing GPU...\n");
    consoleUpdate(NULL);
    consoleExit(NULL);
    (void)freopen(LOG, "a", stdout);
    setvbuf(stdout, NULL, _IONBF, 0);

    (void)setenv("ICO_RHI_BACKEND", "vulkan", 1);
    (void)setenv("ICO_RD_PERF_PASSES", "off", 1);
    (void)setenv("ICO_RD_PERF_LIST_STAMPS", "0", 1);
    (void)setenv("ICO_RHI_TIMESTAMPS", "0", 1);
    rhi_set_pipeline_cache_path(ROOT "/ico-nx-0.6.0.vkcache");
    rd_set_host_call(ico_sched_call_on_host);
    RdSettings settings;
    IcoNxGpuProfile profile = ico_nx_gpu_profile_load(ROOT "/ico-nx-video.txt");
    ico_nx_gpu_profile_apply(profile, &settings);
    ico_diag_log("VIDEO %s: scene=%ux%u output=1280x720 aspect=16:9; vsync=on post_filter=GS-four-tap motion_blur=off softening=off depth_of_field=off GPU_timing=off",
        ico_nx_gpu_profile_name(profile), settings.sceneWidth, settings.sceneHeight);
    ico_diag_start(120, 120);

    char why[512] = "Vulkan initialization failed.";
    if (!rd_init(512, 512, &settings, nwindowGetDefault())) {
        rd_shutdown();
        ico_nx_diag_stop();
        show_error(&pad, why);
        return 0;
    }
    (void)atexit(rd_shutdown); /* Original menu Quit also saves the GPU cache. */
    ico_nx_diag_set_timeout(1200); /* A cold whole-game preparation may take minutes. */
    int warmup = ico_nx_gpu_warmup(&pad, ico_nx_gpu_profile_name(profile), why, sizeof(why));
    ico_nx_diag_set_timeout(30);
    if (warmup == 0) {
        ico_nx_gpu_ui_init();
        if (ico_nx_game_boot(ROOT "/ico.o2r", ROOT "/ico-pc.ini", why, sizeof(why)) == 0) {
            run_game(&pad);
            ico_nx_game_stop();
        } else {
            warmup = -1;
        }
    }
    rd_shutdown();
    ico_nx_diag_stop();
    if (warmup < 0) {
        show_error(&pad, why);
    }
    return 0;
}
