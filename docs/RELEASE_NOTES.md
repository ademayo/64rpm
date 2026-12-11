# 64RPM 1.0.1

Release date: 2026-12-10.

## Changes in 1.0.1

- Fix Add Files importing nothing in builds made with Qt 6.8: their quick
  dialogs hand each selected URL to C++ nested in an extra QVariant.
- Import Opus, M4A/AAC, AIFF, WMA, and other ffmpeg formats, and match file
  extensions case-insensitively for both file and folder selection.
- Decode 24-bit and float WAV to 16-bit 48 kHz PCM so the packer can analyze
  them.
- Apply the same URL unwrapping to plugin asset import.

## 1.0.0

Release date: 2026-12-06.

64RPM turns a folder of music, artwork, lyrics, and notes into a
self-contained N64 ROM. This is the first release-ready cut.

## Highlights

- Qt 6 editor for release metadata, tracks, artwork, lyrics, notes, extras,
  themes, and builds.
- Manifest-driven packer. Audio becomes Opus in wav64, images become sprites,
  and the visualizer data is precomputed at build time.
- Runtime menus, player, timed lyrics, liner notes, credits, and EEPROM saves.
- Artwork-led runtime UI: full-bleed cover on the menu, shared art band on list
  screens, paper liner-notes page, and a visualizer dock on the player.
- Fira Sans replaces the old default font.
- Cartridge storage meter on the Build page: estimated use against the 64 MB
  limit, a 32 MB target marker, free space, and an audio/visuals/images/runtime
  breakdown.
- Audio defaults to 48 kHz mono Opus. Mono keeps the ROM and CPU budget in
  headroom. Remove `--wav-mono` in `runtime/Makefile` for stereo releases.
- Built-in bars, wave, and rings visualizers plus the plugin ABI.
- Linux AppImages for x86_64 and aarch64, Linux and Windows directory bundles,
  a Windows installer, and CI builds for all of them plus the demo ROM.
- `.rpm64` project bundles, embedded tags, and the per-user genre database.

## Requirements

- Qt 6 runtime with Quick, Quick Controls 2, and SQL/SQLite.
- Docker for libdragon builds.
- `ffmpeg` and `ffplay` for non-WAV imports and preview.
- `zip` and `unzip` for `.rpm64` bundles.
- Ares, or a flashcart, for running the resulting ROM.

## Known limits

- No pause or seek in the player. B returns to the track list; L/R changes
  tracks.
- Plugins are not sandboxed. Only build trusted source.
- AppImage builds use linuxdeploy with `NO_STRIP=1`; the non-SQLite Qt SQL
  drivers are excluded because they have optional host dependencies.
- The Windows installer is built with Inno Setup and installs the portable
  bundle. The portable zip remains available without installing.
- The storage meter is an estimate. The actual ROM size appears in the build
  log.
- Frame rate has not been benchmarked on hardware. Ares reports emulator
  performance, not N64 performance.
- A release with no cover art has no designed typographic fallback yet.

## Artifacts

- `dist/64rpm-1.0.1-x86_64.AppImage`: Linux x86_64 AppImage.
- `dist/64rpm-1.0.1-aarch64.AppImage`: Linux ARM64 AppImage.
- `dist/linux-x86_64/`: portable Linux directory bundle.
- `dist/64rpm-1.0.1-windows-x86_64-setup.exe`: Windows installer.
- `dist/windows-x86_64/`: portable Windows bundle.
- `dist/64rpm-demo-1.0.1.z64`: demo ROM, shipped with `licenses/`.
- `SHA256SUMS.txt`: checksums for release assets.

All bundles and the demo ROM include `licenses/` with the Qt and third-party
notices. Run `scripts/license-check.sh` to verify the license tree.

## Verification

- `make app` builds the editor.
- `make runtime` builds the demo ROM.
- `./scripts/lint.sh` passes clang-format, clang-tidy, qmllint, and Python
  syntax checks.
- The demo builds and boots in Ares with Opus playback, visualizer, lyrics, and
  EEPROM saves.
- Linux bundle script produces `dist/linux-x86_64`.
