"""Build an isolated source overlay; keep the pinned ico-pc checkout unchanged."""
from pathlib import Path
import shutil
import argparse
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
source = root / 'upstream/ico-pc'
parser = argparse.ArgumentParser()
parser.add_argument('--gpu', action='store_true', help='Prepare the independent native Vulkan game build')
args = parser.parse_args()
overlay = root / ('build/gpu-game-src' if args.gpu else 'build/headless-src')
excluded = {'.git', 'baserom', 'build', 'build-host', 'dist', '.venv', '__pycache__', 'toolchain'}


def copy_tree(src, dst):
    dst.mkdir(parents=True, exist_ok=True)
    for item in src.iterdir():
        if item.name in excluded:
            continue
        out = dst / item.name
        if item.is_dir():
            copy_tree(item, out)
        elif not out.exists() or out.stat().st_mtime_ns != item.stat().st_mtime_ns:
            shutil.copy2(item, out)


copy_tree(source, overlay)
cmake = (source / 'CMakeLists.txt').read_text(encoding='utf-8')
if args.gpu:
    cmake = cmake.replace('project(ico_pc LANGUAGES C)', '''project(ico_pc LANGUAGES C CXX)
set(CMAKE_LINK_GROUP_USING_RESCAN "LINKER:--start-group" "LINKER:--end-group")
set(CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED TRUE)''', 1)
cmake = cmake.replace('if(NOT ICO_HEADLESS)\n        target_include_directories(ico_${prog}',
    'if(NOT ICO_HEADLESS OR ICONX_PREVIEW)\n        target_include_directories(ico_${prog}')
if args.gpu:
    cmake += '\ninclude("${ICONX_ROOT}/cmake/SwitchGame.cmake")\n'
else:
    cmake += '\ninclude("${ICONX_ROOT}/cmake/GameHooks.cmake")\n'
    cmake += '\nif(ICONX_PREVIEW)\ninclude("${ICONX_ROOT}/cmake/PreviewHooks.cmake")\nendif()\n'
(overlay / 'CMakeLists.txt').write_text(cmake, encoding='utf-8')

# Cygwin exposes the x64 signal context by named registers, unlike glibc.
diag = (source / 'port/platform/diag_host.c').read_text(encoding='utf-8')
diag = diag.replace('uc->uc_mcontext.gregs[REG_RIP]', 'ICONX_CONTEXT_PC(uc)')
diag = diag.replace('uc->uc_mcontext.gregs[REG_RSP]', 'ICONX_CONTEXT_SP(uc)')
diag = diag.replace('extern char __executable_start[] __attribute__((weak));',
    '#if defined(__CYGWIN__)\nstatic char *const __executable_start = NULL;\n'
    '#else\nextern char __executable_start[] __attribute__((weak));\n#endif')
diag = '''#if defined(__CYGWIN__)
#define ICONX_CONTEXT_PC(uc) ((uc)->uc_mcontext.rip)
#define ICONX_CONTEXT_SP(uc) ((uc)->uc_mcontext.rsp)
#else
#define ICONX_CONTEXT_PC(uc) ((uc)->uc_mcontext.gregs[REG_RIP])
#define ICONX_CONTEXT_SP(uc) ((uc)->uc_mcontext.gregs[REG_RSP])
#endif
''' + diag
(overlay / 'port/platform/diag_host.c').write_text(diag, encoding='utf-8')

platform_cmake = (source / 'port/platform/CMakeLists.txt').read_text(encoding='utf-8')
assert 'find_package(Threads REQUIRED)' in platform_cmake
platform_cmake = platform_cmake.replace('find_package(Threads REQUIRED)',
    'if(NOT NINTENDO_SWITCH)\nfind_package(Threads REQUIRED)')
platform_cmake = platform_cmake.replace('target_link_libraries(ico_platform PUBLIC Threads::Threads)',
    'target_link_libraries(ico_platform PUBLIC Threads::Threads)\nendif()')
(overlay / 'port/platform/CMakeLists.txt').write_text(platform_cmake, encoding='utf-8')

host_config = (source / 'port/platform/host_config.c').read_text(encoding='utf-8')
host_config = host_config.replace('int ico_host_exe_dir(char *out, size_t size)\n{\n#ifdef ICO_IOS',
    '''int ico_host_exe_dir(char *out, size_t size)
{
#if defined(__SWITCH__)
    return snprintf(out, size, "sdmc:/switch/ico-nx") < (int)size ? 0 : -1;
#elif defined(ICO_IOS)''')
host_config = host_config.replace('int ico_path_is_absolute(const char *path)\n{',
    '''int ico_path_is_absolute(const char *path)
{
#if defined(__SWITCH__)
    if (strncmp(path, "sdmc:/", 6) == 0) { return 1; }
#endif''')
(overlay / 'port/platform/host_config.c').write_text(host_config, encoding='utf-8')
flags = (source / 'cmake/IcoFlags.cmake').read_text(encoding='utf-8')
flags = flags.replace('if(WIN32)', 'if(WIN32 OR CYGWIN OR MSYS)')
(overlay / 'cmake/IcoFlags.cmake').write_text(flags, encoding='utf-8')

# Evaluate the checked palette index once. GCC 16 otherwise warns about a
# later call returning -1 even inside the successful check's branch.
appearance = (source / 'port/game/appearance.c').read_text(encoding='utf-8')
begin = appearance.index('static int target(IcoAppPart p, AppHsl *t)')
end = appearance.index('static AppHsl anchorHsl', begin)
target = appearance[begin:end]
target = target.replace('if (paletteIndex(p, v) >= 0) {',
    'int palette = paletteIndex(p, v);\n    if (palette >= 0) {')
target = target.replace('kPalette[paletteIndex(p, v)]', 'kPalette[palette]')
appearance = appearance[:begin] + target + appearance[end:]
(overlay / 'port/game/appearance.c').write_text(appearance, encoding='utf-8')
print(f'Isolated {"Vulkan game" if args.gpu else "headless"} source: {overlay}')

# Legacy checks retain the deterministic clock. The GPU build uses the
# device clock through the original shared SPU2 lock, with sync fallback.
audio = (source / 'port/audio/audio_host.c').read_text(encoding='utf-8')
audio = audio.replace('#include "audio_host.h"', '#include "audio_host.h"\n#ifdef ICO_AUDIO_NX\n#include "audio_nx.h"\n#endif')
audio_close = 'ico_nx_audio_pull_close' if args.gpu else 'ico_nx_audio_close'
audio = audio.replace('void ico_audio_host_shutdown(void)\n{',
    'void ico_audio_host_shutdown(void)\n{\n#ifdef ICO_AUDIO_NX\n    '+audio_close+'();\n#endif')
old = '''    fprintf(stderr, "audio: headless build: the driver runs, the output is %s\\n",
            wav != NULL ? "only dumped" : "discarded");'''
assert old in audio
audio_open = '    if (enable == NULL || strcmp(enable, "0") != 0) { (void)ico_nx_audio_open(); }'
if args.gpu:
    audio = audio.replace('#include "audio_nx.h"', '#include "audio_nx.h"\n#include "audio_pull_nx.h"')
    marker = 'void ico_audio_host_init(void)\n{'
    assert marker in audio
    audio = audio.replace(marker, '''#ifdef ICO_AUDIO_NX
static void nx_device_render(int16_t *samples, int count)
{
    spu2_render(samples, count);
    ico_audio_pan_mirror(samples, count, __atomic_load_n(&mirror_now, __ATOMIC_RELAXED));
}
#endif

''' + marker, 1)
    audio_open = '''    if (enable == NULL || strcmp(enable, "0") != 0) {
        if (wav == NULL && ico_nx_audio_pull_open(nx_device_render) == 0) {
            mode = ICO_AUDIO_MODE_PULL;
            mode_why = "";
        } else {
            (void)ico_nx_audio_open();
        }
    }'''
    marker = '    frames = ico_audio_host_frames(hz, vsync_index);'
    assert marker in audio
    audio = audio.replace(marker, '''#ifdef ICO_AUDIO_NX
    if (mode == ICO_AUDIO_MODE_PULL && ico_nx_audio_pull_active()) {
        cut_line(hz);
        vsync_index++;
        return;
    }
    mode = ICO_AUDIO_MODE_SYNC;
#endif
''' + marker, 1)
audio = audio.replace(old, '#ifdef ICO_AUDIO_NX\n' + audio_open + '\n#else\n' + old + '\n#endif')
needle = '    cut_line(hz);\n    vsync_index++;'
assert needle in audio
audio = audio.replace(needle, '#ifdef ICO_AUDIO_NX\n    ico_nx_audio_push(out, frames);\n#endif\n' + needle)
(overlay / 'port/audio/audio_host.c').write_text(audio, encoding='utf-8')

# libnx rename does not replace an existing destination. Retain a rollback
# file while installing the new name, and recover it when reading after a cut.
fs = (source / 'port/platform/host_fs.c').read_text(encoding='utf-8')
fs = fs.replace('#include "host_fs.h"', '#include "host_fs.h"\n#ifdef __SWITCH__\n#include "fs_nx.h"\n#endif')
fs = fs.replace('    return fopen(path, mode);',
    '#ifdef __SWITCH__\n    return ico_nx_fopen_recover(path, mode);\n#else\n    return fopen(path, mode);\n#endif')
needle = '    if (rename(from, to) != 0) {'
assert needle in fs
fs = fs.replace(needle, '#ifdef __SWITCH__\n    return ico_nx_rename_replace(from, to);\n#endif\n' + needle)
(overlay / 'port/platform/host_fs.c').write_text(fs, encoding='utf-8')

if args.gpu:
    subprocess.run([sys.executable, str(root / 'tools/prepare_gpu_renderer.py'), str(overlay)], check=True)
    # Windows Python receives converted argv from MSYS, but paths embedded
    # inside the manifest are data and need explicit host-path conversion.
    shader_cmake = (source / 'cmake/IcoShaders.cmake').read_text()
    shader_cmake = shader_cmake.replace('if(CMAKE_GENERATOR MATCHES "Ninja|Makefiles")',
        'if(CMAKE_GENERATOR MATCHES "Ninja|Makefiles" AND NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "MSYS")', 1)
    marker = '    list(JOIN manifest "\\n" manifest_text)'
    assert marker in shader_cmake
    shader_cmake = shader_cmake.replace(marker, marker + '''
    if(CMAKE_HOST_SYSTEM_NAME STREQUAL "MSYS")
        execute_process(COMMAND cygpath -m "${ICO_SHADER_OUT_DIR}"
            OUTPUT_VARIABLE _native_shader_dir OUTPUT_STRIP_TRAILING_WHITESPACE
            COMMAND_ERROR_IS_FATAL ANY)
        string(REPLACE "${ICO_SHADER_OUT_DIR}/" "${_native_shader_dir}/"
            manifest_text "${manifest_text}")
    endif()''', 1)
    (overlay / 'cmake/IcoShaders.cmake').write_text(shader_cmake)
    subprocess.run([sys.executable, str(root / 'tools/prepare_vulkan_project.py'),
                    '--output', str(overlay / 'port/rhi')], check=True)
    rhi_cmake = overlay / 'port/rhi/CMakeLists.txt'
    rhi_cmake.write_text('include("${ICONX_ROOT}/cmake/VulkanNative.cmake")\n')
