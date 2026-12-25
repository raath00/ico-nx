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

# HOS does not expose the desktop statfs filesystem-type interface.
old = '#if !defined(_WIN32)\n#if defined(__APPLE__)'
new = '#if !defined(_WIN32) && !defined(__SWITCH__)\n#if defined(__APPLE__)'
assert fs.count(old) == 1
fs = fs.replace(old, new, 1)

old = '''#else
    {
        struct statfs sf;
        const char *w = "fixed";'''

new = '''#elif defined(__SWITCH__)
    return drive_word(out, n,
        strncmp(path, "sdmc:/", 6) == 0 ? "removable" : "unknown");
#else
    {
        struct statfs sf;
        const char *w = "fixed";'''

assert fs.count(old) == 1
fs = fs.replace(old, new, 1)

old = '''#else
    {
        struct statfs sf;
        const char *w = NULL;'''

new = '''#elif defined(__SWITCH__)
    /* The filesystem format is not available through this interface. */
    (void)path;
    (void)out;
    (void)n;
    return -1;
#else
    {
        struct statfs sf;
        const char *w = NULL;'''

assert fs.count(old) == 1
fs = fs.replace(old, new, 1)

(overlay / 'port/platform/host_fs.c').write_text(fs, encoding='utf-8')

# Construct restore backup paths without truncating filenames.
backup = (source / 'port/platform/backup.c').read_text()

marker = 'IcoBackupResult ico_backup_apply_pending('
assert backup.count(marker) == 1

backup = backup.replace(marker, '''static int restore_old_path(char *out, size_t cap,
                            const char *path, long long now, int number)
{
    char suffix[64];
    int n;

    if (number > 0) {
        n = snprintf(suffix, sizeof(suffix), ".old-%lld-%d", now, number);
    } else {
        n = snprintf(suffix, sizeof(suffix), ".old-%lld", now);
    }

    const size_t len = strlen(path);
    if (n < 0 || (size_t)n >= sizeof(suffix) ||
        len >= cap || (size_t)n >= cap - len) {
        return -1;
    }

    memcpy(out, path, len);
    memcpy(out + len, suffix, (size_t)n + 1);
    return 0;
}

''' + marker, 1)

old = '''            snprintf(old[k], sizeof(old[k]), "%s.old-%lld", target[k], now) >=
                (int)sizeof(old[k])) {'''

new = '''            restore_old_path(old[k], sizeof(old[k]), target[k], now, 0) != 0) {'''

assert backup.count(old) == 1
backup = backup.replace(old, new, 1)

old = '''        for (int u = 2; exists(old[k]) && u < 100; u++) {
            snprintf(old[k], sizeof(old[k]), "%s.old-%lld-%d", target[k], now, u);
        }'''

new = '''        for (int u = 2; exists(old[k]) && u < 100; u++) {
            if (restore_old_path(old[k], sizeof(old[k]), target[k], now, u) != 0) {
                say(out, "the path of %s is too long%s", it.name[k], NULL);
                r = ICO_BACKUP_WRITE;
                break;
            }
        }
        if (r != ICO_BACKUP_OK) {
            break;
        }
        if (exists(old[k])) {
            say(out, "no unused backup name for %s%s", it.name[k], NULL);
            r = ICO_BACKUP_WRITE;
            break;
        }'''

assert backup.count(old) == 1
backup = backup.replace(old, new, 1)

(overlay / 'port/platform/backup.c').write_text(backup)

# HOS uses the applet lifecycle rather than desktop POSIX signals.
end_watch = (source / 'port/platform/end_watch.c').read_text()

old = '#if !defined(_WIN32) && !defined(__ANDROID__)'
new = old + ' && !defined(__SWITCH__)'

assert end_watch.count(old) == 1
end_watch = end_watch.replace(old, new, 1)
end_watch = end_watch.replace(
    '#else /* Windows, Android */',
    '#else /* Windows, Android, Switch */'
)

(overlay / 'port/platform/end_watch.c').write_text(end_watch)

# Obtain the native executable's image ranges from libnx's linker symbols.
state = (source / 'port/platform/state_check.c').read_text()

old = '#else\n#include <link.h>\n#endif'
new = '#elif !defined(__SWITCH__)\n#include <link.h>\n#endif'

assert state.count(old) == 1
state = state.replace(old, new, 1)

old = '#else\n\ntypedef struct ImageFind {'

new = '''#elif defined(__SWITCH__)

/* Boundaries supplied by libnx's switch.ld. */
extern const unsigned char _start[];
extern const unsigned char __rodata_start[];
extern const unsigned char __relro_start[];
extern const unsigned char __bss_end__[];

int ico_state_image_range(IcoStateImage *out)
{
    const uint64_t lo = (uintptr_t)_start;
    const uint64_t ro = (uintptr_t)__rodata_start;
    const uint64_t data = (uintptr_t)__relro_start;
    const uint64_t hi = (uintptr_t)__bss_end__;
    const uint64_t probe =
        (uintptr_t)(const void *)ico_state_image_range;

    memset(out, 0, sizeof(*out));

    if (!lo || lo >= ro || ro >= data || data >= hi ||
        probe < lo || probe >= ro) {
        return -1;
    }

    out->lo = lo;
    out->hi = hi;
    out->text_lo = lo;
    out->text_hi = ro;
    out->n_ro = 1;
    out->ro_lo[0] = ro;
    out->ro_hi[0] = data;

    return 0;
}

#else

typedef struct ImageFind {'''

assert state.count(old) == 1
state = state.replace(old, new, 1)

(overlay / 'port/platform/state_check.c').write_text(state)

# HOS CPU count: use the cores actually permitted to this process.
thread = (source / 'port/platform/ico_thread.c').read_text()

old = '#include <time.h>\n#include <unistd.h>'
new = old + '\n#ifdef __SWITCH__\n#include <switch.h>\n#endif'

assert thread.count(old) == 1
thread = thread.replace(old, new, 1)

old = '''    const long n = sysconf(_SC_NPROCESSORS_ONLN);

    return n > 0 ? (int)n : 1;'''

new = '''#ifdef __SWITCH__
    u64 mask = 0;
    if (R_SUCCEEDED(svcGetInfo(&mask, InfoType_CoreMask,
                               CUR_PROCESS_HANDLE, 0)) && mask) {
        return __builtin_popcountll(mask);
    }
    return 1;
#else
    const long n = sysconf(_SC_NPROCESSORS_ONLN);

    return n > 0 ? (int)n : 1;
#endif'''

assert thread.count(old) == 1
thread = thread.replace(old, new, 1)

(overlay / 'port/platform/ico_thread.c').write_text(thread)


# Keep the asynchronous picture readback without depending on SDL3.
if args.gpu:
    live = (source / 'port/render/rd_live_pic.c').read_text()

    def live_replace(old, new):
        global live
        assert live.count(old) == 1, old
        live = live.replace(old, new, 1)

    live_replace(
        '#include <SDL3/SDL.h>',
        '#include <pthread.h>'
    )

    live_replace(
        '    SDL_Thread *thread;',
        '    pthread_t thread;\n    int thread_live;'
    )

    marker = 'static bool copyJoin(bool wait)'
    live_replace(marker, '''static void *copyMainNx(void *unused)
{
    (void)copyMain(unused);
    return NULL;
}

''' + marker)

    live_replace(
        '''    if (s_cp.thread) {
        SDL_WaitThread(s_cp.thread, NULL);
        s_cp.thread = NULL;
    }''',
        '''    if (s_cp.thread_live) {
        if (pthread_join(s_cp.thread, NULL) != 0) {
            abort();
        }
        s_cp.thread_live = 0;
    }'''
    )

    live_replace(
        '''    s_cp.thread = s_cp.src ? SDL_CreateThread(copyMain, "rd live copy", NULL) : NULL;
    if (!s_cp.thread) {''',
        '''    s_cp.thread_live = s_cp.src &&
        pthread_create(&s_cp.thread, NULL, copyMainNx, NULL) == 0;
    if (!s_cp.thread_live) {'''
    )

    (overlay / 'port/render/rd_live_pic.c').write_text(live)


if args.gpu:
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
