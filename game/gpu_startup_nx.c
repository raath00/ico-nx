/* Prepare the renderer's complete reachable set before the game fiber starts. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gpu_startup_nx.h"
#include "diag_host.h"
#include "diag_nx.h"
#include "font.h"
#include "rd_internal.h"

typedef struct Warmup {
    PadState *pad;
    const char *profile;
    uint32_t done,total;
    u64 last_draw,exit_hold,started;
    int closing;
    int failed;
    const char *phase;
} Warmup;

static void overlay(const RdOverlayCtx *ctx,void *user)
{
    const Warmup *w=user;
    static const uint8_t title[4]={128,124,112,128},body[4]={104,104,104,128};
    static const uint8_t edge[4]={72,72,72,128},track[4]={12,12,12,128},fill[4]={48,112,128,128};
    char line[128];
    unsigned pct=w->total?(unsigned)((uint64_t)w->done*100/w->total):0;
    ui_begin_overlay(ctx);
    ui_draw_text(320,166,30,title,"ICO-NX",UI_ALIGN_CENTER|UI_VALIGN_BASELINE);
    ui_draw_text(320,207,22,body,w->phase,UI_ALIGN_CENTER|UI_VALIGN_BASELINE);
    snprintf(line,sizeof(line),"%u / %u   %u%%",w->done,w->total,pct);
    ui_draw_text(320,239,18,body,line,UI_ALIGN_CENTER|UI_VALIGN_BASELINE);
    ui_draw_rect(116,257,524,275,edge);
    ui_draw_rect(118,259,522,273,track);
    if(pct)ui_draw_rect(118,259,118+404.0f*(float)pct/100.0f,273,fill);
    snprintf(line,sizeof(line),"Profile: %s   |   %.0f s",w->profile,
        (double)armTicksToNs(armGetSystemTick()-w->started)/1e9);
    ui_draw_text(320,311,17,body,line,UI_ALIGN_CENTER|UI_VALIGN_BASELINE);
    ui_draw_text(320,338,16,body,"The first start takes longer. Cache is kept on SD.",UI_ALIGN_CENTER|UI_VALIGN_BASELINE);
    ui_draw_text(320,373,14,body,"Hold - and + to close",UI_ALIGN_CENTER|UI_VALIGN_BASELINE);
    ui_end_overlay();
}

static int progress(void *user,uint32_t done,uint32_t total)
{
    Warmup *w=user;
    ico_nx_diag_pet();
    if(!appletMainLoop())w->closing=1;
    padUpdate(w->pad);
    u64 now=armGetSystemTick(),held=padGetButtons(w->pad);
    if((held&(HidNpadButton_Minus|HidNpadButton_Plus))==(HidNpadButton_Minus|HidNpadButton_Plus)){
        if(!w->exit_hold)w->exit_hold=now;
        if(armTicksToNs(now-w->exit_hold)>=UINT64_C(1500000000))w->closing=1;
    }else w->exit_hold=0;
    w->done=done;w->total=total;
    ico_diag_set_pipelines(done,total,(unsigned)rd_precreate_longest_ms());
    if(!w->closing&&(!w->last_draw||done==total||armTicksToNs(now-w->last_draw)>=UINT64_C(100000000))){
        /* Compile the progress screen's few pipelines before the main set and
         * present from its callback, as the original desktop host does. */
        if(!rd_present_blank()){w->failed=1;w->closing=1;}
        w->last_draw=now;
    }
    return w->closing;
}

static void activity(const char *note)
{
    if(note)ico_diag_set_activity("%s",note);else ico_diag_clear_activity();
}

int ico_nx_gpu_warmup(PadState *pad,const char *profile,char *why,size_t why_size)
{
    Warmup w={.pad=pad,.profile=profile,.started=armGetSystemTick(),.phase="Preparing full-game pipelines"};
    void *previous_user=NULL;
    RdOverlayFn previous=rd_get_present_overlay(&previous_user);
    RdPipeKeyInt *keys=calloc(RD_PIPELINE_CACHE_MAX,sizeof(*keys));
    if(!keys){snprintf(why,why_size,"Cannot allocate the shader preparation set.");return -1;}
    uint32_t expected=rd__enumerate_reachable(keys,RD_PIPELINE_CACHE_MAX);
    if(!expected||expected>RD_PIPELINE_CACHE_MAX){
        free(keys);snprintf(why,why_size,"Shader set exceeds the supported pipeline budget (%u).",expected);return -1;
    }
    if(!ui_font_init()){free(keys);snprintf(why,why_size,"Cannot initialize the loading screen font.");return -1;}
    RdPipelineSetPolicy policy={.batch=16,.maxThreads=1,.memoryBudgetMB=0,.cacheEachBatch=true};
    rd_set_pipeline_policy(&policy);
    rd_set_present_overlay(overlay,&w);
    rd_set_pipeline_progress(progress,&w);
    rd_set_activity_fn(activity);
    ico_diag_log("GPU WARMUP BEGIN: expected=%u cached_on_disk=%d profile=%s; game has not started",
        expected,rhi_pipeline_cache_loaded(),profile);
    ico_diag_log("GPU WARMUP SCOPE: all static families: screen, VU, shadows, water, fog, DATE, CRT and post effects; no room filter; no deferred/budget-limited compilation");
    uint32_t made=rd_precreate_pipelines();
    rd_set_pipeline_progress(NULL,NULL);
    rd_set_activity_fn(NULL);ico_diag_clear_activity();
    RhiStats stats;rhi_get_stats(&stats);
    /* A processed key may have failed before it reached the driver (e.g. an
     * absent shader description). Verify every key has a successful pipeline,
     * rather than treating the progress counter alone as proof of completion. */
    uint32_t missing=0,live=rd__pipeline_count();
    if(!w.closing){
        for(uint32_t i=0;i<expected;i++){
            int found=0;
            for(uint32_t j=0;j<live&&!found;j++){
                const RdPipeKeyInt *key=rd__pipeline_key_at(j);
                found=key&&memcmp(&keys[i],key,sizeof(*key))==0;
            }
            missing+=!found;
        }
    }
    free(keys);
    int result=0;
    if(w.failed){snprintf(why,why_size,"The shader loading screen could not be presented.");result=-1;}
    else if(w.closing)result=1;
    else if(missing||w.total!=expected||w.done!=expected||rd_pipelines_lazy_on()||
        stats.pipelineFailures||stats.pipelinePoolFull||rhi_device_lost()){
        snprintf(why,why_size,"Shader preparation failed (%u/%u, missing %u, errors %llu, pool %llu).",
            w.done,expected,missing,(unsigned long long)stats.pipelineFailures,(unsigned long long)stats.pipelinePoolFull);
        result=-1;
    }
    if(!result){
        /* These pixel checks run once before boot, never in the game loop.
         * DATE/FX disable a failed local path; fog selects a passing fallback. */
        w.phase="Checking rendering";
        ico_nx_diag_pet();
        if(!rd_present_blank()||!rd_fog_selftest()||rhi_device_lost()){
            snprintf(why,why_size,"The startup rendering check failed. See ico-vulkan.log.");
            result=-1;
        }
        ico_nx_diag_pet();
        ico_diag_log("GPU PATH CHECK %s: %s",result?"FAILED":"PASS",rd__profile_text());
    }
    bool saved=rhi_pipeline_cache_save();
    ico_diag_log("GPU WARMUP %s: processed=%u expected=%u created=%u live=%u missing=%u failures=%llu pool_full=%llu cache_saved=%d cache_bytes=%llu elapsed_ms=%.2f",
        result==0?"PASS":result==1?"CANCELLED":"FAILED",w.done,expected,made,rd_pipeline_count(),missing,
        (unsigned long long)stats.pipelineFailures,(unsigned long long)stats.pipelinePoolFull,saved,
        (unsigned long long)rhi_pipeline_cache_size(),(double)armTicksToNs(armGetSystemTick()-w.started)/1e6);
    if(!result){w.phase="Shaders ready - loading game";(void)rd_present_blank();}
    rd_set_present_overlay(previous,previous_user);
    return result;
}
