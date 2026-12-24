# ICO-NX

Experimental native Switch port of [ico-pc](https://github.com/nathanialf/ico-pc),
using the original game code and GPU renderer with HOS adapters and
Mesa Switch/NVK. This is a native homebrew application, not a PS2 emulator.

**Version 0.6.11 - early playable prototype.** Performance and visual
correctness remain under development. There is no stable 30 or 60 FPS claim.

## Current status

- Internal rendering at **960x540**, displayed at **1280x720**, always **16:9**.
  A 720p internal profile is also available.
- Physical controller input from the first menu, manual cutscene skipping,
  device-paced audio, save support and a small FPS counter.
- Startup shader preparation with a progress display and persistent cache.
  It covers the upstream renderer's statically enumerated pipeline families
  for the active settings; unenumerated runtime states may still compile later.
- Glow and fog enabled; motion blur, softening and depth of field disabled.
- No overclocking, recording or periodic gameplay GPU timing enabled by default.

Earlier handheld tests reached roughly 15-30 FPS depending on the view and
location, with slower menus and cutscenes. Later areas need more testing.
Version 0.6.11 reduces upload-buffer capacity rounding and moves audio to
another permitted application core when available. Its performance effect
has not yet been verified on hardware. The current host cadence is about
30 FPS; 60 FPS interpolation is not integrated.

## Game data

Provide your own European PAL ICO PS2 disc image, **SCES-50760**. This source
package contains no disc image, extracted game assets, `ico.o2r`, saves,
device logs or compiled game binaries.

The independent PC extractor verifies the supported disc and creates
`ico.o2r`. Models, textures, movies, audio and game tables are loaded from
that external archive at runtime. The extractor is a data preparation tool;
it does not compile the Switch application.

After fetching the pinned dependencies, follow [BUILDING.md](docs/BUILDING.md)
to build the PC tool, then run:

```powershell
scripts/prepare-data.ps1 -DiscImage 'D:/MyGames/Ico-PAL.iso'
```

On Linux, build the extractor and prepare the game data using:

```sh
bash scripts/build-extractor.sh
bash scripts/prepare-data.sh "/path/to/Ico-PAL.iso"
```

Copy the resulting private `data/ico.o2r` to `switch/ico-nx/` on the SD card.
Keep game data separate from the repository and public release packages.
The extractor supports both Windows/MSYS2 and native Linux.
A standalone portable distribution is not included.

## Build

ICO-NX supports native development on Windows (devkitPro/MSYS2)
and x86-64 Linux. Both platforms use the same pinned upstream
revisions and GPU dependencies.

- [Windows build instructions](docs/BUILDING.md)
- [Linux build instructions](docs/BUILDING-LINUX.md)

### Windows

```powershell
scripts/fetch-upstream.ps1
# Install the pinned GPU dependencies described in docs/BUILDING.md.
scripts/build-gpu-game.ps1
scripts/stage-gpu-game.ps1
```

### Linux

After installing the prerequisites:

```sh
python3 scripts/fetch-upstream.py
python3 scripts/setup-gpu-linux.py
bash scripts/build-gpu-game.sh
bash scripts/stage-gpu-game.sh
```

The build produces `build/gpu-game-switch/ico-nx.nro`. The staged SD update
is in `dist/current/switch/ico-nx/`; add your private archive separately.
No disc image is required to compile the application.

```text
switch/ico-nx/
  ico-nx.nro
  ico-nx-video.txt       # 540p or 720p; both use 16:9
  README.txt
  licenses-vulkan/
  ico.o2r               # supplied privately by the player
```

Launch through the Homebrew Menu in full application mode. Wait for startup
shader preparation to finish before entering the game.

## Controls

| Input | Action |
| --- | --- |
| Left stick | Move Ico |
| A / B in menus | Confirm / back |
| B / A / Y / X during gameplay | PlayStation Cross / Circle / Square / Triangle positions |
| Plus | Pause or skip a scene when allowed |
| Hold Minus + Plus for 1.5 seconds | Exit |

Menus and cutscenes are not skipped automatically.

## Source layout

| Directory | Purpose |
| --- | --- |
| `game/` | Startup, input, audio, filesystem, display settings and FPS overlay |
| `switch/` | HOS memory arena and fiber adapters |
| `cmake/` | Switch target and Vulkan integration |
| `gpu/` | Locked GPU dependencies, Rust runtime shim and shared shader helper |
| `tools/prepare_*.py` | Checked adaptations applied to a generated build copy |
| `tools/extractor/` | Independent PC data tool |
| `tests/` | Host regression checks for adapters and generated renderer code |
| `scripts/` | Dependency fetching, builds, data preparation and SD staging |

The original dependencies are fetched at the exact revisions in
`upstream.lock.json`. Platform changes are applied to the generated copy
under `build/`, keeping the pinned upstream checkout unchanged.

## Validation and source export

Build instructions are available for [Windows](docs/BUILDING.md)
and [Linux](docs/BUILDING-LINUX.md).
Host-check instructions are documented in [BUILDING.md](docs/BUILDING.md).
Host checks cover profiles, filtering guards, shader selection, upload
allocation, Vulkan state reuse, audio ownership, pacing and cache recovery.
They do not establish hardware frame rate or complete game compatibility.

`python tools/audit_nro.py` checks the built NRO for an empty RomFS, the
libnx default icon and 75 runtime-loaded game-table arrays in BSS. These
are specific build-content checks, not a general asset detector.

`python tools/export_source.py` creates an allowlisted source tree and ZIP
with a SHA-256 manifest. Build outputs, game data, logs and caches are
excluded. [GITHUB-DESCRIPTION.txt](docs/GITHUB-DESCRIPTION.txt) contains a
short description for the repository's About field.

## Credits and licenses

This port builds on the work of the ico-pc contributors, switchbrew,
devkitPro, Mesa/NVK and mesa-switch contributors. Dependency revisions and
notices are documented in [THIRD_PARTY.md](THIRD_PARTY.md) and `LICENSES/`.

The ICO-NX adapter code is licensed under [MIT](LICENSE). Dependency
licenses remain separate. No license to the original game assets or
trademarks is granted. ICO and PlayStation belong to their respective
owners. This project is not affiliated with Sony or Team Ico.
