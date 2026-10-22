#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "gpu_profile.h"
#include "video_options.h"

/* Isolate file selection from user config; all profile rules/sanitizing and
 * native-frame geometry below are the real original video_options.c. */
const char *ico_config_get_string(const char *path,const char *def){(void)path;return def;}
int ico_config_get_bool(const char *path,int def){(void)path;return def;}
long long ico_config_get_int(const char *path,long long def){(void)path;return def;}
double ico_config_get_float(const char *path,double def){(void)path;return def;}
int ico_config_set_string(const char *path,const char *value){(void)path;(void)value;assert(!"Profile must not save shared config");return -1;}
int ico_config_set_bool(const char *path,int value){(void)path;(void)value;assert(!"Profile must not save shared config");return -1;}
int ico_config_set_int(const char *path,long long value){(void)path;(void)value;assert(!"Profile must not save shared config");return -1;}
int ico_config_set_float(const char *path,double value){(void)path;(void)value;assert(!"Profile must not save shared config");return -1;}
int ico_config_save(void){assert(!"Profile must not save shared config");return -1;}

static void write_profile(const char *path,const char *word)
{
    FILE *f=fopen(path,"wb");assert(f);fputs(word,f);assert(fclose(f)==0);
}

int main(int argc,char **argv)
{
    assert(argc==2);
    char path[4096];snprintf(path,sizeof(path),"%s/gpu-profile-test.txt",argv[1]);
    remove(path);
    assert(ico_nx_gpu_profile_load(path)==ICO_NX_GPU_540P);
    FILE *f=fopen(path,"rb");assert(f);fclose(f);
    const struct {const char *text;IcoNxGpuProfile profile;unsigned w,h;} cases[]={
        {"720p\n",ICO_NX_GPU_720P,1280,720},
        {"540p\n# lower workload\n",ICO_NX_GPU_540P,960,540},
        {"native\n",ICO_NX_GPU_540P,960,540}, /* Old 4:3 setting migrates to 16:9. */
        {"bad-profile\n",ICO_NX_GPU_540P,960,540}};
    for(unsigned i=0;i<sizeof(cases)/sizeof(cases[0]);i++){
        write_profile(path,cases[i].text);
        IcoVideoOptions before;ico_video_get(&before);
        before.effectFog=0;before.effectMotionBlur=1;before.effectSoftening=1;before.effectDepthOfField=1;
        before.effectGlow=1;ico_video_set(&before);
        IcoNxGpuProfile profile=ico_nx_gpu_profile_load(path);
        assert(profile==cases[i].profile);
        RdSettings settings;ico_nx_gpu_profile_apply(profile,&settings);
        IcoVideoOptions after;ico_video_get(&after);
        IcoFrame frame;ico_video_frame(&frame,448);
        assert(settings.outputWidth==1280&&settings.outputHeight==720);
        assert(settings.vsync==1&&after.vsync==1);
        assert(settings.sceneWidth==cases[i].w&&settings.sceneHeight==cases[i].h);
        assert(settings.interpolate==0&&after.framerate==ICO_FRAMERATE_ORIGINAL);
        assert(after.effectFog==0&&after.effectGlow==1);
        assert(after.effectMotionBlur==0&&after.effectSoftening==0);
        assert(after.effectDepthOfField==0);
        assert(fabsf(frame.aspect-settings.aspect)<0.00001f);
        assert(frame.w>512&&fabsf(frame.aspect-16.0f/9.0f)<0.00001f);
        assert(after.fullHeight&&settings.fullHeightScene&&settings.sceneScale==0);
        assert(after.resW==(int)cases[i].w&&after.resH==(int)cases[i].h);
    }
    /* Reading a user-selected fallback does not overwrite their file. */
    write_profile(path,"720p\n");
    assert(ico_nx_gpu_profile_load(path)==ICO_NX_GPU_720P);
    char word[16]={0};f=fopen(path,"rb");assert(f);assert(fscanf(f,"%15s",word)==1);fclose(f);
    assert(strcmp(word,"720p")==0);remove(path);
    puts("PASS: 540p/720p are always 16:9, expensive blurs disabled, other effects and saved config preserved.");
    return 0;
}
