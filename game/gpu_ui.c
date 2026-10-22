/* The original UI host's frame/scale hooks, without its SDL event layer. */
#include "font.h"
#include "ui_internal.h"
#include "rd.h"
extern int ScreenWidth,ScreenHeight;
extern float center_X,center_Y;
void gif_HostFlush(void);
void ui_settings_apply_language(void);

static void sync_frame(void)
{
    UiGsFrame frame={ScreenWidth>0?ScreenWidth:512,ScreenHeight>0?ScreenHeight:512,
        center_X,center_Y,UI_LAYOUT_Z};
    ui_set_gs_frame(&frame);
    ui_settings_apply_language();
    const RdSettings *settings=rd_get_settings();
    if(settings)ui_set_scale(ui_scale_for((int)settings->preset,settings->outputHeight));
}

void ico_nx_gpu_ui_init(void)
{
    ui__set_sync_hook(sync_frame);
    ui__set_record_hook(gif_HostFlush);
}
