"""Extract the exact generated RHI cache rename function for hosted HOS-FS tests."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
text=(root/'build/gpu-game-src/port/rhi/vk/vk_pipeline.c').read_text()
begin=text.index('static bool vkr_rename_over(')
end=text.index('\n}\n',begin)+3
excerpt='#include <stdbool.h>\n#include <stdio.h>\n#include "fs_nx.h"\n'+text[begin:end]
excerpt+='\nint ico_nx_cache_replace(const char *from,const char *to) { return vkr_rename_over(from,to) ? 0 : -1; }\n'
(root/'build/vulkan-cache-fs-excerpt.c').write_text(excerpt)
print('Prepared exact RHI cache-replacement excerpt for the HOS filesystem regression.')

text=(root/'build/gpu-game-src/port/rhi/vk/vk_cmd.c').read_text()
functions=[]
for name in ('viewport','scissor','vertex_buffer','index_buffer','stencil_ref','blend_constant'):
    begin=text.index(f'void rhi_cmd_set_{name}(')
    end=text.index('\n}\n',begin)+3
    functions.append(text[begin:end])
excerpt='#include "vk_internal.h"\n#include "rhi_bind_cache.h"\n#include <string.h>\nvoid vkr_flush_barriers(VkrCmdList *c);\n'
known = [
    line for line in text.splitlines()
    if line.startswith("#define VKR_KNOW_")
]
assert known, "Missing upstream Vulkan state cache definitions"
excerpt += '\n'.join(known) + '\n'
excerpt += '\n'.join(functions)
(root/'build/vulkan-state-excerpt.c').write_text(excerpt)
print('Prepared exact command setters for the Vulkan state regression.')

text=(root/'build/gpu-game-src/port/render/rd_replay.c').read_text()
begin=text.index('static void blurAux1(IcoDrawCB *cb)')
end=text.index('\n}\n',begin)+3
function=text[begin:end].replace('static void blurAux1','void ico_nx_test_blur_aux1',1)
excerpt='#include <stdint.h>\n#include <string.h>\n#include <math.h>\n#include "shader_consts.h"\n'
(root/'build/gpu-filter-uniform-excerpt.c').write_text(excerpt+function)

# Exercise the actual selector, metadata validity check and all-level scan.
excerpt = '#include "rd_internal.h"\n#include "rd_tex.h"\n'
text = (root/'build/gpu-game-src/port/render/rd_tex.c').read_text()
for name in ('void rdtex_alpha_scan_begin(', 'void rdtex_alpha_scan(', 'int rdtex_alpha_range('):
    begin = text.index(name)
    end = text.index('\n}\n', begin) + 3
    excerpt += text[begin:end] + '\n'
text = (root/'build/gpu-game-src/port/render/rd_upload.c').read_text()
begin = text.index('typedef struct TexAlpha {')
end = text.index('\n}\n', text.index('bool rd__tex_alpha_scan(', begin)) + 3
excerpt += text[begin:end] + '\n'
excerpt += '''void ico_nx_test_alpha_keep(const RdTexRec *t, const RdTexAlphaScan *a)
{
    texAlphaKeep(0, t, a);
}
'''
text = (root/'build/gpu-game-src/port/render/rd_pipeline.c').read_text()
begin = text.index('int rd__texa_per_texel(')
end = text.index('\n}\n', begin) + 3
excerpt += text[begin:end]
(root/'build/gpu-texa-excerpt.c').write_text(excerpt)
print('Prepared exact TEXA selector and upload metadata for the texture regression.')

# The new fractional-scale family must preserve every TEXA flag and prepare
# its complete key before play. Keep the real key insertion and flag builder.
excerpt = '#include "rd_replay.h"\n#include <string.h>\n'
text = (root/'build/gpu-game-src/port/render/rd_pipeline.c').read_text()
for name in ('static bool keyEqual(', 'uint32_t rd__add_pipe_key(', 'int rd__gs_filter_int('):
    begin = text.index(name)
    end = text.index('\n}\n', begin) + 3
    excerpt += text[begin:end] + '\n'
text = (root/'build/gpu-game-src/port/render/rd_replay.c').read_text()
begin = text.index('static int texSamplerUpgraded(')
end = text.index('\n}\n', begin) + 3
excerpt += text[begin:end] + '\n'
begin = text.index('    const int fs = dp->key.fs;', text.index('static void fillDrawCB('))
end = text.index('    if (ds->textured && ds->gsLevels)', begin)
excerpt += '''void ico_nx_test_texa_flags(const Replay *r, const RdDrawPass *dp,
                            const DrawSetup *ds, IcoDrawCB *cb)
{
''' + text[begin:end] + '\n}\n'
(root/'build/gpu-scene-excerpt.c').write_text(excerpt)
print('Prepared exact key insertion and TEXA flags for the scene regression.')

text = (root/'build/gpu-game-src/port/render/rd_upload.c').read_text()
excerpt = '#include "rd_internal.h"\n#include "rd_diag_notes.h"\nuint64_t g_rdRingFailOver;\n'
begin = text.index('static RdRingNote s_ringNote[')
end = text.index(';', begin) + 1
excerpt += text[begin:end] + '\n'
for name in ('static bool newRing(', 'bool rd__ensure_ring('):
    begin = text.index(name)
    end = text.index('\n}\n', begin) + 3
    excerpt += text[begin:end] + '\n'
(root/'build/gpu-upload-excerpt.c').write_text(excerpt)
print('Prepared exact upload allocation and replacement for the memory regression.')
