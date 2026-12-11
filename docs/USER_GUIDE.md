# 64RPM User Guide

64RPM turns a release folder into a self-contained N64 ROM. The editor is built
with Qt 6 Quick/QML, the runtime uses libdragon, and builds run inside Docker.

## Install

Release artifacts:

- `64rpm-1.0.1-x86_64.AppImage` for Linux x86_64.
- `64rpm-1.0.1-aarch64.AppImage` for Linux ARM64.
- `64rpm-1.0.1-windows-x86_64-setup.exe` for Windows.
- Portable Linux and Windows bundles as an alternative.

AppImages carry their own Qt runtime. Mark the file executable and run it:

```sh
chmod +x 64rpm-1.0.1-x86_64.AppImage
./64rpm-1.0.1-x86_64.AppImage
```

For local builds:

```sh
make app
packaging/linux/appimage.sh
```

Linux directory bundle:

```sh
packaging/linux/bundle.sh
./dist/linux-x86_64/run.sh
```

Windows portable bundle (from an MSYS2/MinGW Qt shell):

```powershell
qmake app\64rpm.pro
mingw32-make -j
packaging\windows\bundle.ps1
```

You need Docker for ROM builds. Install `ffmpeg` and `ffplay` for non-WAV
imports and audio preview. See `docs/PACKAGING.md` for bundle and installer
details.

## First run

1. Open the Build page.
2. Keep the Docker image as `rpm64-builder`, or choose another name.
3. Select **Build Image** once. This builds the pinned libdragon toolchain image
   from the bundled engine. It needs network access and takes a few minutes.
4. Create a release or open an existing one.

## Create a release

### Release page

- **Release Type**: single, EP, album, or compilation.
- **Release Details**: title, artist, year, genre, and ROM filename.
- **Cover**: choose a square image.
- **Credits**: add a role and a name for each credit. Remove rows with the `×`
  button.
- **Description**: a short blurb shown on the release screen.
- **Theme**: background, text, and accent colors. These drive the N64 menu and
  player. Pick a swatch or type a hex value.
- **Light Mode** and **Dark Mode** apply to the editor and are saved between
  sessions.
- **Resolution**: choose 320x240 or 640x480 on the Build page.

### Tracks page

- Add individual WAV, FLAC, MP3, OGG, Opus, M4A/AAC, AIFF, or WMA files, or
  choose a whole folder. You can also drop files or folders onto the page.
  Non-WAV files are decoded to WAV with host `ffmpeg`; the ROM build encodes
  them to Opus.
- Existing ID3/Vorbis tags fill track titles. Empty artist and genre fields are
  filled from the first tagged track. A default release title or year is replaced
  by the album title or date when available. Track numbers order folder imports.
- Drag the handle on the left of a track to reorder it. There are no up or down
  buttons.
- For each track you can set a title, artwork, lyrics, visualizer preset, and
  palette.
- Visualizer presets: **Bars**, **Wave**, **Rings**, and **Plugin**.
- **Plugin** uses the ID of a `visual` extra, for example `orbit`.
- **Preview** plays the source file with `ffplay`.
- **Lyrics** accept LRC timestamps or plain lines.

### Notes page

- Liner notes are ordered pages, each with a title, artwork, and body text.
- Drag a page by its handle to reorder it.
- Each page fills one screen in the ROM. Split long text across pages.

### Extras page

- Drag a card by its handle to reorder it.
- App plugins appear under EXTRAS in the ROM. Visual plugins are selected per
  track.
- Set the plugin type, menu title, plugin ID, C source, icon, and assets.
- PNG and JPG icons or assets become sprites under `rom:/extras/<id>/`. Other
  files are copied as-is. See `docs/PLUGIN_ABI.md`.

## Build and run

- **Build ROM** writes `<project>/dist/<romName>.z64`.
- **Run in Ares** uses the command configured on the Build page.
- The Build page shows a cartridge storage bar: estimated ROM size against the
  64 MB cart limit, with a 32 MB target marker, free space, and a breakdown for
  audio, visualizer data, images, and runtime. Keep releases well under 32 MB
  where possible. Audio is encoded as 48 kHz mono Opus by default to protect
  that headroom. The actual ROM size is logged after a build.
- A successful build is required before **Run in Ares** is enabled.

N64 controls:

- Menu: D-pad to select, A to open, B to go back.
- Player: B for the menu, L/R for previous/next track, START for lyrics,
  C-Up/C-Down for volume.
- Notes: L/R to change page, B to go back.
- Extras: A to run, B to leave the list or a plugin.

## Project folder

```
MyRelease/
  release.json
  audio/
  art/
  lyrics/
  notes/
  extras/
  dist/          # ROM output
```

Keep `release.json`, sources, and artwork in version control. `dist/` is
disposable.

## Bundles

**Save Bundle** writes a single `.rpm64` file. It is a zip of the flat project
folder: `release.json`, `audio/`, `art/`, `lyrics/`, `notes/`, and `extras/`.
The working folder stays on disk. Opening a bundle extracts it to the app data
directory, and later saves update the same `.rpm64`.

Every save writes title, artist, album, track number, year, and genre into each
audio file. WAV files get ID3v2 tags; other formats use their native tags.
Bundle save and open require `zip` and `unzip` on `PATH`.

## Genres

The genre picker reads a per-user SQLite database, seeded with common Bandcamp
style genres and subgenres. Type a new tag and press Enter, or use **Add** in the
picker, to store it for every project.

## Troubleshooting

- **Build Image fails**: Docker must be running and online.
- **Build fails**: check the log. Confirm that the source root points at the
  bundled engine, or at a checkout containing `runtime/` and `tools/`.
- **No save in the emulator**: the ROM advertises 4K EEPROM. Some flashcarts and
  emulators need EEPROM saves enabled.
- **Plugin crash**: plugins are not sandboxed. Remove the plugin and rebuild.
- **Non-WAV import fails**: install `ffmpeg` and make sure it is on `PATH`.
- **Bundle save or open fails**: install `zip` and `unzip`.
