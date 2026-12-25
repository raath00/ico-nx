"""Adapt the real Vulkan backend for HOS loading, cache files and state reuse.

The existing texel-comparison integration checks are retained unchanged.
The pinned upstream checkout and the working 0.5.1 game build are preserved.
"""
from pathlib import Path
import shutil
import argparse

root = Path(__file__).resolve().parents[1]
source = root / 'upstream/ico-pc/port/rhi'
parser = argparse.ArgumentParser()
parser.add_argument('--output', type=Path, default=root / 'build/vulkan-rhi-src')
args = parser.parse_args()
target = args.output.resolve()
if not target.is_relative_to((root / 'build').resolve()):
    raise SystemExit('The generated RHI must stay within build/')
shutil.copytree(source, target, dirs_exist_ok=True)
header = target / 'vk/vk_internal.h'
text = header.read_text()
text = text.replace('#ifdef ICO_RHI_MOLTENVK\n#define VK_ENABLE_BETA_EXTENSIONS 1',
    '#if defined(ICO_RHI_MOLTENVK) || defined(ICO_RHI_STATIC_NX)\n#define VK_ENABLE_BETA_EXTENSIONS 1', 1)
text = '#ifdef ICO_RHI_STATIC_NX\n#define VK_USE_PLATFORM_VI_NN 1\n#endif\n' + text
header.write_text(text)
device = target / 'vk/vk_device.c'
text = device.read_text()
# Support directly linked NVK without enabling MoltenVK-specific
# portability features or device workarounds.
for marker in [
    "    uint32_t loaderVersion = VK_API_VERSION_1_0;",
    "    /* SDL's surface and the backend must use the same statically linked driver. */",
]:
    old = '#ifdef ICO_RHI_MOLTENVK\n' + marker
    new = '#if defined(ICO_RHI_MOLTENVK) || defined(ICO_RHI_STATIC_NX)\n' + marker
    assert text.count(old) == 1, marker
    text = text.replace(old, new, 1)

# These paths require writable Volk function pointers, which are
# unavailable when Vulkan functions are linked directly.
for marker in [
    "\n/* ICO_VK_FAKE_API=1.0:",
    "    volkLoadInstanceOnly(g_vkr.instance);",
    "    if (fake10) {",
    "    volkLoadDevice(g_vkr.device);",
]:
    old = '#ifndef ICO_RHI_MOLTENVK\n' + marker
    new = '#if !defined(ICO_RHI_MOLTENVK) && !defined(ICO_RHI_STATIC_NX)\n' + marker
    assert text.count(old) == 1, marker
    text = text.replace(old, new, 1)

text = text.replace(
    "the Vulkan loader differs from the linked MoltenVK driver",
    "the Vulkan loader differs from the statically linked driver"
)

# RhiDeviceDesc's opaque window slot carries the native libnx NWindow on HOS.
# No SDL loader, EGL or CPU framebuffer is involved in this path.
needle = '    if (desc->sdlWindow) {\n#ifdef ICO_RHI_HAVE_SDL\n        Uint32 n = 0;'
assert needle in text
text = text.replace(needle, '''    if (desc->sdlWindow) {
#ifdef ICO_RHI_STATIC_NX
        exts[extCount++] = VK_KHR_SURFACE_EXTENSION_NAME;
        exts[extCount++] = VK_NN_VI_SURFACE_EXTENSION_NAME;
#elif defined(ICO_RHI_HAVE_SDL)
        Uint32 n = 0;''', 1)
needle = '    if (desc->sdlWindow) {\n#ifdef ICO_RHI_HAVE_SDL\n        g_vkr.window = desc->sdlWindow;'
assert needle in text
text = text.replace(needle, '''    if (desc->sdlWindow) {
#ifdef ICO_RHI_STATIC_NX
        g_vkr.window = desc->sdlWindow;
        VkViSurfaceCreateInfoNN ci = {
            .sType = VK_STRUCTURE_TYPE_VI_SURFACE_CREATE_INFO_NN,
            .window = desc->sdlWindow,
        };
        if (!VKR_CHECK(vkCreateViSurfaceNN(g_vkr.instance, &ci, NULL, &g_vkr.surface))) {
            rhi_shutdown();
            return false;
        }
#elif defined(ICO_RHI_HAVE_SDL)
        g_vkr.window = desc->sdlWindow;''', 1)
needle = '        int w = 0, h = 0;\n#ifdef ICO_RHI_HAVE_SDL'
assert needle in text
text = text.replace(needle, '''        int w = 0, h = 0;
#ifdef ICO_RHI_STATIC_NX
        uint32_t nw = 0, nh = 0;
        if (R_FAILED(nwindowGetDimensions((NWindow *)g_vkr.window, &nw, &nh))) {
            rhi_shutdown();
            return false;
        }
        w = (int)nw; h = (int)nh;
#endif
#ifdef ICO_RHI_HAVE_SDL''', 1)
text = '#ifdef ICO_RHI_STATIC_NX\n#include <switch.h>\n#endif\n' + text
needle = '        g_vkr.timestamps = bits > 0 && g_vkr.props.limits.timestampPeriod > 0.0f;'
assert needle in text
text = text.replace(needle, '''        const char *timing = getenv("ICO_RHI_TIMESTAMPS");
        g_vkr.timestamps = bits > 0 && g_vkr.props.limits.timestampPeriod > 0.0f &&
                           !(timing && timing[0] == '0');''', 1)
device.write_text(text)

# HOS cannot rename over an existing file. Route only the game's persistent
# pipeline cache through the same recoverable replacement used for saves.
pipeline = target / 'vk/vk_pipeline.c'
text = pipeline.read_text()
text = '#ifdef ICO_RHI_NX_CACHE_FS\n#include "fs_nx.h"\n#endif\n' + text
needle = 'static bool vkr_rename_over(const char *from, const char *to)\n{\n#ifdef _WIN32'
assert needle in text
text = text.replace(needle, '''static bool vkr_rename_over(const char *from, const char *to)
{
#if defined(ICO_RHI_NX_CACHE_FS)
    return ico_nx_rename_replace(from, to) == 0;
#elif defined(_WIN32)''', 1)
needle = 'FILE *fp = s_cachePath[0] ? fopen(s_cachePath, "rb") : NULL;'
assert needle in text
text = text.replace(needle, '''#ifdef ICO_RHI_NX_CACHE_FS
    FILE *fp = s_cachePath[0] ? ico_nx_fopen_recover(s_cachePath, "rb") : NULL;
#else
    ''' + needle + '\n#endif', 1)
pipeline.write_text(text)
print(f'Prepared original ico-pc Vulkan RHI in {target}')
