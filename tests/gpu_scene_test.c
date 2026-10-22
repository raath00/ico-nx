#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rd_replay.h"

RdContext g_rd;
RdPerfRecord g_rdPerf;
static RdTexRec texture;
void ico_nx_test_texa_flags(const Replay *r, const RdDrawPass *dp,
                          const DrawSetup *ds, IcoDrawCB *cb);
void rd__log(const char *fmt, ...) { (void)fmt; }
RdTexRec *rd__tex_rec(uint32_t id) { return id == 1 ? &texture : NULL; }

static void check_selection(void)
{
    const struct { float x, y; int whole; } scales[] = {
        {1,1,1}, {2,2,1}, {960.0f/688,540.0f/448,0},
        {1280.0f/688,720.0f/448,0}, {2,2.5f,0}
    };
    const RdFsId shaders[] = {RD_FS_VU, RD_FS_VU_TEXA, RD_FS_SPRITE};
    unsigned cells = 0;
    g_rd.hasDevice = true;
    g_rd.fs[RD_FS_VU_NP].id = 1;
    g_rd.fs[RD_FS_VU_TEXA_NP].id = 2;
    for (int flag=0; flag<2; flag++)
    for (int preset=0; preset<2; preset++)
    for (int exact=0; exact<3; exact++)
    for (unsigned scale=0; scale<sizeof(scales)/sizeof(scales[0]); scale++)
    for (int filters=0; filters<4; filters++)
    for (int tex=0; tex<4; tex++)
    for (int plane=0; plane<2; plane++)
    for (unsigned fs=0; fs<sizeof(shaders)/sizeof(shaders[0]); fs++) {
        g_rd.profile.vuPlanesFrac = flag;
        g_rd.settings.preset = preset ? RD_PRESET_ENHANCED : RD_PRESET_ORIGINAL;
        g_rd.dstMode = (uint8_t)exact;
        RdStateBlock s = {0};
        s.ds.texEnabled = tex != 0;
        s.ds.magFilter = filters & 1 ? RD_FILTER_LINEAR : RD_FILTER_NEAREST;
        s.ds.minFilter = filters & 2 ? RD_FILTER_LINEAR : RD_FILTER_NEAREST;
        s.tex = tex ? 1 : 0;
        texture.kind = RD_TEXKIND_IMAGE;
        texture.gsLevels = tex >= 2 ? 3 : 1;
        texture.replacement = tex == 3;
        RdTargetRec target = {0};
        target.sx = scales[scale].x;
        target.sy = scales[scale].y;
        RdDrawPass p = {0};
        p.flags = plane ? ICO_DF_PLANE : 0;
        RdFsId today = shaders[fs];
        int drop = flag && preset && !exact && !scales[scale].whole &&
                   !(tex && filters == 0) && tex != 2 && !plane && fs < 2;
        RdFsId want = drop ? (fs ? RD_FS_VU_TEXA_NP : RD_FS_VU_NP) : today;
        assert(rd__vu_pixel_fs(today, &s, &target, &p) == want);
        cells++;
    }
    printf("PASS: %u scene selection cells: both shader families and all precision exclusions\n", cells);
}

static void check_warmup(void)
{
    g_rd.profile.vuPlanesFrac = true;
    g_rd.settings.preset = RD_PRESET_ENHANCED;
    g_rd.dstMode = RD_BLEND_EXACT_OFF;
    g_rd.sceneSx = 960.0f/688;
    g_rd.sceneSy = 540.0f/448;
    for (int texa=0; texa<2; texa++) {
        RdPipeKeyInt key = {0}, out[3] = {0};
        key.fs = texa ? RD_FS_VU_TEXA : RD_FS_VU;
        key.vs = RD_VS_VU_MAIN;
        key.gs.colorMask = 7;
        key.gs.blend = RD_BLEND_LERP_AS;
        key.gs.zwrite = RD_ZWRITE_ON;
        key.depthFmt = RHI_FMT_D32F_S8;
        key.colorFmt = RHI_FMT_RGBA8_UNORM;
        RdPipeKeyInt want = key;
        want.fs = texa ? RD_FS_VU_TEXA_NP : RD_FS_VU_NP;
        assert(rd__vu_pixel_fs_enum(out, 3, 0, &key) == 1);
        assert(memcmp(&out[0], &want, sizeof(want)) == 0);
        assert(rd__vu_pixel_fs_enum(out, 3, 1, &key) == 1); /* No duplicates. */
        memset(out, 0xA5, sizeof(out));
        RdPipeKeyInt sentinel = out[0];
        assert(rd__vu_pixel_fs_enum(out, 0, 0, &key) == 1);
        assert(memcmp(out, &sentinel, sizeof(sentinel)) == 0); /* Count overflow safely. */
        g_rd.fs[want.fs].id = 0;
        assert(rd__vu_pixel_fs_enum(out, 3, 0, &key) == 0);
        RdStateBlock s = {0}; RdTargetRec target = {0};
        target.sx = g_rd.sceneSx; target.sy = g_rd.sceneSy;
        assert(rd__vu_pixel_fs((RdFsId)key.fs, &s, &target, NULL) == key.fs);
        g_rd.fs[want.fs].id = 1;
        g_rd.sceneSx = g_rd.sceneSy = 2;
        assert(rd__vu_pixel_fs_enum(out, 3, 0, &key) == 0);
        g_rd.sceneSx = 960.0f/688; g_rd.sceneSy = 540.0f/448;
    }
    puts("PASS: both warmup twins preserve complete keys, deduplicate, respect capacity and missing modules");
}

static void check_flags(void)
{
    for (int filters=0; filters<4; filters++)
    for (int wraps=0; wraps<4; wraps++)
    for (int mips=0; mips<2; mips++)
    for (int gs=0; gs<2; gs++)
    for (int replacement=0; replacement<2; replacement++) {
        Replay r = {0}; RdDrawPass pass = {0}; DrawSetup setup = {0};
        r.st.ds.magFilter = filters & 1 ? RD_FILTER_LINEAR : RD_FILTER_NEAREST;
        r.st.ds.minFilter = filters & 2 ? RD_FILTER_LINEAR : RD_FILTER_NEAREST;
        r.st.ds.wrap.s = wraps & 1 ? RD_WRAP_CLAMP : RD_WRAP_REPEAT;
        r.st.ds.wrap.t = wraps & 2 ? RD_WRAP_CLAMP : RD_WRAP_REPEAT;
        setup.mipmapped = mips; setup.gsLevels = gs ? 3 : 0;
        setup.replacement = replacement; g_rd.filterUpgrade = 1;
        IcoDrawCB original, twin;
        memset(&original, 0, sizeof(original)); original.mode[0] = ICO_DF_DATE;
        twin = original;
        pass.key.fs = RD_FS_VU_TEXA;
        ico_nx_test_texa_flags(&r, &pass, &setup, &original);
        pass.key.fs = RD_FS_VU_TEXA_NP;
        ico_nx_test_texa_flags(&r, &pass, &setup, &twin);
        assert(memcmp(&original, &twin, sizeof(twin)) == 0);
        assert((twin.mode[0] & ICO_DF_DATE) != 0);
        assert(!!(twin.mode[0] & ICO_DF_TEXA_MAG_LINEAR) == !!(filters & 1));
        assert(!!(twin.mode[0] & ICO_DF_TEXA_MIN_LINEAR) == !!(filters & 2));
        assert(!!(twin.mode[0] & ICO_DF_TEXA_CLAMP_S) == !!(wraps & 1));
        assert(!!(twin.mode[0] & ICO_DF_TEXA_CLAMP_T) == !!(wraps & 2));
        assert(!!(twin.mode[0] & ICO_DF_TEXA_MIN_SAMPLED) ==
               (!gs && mips && (replacement || !!(filters & 2))));
    }
    puts("PASS: actual generated TEXA flags agree for full/simplified shaders across filters, wraps and mip modes");
}

int main(void)
{
    check_selection(); check_warmup(); check_flags();
    return 0;
}
