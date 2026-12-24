#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "Usage: $0 <disc-image>" >&2
    exit 1
fi

project_dir="$(cd "$(dirname "$0")/.." && pwd)"
extractor="$project_dir/build/extractor/ico_data"
data_dir="$project_dir/data"
archive="$data_dir/ico.o2r"

if [[ ! -x "$extractor" ]]; then
    echo "Run scripts/build-extractor.sh first" >&2
    exit 1
fi

image="$1"

if [[ ! -f "$image" ]]; then
    echo "Disc image not found: $image" >&2
    exit 1
fi

mkdir -p "$data_dir"

if [[ -e "$archive" || -L "$archive" ]]; then
    echo "Output already exists: $archive" >&2
    exit 1
fi

exec "$extractor" extract "$image" "$archive"
