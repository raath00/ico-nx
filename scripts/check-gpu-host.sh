#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/gpu-host-check
flags=(-O2 -g -ffunction-sections -fdata-sections -Igame
    -Iupstream/ico-pc/port/render -Iupstream/ico-pc/port/rhi
    -Iupstream/ico-pc/port/game -Iupstream/ico-pc/port/config)
gcc "${flags[@]}" tests/gpu_profile_test.c game/gpu_profile.c \
    upstream/ico-pc/port/game/video_options.c -Wl,--gc-sections -lm \
    -o build/gpu-host-check/profile.exe
build/gpu-host-check/profile.exe build/gpu-host-check

gcc "${flags[@]}" -D__SWITCH__ tests/gpu_backend_profile_test.c \
    build/gpu-game-src/port/render/rd_profile.c \
    upstream/ico-pc/port/render/rd_device_rows.c \
    upstream/ico-pc/port/rhi/rhi_device_table.c \
    upstream/ico-pc/port/rhi/rhi_driver_version.c \
    -Wl,--gc-sections \
    -o build/gpu-host-check/backend-profile.exe
build/gpu-host-check/backend-profile.exe

gcc -O2 -Iupstream/ico-pc/port/shaders/test -Iupstream/ico-pc/port/shaders \
    tests/gpu_filter_test.c build/gpu-filter-uniform-excerpt.c -lm -o build/gpu-host-check/filter.exe
build/gpu-host-check/filter.exe

gcc "${flags[@]}" tests/gpu_texa_test.c build/gpu-texa-excerpt.c \
    -o build/gpu-host-check/texa.exe
build/gpu-host-check/texa.exe

gcc "${flags[@]}" -Iupstream/ico-pc/port/shaders \
    tests/gpu_scene_test.c build/gpu-scene-excerpt.c \
    build/gpu-texa-excerpt.c \
    -o build/gpu-host-check/scene.exe
build/gpu-host-check/scene.exe

gcc "${flags[@]}" tests/gpu_upload_test.c build/gpu-upload-excerpt.c \
    upstream/ico-pc/port/render/rd_diag_notes.c \
    -o build/gpu-host-check/upload.exe
build/gpu-host-check/upload.exe

sdk="${MESA_SWITCH_SDK:-build/mesa-switch-audit/artifact/opt/devkitpro/portlibs/switch}"
gcc "${flags[@]}" -DICO_RHI_MOLTENVK -I"$sdk/include" \
    -Ibuild/gpu-game-src/port/rhi/vk -Ibuild/gpu-game-src/port/rhi \
    tests/gpu_state_test.c build/vulkan-state-excerpt.c \
    upstream/ico-pc/port/rhi/rhi_bind_cache.c \
    -o build/gpu-host-check/state.exe
ICO_RHI_BIND_CACHE=1 build/gpu-host-check/state.exe
ICO_RHI_BIND_CACHE=0 build/gpu-host-check/state.exe

# The HLSL scalar arithmetic is valid C: use upstream's independent division
# sweeps, including the reciprocal helper used by folded blur taps.
gcc -O2 -Iupstream/ico-pc/port/shaders/test -Iupstream/ico-pc/port/shaders \
    upstream/ico-pc/port/shaders/test/gs_math_test.c -lm \
    -o build/gpu-host-check/gs-math.exe
build/gpu-host-check/gs-math.exe
gcc "${flags[@]}" tests/frame_clock_test.c -o build/gpu-host-check/frame-clock.exe
build/gpu-host-check/frame-clock.exe
gcc "${flags[@]}" -Itests/mock_nx -Iupstream/ico-pc/port/ui \
    tests/gpu_hud_test.c game/gpu_hud_nx.c -lm -o build/gpu-host-check/hud.exe
build/gpu-host-check/hud.exe
audio_flags=(-Itests/mock_nx -Iupstream/ico-pc/port/audio -Iupstream/ico-pc/port/platform)
gcc "${flags[@]}" "${audio_flags[@]}" tests/nx_audio_test.c game/audio_nx.c \
    upstream/ico-pc/port/audio/volume.c -lm -o build/gpu-host-check/audio.exe
build/gpu-host-check/audio.exe
gcc "${flags[@]}" "${audio_flags[@]}" -pthread tests/audio_pull_test.c \
    game/audio_pull_nx.c game/audio_nx.c upstream/ico-pc/port/audio/audio_lock.c \
    upstream/ico-pc/port/audio/volume.c -lm -o build/gpu-host-check/audio-pull.exe
build/gpu-host-check/audio-pull.exe
# Reuse all existing rollback/recovery tests, routing their writes through the
# exact original RHI adapter from the generated Switch source.
gcc "${flags[@]}" -Dico_nx_rename_replace=ico_nx_cache_replace \
    -c tests/nx_fs_test.c -o build/gpu-host-check/cache-test.o
gcc "${flags[@]}" -DICO_RHI_NX_CACHE_FS=1 build/gpu-host-check/cache-test.o \
    build/vulkan-cache-fs-excerpt.c game/fs_nx.c -Wl,--gc-sections -Wl,--wrap=rename \
    -o build/gpu-host-check/cache.exe
build/gpu-host-check/cache.exe build/gpu-host-check
