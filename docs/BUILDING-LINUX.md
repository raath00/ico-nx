# Building ICO-NX on Linux

ICO-NX and its PC data extractor can be built natively on Linux
without Windows, Wine, or MSYS2.

The Linux build uses the same pinned upstream revisions and GPU
dependencies as the Windows build.

For Windows instructions, see [BUILDING.md](BUILDING.md).

## Prerequisites

The automated Linux setup currently supports x86-64 Linux hosts.

Install the following development tools:

- Git
- Python 3
- CMake 3.25 or newer
- GNU Make
- GCC
- GitHub CLI (`gh`)
- Rustup
- unzip
- tar
- devkitPro with devkitA64 and libnx

Install the required Switch portlibs using devkitPro's package manager:

```sh
pacman -S --needed switch-zlib switch-libzstd switch-libexpat
```

The build assumes devkitPro is installed at `/opt/devkitpro`.

## Fetch dependencies

Authenticate with GitHub CLI if necessary:

```sh
gh auth login
```

From the repository root, fetch the pinned upstream dependencies:

```sh
python3 scripts/fetch-upstream.py
```

This fetches the exact revisions specified in `upstream.lock.json`.
Existing checkouts are verified against the lock file and are not
replaced automatically.

Prepare the GPU dependencies:

```sh
python3 scripts/setup-gpu-linux.py
```

The setup script reads `gpu/dependencies.json` and automatically:

- Downloads the pinned Mesa Switch SDK.
- Downloads the pinned Linux DirectX Shader Compiler (DXC).
- Verifies both archives using their SHA256 checksums.
- Extracts the verified archives.
- Installs the matching Rust nightly toolchain and target.
- Verifies the Rust compiler version.
- Builds the required Rust runtime library.

Previously downloaded archives are reused after checksum verification.
The script terminates if any verification step fails.

No game disc image or extracted game data is required during
dependency preparation.

## Build the Switch application

```sh
bash scripts/build-gpu-game.sh
```

The build script prepares the source overlay, configures CMake and
compiles the Switch application.

The resulting NRO is located at:

`build/gpu-game-switch/ico-nx.nro`

Alternative host Python and DXC executable paths may be specified
using the `ICONX_PYTHON` and `ICONX_DXC` environment variables.

## Stage the Switch application

```sh
bash scripts/stage-gpu-game.sh
```

The staging script creates an SD-card package under
`dist/current/switch/ico-nx/`, containing:

```text
switch/ico-nx/
    ico-nx.nro
    ico-nx-video.txt
    README.txt
    licenses-vulkan/
```

The package includes the application, installation instructions,
default video configuration and applicable dependency license notices.

The version specified in `VERSION` is used by default. An alternative
version may be supplied as the first argument to the staging script.

The default internal rendering profile is 540p. The optional 720p
profile can be selected by editing `ico-nx-video.txt`.

No game data is added by the staging script.

## Build the data extractor

The data extractor is a separate native host application and does not
require the Switch GPU dependencies.

```sh
bash scripts/build-extractor.sh
```

The resulting executable is located at:

`build/extractor/ico_data`

## Prepare the game data

Provide your own supported European PAL ICO disc image
(SCES-50760).

```sh
bash scripts/prepare-data.sh "/path/to/Ico-PAL.iso"
```

The extractor verifies the disc image and produces:

`data/ico.o2r`

The preparation script will refuse to overwrite an existing archive.

## Installation

Copy the staged `dist/current/switch/ico-nx/` directory to the
`switch/` directory on the Switch SD card.

Copy your privately generated `data/ico.o2r` into
`switch/ico-nx/` separately.

The resulting SD-card layout should be:

```text
switch/ico-nx/
    ico-nx.nro
    ico-nx-video.txt
    README.txt
    licenses-vulkan/
    ico.o2r
```

Launch ICO-NX through the Homebrew Menu in full application mode.
Allow startup shader preparation to finish before entering the game.

Keep extracted game data, saves and caches separate from public
release packages and source control.

## Quick reference

After installing the prerequisites and authenticating with GitHub:

```sh
# Prepare dependencies
python3 scripts/fetch-upstream.py
python3 scripts/setup-gpu-linux.py

# Build and stage the Switch application
bash scripts/build-gpu-game.sh
bash scripts/stage-gpu-game.sh

# Build the extractor and prepare game data
bash scripts/build-extractor.sh
bash scripts/prepare-data.sh "/path/to/Ico-PAL.iso"
```

## Validation

After building the application, run the NRO audit and host
regression checks:

```sh
python3 tools/audit_nro.py
python3 tools/prepare_gpu_checks.py
bash scripts/check-gpu-host.sh
```