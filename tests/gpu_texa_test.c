#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "rd_internal.h"
#include "rd_tex.h"

static RdTexRec texture;
enum { TEXTURE_ID = (7u << 16) | 1u };
void ico_nx_test_alpha_keep(const RdTexRec *t, const RdTexAlphaScan *a);

RdTexRec *rd__tex_rec(uint32_t id)
{
    return id == TEXTURE_ID ? &texture : NULL;
}

int main(void)
{
    RdStateBlock s = {0};
    s.tex = TEXTURE_ID;
    s.ds.texEnabled = 1;
    s.ds.tcc = RD_TCC_RGBA;
    s.ds.magFilter = RD_FILTER_LINEAR;
    s.ds.texa = RD_TEXA_80_80_AEM;
    texture.kind = RD_TEXKIND_IMAGE;
    texture.format = RD_TEXEL_RGBA8;
    texture.src = RD_TEXSRC_RGB24;
    texture.gen = 7;
    texture.rhi.id = 12;
    texture.state = RHI_STATE_SHADER_READ;
    RdTexAlphaScan scan;
    const uint8_t stone[] = {32,40,48,0, 64,90,100,0, 2,5,9,0};
    rdtex_alpha_scan_begin(&scan);
    rdtex_alpha_scan(&scan, stone, 3);
    ico_nx_test_alpha_keep(&texture, &scan);
    assert(rd__texa_per_texel(&s) == 0);

    /* A black texel in a later mip invalidates the constant-alpha proof. */
    const uint8_t black[] = {0,0,0,0};
    rdtex_alpha_scan(&scan, black, 1);
    ico_nx_test_alpha_keep(&texture, &scan);
    assert(rd__texa_per_texel(&s) == 1);
    s.ds.tcc = RD_TCC_RGB;
    assert(rd__texa_per_texel(&s) == 0); /* Black alpha is unused in RGB draws. */
    texture.dirty = 1;
    assert(rd__texa_per_texel(&s) == 0); /* Does not need scan metadata. */
    texture.dirty = 0;
    s.ds.tcc = RD_TCC_RGBA;
    assert(rd__texa_per_texel(&s) == 1);
    rdtex_alpha_scan_begin(&scan);
    rdtex_alpha_scan(&scan, stone, 3);
    texture.src = RD_TEXSRC_RGBA16;
    s.ds.texa = RD_TEXA_7F_81_AEM;
    ico_nx_test_alpha_keep(&texture, &scan);
    assert(rd__texa_per_texel(&s) == 0); /* Constant 127, all A bits zero. */
    const uint8_t bit[] = {20,20,20,1};
    rdtex_alpha_scan(&scan, bit, 1);
    ico_nx_test_alpha_keep(&texture, &scan);
    assert(rd__texa_per_texel(&s) == 1); /* Mixed 127/129. */
    rdtex_alpha_scan_begin(&scan);
    rdtex_alpha_scan(&scan, bit, 1);
    ico_nx_test_alpha_keep(&texture, &scan);
    assert(rd__texa_per_texel(&s) == 0); /* Constant 129, all A bits one. */
    rdtex_alpha_scan(&scan, stone, 3);
    ico_nx_test_alpha_keep(&texture, &scan);
    s.ds.texa = RD_TEXA_80_80_AEM;
    assert(rd__texa_per_texel(&s) == 0); /* Both bits expand to 128. */

    /* These exercise the real upload metadata accessor, not a test stub. */
    texture.dirty = 1; assert(rd__texa_per_texel(&s) == 1); texture.dirty = 0;
    texture.refused = 1; assert(rd__texa_per_texel(&s) == 1); texture.refused = 0;
    texture.state = RHI_STATE_COPY_DST;
    assert(rd__texa_per_texel(&s) == 1);
    texture.state = RHI_STATE_SHADER_READ;
    texture.rhi.id++; assert(rd__texa_per_texel(&s) == 1); texture.rhi.id--;
    texture.gen++;
    ico_nx_test_alpha_keep(&texture, &scan);
    assert(rd__texa_per_texel(&s) == 1); /* Stale slot generation. */
    texture.gen--;
    ico_nx_test_alpha_keep(&texture, NULL);
    assert(rd__texa_per_texel(&s) == 1); /* An unscanned upload. */
    rdtex_alpha_scan_begin(&scan);
    ico_nx_test_alpha_keep(&texture, &scan);
    assert(rd__texa_per_texel(&s) == 1); /* Empty metadata. */
    rdtex_alpha_scan(&scan, stone, 3);
    ico_nx_test_alpha_keep(&texture, &scan);
    texture.kind = RD_TEXKIND_TARGET;
    assert(rd__texa_per_texel(&s) == 1);
    texture.kind = RD_TEXKIND_IMAGE;
    texture.format = RD_TEXEL_BC1;
    assert(rd__texa_per_texel(&s) == 1);
    texture.format = RD_TEXEL_RGBA8;
    texture.src = RD_TEXSRC_RGBA32;
    assert(rd__texa_per_texel(&s) == 0); /* Existing trivial cases remain. */
    texture.src = RD_TEXSRC_RGB24;
    s.ds.magFilter = RD_FILTER_NEAREST;
    assert(rd__texa_per_texel(&s) == 0);
    s.ds.magFilter = RD_FILTER_LINEAR;
    s.ds.texEnabled = 0;
    assert(rd__texa_per_texel(&s) == 0);
    s.ds.texEnabled = 1;
    s.tex = 0;
    assert(rd__texa_per_texel(&s) == 0);
    puts("PASS: actual TEXA selector: unused RGB alpha, constant alpha, all mips, mixed/black alpha and stale/dirty fallback");
    return 0;
}
