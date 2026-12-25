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

static void check_keys(void)
{
    RdPipeKeyInt key = {0}, out[3] = {0};
    key.fs = RD_FS_VU_TEXA;
    key.vs = RD_VS_VU_MAIN;
    key.gs.colorMask = 7;
    key.gs.blend = RD_BLEND_LERP_AS;
    key.gs.zwrite = RD_ZWRITE_ON;
    key.depthFmt = RHI_FMT_D32F_S8;
    key.colorFmt = RHI_FMT_RGBA8_UNORM;

    assert(rd__add_pipe_key(out, 3, 0, &key) == 1);
    assert(memcmp(&out[0], &key, sizeof(key)) == 0);
    assert(rd__add_pipe_key(out, 3, 1, &key) == 1);

    key.fs = RD_FS_SPRITE_TEXA;
    assert(rd__add_pipe_key(out, 3, 1, &key) == 2);
    assert(memcmp(&out[1], &key, sizeof(key)) == 0);

    memset(out, 0xA5, sizeof(out));
    RdPipeKeyInt sentinel = out[0];
    assert(rd__add_pipe_key(out, 0, 0, &key) == 1);
    assert(memcmp(out, &sentinel, sizeof(sentinel)) == 0);

    puts("PASS: pipeline key insertion, deduplication and capacity");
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
        pass.key.fs = RD_FS_SPRITE_TEXA_PLANES;
        ico_nx_test_texa_flags(&r, &pass, &setup, &twin);
        assert(memcmp(&original, &twin, sizeof(twin)) == 0);
        IcoDrawCB sprite = {0};
        sprite.mode[0] = ICO_DF_DATE;
        pass.key.fs = RD_FS_SPRITE_TEXA;
        ico_nx_test_texa_flags(&r, &pass, &setup, &sprite);
        assert(memcmp(&original, &sprite, sizeof(sprite)) == 0);

        assert((twin.mode[0] & ICO_DF_DATE) != 0);
        assert(!!(twin.mode[0] & ICO_DF_TEXA_MAG_LINEAR) == !!(filters & 1));
        assert(!!(twin.mode[0] & ICO_DF_TEXA_MIN_LINEAR) == !!(filters & 2));
        assert(!!(twin.mode[0] & ICO_DF_TEXA_CLAMP_S) == !!(wraps & 1));
        assert(!!(twin.mode[0] & ICO_DF_TEXA_CLAMP_T) == !!(wraps & 2));
        assert(!!(twin.mode[0] & ICO_DF_TEXA_MIN_SAMPLED) ==
               (!gs && mips && (replacement || !!(filters & 2))));
    }
    puts("PASS: actual generated TEXA flags agree for VU and sprite shader families across filters, wraps and mip modes");
}

int main(void)
{
    check_keys(); check_flags();
    return 0;
}
