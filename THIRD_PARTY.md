# Third-party code

Exact source revisions are in `upstream.lock.json`. Original checkouts are
preserved; `tools/prepare_game_project.py` applies platform adaptations to
the isolated build copy. The active Switch target links the original game
and GPU renderer with small HOS adapters. Player disc data stays external.

- **ico-pc** — https://github.com/nathanialf/ico-pc — MIT;
  `upstream/ico-pc/LICENSE`. Includes game, platform, data, audio, movie and
  headless rendering sources. Its free UI fonts are linked as well.
- **miniz** — bundled by ico-pc and libchdr — MIT;
  `upstream/ico-pc/port/third_party/miniz/LICENSE`. This notice includes the
  RAD/Valve and Rich Geldreich/Tenacious Software copyrights also present
  in libchdr's bundled miniz-3.1.1 source.
- **minicoro** — bundled by ico-pc — Unlicense or MIT-0;
  `upstream/ico-pc/port/third_party/minicoro/LICENSE`.
  Used for AArch64 stack switching in the HOS fiber adapter.
- **libchdr v0.3.0** — https://github.com/rtissera/libchdr — BSD-3-Clause;
  `upstream/libchdr/LICENSE.txt`. Linked by the production data/disc layer
  on both host and Switch, together with its miniz, LZMA and Zstandard code.
- **LZMA SDK** — bundled by libchdr — public domain;
  `upstream/libchdr/deps/lzma-25.01/LICENSE`.
- **Zstandard v1.5.7** — bundled by libchdr — BSD-3-Clause option;
  `LICENSES/zstd.txt`, copied from
  https://github.com/facebook/zstd/blob/v1.5.7/LICENSE.
- **Android libmpeg2** — https://android.googlesource.com/platform/external/libmpeg2
  — Apache-2.0; `upstream/libmpeg2/LICENSE` and `NOTICE`.
  Used by the actual movie playback logic in the headless game.
- **Arimo, Noto Sans JP and Noto Sans KR** — SIL Open Font License 1.1;
  `upstream/ico-pc/port/assets/fonts/OFL.txt`, `NotoSansJP-OFL.txt`,
  `NotoSansKR-OFL.txt`. Included in upstream UI sources.
- **stb_truetype** — bundled by ico-pc — MIT or public domain;
  `upstream/ico-pc/port/third_party/stb/LICENSE`. Rasterises the UI fonts.
- **libnx / devkitPro** — installed toolchain and runtime;
  libnx's ISC notice is retained in `LICENSES/libnx.txt`, from
  https://github.com/switchbrew/libnx/blob/master/LICENSE.md.
  Toolchain notices are installed under `C:/devkitPro/licenses`.

The staged SD package contains these notices in `switch/ico-nx/licenses-vulkan`.
The NRO does not embed original game assets. For further upstream dependency
details see `upstream/ico-pc/docs/THIRD_PARTY.md`.
## Vulkan game integration

The active Vulkan game build additionally statically links Mesa Switch/NVK
26.2.4 and the matching Rust runtime, with Expat, Zstandard and zlib. Pinned
versions and artifact hashes are in `gpu/dependencies.json`; notices ship in
`licenses-vulkan/`. DXC v1.9.2609 is a build tool only and is not shipped in NRO.
See `docs/BUILDING.md` for setup and validation instructions.

