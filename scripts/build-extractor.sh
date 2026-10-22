#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -S tools/extractor -B build/extractor -G 'Unix Makefiles' \
    -DCMAKE_BUILD_TYPE=Release
cmake --build build/extractor --parallel 4
