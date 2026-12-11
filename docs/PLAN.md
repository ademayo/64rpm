# 64RPM: N64 Release Framework

64RPM is a desktop authoring app plus a libdragon runtime. It turns a folder of
music and artwork into a self-contained N64 ROM: a single, EP, album, or
compilation.

Status: 1.0.1. M1 through M5 are implemented. Linux AppImages, Linux/Windows
bundles, and the Windows installer are produced by CI.

## 1. Product

One project folder per release:

```
MyAlbum/
  release.json          # everything below is referenced from here
  audio/01.wav
  art/cover.png
  art/01.png
  lyrics/01.lrc
  notes/01.png
  notes/01.txt
  extras/jukebox.c
  extras/jukebox_assets/
  .rpm64/               # generated build and cache, gitignored
  dist/MyAlbum.z64      # build output
```

The GUI edits `release.json` and its assets. A build produces one `.z64` with all
audio, art, text, and plugin code inside. No SD card and no external files are
needed at runtime.

All release kinds share one schema. `kind` only changes labels and the default menu
order: `single`, `ep`, `album`, `compilation`.

Non-goals for v1: 3D visualizers, networked features, in-app audio mastering,
rich-text editing, and arbitrary scripting. Custom code is C, not a sandboxed
language.

## 2. Decisions

| Area | Choice |
| --- | --- |
| Authoring app | C++20 backend, Qt 6 Quick/QML UI, qmake |
| App OS | Linux directory bundle, Windows windeployqt bundle |
| Runtime | libdragon preview branch, pinned commit |
| Audio | Opus in wav64, streamed from ROM |
| Visuals | rdpq 2D, precomputed spectrum data, data-driven presets |
| Text | rdpq_text preview plus a bundled OFL font |
| Project format | JSON manifest plus referenced files |
| Custom code | Per-release C DSO overlays, loaded with `dlopen` |
| Preview | Build and launch Ares; the app previews audio and static art |
| Build | The app generates a project and invokes libdragon `make` |

`N64_INST` and the libdragon toolchain are prerequisites. The app detects them and
links to install docs. It does not bundle or download the roughly 1 GB toolchain
in v1.

## 3. Runtime

Boot flow:

```
boot -> main menu -> track list -> player (visualizer + optional lyrics)
                  -> liner notes
                  -> extras (DSO plugin)
                  -> options
                  -> credits
```

Main menu: PLAY, TRACKS, LINER NOTES, EXTRAS, OPTIONS, CREDITS. Cover art is the
background. PLAY starts the release from track 1.

Player:

- `wav64_play` with Opus decompression, one stream at a time.
- Framed visualizer panel. START toggles the lyrics overlay.
- A pauses, B returns to the menu, L/R changes track, Z cycles visualizer presets.
- No seek in v1. Opus stream seeking adds complexity and is not needed for an
  album.
- Track end advances to the next track. The last track returns to the track list.

Audio and visual sync: visuals run on elapsed playback time from controller
polling, not on a runtime FFT. The build step precomputes 16 log-spaced bands at
30 fps, one byte per band. A 40 minute album of spectrum data is about 1.2 MB.
This keeps CPU available for Opus and drawing, and makes visuals identical on
emulator and hardware. Seek and restart rebase the clock.

Visualizer presets:

- `bars`: gradient frequency bars on a shared baseline.
- `wave`: a mirrored waveform envelope built from the band data.
- `rings`: a radial spectrum around a center disc.
- `plugin`: a visualizer DSO from the release.

A `starfield` preset is a possible later addition.

Every preset takes a two-color palette plus a free-form `params` object:
sensitivity, smoothing, bar count, mirror, background dim, and similar options.
Presets share one 2D canvas and drawing helpers, so there is no per-preset asset
pipeline.

Liner notes: ordered pages, each with an optional image and plain text,
word-wrapped by rdpq_text. L/R turns pages. Markdown is not parsed; a blank line
starts a new paragraph.

Extras: menu entries backed by DSO overlays. Selecting an entry calls
`dlopen("rom://extras/x.dso")`, runs the versioned entry point until it returns,
then unloads the DSO. Plugins may draw with libdragon directly and may use host
services through a small ABI. There is no sandbox: a plugin has full control, the
same trust model as the ROM itself.

Save data (EEPROM or flash, when present): volume, last track, unlocked extras, and
one per-plugin blob. If no save hardware is detected, the runtime keeps state for
the session only and does not block anything.

Display: 320x240 by default, with optional 640x480 per release. 320x240 leaves the
most headroom and is the safe default. 640x480 is better for lyric-heavy
releases. Design for 4 MB RDRAM without an Expansion Pak. Stream audio and load
one full-screen image at a time.

CPU budget: Opus mono at 48 kHz costs about 20% CPU and leaves more plugin
headroom. Stereo at 48 kHz costs about 35% CPU and 15% RSP in the libdragon
benchmark. The build defaults to mono 48 kHz Opus to keep storage and CPU in
headroom; removing `--wav-mono` in `runtime/Makefile` restores stereo. The GUI
shows an estimated CPU and ROM budget.

## 4. Manifest

`release.json` is the single source of truth. Paths are relative to the project
folder. Strings are UTF-8.

```json
{
  "version": 1,
  "kind": "album",
  "metadata": {
    "title": "Example Album",
    "artist": "Example Artist",
    "year": 2026,
    "genre": "chiptune",
    "explicit": false,
    "description": "Short release blurb.",
    "credits": [
      { "role": "Written and produced by", "name": "Example Artist" },
      { "role": "Cover art", "name": "Someone Else" }
    ]
  },
  "artwork": {
    "cover": "art/cover.png",
    "back": "art/back.png"
  },
  "theme": {
    "bg": "#101014",
    "fg": "#f2f2f2",
    "accent": "#ff3b30",
    "font": null
  },
  "tracks": [
    {
      "title": "First Track",
      "audio": "audio/01.wav",
      "artwork": "art/01.png",
      "lyrics": "lyrics/01.lrc",
      "visualizer": {
        "preset": "bars",
        "palette": ["#ff3b30", "#0a84ff"],
        "params": { "sensitivity": 1.0, "smoothing": 0.8, "bars": 24 }
      },
      "encode": { "codec": "opus", "sampleRate": 48000, "channels": 1 }
    }
  ],
  "notes": [
    { "title": "Liner Notes", "image": "notes/01.png", "text": "notes/01.txt" }
  ],
  "extras": [
    {
      "id": "jukebox",
      "title": "Jukebox",
      "type": "app",
      "source": "extras/jukebox.c",
      "assets": ["extras/jukebox_assets/"],
      "icon": null
    }
  ],
  "build": {
    "resolution": "320x240",
    "region": "ntsc",
    "romName": "ExampleAlbum",
    "saveSlot": 0
  }
}
```

Rules:

- `kind` is one of `single`, `ep`, `album`, or `compilation`. A release needs at
  least one track.
- Lyrics use LRC (`[mm:ss.xx] line`) or plain text. Timestamps must be monotonic.
- `visualizer.preset` is a built-in name, or `"plugin"` with
  `plugin: "<id>"`.
- `extras[].type` is `app` or `visual`. Visual plugins can be selected per track.
- Unknown keys are preserved on save, so newer files survive older app versions.
- Durations, file sizes, and waveform data are computed, never hand-entered.
- The GUI validates required fields, file existence, decodability, image size,
  LRC order, ROM estimate, and plugin ABI version at build time. A formal JSON
  Schema can be generated from the C++ model later. v1 ships hand-written
  validation only.

## 5. Build pipeline

The app owns conversion. The release folder stays portable and human-editable.

1. Validate the manifest and assets.
2. Use the WAV tracks as analysis input. The app converts FLAC, MP3, and OGG to
   WAV on import with host ffmpeg.
3. Analyze PCM with a 16-band Goertzel bank at 30 fps, AGC-normalized to 0..255,
   plus a 512-point waveform envelope per track. Write compact `.vis` blobs.
4. Convert to 48 kHz mono wav64 with Opus by default:
   `audioconv64 --wav-compress 3 --wav-mono --wav-resample 48000`.
5. Convert images with `mksprite`, the bundled font with `mkfont`, and plugin
   assets.
6. Extract the pinned runtime sources into `.rpm64/build/` and generate
   `release_data.c`, `assets.mk`, and the DSO lists.
7. Run `make -j` with `N64_INST` in the environment and stream the log into the
   app.
8. Copy `<romName>.z64` to `dist/`, show its size against the 64 MB cart limit, and
   offer **Run in Ares** through a configurable command template with a `{rom}`
   placeholder.

Caching: analysis and conversion outputs are keyed by source file hash and encode
settings. Rebuilding a 14-track album after a palette change is fast. Release
bundles ship the runtime sources next to the app, or under
`share/64rpm/engine`, so users do not need a separate engine checkout. Engine and
app versions are pinned together. Generated build output is disposable and safe
to delete.

CI builds the example release with the libdragon Docker image at the pinned
preview commit. CI does not run an emulator.

## 6. GUI

Qt Quick/QML in one window: dark sidebar navigation, project identity, and five
pages. The C++ `Backend` exposes the project model, file imports, Docker build,
and Ares launch through properties and invokables. QML owns presentation.

1. **Release**: release type, title, artist, year, genre, ROM filename,
   description, runtime theme colors, credits, cover import, and preview.
2. **Tracks**: ordered track list, per-track title, audio import, duration,
   ffplay preview, artwork, LRC or plain lyrics, visualizer preset, and palette.
3. **Notes**: ordered liner-note pages with title, artwork, and body text.
4. **Extras**: ordered plugin list with title, ID, app or visual type, C source,
   icon, assets, add, remove, and reorder.
5. **Build**: source root, Docker image, Ares command, resolution, estimated ROM
   and CPU, Build Image, Build ROM, log console, Run in Ares, and open output
   folder.

Global features: dark and light themes, New, Open, Save, Save Bundle, dirty-state
prompts, error dialog, status footer, keyboard shortcuts, and a headless
`--build` mode. Tracks import from files or a folder, read ID3/Vorbis tags through
ffprobe, and reorder by dragging a handle. App preview is audio plus static art.
The N64 look is verified by building and running in Ares. There is no host
reimplementation of the N64 renderer.

## 7. Plugin ABI

Header: `runtime/include/rpm64.h`. Full contract: `docs/PLUGIN_ABI.md`.

- **App plugins** export `rpm64_entry(const rpm64_host_t *)`, run their own loop,
  and return to the EXTRAS menu. They can call libdragon and engine symbols
  directly.
- **Visualizer plugins** export `rpm64_visual`, a descriptor with create, frame,
  and destroy callbacks. The player calls `frame` with precomputed bands, level,
  beat, position, delta time, and the track palette. The host draws UI on top.
- **Host services**: ABI version, screen size, font ID, background, foreground,
  and accent colors, plus read and write callbacks for one 64-byte EEPROM blob
  shared by plugins.
- **Packaging**: sources, icons, and assets are copied per release. Images become
  sprites under `rom:/extras/<id>/`. DSOs are built with `n64.mk` and loaded with
  `dlopen` and `dlsym`.
- **Safety**: no sandbox. A plugin crash is unrecoverable. Only run trusted
  source. ABI-breaking changes bump `RPM64_ABI_VERSION`.

## 8. Repository layout

```
64rpm/
  Makefile                       # image, runtime, app, lint, format, sanitize
  docker/Dockerfile              # pinned toolchain and libdragon
  app/
    64rpm.pro
    qml.qrc
    src/main.cpp                 # QML bootstrap, headless build and bundle paths
    src/backend.{h,cpp}          # QObject bridge and track list model
    src/project.{h,cpp}          # manifest load and save
    src/genredb.{h,cpp}          # SQLite genre tag store
    qml/Main.qml                 # shell, navigation, dialogs
    qml/ReleasePage.qml
    qml/TracksPage.qml
    qml/NotesPage.qml
    qml/ExtrasPage.qml
    qml/BuildPage.qml
    qml/Theme.qml
    qml/qmldir
    qml/.qmllint.ini
    qml/components/
      AccentButton.qml
      ColorField.qml
      Field.qml
      GenreField.qml
      InlineField.qml
      SecondaryButton.qml
      SegmentButton.qml
      TextAreaField.qml
  runtime/
    Makefile                     # n64.mk and DSO builds
    include/rpm64.h              # plugin ABI v1
    src/main.c                   # menu, player, visualizers, lyrics, notes, extras
    src/release.h
    src/generated/               # release_data.c at build time
    assets/font.ttf              # OFL Fira Sans
  examples/test-release/         # demo single
    extras/dodge.c               # app DSO minigame
    extras/orbit.c               # visualizer DSO
  tools/pack.py                  # current packer
  scripts/lint.sh
  docs/
    PLAN.md
    PLUGIN_ABI.md
    BUILDING.md
    USER_GUIDE.md
    PACKAGING.md
  packaging/linux/bundle.sh
  packaging/windows/bundle.ps1
  .github/workflows/build.yml
```

Third-party code is vendored or linked as follows: Qt under LGPL with dynamic
linking, and the bundled Fira Sans font under the OFL. Goertzel analysis
avoids the need for a separate FFT library.

## 9. Milestones

**M1: Playable single (runtime first).** Pin libdragon preview. Build a ROM that
boots to a menu, reads a generated `release_data.c`, plays one Opus track, draws
the bars preset from a precomputed blob, and shows timed lyrics. Hand-pack the
example assets with a small script. No GUI yet. Acceptance: reproducible `make`,
recorded Ares footage, and audio/visual sync over a 5 minute track.

*M1 status: implemented.* `docker/Dockerfile` pins libdragon
`39d0d6096130836a65710da6730290701d060272` and the toolchain package hash.
`tools/pack.py` generates `release_data.c`, spectrum blobs, and the asset list.
`runtime/` builds a 624 KB ROM from `examples/test-release/`. Verified in Ares:
menu with cover art, track list, credits, Opus playback, bars synced from the
blob, and LRC lyrics synced to playback position. Known M1 gaps: no pause, no
seek, notes and extras were M3 and M4 work, and the packer is Python at roughly
0.5x realtime. The build supports `AUTOPLAY=1` for headless screenshots.

**M2: Authoring MVP.** Qt app with new, open, and save; release metadata; track
import and preview; lyrics; one visualizer; build button; log; and Ares launch.
The packer implements decode, analysis, conversion, sprite and font generation,
and project generation. Acceptance: create a one-track single entirely in the GUI
and get a running ROM.

*M2 status: core implemented.* Qt 6 Quick/QML app in `app/`: C++ `Backend` plus a
QML sidebar with Release, Tracks, and Build pages; new, open, and save; metadata,
credits, description, cover import, and preview; audio import (WAV direct,
FLAC/MP3/OGG through host ffmpeg), duration, ffplay preview, artwork, and LRC or
plain lyrics; Docker build runner with streamed log; ROM copied to
`<project>/dist/<romName>.z64`; Run in Ares. The build runner also works headless
with `rpm64-editor --build <project>`. Verified by building
`examples/test-release` through that path. Later milestones added folder import,
tag prefill, drag reorder, visualizer and palette editing, and a bundled engine.

**M3: Album shell.** Multi-track flow, liner notes, credits, themes, `wave` and
`rings` presets, resolution option, size and CPU estimates, and saved last track
and volume.

*M3 status: complete.* Ordered note pages with title, body, and artwork are
authored in the Notes page, packed as sprites and strings, and read at runtime
from the LINER NOTES menu. L/R turns pages and B returns. The Release page edits
runtime background, text, and accent colors. Each track selects `bars`, `wave`, or
`rings` and a two-color palette. The runtime draws from the precomputed spectrum.
320x240 and 640x480 builds are selected per release; the build picks the matching
font and framebuffer size. Last-played track and volume persist through the EEPROM
filesystem (`N64_ROM_SAVETYPE=eeprom4k`). The Build page reports estimated ROM
size and Opus CPU, and the actual ROM size after a build.

**M4: Extras.** Finalize the plugin ABI, loader, demo app plugin, demo visual
plugin, save-backed high scores, Windows build, and plugin docs.

*M4 status: feature-complete on Linux.* `runtime/include/rpm64.h` defines ABI v1.
App plugins export `rpm64_entry`. Visualizer plugins export `rpm64_visual` and are
driven per frame with bands, level, position, and palette. `pack.py` copies
sources, icons, and assets. The Makefile builds DSOs and converts images. The
runtime loads app DSOs from EXTRAS and visual DSOs per track. Save, read, and write
callbacks share a 64-byte EEPROM blob. Demos: `Dodge` (save-backed high score) and
`Orbit` (reactive visualizer). The Extras page edits type, source, icon, and
assets. Windows packaging moved to M5.

**M5: Ship.** Linux and Windows bundles in CI, example release, templates, export
project for CI and CLI builds, and user docs.

*M5 status: implemented except AppImage.* The editor locates a bundled engine
(`runtime/`, `tools/pack.py`, `docker/Dockerfile`) next to the binary or under
`share/64rpm/engine`, so installed builds work without a source checkout. The
Build page can build the pinned Docker image on first run. Linux and Windows
bundle scripts and a CI workflow produce artifacts. The demo ROM is a CI
artifact. User, packaging, and plugin ABI docs are included.
AppImage is deferred because linuxdeploy's bundled `strip` rejected current distro
libraries. A standalone `rpm64-pack` CLI is not implemented; `--build` covers
headless builds.

Post-M5 additions: `.rpm64` project bundles, embedded audio tags, a per-user genre
database, hardened editor builds, lint configuration, and sanitizer targets.

## 10. Risks and Defaults to Confirm

- Preview-branch API churn: pin a commit and keep a thin wrapper around rdpq,
  text, and DSO APIs.
- Opus stereo at 35% CPU: heavy plugin visualizers may drop frames. The default
  is mono; stereo is opt-in by removing `--wav-mono` in `runtime/Makefile`.
- Windows toolchain setup is the roughest install path. Detect problems,
  document them, and fail clearly.
- There is no emulator automation. Visual regressions are caught by people until
  a headless Ares setup exists.
- DSOs have no memory isolation. Only build and run trusted plugin source.
- Save hardware is optional. Features must degrade gracefully without it.
- Defaults chosen here: name "64RPM", 320x240, Opus 48 kHz mono, English UI,
  MIT for framework code, and the OFL font. These can still change.
