#include <switch.h>
#include <stdio.h>
#include <string.h>
#include "rd.h"
#include "rhi.h"
#include "font.h"
#include "frame_clock.h"
#include "gpu_hud_nx.h"

static IcoNxFrameMeter s_meter;
static RdOverlayFn s_previous;
static void *s_previous_user;

static void hud(const RdOverlayCtx *ctx,void *user)
{
    (void)user;
    if(s_previous)s_previous(ctx,s_previous_user);
    if(!ctx->outW||!ctx->outH)return;
    RhiStats stats;rhi_get_stats(&stats);
    ico_nx_frame_meter(&s_meter,armTicksToNs(armGetSystemTick()),stats.presents);
    char text[32];
    if(s_meter.valid)snprintf(text,sizeof(text),"FPS %.1f",(double)s_meter.fps);
    else snprintf(text,sizeof(text),"FPS --");
    /* Anchor to output pixels, including the letterboxed cinematics. The
     * font API uses a centred 640x448 grid, so invert its mapping here. */
    RdOverlayCtx full=*ctx;
    full.box=(RdRect){0,0,(int32_t)ctx->outW,(int32_t)ctx->outH};
    full.boxScale=(float)ctx->outH/448.0f;
    float width=(float)ctx->outW;
    float grid_width=width<ctx->outH*(4.0f/3.0f)?width:ctx->outH*(4.0f/3.0f);
    float left=(width-grid_width)*0.5f,sx=grid_width/640.0f,sy=full.boxScale;
    float right=(width-12-left)/sx,top=2+12/sy;
    static const uint8_t bg[4]={0,0,0,88},fg[4]={128,128,128,128};
    ui_begin_overlay(&full);
    ui_draw_rect(right-110/sx,top,right,top+32/sy,bg);
    ui_draw_text(right-8/sx,top+5/sy,20/sy,fg,text,UI_ALIGN_RIGHT|UI_VALIGN_TOP);
    ui_end_overlay();
}

void ico_nx_gpu_hud_init(void)
{
    memset(&s_meter,0,sizeof(s_meter));
    s_previous=rd_get_present_overlay(&s_previous_user);
    rd_set_present_overlay(hud,NULL);
}

void ico_nx_gpu_hud_shutdown(void)
{
    rd_set_present_overlay(s_previous,s_previous_user);
}
