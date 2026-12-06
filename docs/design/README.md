# ROM UI concept frames

Artwork-led concepts and current runtime captures for the N64 UI.

Current runtime captures, 640x480, no emulator chrome:

- `runtime/menu.png`
- `runtime/tracks.png`
- `runtime/player.png`
- `runtime/notes.png`
- `runtime/credits.png`
- `runtime/extras.png`

Concept frames (not current runtime output):

- `contact-sheet.png`: all five frames in one sheet.
- `01-menu-modern.png`, `02-tracks-modern.png`, `03-player-modern.png`: modern
  UI direction using Fira Sans, 24px display type, pill selection, rounded
  progress, and cleaner footer.
- `01-menu`: Sleeve direction. Cover bleeds right; type and navigation sit in
  the dark crop.
- `02-tracks`: Back-cover direction. Ring and bars remain visible; track list
  uses the artwork's rhythm.
- `03-player`: Signal direction. The cover's ring becomes the visualizer;
  lyrics sit on a scrim.
- `04-notes`: Gatefold direction. Note art runs full-bleed; text sits in the
  image's quiet side.
- `05-credits`: Back-cover credits with the cover motif retained.

All frames are 320x240, rendered at 3x (960x720). Track names and some credit
names are placeholders for layout demonstration. The demo cover and note art
are the real `examples/test-release` assets.

SVG files are self-contained (art embedded as data URIs). Rebuild a PNG with:

```sh
rsvg-convert -w 960 -h 720 01-menu.svg -o 01-menu.png
```
