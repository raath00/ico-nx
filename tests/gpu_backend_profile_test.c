/* Exercise the actual generated renderer profile and its automatic fallback. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "rd_internal.h"

RdContext g_rd;
static RhiLimits limits;
const RhiLimits *rhi_limits(void) { return &limits; }
RhiBackendKind rhi_backend(void) { return RHI_BACKEND_VULKAN; }
int rd__dst_asked_env(void) { return RD_BLEND_EXACT_OFF; }
const char *rd__blend_exact_name(int mode) { (void)mode; return "off"; }
void rd__log(const char *fmt, ...) { (void)fmt; }

int main(void)
{
    const char *names[] = {"FOG_PATH", "DATE_PATH", "STORE_PLAN", "BLUR_FOLD",
        "UINT_VIEW", "ALPHA_PLAN", "FX_PLAN", "FX_DST_LOCAL", "VU_PLANES"};
    for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++){
        char name[64]; snprintf(name,sizeof(name),"ICO_RD_%s",names[i]); unsetenv(name);
    }
    limits.vendorId=0x10DEu; limits.driverText="NVK";
    limits.localRead=true; limits.uintView=true;
    rd__profile_init();
    assert(g_rd.profile.dateStencil&&g_rd.profile.fxDstLocal&&g_rd.profile.fogLocal);
    assert(g_rd.profile.blurFold&&!g_rd.profile.uintViewScene&&!g_rd.profile.uintViewWork);
    assert(!g_rd.profile.devSet); /* Self-tests must be allowed to reject defaults. */
    unsigned bits=RD_PROFILE_DATE_STENCIL|RD_PROFILE_FX_DST_LOCAL|RD_PROFILE_FOG_LOCAL;
    rd__profile_self_test_off(bits);
    assert(!g_rd.profile.dateStencil&&!g_rd.profile.fxDstLocal&&!g_rd.profile.fogLocal);
    assert((g_rd.profile.selfTestOff&bits)==bits);
    assert(g_rd.profile.blurFold); /* An unrelated path is not disabled. */
    limits.localRead=false;
    rd__profile_init();
    assert(!g_rd.profile.dateStencil&&!g_rd.profile.fxDstLocal&&!g_rd.profile.fogLocal);
    puts("PASS: native copy-eliding defaults respect capabilities and automatic self-test fallback");
    return 0;
}
