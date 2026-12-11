# 64RPM

64RPM is a desktop authoring app and libdragon runtime that turns a folder of
music, artwork, and notes into a self-contained N64 ROM. It supports singles, EPs,
albums, and compilations.

## What you get

- A Dockerized libdragon build with a pinned toolchain and libdragon commit.
- A manifest-driven packer. It converts audio to 48 kHz mono Opus in wav64 by
  default, images to sprites, and precomputes spectrum data for the visualizer.
- A Qt 6 Quick/QML editor with dark and light themes. It handles release metadata,
  credits, cover art, folder import, ID3/Vorbis prefill, drag reordering, audio
  preview, lyrics, per-track visualizers, a cartridge storage meter, and
  one-click builds.
- Runtime menus, an artwork-led player with a visualizer dock, timed lyrics,
  paged liner notes, credits, EEPROM saves, Fira Sans, and 320x240 or 640x480
  output.
- Plugin ABI v1 for C app plugins and visualizer plugins. Demo plugins: Dodge
  (save-backed minigame) and Orbit (reactive visualizer).
- `.rpm64` project bundles, embedded audio tags, and a per-user genre database.
- Linux AppImages for x86_64 and aarch64, Linux directory bundles, and a Windows
  installer plus portable bundle. CI builds all of them and the demo ROM.

Status: 1.0.1. Linux AppImages for x86_64 and aarch64, Linux/Windows bundles, and
the Windows installer are produced by CI.

## Build and run

Runtime:

```sh
make image
make runtime
ares --system "Nintendo 64" --no-file-prompt runtime/rpm64.z64
```

Editor:

```sh
make app
./app/build/rpm64-editor examples/test-release
```

## Documentation

- `docs/USER_GUIDE.md`: day-to-day use of the editor and runtime.
- `docs/BUILDING.md`: build, lint, and sanitizer commands.
- `docs/PACKAGING.md`: producing Linux and Windows bundles.
- `docs/PLUGIN_ABI.md`: writing app and visualizer plugins.
- `docs/ROM_UI_DESIGN.md`: runtime UI design brief, screen specs, and handoff.
- `docs/design/`: artwork-led concept frames for the ROM runtime.
- `docs/RELEASE_NOTES.md`: 1.0.1 highlights, requirements, and known limits.
- `docs/PLAN.md`: architecture, manifest format, and milestone history.

64RPM. Source prefix: `RPM64_`. Licensed under MIT.
