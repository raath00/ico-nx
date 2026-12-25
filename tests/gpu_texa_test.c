#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "rd_internal.h"
#include "rd_tex.h"

static RdTexRec texture;
enum { TEXTURE_ID = (7u << 16) | 1u };

void ico_nx_test_alpha_keep(const RdTexRec *t,
                           const RdTexAlphaScan *a);

RdTexRec *rd__tex_rec(uint32_t id)
{
    return id == TEXTURE_ID ? &texture : NULL;
}

static void check_range(const RdTexAlphaScan *scan,
                        RdTexSrc src, int texa,
                        unsigned low, unsigned high)
{
    uint8_t lo, hi;
    assert(rdtex_alpha_range(scan, src, texa, &lo, &hi));
    assert(lo == low && hi == high);
}

static void check_metadata(void)
{
    RdTexAlphaScan scan, out;
    const uint8_t stone[] = {
        32,40,48,0, 64,90,100,0, 2,5,9,0
    };
    const uint8_t black[] = {0,0,0,0};
    const uint8_t bit[] = {20,20,20,1};

    rdtex_alpha_scan_begin(&scan);
    assert(!scan.any);

    rdtex_alpha_scan(&scan, stone, 3);
    check_range(&scan, RD_TEXSRC_RGB24,
                RD_TEXA_80_80_AEM, 128, 128);

    rdtex_alpha_scan(&scan, black, 1);
    check_range(&scan, RD_TEXSRC_RGB24,
                RD_TEXA_80_80_AEM, 0, 128);

    rdtex_alpha_scan_begin(&scan);
    rdtex_alpha_scan(&scan, stone, 3);
    check_range(&scan, RD_TEXSRC_RGBA16,
                RD_TEXA_7F_81_AEM, 127, 127);

    rdtex_alpha_scan(&scan, bit, 1);
    check_range(&scan, RD_TEXSRC_RGBA16,
                RD_TEXA_7F_81_AEM, 127, 129);
    check_range(&scan, RD_TEXSRC_RGBA16,
                RD_TEXA_80_80_AEM, 128, 128);

    rdtex_alpha_scan_begin(&scan);
    rdtex_alpha_scan(&scan, bit, 1);
    check_range(&scan, RD_TEXSRC_RGBA16,
                RD_TEXA_7F_81_AEM, 129, 129);

    ico_nx_test_alpha_keep(&texture, &scan);
    assert(rd__tex_alpha_scan(TEXTURE_ID, &out));
    check_range(&out, RD_TEXSRC_RGBA16,
                RD_TEXA_7F_81_AEM, 129, 129);

    texture.dirty = 1;
    assert(!rd__tex_alpha_scan(TEXTURE_ID, &out));
    texture.dirty = 0;

    texture.refused = 1;
    assert(!rd__tex_alpha_scan(TEXTURE_ID, &out));
    texture.refused = 0;

    texture.state = RHI_STATE_COPY_DST;
    assert(!rd__tex_alpha_scan(TEXTURE_ID, &out));
    texture.state = RHI_STATE_SHADER_READ;

    texture.rhi.id++;
    assert(!rd__tex_alpha_scan(TEXTURE_ID, &out));
    texture.rhi.id--;

    texture.gen++;
    ico_nx_test_alpha_keep(&texture, &scan);
    assert(!rd__tex_alpha_scan(TEXTURE_ID, &out));
    texture.gen--;

    ico_nx_test_alpha_keep(&texture, NULL);
    assert(!rd__tex_alpha_scan(TEXTURE_ID, &out));

    rdtex_alpha_scan_begin(&scan);
    ico_nx_test_alpha_keep(&texture, &scan);
    assert(!rd__tex_alpha_scan(TEXTURE_ID, &out));

    puts("PASS: TEXA alpha ranges and upload metadata validity");
}

static void check_selector(void)
{
    RdStateBlock s = {0};
    s.tex = TEXTURE_ID;
    s.ds.texEnabled = 1;
    s.ds.texa = RD_TEXA_80_80_AEM;

    texture.src = RD_TEXSRC_RGB24;

    for (int filters = 0; filters < 4; filters++) {
        s.ds.magFilter = filters & 1 ?
            RD_FILTER_LINEAR : RD_FILTER_NEAREST;
        s.ds.minFilter = filters & 2 ?
            RD_FILTER_LINEAR : RD_FILTER_NEAREST;

        assert(!!rd__texa_per_texel(&s) == !!filters);
    }

    texture.src = RD_TEXSRC_RGBA16;
    assert(rd__texa_per_texel(&s));

    texture.src = RD_TEXSRC_RGBA32;
    assert(!rd__texa_per_texel(&s));

    texture.src = RD_TEXSRC_RGB24;
    s.ds.texa = RD_TEXA_80_80;
    assert(!rd__texa_per_texel(&s));

    s.ds.texa = RD_TEXA_80_80_AEM;
    s.ds.texEnabled = 0;
    assert(!rd__texa_per_texel(&s));

    s.ds.texEnabled = 1;
    s.tex = 0;
    assert(!rd__texa_per_texel(&s));

    puts("PASS: upstream TEXA selector and filter eligibility");
}

int main(void)
{
    texture.kind = RD_TEXKIND_IMAGE;
    texture.format = RD_TEXEL_RGBA8;
    texture.gen = 7;
    texture.rhi.id = 12;
    texture.state = RHI_STATE_SHADER_READ;

    check_metadata();
    check_selector();
    return 0;
}
