#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "rd.h"
#include "rhi.h"
#include "font.h"
#include "gpu_hud_nx.h"

static RdOverlayFn callback;
static void *callback_user;
static RdOverlayCtx ui_ctx;
static uint64_t clock_ns,pictures;
static unsigned previous_calls;
static char last_text[32];
static float rect[4];
uint64_t armGetSystemTick(void){return clock_ns;}
uint64_t armTicksToNs(uint64_t tick){return tick;}
void rhi_get_stats(RhiStats *s){memset(s,0,sizeof(*s));s->presents=pictures;}
RdOverlayFn rd_get_present_overlay(void **user){*user=callback_user;return callback;}
void rd_set_present_overlay(RdOverlayFn fn,void *user){callback=fn;callback_user=user;}
void ui_begin_overlay(const RdOverlayCtx *ctx){ui_ctx=*ctx;}
void ui_end_overlay(void){}
static void pixel(float x,float y,float *px,float *py)
{
    float w=fminf((float)ui_ctx.box.w,ui_ctx.box.h*4.0f/3.0f);
    *px=ui_ctx.box.x+(ui_ctx.box.w-w)*0.5f+x*w/640;
    *py=ui_ctx.box.y+(y-2)*ui_ctx.box.h/448;
}
void ui_draw_rect(float x0,float y0,float x1,float y1,const uint8_t c[4])
{
    (void)c;pixel(x0,y0,&rect[0],&rect[1]);pixel(x1,y1,&rect[2],&rect[3]);
}
void ui_draw_text(float x,float y,float size,const uint8_t c[4],const char *text,unsigned flags)
{
    (void)c;float px,py;pixel(x,y,&px,&py);
    assert(fabsf(px-((float)ui_ctx.outW-20))<0.001f&&fabsf(py-17)<0.001f);
    assert(fabsf(size*ui_ctx.boxScale-20)<0.001f);
    assert(flags==(UI_ALIGN_RIGHT|UI_VALIGN_TOP));
    snprintf(last_text,sizeof(last_text),"%s",text);
}
static void previous(const RdOverlayCtx *ctx,void *user)
{
    assert(ctx&&user==(void *)&previous_calls);previous_calls++;
}
int main(void)
{
    callback=previous;callback_user=&previous_calls;
    ico_nx_gpu_hud_init();
    RdOverlayCtx ctx={.outW=1280,.outH=720,.box={0,0,1280,720},.boxScale=720.0f/448};
    pictures=500;callback(&ctx,callback_user);assert(!strcmp(last_text,"FPS --"));
    clock_ns=1000000000;pictures=530;callback(&ctx,callback_user);
    assert(!strcmp(last_text,"FPS 30.0"));
    assert(fabsf(rect[0]-1158)<0.001f&&fabsf(rect[1]-12)<0.001f);
    assert(fabsf(rect[2]-1268)<0.001f&&fabsf(rect[3]-44)<0.001f);
    ctx.box=(RdRect){160,120,960,480}; /* cinematic/pillarbox still top right */
    callback(&ctx,callback_user);assert(fabsf(rect[2]-1268)<0.001f&&fabsf(rect[1]-12)<0.001f);
    ctx.outW=1920;ctx.outH=1080;callback(&ctx,callback_user);
    assert(fabsf(rect[2]-1908)<0.001f&&fabsf(rect[1]-12)<0.001f);
    ico_nx_gpu_hud_shutdown();assert(callback==previous&&callback_user==&previous_calls);
    assert(previous_calls==4);
    puts("PASS: production FPS HUD text, output-corner placement and overlay restoration");
    return 0;
}
