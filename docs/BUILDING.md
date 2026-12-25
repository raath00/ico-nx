# Building ICO-NX

The active path is one Switch game build plus one independent PC extractor.
The Switch build uses the original decompiled program, not an emulator.

## Dependencies

On Windows install devkitPro with devkitA64/libnx and its MSYS2 environment,
Python 3, Git and CMake. Install `switch-zlib`, `switch-libzstd` and
`switch-libexpat` through devkitPro's package manager. The current scripts
default to `C:\devkitPro`.

Run `scripts/fetch-upstream.ps1`. It fetches the exact commits in
`upstream.lock.json`; it refuses an existing checkout with another commit.
No disc data is downloaded.

The GPU dependencies have precise versions and SHA256 hashes in
`gpu/dependencies.json`. Place them at these paths relative to the project:

- Mesa Switch 26.3.1 HOS SDK from [mesa-switch](https://github.com/danfromtico/mesa-switch),
  workflow run 51624573892, artifact 17783609271, extracted so
  `build/mesa-switch-audit/artifact/opt/devkitpro/portlibs/switch/lib/libvulkan.a`
  and the adjacent `include/` exist. Downloading an Actions artifact may require
  your own GitHub login. No credentials are stored in this repository.
- Matching official Rust nightly distribution dated 2026-10-07, version
  `1.101.0-nightly (8d1a76430 2026-10-06)`, with the
  `aarch64-unknown-linux-gnu` target standard library, under
  `build/rust-nvk/sysroot`. The SDK's Rust crates require this matching runtime.
- Official DirectXShaderCompiler `v1.9.2609` Windows archive, extracted so
  `build/dxc/sdk/bin/x64/dxc.exe` exists beside its DLLs. DXC is a build tool;
  it is not shipped inside the NRO.

Verify downloaded archives against the lock file. Build the Rust runtime:

```powershell
build/rust-nvk/sysroot/bin/rustc.exe --sysroot build/rust-nvk/sysroot `
  --target aarch64-unknown-linux-gnu --crate-type staticlib `
  --crate-name ico_nx_rust_runtime -C opt-level=2 gpu/rust_runtime.rs `
  -o build/rust-nvk/libico_nx_rust_runtime.a
```

## Switch build

```powershell
scripts/build-gpu-game.ps1
scripts/stage-gpu-game.ps1
```

This produces `build/gpu-game-switch/ico-nx.nro` and a data-free SD update
under `dist/current/switch/ico-nx/`. The stage includes a 540p/16:9 profile;
the optional 720p profile also remains 16:9. `VERSION` is the version source.
Shaders are compiled from the pinned upstream renderer source.
Switch platform and Vulkan integration adaptations are applied by
`tools/prepare_game_project.py` and `tools/prepare_vulkan_project.py`. No ISO or archive is read by
the build. GPU pipeline objects are prepared on the Switch before game boot.

## PC data tool

```powershell
scripts/build-extractor.ps1
scripts/prepare-data.ps1 -DiscImage 'D:\MyGames\Ico-PAL.iso'
```

The independent host target produces `build/extractor/ico_data.exe`. This
Windows/MSYS2 build uses the MSYS2 runtime, which `prepare-data.ps1` locates
in devkitPro. It is not yet a standalone portable Windows distribution.
The extraction library verifies the supported disc and writes `data/ico.o2r`;
the probe then checks the archive, boot ELF hash and DATA.DF directory CRC.
Copy that private archive to SD separately. The game data and extractor
test fixtures must never be added to a public release.

## Checks

After preparing the Switch source overlay:

```powershell
python tools/prepare_gpu_checks.py
```

Run `scripts/check-gpu-host.sh` from devkitPro MSYS2. It checks 16:9 profiles,
blur settings, pacing, FPS display positioning, cache file replacement and
device-clock audio under a stalled main thread, including buffer ownership,
allowed-core selection/default fallback and thread creation/start failure cleanup.
The checks also exercise the generated HOS renderer profile and automatic
fallback, and run upstream shader-arithmetic sweeps for the reciprocal
helper used by folded blur. Real generated Vulkan setters are checked with
a recording sink, with the upstream binding cache both enabled and disabled.
The FX uniform builder is checked for logical dimensions, reciprocals and
empty spans. TEXA tests cover alpha ranges, selector eligibility and upload
metadata validity. Scene tests exercise pipeline-key insertion,
deduplication, capacity and the actual TEXA flag builder across filters,
wrap modes and mip modes.
The checks require the pinned SDK Vulkan headers already used by the game
build. Set MESA_SWITCH_SDK to override the default SDK location.
The actual upload allocator is tested for growth, reuse, safe replacement,
fallback and map/allocation failure without losing the old buffer.
Run `tools/test_probe.py` with the built PC tool and a directory under `build/`
to check rejection of missing/broken/forged archives. It uses synthetic data.
`python tools/audit_nro.py` checks the built NRO container and table symbols.
`python tools/export_source.py` creates the source-only publication bundle.
