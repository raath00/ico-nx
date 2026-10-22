// Hardware filtering for ordinary clamped RGBA32 post effects.
// Other formats, wrapping and alpha tests retain the GS arithmetic.
#ifndef ICONX_FX_FILTER_HLSLI
#define ICONX_FX_FILTER_HLSLI
#define NX_FXF_FILTERABLE 65536u // CPU confirmed an RGBA8_UNORM source target.
#ifdef ICO_GS_MATH_C
#define NX_FX_FN static inline
#else
#define NX_FX_FN
#endif

NX_FX_FN bool nx_fx_linear_ok(uint flags, uint format, uint test,
                             int logicalW, int logicalH, int width, int height, int crop)
{
    const uint linearClamp = 16u | 32u | 64u; // FXF_LINEAR, CLAMP_S, CLAMP_T
    return (flags & NX_FXF_FILTERABLE) != 0u && format == 0u &&
           (flags & linearClamp) == linearClamp &&
           (flags & 1024u) == 0u && // No DATE; preserve exact alpha-test boundaries.
           ((test & 256u) == 0u || (test & 255u) == 1u) &&
           width > 0 && height > 0 && crop >= 0 &&
           logicalW >= width + crop && logicalH >= height;
}

#if !defined(ICO_GS_MATH_C) && !defined(ICO_UINT_SRC) && !defined(ICO_FX_DST_LOCAL)
bool nx_fx_sample_linear(int u, int v, uint flags, float2 size, int crop, out uint4 texel)
{
    texel = uint4(0u, 0u, 0u, 0u);
    [branch] if (!nx_fx_linear_ok(flags, g_mode.y >> 8, g_mode.z,
                         int(g_aux1.z), int(g_aux1.w), int(size.x), int(size.y), crop)) {
        return false;
    }
    // UVs are already on the GS's 1/16-texel grid. The bound sampler's
    // magnification filter is linear; both axes clamp to the backing image.
    float2 uv = float2(u, v) * (1.0 / 16.0) * g_tex.xy; // CPU's reciprocal image size.
    texel = uint4(floor(saturate(g_texture.SampleLevel(g_sampler, uv, 0.0)) * 255.0 + 0.5));
    return true;
}
#endif
#undef NX_FX_FN
#endif
