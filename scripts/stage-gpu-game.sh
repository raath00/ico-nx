#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

version="${1:-$(<VERSION)}"
version="${version%$'\r'}"

stage_dir="$PWD/dist/current/switch/ico-nx"
license_dir="$stage_dir/licenses-vulkan"

mkdir -p "$license_dir"

cp -f build/gpu-game-switch/ico-nx.nro \
    "$stage_dir/ico-nx.nro"

cp -f "docs/INSTALL-$version.txt" \
    "$stage_dir/README.txt"

rm -f "$stage_dir/ico-boot-test.txt"

printf '540p\n# 16:9 profiles: 540p, 720p\n' \
    > "$stage_dir/ico-nx-video.txt"

for source in LICENSES LICENSES/vulkan; do
    if [[ ! -d "$source" ]]; then
        echo "Missing license directory: $source" >&2
        exit 1
    fi

    for license in "$source"/*; do
        [[ -f "$license" ]] || continue
        cp -f "$license" "$license_dir/"
    done
done

printf 'GPU package: %s\n' "$stage_dir"
echo '540p/16:9 profile included. No game archive, saves or shared config added.'
