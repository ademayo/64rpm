# Building

The runtime build needs Docker and GNU make on the host. Nothing else is required.

The editor needs Qt 6 Quick, Quick Controls 2, SQL, and qmake6. `ffmpeg` and
`ffplay` are optional; they are used for non-WAV imports and the Preview button.
Linux is the tested platform.

```sh
make image      # build the pinned libdragon and toolchain image (once, about 2 min)
make runtime    # generate demo assets, pack them, build runtime/rpm64.z64
```

Run the ROM:

```sh
ares --system "Nintendo 64" --no-file-prompt runtime/rpm64.z64
```

## Authoring app

The editor targets Qt 6.8 or newer and is developed against Qt 6.12. It builds
with qmake on the host; CMake is not required.

```sh
cd app
mkdir -p build && cd build
qmake6 ../64rpm.pro
make -j"$(nproc)"
./rpm64-editor ../../examples/test-release
```

The app stores settings with `QSettings`: source root, Docker image, Ares command,
last project, and theme. Audio import accepts 8/16-bit PCM WAV directly.
FLAC, MP3, OGG, Opus, M4A/AAC, AIFF, WMA, and the other listed formats are
decoded to a temporary WAV with host `ffmpeg`. Preview uses
`ffplay -nodisp -autoexit`.

Useful development flags:

- `--page 0|1|2|3|4` opens Release, Tracks, Notes, Extras, or Build.
- `--build <project>` runs the build path headless and exits 0 on success. This is
  the CI path.
- `--save-bundle <file.rpm64>` saves a project bundle headless.
- A project argument ending in `.rpm64` opens a bundle.

```sh
QT_QPA_PLATFORM=offscreen app/build/rpm64-editor --build "$PWD/examples/test-release"
```

Memory safety and style checks:

```sh
make app-sanitize   # ASan + UBSan build in app/build-sanitize
make lint           # clang-format, clang-tidy, qmllint, shellcheck, Python syntax
make format         # apply .clang-format
```

## Build steps

The Build tab invokes:

```sh
docker run --rm --user "$(id -u):$(id -g)" \
  -v <source-root>:/work -v <project>:/project -w /work/runtime \
  rpm64-builder make PROJECT=/project
```

It copies `runtime/rpm64.z64` to `<project>/dist/<romName>.z64`. The Build page
shows an approximate ROM size and Opus CPU estimate; the actual size is logged
after a successful build. Runtime volume and the last played track persist in the
EEPROM filesystem. The ROM advertises a 4K EEPROM save type.

## What the build does

1. `examples/test-release/generate.py` writes a 24 second stereo WAV and a
   320x240 cover PNG if they are missing.
2. `tools/pack.py` validates `release.json`, copies assets, computes 16-band
   spectrum data at 30 fps, parses LRC, and writes
   `runtime/src/generated/release_data.c`, `runtime/generated/assets.mk`, and
   `runtime/generated/build.mk` for the selected resolution.
3. The container converts the WAV to Opus with
   `audioconv64 --wav-compress 3`, PNG files to sprites with `mksprite`, and the
   TTF to `font64` with `mkfont` at size 16 or 32. It then runs `n64.mk`. The ROM
   advertises `eeprom4k` saves.
4. Output: `runtime/rpm64.z64`.

Packer output is cached by source path, size, and modification time. Changing
theme or UI code does not re-analyse audio.

## Using a different release

The GUI can open any release folder. From the command line, point `PROJECT` at a
folder with the same layout:

```sh
docker run --rm --user "$(id -u):$(id -g)" \
  -v "$PWD":/work -w /work/runtime rpm64-builder \
  make PROJECT=../path/to/release
```

The project needs `release.json`, WAV tracks, and optional cover art, track
artwork, note images, `.lrc` lyrics, and C extras. The GUI converts FLAC, MP3, and
OGG to WAV on import. Supported resolutions are 320x240 and 640x480. Extras are
built as DSOs; see `docs/PLUGIN_ABI.md`.

## Development screenshots

`AUTOPLAY=1` starts the first track immediately. `START_MODE=2` opens liner notes,
`START_MODE=3` opens credits, `START_MODE=4` opens extras, and `START_MODE=5`
launches the first extra. Changing either flag requires recompiling `main.c`:

```sh
docker run --rm --user "$(id -u):$(id -g)" -v "$PWD":/work -w /work/runtime \
  rpm64-builder sh -c 'rm -f build/src/main.o rpm64.z64 && make AUTOPLAY=1'
```

## Notes

- The image is pinned to libdragon preview `39d0d60` and a specific toolchain
  `.deb` SHA-256. Update both together in `docker/Dockerfile`.
- Generated assets and ROMs are gitignored.
- `tools/pack.py` is the current packer. The generated C interface and `.vis`
  format are the contract for a future C++ packer.
