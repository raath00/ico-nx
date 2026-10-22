/* Shared real-game initialization, exercised by the PC check and HOS NRO. */
#include <stdio.h>
#include <stdlib.h>
#include "archive.h"
#include "boot.h"
#include "diag_host.h"
#include "fpenv.h"
#include "host_config.h"
#include "host_loop.h"
#include "input.h"
#include "kernel_host.h"
#include "sched.h"
#include "tables.h"
#include "trace_host.h"
#include "port/core/region.h"
#include "audio_host.h"
#include "port/game/achievements.h"

static void (*shutdown_steps[24])(void);
static unsigned shutdown_count;
static IcoVfs *game_vfs;

void ico_host_at_shutdown(void (*fn)(void))
{
    if (shutdown_count < 24) { shutdown_steps[shutdown_count++] = fn; }
    else { ico_diag_log("shutdown callback list full"); abort(); }
}
void ico_host_shutdown(void)
{
    while (shutdown_count) { shutdown_steps[--shutdown_count](); }
}

int ico_nx_game_boot(const char *archive, const char *ini_path, char *why, size_t why_size)
{
    IcoIni ini;
    IcoArchiveInfo info;
    if (ini_path) { (void)ico_ini_load(&ini,ini_path); }
    setenv("ICO_FIXED_CLOCK","1",1);
    if (ico_region_select("pal") != 0) { return -1; }
    ico_diag_set_disc("PAL SCES-50760");
    if (ico_archive_read_info(archive,&info,why,why_size)!=0 ||
        !ico_archive_info_acceptable(&info,why,why_size)) { return -1; }
    game_vfs=ico_vfs_mount_archive(archive);
    if (game_vfs==NULL) { snprintf(why,why_size,"Cannot mount PAL archive"); return -1; }
    if (ico_tables_load_vfs(game_vfs,&ico_table_set_pal,why,why_size)!=0) {
        ico_vfs_unmount(game_vfs); game_vfs=NULL; return -1;
    }
    ico_vfs_set_disc(game_vfs);
    ico_input_set_live(1);
    ico_kernel_reset();
    ico_diag_log("Real tables OK: %u rows, %u records; function registry=GAME",
        ico_tables_loaded_rows(),ico_tables_loaded_records());
    ico_diag_milestone("boot starts (ico_host_init)");
    ico_host_init();
    ico_fpenv_host_enter();
    ico_diag_milestone("boot returned to host; entering real game vsync loop");
    return 0;
}

void ico_nx_game_stop(void)
{
    ico_fpenv_host_enter();
    /* Join the device audio thread before tearing down game resources. */
    ico_audio_host_shutdown();
    ico_sched_reset();
    ico_trace_close();
    ico_host_shutdown();
    ico_ach_flush();
    /* Upstream shutdown handlers tolerate their later atexit call. */
    ico_vfs_unmount(game_vfs);
    game_vfs=NULL;
}
