/* Keep the game's widened cull and the renderer's projection in agreement. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "gpu_profile.h"
#include "video_options.h"

const char *ico_nx_gpu_profile_name(IcoNxGpuProfile profile)
{
    return profile == ICO_NX_GPU_720P ? "720p" : "540p";
}

IcoNxGpuProfile ico_nx_gpu_profile_load(const char *path)
{
    char word[16] = {0};
    FILE *file = fopen(path, "rb");
    if (!file) {
        if (errno == ENOENT) {
            file = fopen(path, "wb");
            if (file) {
                fputs("540p\n# 16:9 profiles: 540p, 720p\n", file);
                fclose(file);
            }
        }
        return ICO_NX_GPU_540P;
    }
    int fields = fscanf(file, "%15s", word);
    fclose(file);
    return fields == 1 && strcmp(word, "720p") == 0 ? ICO_NX_GPU_720P : ICO_NX_GPU_540P;
}

void ico_nx_gpu_profile_apply(IcoNxGpuProfile profile, RdSettings *settings)
{
    IcoVideoOptions options;
    ico_video_get(&options);
    /* IMMEDIATE did not improve throughput in the hardware comparison. */
    options.vsync = 1;
    options.antiAlias = ICO_AA_OFF;
    options.framerate = ICO_FRAMERATE_ORIGINAL;
    options.crt = 0;
    options.resScale = 0;
    options.resW = profile == ICO_NX_GPU_720P ? 1280 : 960;
    options.resH = profile == ICO_NX_GPU_720P ? 720 : 540;
    options.aspect = ICO_ASPECT_16_9;
    options.fullHeight = 1;
    options.filter = ICO_FILTER_TRILINEAR;
    /* Motion blur and softening cost about 19 ms at 720p in the hardware log.
     * Also skip depth blur. Apply in memory; do not overwrite user config. */
    options.effectMotionBlur = 0;
    options.effectSoftening = 0;
    options.effectDepthOfField = 0;

    memset(settings, 0, sizeof(*settings));
    settings->outputWidth = 1280;
    settings->outputHeight = 720;
    settings->vsync = 1;
    settings->preset = RD_PRESET_ENHANCED;
    settings->sceneWidth = (unsigned)options.resW;
    settings->sceneHeight = (unsigned)options.resH;
    settings->fullHeightScene = 1;
    settings->filterUpgrade = RD_FILTER_UPGRADE_TRILINEAR;
    ico_video_set_window(1280, 720);
    ico_video_set(&options);
    settings->aspect = ico_video_aspect();
    settings->fullPixel = (uint8_t)(options.fullPixel != 0);
    settings->borderMask = (uint8_t)(options.fullPixel == 0);
}
