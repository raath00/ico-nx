#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

case "$(uname -s)" in
    MSYS*|MINGW*|CYGWIN*)
        : "${ICONX_PYTHON:?Run scripts/build-gpu-game.ps1 to select the host Python interpreter}"
        python_host="$(cygpath -u "$ICONX_PYTHON")"
        dxc_host="${ICONX_DXC:-$PWD/build/dxc/sdk/bin/x64/dxc.exe}"
        ;;
    *)
        python_host="${ICONX_PYTHON:-$(command -v python3)}"
        dxc_host="${ICONX_DXC:-$PWD/build/dxc/sdk/bin/dxc}"
        "$python_host" tools/prepare_game_project.py --gpu
        ;;
esac

version="$(<VERSION)"

cmake -S build/gpu-game-src -B build/gpu-game-switch -G 'Unix Makefiles' \
    "-DICONX_ROOT=$PWD" -DICONX_GPU=ON -DICO_HEADLESS=ON -DICO_LINK_EXE=ON \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo "-DICO_VERSION_LABEL=$version" \
    "-DICO_LIBCHDR_DIR=$PWD/upstream/libchdr" "-DICO_LIBMPEG2_DIR=$PWD/upstream/libmpeg2" \
    -DICO_SHADERS_DXIL=OFF "-DICO_DXC=$dxc_host" \
    "-DPython3_EXECUTABLE=$python_host" \
    -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake -DCMAKE_DEPENDS_USE_COMPILER=OFF
cmake --build build/gpu-game-switch --target ico_pc_nro --parallel 4
