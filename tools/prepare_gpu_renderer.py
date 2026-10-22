"""Small HOS changes: optional profiling and cheaper scaled post filtering."""
from pathlib import Path
import argparse
import shutil

parser = argparse.ArgumentParser()
parser.add_argument('source', type=Path)
args = parser.parse_args()

# Keep large upload buffers close to their conservative requirement.
# Doubling 34 MiB to 64 MiB wastes 30 MiB in each of the two frame slots.
upload = args.source / 'port/render/rd_upload.c'
text = upload.read_text()
old = '''    while (cap < need) {
        cap *= 2;
    }'''
new = '''    while (cap < need && cap < (32ull << 20)) {
        cap *= 2;
    }
    if (cap < need) {
        const uint64_t step = 8ull << 20;
        if (need > UINT64_MAX - (step - 1)) {
            return false;
        }
        cap = (need + step - 1) & ~(step - 1);
    }'''
assert text.count(old) == 1
text = text.replace(old, new, 1)
old = 'if (g_rd.ringCap[rd__ring_slot()] >= (64ull << 20))'
assert text.count(old) == 1
upload.write_text(text.replace(old, 'if (g_rd.ringCap[rd__ring_slot()] >= (32ull << 20))', 1))

# Reuse the upload's existing all-mip scan: a constant expanded alpha can
# move through the sampler unchanged. Keep the per-texel shader otherwise.
pipeline = args.source / 'port/render/rd_pipeline.c'
text = pipeline.read_text()
marker = '#include "rd_internal.h"'
assert text.count(marker) == 1
text = text.replace(marker, marker + '\n#include "rd_tex.h"', 1)
old = '''    if (!d->texEnabled || d->texa == RD_TEXA_80_80) {
        return 0; /* TEXA 80/80 gives every texel alpha 0x80: no order to keep */
    }'''
new = '''    if (!d->texEnabled || d->tcc == RD_TCC_RGB || d->texa == RD_TEXA_80_80) {
        return 0; /* TEXA changes alpha only; RGB draws do not use it. */
    }'''
assert text.count(old) == 1
text = text.replace(old, new, 1)
old = '''    return tr && tr->src != RD_TEXSRC_RGBA32 &&
           !(tr->kind == RD_TEXKIND_IMAGE && rd__texel_is_coverage(tr->format));'''
new = '''    if (!tr || tr->src == RD_TEXSRC_RGBA32 ||
        (tr->kind == RD_TEXKIND_IMAGE && rd__texel_is_coverage(tr->format))) {
        return 0;
    }
    /* The scan covers every uploaded level, including padding. Constant
     * expanded alpha commutes with filtering; unknown/dirty images do not. */
    RdTexAlphaScan scan;
    uint8_t lo, hi;
    if (tr->kind == RD_TEXKIND_IMAGE && tr->format == RD_TEXEL_RGBA8 &&
        rd__tex_alpha_scan(s->tex, &scan) &&
        rdtex_alpha_range(&scan, (RdTexSrc)tr->src, d->texa, &lo, &hi) && lo == hi) {
        return 0;
    }
    return 1;'''
assert text.count(old) == 1
pipeline.write_text(text.replace(old, new, 1))

# Let TEXA draws use the existing smaller pixel shader at fractional scene
# scales too. Keep nearest/GS-level/clip/exact-blend exclusions upstream.
plan = args.source / 'port/render/rd_pixel_plan.c'
text = plan.read_text()
replacements = (
    ('static bool twinLoaded(void)', 'static bool twinLoaded(RdFsId fs)'),
    ('g_rd.fs[RD_FS_VU_NP].id', 'g_rd.fs[fs].id'),
    ('rd__log("planes: vu_np_ps is not loaded: the VU draws keep their planes at every scale");',
     'rd__log("planes: simplified fragment module %u is not loaded; keeping planes", (unsigned)fs);'),
    ('    if (today != RD_FS_VU || g_rd.dstMode != RD_BLEND_EXACT_OFF ||',
     '''    const RdFsId twin = today == RD_FS_VU_TEXA ? RD_FS_VU_TEXA_NP : RD_FS_VU_NP;
    if ((today != RD_FS_VU && today != RD_FS_VU_TEXA) || g_rd.dstMode != RD_BLEND_EXACT_OFF ||'''),
    ('!twinLoaded()) {\n        return today;', '!twinLoaded(twin)) {\n        return today;'),
    ('    return RD_FS_VU_NP;', '    return twin;'),
    ('    if (k->fs != RD_FS_VU || !g_rd.profile.vuPlanesFrac ||',
     '''    const RdFsId twin = k->fs == RD_FS_VU_TEXA ? RD_FS_VU_TEXA_NP : RD_FS_VU_NP;
    if ((k->fs != RD_FS_VU && k->fs != RD_FS_VU_TEXA) || !g_rd.profile.vuPlanesFrac ||'''),
    ('!twinLoaded()) {\n        return n;', '!twinLoaded(twin)) {\n        return n;'),
    ('    t.fs = RD_FS_VU_NP;', '    t.fs = (uint8_t)twin;'),
    ('if (dp && dp->key.fs == RD_FS_VU_NP)',
     'if (dp && (dp->key.fs == RD_FS_VU_NP || dp->key.fs == RD_FS_VU_TEXA_NP))'),
)
for old, new in replacements:
    assert text.count(old) == 1, old
    text = text.replace(old, new, 1)
text = text.replace(' * distance 0), vu_texa_ps\'s draws (its twin vu_texa_np_ps is built, but\n'
                    ' * fillDrawCB\'s per-texel TEXA bits are vu_texa_ps\'s alone and the start-up\n'
                    ' * set would need a twin of every vu_texa_ps key), and every draw under an\n',
                    ' * distance 0), and every draw under an\n')
text = '// HOS: both VU pixel families use their existing fractional-scale twins.\n' + text
plan.write_text(text)

# Scaled screen-target copies use the existing ordinary sampler. Remove
# the PC area/B-spline enhancement from both planning and generated shader.
replay = args.source / 'port/render/rd_replay.c'
text = replay.read_text()
begin = text.index('static int spriteAbove1x(')
end = text.index('\n}\n', begin) + 3
signature = text[begin:text.index('\n{', begin)]
text = text[:begin] + signature + '''
{
    (void)r;
    (void)dp;
    (void)ds;
    return 0; /* HOS: ordinary filtering, without scaled-copy enhancement. */
}
''' + text[end:]
old = 'fs == RD_FS_SPRITE_TEXA || fs == RD_FS_VU_TEXA || fs == RD_FS_SPRITE_TEXA_PLANES || stqTexa;'
new = '''fs == RD_FS_SPRITE_TEXA || fs == RD_FS_VU_TEXA || fs == RD_FS_VU_TEXA_NP ||
        fs == RD_FS_SPRITE_TEXA_PLANES || stqTexa;'''
assert text.count(old) == 1
replay.write_text(text.replace(old, new, 1))

shader = args.source / 'port/shaders/sprite.hlsl'
text = shader.read_text()
begin = text.index('bool sprite_above1x(')
end = text.index('\n}\n', begin) + 3
text = text[:begin] + '''bool sprite_above1x(float2 uv, out uint4 t)
{
    t = uint4(0u, 0u, 0u, 0u);
    return false; // HOS: use the normal sampler path below.
}
''' + text[end:]
shader.write_text(text)

file = args.source / 'port/render/rd_perf.c'
text = file.read_text()
replacements = {
    'static bool s_passesMode;':
        'static bool s_samplePasses = true;\nstatic bool s_passesMode;',
    "    s_passesMode = env && env[0] == '1';":
        "    s_passesMode = env && env[0] == '1';\n"
        '    s_samplePasses = !env || strcmp(env, "off") != 0;',
    '    } else if (s_passesMode) {':
        '    } else if (!s_samplePasses) {\n'
        '        rd__log("GPU pass timing: off (ICO_RD_PERF_PASSES=off)");\n'
        '    } else if (s_passesMode) {',
    '(s_passesMode || s_t0 - s_passLastMs >= RD_PERF_PASS_EVERY_MS)':
        '(s_passesMode || (s_samplePasses && s_t0 - s_passLastMs >= RD_PERF_PASS_EVERY_MS))',
}
for old, new in replacements.items():
    if text.count(old) != 1:
        raise SystemExit(f'Unexpected upstream timing code: {old}')
    text = text.replace(old, new, 1)
file.write_text(text)

# HOS has less bandwidth than a desktop GPU. Try the existing copy-eliding
# paths as defaults, not forced developer overrides: their startup pixel
# self-tests can disable them if the driver returns incorrect data.
profile = args.source / 'port/render/rd_profile.c'
text = profile.read_text()
marker = '    /* the [dev] keys, through the host\'s environment */'
assert text.count(marker) == 1
text = text.replace(marker, '''#ifdef __SWITCH__
    p->fogLocal = p->localRead;
    p->dateStencil = p->localRead;
    p->fxDstLocal = p->localRead;
    p->blurFold = true;
    /* Post sprites need a filterable UNORM view for the hardware sampler. */
    p->uintViewWork = false;
    p->uintViewScene = false;
#endif

''' + marker, 1)
profile.write_text(text)

# A folded pair evaluates the first pass at four taps of the second pass.
# Compute its reciprocal once on the CPU, instead of dividing eight times
# per output pixel. Folded pairs have no blend, so blend.xy is spare.
replay = args.source / 'port/render/rd_replay_tiler.c'
text = replay.read_text()
marker = '    cb.scale[0] = (float)p1.src->tw; /* pass 1\'s t1: WORK0, its fetch\'s clamp */'
assert text.count(marker) == 1
text = text.replace(marker, '''    const float firstReciprocal[2] = {
        1.0f / (p1.p.rect[2] - p1.p.rect[0]),
        1.0f / (p1.p.rect[3] - p1.p.rect[1])};
    memcpy(cb.blend, firstReciprocal, sizeof(firstReciprocal)); /* unused blend.xy */
''' + marker, 1)
replay.write_text(text)

replay = args.source / 'port/render/rd_replay.c'
text = replay.read_text()
begin = text.index('static void blurAux1(IcoDrawCB *cb)')
end = text.index('\n}\n', begin)
text = text[:end] + '''
    /* TEX0's logical size is in aux1.zw now; FX does not read tex.xy.
     * Reuse it for the sampler's inverse image size, once per draw. */
    cb->tex[0] = cb->tex[2] > 0.0f ? 1.0f / cb->tex[2] : 0.0f;
    cb->tex[1] = cb->tex[3] > 0.0f ? 1.0f / cb->tex[3] : 0.0f;
''' + text[end:]
marker = '    blurAux1(&cb);'
assert text.count(marker) == 1
text = text.replace(marker, marker + '''
    if (src && src->format == RHI_FMT_RGBA8_UNORM) {
        cb.mode[0] |= 65536u; /* nx_fx_filter.hlsli NX_FXF_FILTERABLE */
    }''', 1)
replay.write_text(text)

replay = args.source / 'port/render/rd_replay_tiler.c'
text = replay.read_text()
marker = '    cb.scale[1] = (float)p1.src->th;'
assert text.count(marker) == 1
text = text.replace(marker, marker + '''
    cb.tex[0] = 1.0f / (float)p1.src->tw; /* sampler reads WORK0, not WORK1 */
    cb.tex[1] = 1.0f / (float)p1.src->th;''', 1)
text = text.replace('    cb.mode[0] = p2.flags;',
                    '    cb.mode[0] = p2.flags | 65536u; /* fold requires RGBA8 targets */', 1)
replay.write_text(text)

plan = args.source / 'port/render/rd_fx_plan.c'
text = plan.read_text()
marker = '    rd__replay_blur_aux1(&cb);'
assert text.count(marker) == 1
text = text.replace(marker, marker + '''
    if (x->src && x->src->format == RHI_FMT_RGBA8_UNORM) {
        cb.mode[0] |= 65536u; /* nx_fx_filter.hlsli NX_FXF_FILTERABLE */
    }''', 1)
plan.write_text(text)

# Use the existing GS four-tap/nearest path for scaled post effects. The PC
# enhancement used an area/B-spline kernel with nested taps and integer
# division at each pixel. Keep TEXA, wrapping, alpha tests and blending.
shader = args.source / 'port/shaders/fx_sprite.hlsl'
text = shader.read_text()
function = text.index('uint4 fx_sprite_texel(')
start = text.index('    if ((flags & FXF_ABOVE1X) != 0u) {', function)
end = text.index('    } else if ((flags & FXF_LINEAR) != 0u) {', start)
text = text[:start] + text[end:].replace('    } else if', '    if', 1)
text = text.replace(
    "// The sprite's texel at (su, sv), t1's 12.4 texels: above 1x the step's\n"
    "// kernel (FXF_ABOVE1X, g_scale.w), else the GS's bilinear (FXF_LINEAR) or\n"
    "// nearest texel, each tap addressed by fx_texel's rules and TEXA'd before\n"
    "// filtering",
    "// GS bilinear or nearest sampling at every scene scale; preserve TEXA and wrapping.")
# With the area kernel removed, the existing alpha-only shortcut is exact
# at scaled resolutions too: it is the same bilinear calculation on alpha.
old = 'if ((flags & (FXF_ALPHA_ONLY | FXF_ABOVE1X)) == FXF_ALPHA_ONLY) {'
assert text.count(old) == 1
text = text.replace(old, 'if ((flags & FXF_ALPHA_ONLY) != 0u) {')
text = text.replace('// FXF_ALPHA_ONLY below 1x (the kernels\' path takes the whole texel): the',
                    '// FXF_ALPHA_ONLY at every scene scale: the')
for old, new in (
    ('gs_div_trunc((X - x0) * (u1 - u0), x1 - x0)',
     'gs_div_trunc_rcp((X - x0) * (u1 - u0), x1 - x0, asfloat(g_blend.x))'),
    ('gs_div_trunc((Y - y0) * (v1 - v0), y1 - y0)',
     'gs_div_trunc_rcp((Y - y0) * (v1 - v0), y1 - y0, asfloat(g_blend.y))')):
    assert text.count(old) == 1
    text = text.replace(old, new, 1)
text = text.replace('//   g_aux0   x x0 | y0 << 16, y x1 | y1 << 16 (its rect, 12.4),',
                    '//   g_blend.xy  pass 1 rect reciprocals as float bits (no blend in a folded pair)\n'
                    '//   g_aux0   x x0 | y0 << 16, y x1 | y1 << 16 (its rect, 12.4),')
text = '// HOS: scaled post effects use the GS four-tap filter, not the PC resampling kernel.\n' + text
# The sampler replaces four manual loads only where its addressing and
# RGBA32 interpretation match. Its rounding differs slightly from GS's
# three truncated lerps; alpha-tested/DATE draws keep the exact path.
shutil.copyfile(Path(__file__).resolve().parents[1] / 'gpu/fx_filter.hlsli',
                args.source / 'port/shaders/nx_fx_filter.hlsli')
marker = '// The destination at the fragment\'s texel px, 0..255:'
assert text.count(marker) == 1
text = text.replace(marker, '#include "nx_fx_filter.hlsli"\n\n' + marker, 1)
marker = 'uint4 fx_sprite_texel(int su, int sv, uint flags)\n{\n    uint4 t;'
assert text.count(marker) == 1
text = text.replace(marker, marker + '''
#if !defined(ICO_UINT_SRC) && !defined(ICO_FX_DST_LOCAL)
    [branch] if (nx_fx_sample_linear(su, sv, flags, g_tex.zw, fx_src_crop16() >> 4, t)) {
        return t;
    }
#endif''', 1)
marker = '    uint ta;\n    if ((flags & FXF_LINEAR) != 0u) {'
assert text.count(marker) == 1
text = text.replace(marker, '''    uint4 sampled;
    [branch] if (nx_fx_sample_linear(su, sv, flags, g_tex.zw, fx_src_crop16() >> 4, sampled)) {
        return min((sampled.a * a) >> 7, 255u);
    }
''' + marker, 1)
begin = text.index('    const uint4 a = fx2_texel(i0, flags);')
end = text.index('    const uint rg = uint(g_scale.z)', begin)
original = text[begin:end]
text = text[:begin] + '''    uint4 filtered;
    [branch] if (!nx_fx_sample_linear(u, v, flags, g_scale.xy, 0, filtered)) {
''' + ''.join('    ' + line + '\n' for line in original.splitlines()) + '''        filtered = gs_bilerp(a, b, cc, d, fu, fv);
    }
''' + text[end:]
old = 'fx2_tfx(gs_bilerp(a, b, cc, d, fu, fv), col, flags)'
assert text.count(old) == 1
text = text.replace(old, 'fx2_tfx(filtered, col, flags)', 1)
old = "#ifndef ICO_UINT_SRC\n// fx_texel's addressing at scale 1"
assert text.count(old) == 1
text = text.replace(old, "#if !defined(ICO_UINT_SRC) && !defined(ICO_FX_DST_LOCAL)\n"
                    "// fx_texel's addressing at scale 1", 1)
shader.write_text(text)
