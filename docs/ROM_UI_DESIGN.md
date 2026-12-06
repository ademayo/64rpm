# 64RPM ROM UI Design Brief

Audience: product, visual, and interaction designers.
Scope: the interface rendered by the N64 runtime inside a release ROM. The Qt
desktop editor is a separate surface and is not covered here.

This document records what the runtime actually draws today, with exact
coordinates; sets the artwork-led target for the design pass; and lists the
constraints, open problems, and handoff format. Treat the current
implementation as a starting point, not as a finished visual system.

Prepared: 2026-12-05.

## 1. Product context

A release is a folder of music, artwork, lyrics, and notes. The desktop editor
writes a manifest and builds a self-contained N64 ROM. The ROM is the product
the listener sees on a TV. There is no network, no install screen, and no
external storage requirement.

Boot flow:

```
boot -> main menu -> track list -> player
                  -> liner notes
                  -> extras (app plugins)
                  -> credits
```

Release kinds (`single`, `ep`, `album`, `compilation`) change labels and
default ordering in the editor. They do not change the runtime screen set.

The author controls three theme colors: background, foreground, and accent.
Every other runtime color is derived from those. A release may also choose
320x240 or 640x480 output. Both are 4:3.

### Design thesis

The current runtime is a functional baseline, not the visual target. A
thumbnail, a list, and a boxed visualizer are readable, but the result reads
like a generic MP3 player. The design pass should make each ROM feel authored
by its release art.

Five rules guide the pass:

1. **The cover is the stage.** One full-bleed artwork surface does more for
   identity than a dozen chrome details.
2. **Derive, don't decorate.** Pull palette, crop, and a visual motif from the
   artwork. Do not apply one fixed skin to every release.
3. **Type against art, not inside boxes.** Use negative space and intentional
   scrims instead of card-on-background layouts.
4. **Keep one loud element.** The cover, the visualizer, or the lyric line
   leads; everything else recedes.
5. **Design the fallback.** No cover, no track art, and no note image are normal
   release states.

## 2. What exists today

All runtime UI is drawn by `runtime/src/main.c`. It is immediate-mode 2D:
filled rectangles, 1px frames, single-line or wrapped text, and sprite blits.
There are no reusable widgets, no animation system, and no visual assets for
chrome.

| Screen | Purpose | Main elements |
| --- | --- | --- |
| Main menu | Release identity and top-level navigation | Cover, title, artist, track count, five menu items |
| Track list | Pick a track | Header, eight visible rows, number, title, duration |
| Player | Playback, visualizer, lyrics | Title, time, volume, visualizer panel, progress, two lyric lines |
| Liner notes | Paged notes | Header, optional image, title, clipped body text |
| Extras | Launcher for app plugins | Header, seven visible rows, optional icon |
| Credits | Static credit list | Header, up to eight single-line role/name entries |
| App plugin | Plugin-owned screen | Entire display, plugin draws its own UI |
| Visualizer plugin | Plugin-owned visual layer | Full display, host UI redrawn on top |

Implemented vs. intended matters for design. `docs/PLAN.md` describes features
that are not in the code.

| Feature | Status |
| --- | --- |
| Menu, track list, player, notes, extras, credits | Implemented |
| 320x240 and 640x480 | Implemented, exact 2x layout scale |
| Theme from background, foreground, accent | Implemented |
| Bars, wave, rings visualizers | Implemented |
| Plugin visualizer | Implemented |
| Per-track artwork | Packed, but not displayed by the runtime |
| Cover as a screen background | Not implemented; cover is a boxed thumbnail |
| Palette extracted from artwork | Not implemented; theme and track palettes are manual |
| Back cover artwork | Manifest mentions `artwork.back`, but the editor does not author it and the packer ignores it |
| Typographic fallback cover | Not implemented; missing art shows `NO COVER` |
| Release description | Stored, but not displayed by the runtime |
| Visualizer `params` | Stored, but ignored by packer and runtime |
| Pause on A | Not implemented |
| Seek | Not implemented |
| Z cycles visualizer presets | Not implemented |
| Mirrored bars | Not implemented; bars are upright |
| Scrolling waveform | Not implemented; wave is a static frame envelope |
| Starfield preset | Not implemented |
| Cover art behind visualizer | Not implemented |
| Scroll indicators | Not implemented |
| Volume overlay | Not implemented; only a number in the player header |
| More than 8 credits or 7 extras at once | No paging beyond these limits; tracks scroll in a window of 8 |

## 3. Hard constraints

These are properties of the target, not preferences.

- **Display.** 320x240 or 640x480, 16-bit color, 4:3. The layout is authored at
  320x240 and multiplied by 2 for 640x480 with `S(v)`. Every coordinate in
  this document is low-resolution; double it for the high-resolution build.
- **Pixel grid.** All layout constants are integers. A high-resolution design
  must be an exact 2x of the low-resolution design unless the team explicitly
  proposes a separate hi-res layout. Half-pixel placement will not survive.
- **Overscan.** The current outer margin is 12px on a 320px-wide screen. CRTs
  commonly crop more than that. Verify critical text against a real CRT or an
  emulator with overscan enabled before locking the margin.
- **Typography.** One font, Fira Sans, rasterized at 16px for 320x240
  and 32px for 640x480. One style per color. Text coordinates are baselines,
  not top-left corners. There is no bold, italic, outline, shadow, or rich
  text. The runtime estimates width as 9px per byte for right alignment and
  credit layout, so proportional text can still overflow or sit off-center.
- **Text truncation.** Several fields use `snprintf("%.Ns")`, which truncates
  bytes and can split a UTF-8 character. Designs must assume a single line and
  a hard byte limit until the runtime truncates by glyph.
- **Content limits.** Menu title and artist 21 bytes, track titles 25 bytes,
  player title 18 bytes, note title 20 bytes, extra title 26 bytes. Player
  titles longer than 18 bytes become 15 bytes plus `...`. Credits are a single
  line each, limited to eight entries. Notes clip at y=210.
- **Cover-first layout.** Cover art is the background on menu, track list,
  player, notes, credits, and extras. Text and UI are placed only in safe
  scrim regions or quiet areas of the art. No boxed thumbnails.
- **Images.** Cover is a single 96x96 box, scaled to fit without cropping.
  Note images are one 100x100 box. Extra icons are 18x18. Only one note image
  is loaded at a time; cover art stays resident.
- **Memory.** Design for 4 MB RDRAM without an Expansion Pak. Stream audio and
  keep one full-screen image at a time. Large layered artwork costs RAM.
- **CPU.** Stereo Opus at 48 kHz consumes roughly 35% of CPU and 15% of RSP.
  Visuals must be cheap per frame. A 60 fps effect is not free just because the
  display can show it.
- **Visualizer data.** Precomputed, 16 log-spaced bands, 30 fps, one byte per
  band, normalized to 0..255. There is no runtime FFT. Visualizers work from
  `bands`, `level`, `beat` (band 0), playback position, delta time, and two
  palette colors.
- **Input.** Controller only. No pointer, hover, touch, or text entry. Current
  bindings are listed per screen below.
- **Save data.** 4K EEPROM if present; optional. Volume and last track persist.
  Design must not require a save device.
- **Audio.** One stream at a time. No seek. Track end advances. L/R restarts
  the adjacent track.
- **Plugins.** App plugins own the whole screen and their own loop. Visualizer
  plugins receive a frame callback and may draw anywhere; the host redraws the
  player header, progress, lyrics, and footer afterward. There is no sandbox
  and no guaranteed visual consistency. A plugin UI kit is a design
  opportunity, not a current guarantee.

## 4. Canvas and scale

Base canvas: **320x240**.

```
0                                                              320
+--------------------------------------------------------------+ 0
|  [accent bar]  SCREEN TITLE                     right meta   |
|--------------------------------------------------------------| 40
|                                                              |
|  content                                                     |
|                                                              |
|--------------------------------------------------------------| 218
|  controller hint                                             | 236 baseline
+--------------------------------------------------------------+ 240
```

The generic header and footer above are used by every screen except the menu
and player, which have custom arrangements.

Current spacing values:

| Token | Value | Use |
| --- | --- | --- |
| Screen margin | 12 | Outer frame and rules |
| Text inset | 14, 20 | List text starts at 14 or 20 |
| Header label baseline | 30 | Title in header |
| Header accent bar | 3x22 at 12,12 | Left rule in header |
| Header rule | y=40 | Full width |
| List start | y=64 | First row baseline |
| Row pitch | 18 menu, 21 tracks, 22 extras | Baseline-to-baseline |
| Selection bar | 20 or 21px tall | Around selected row |
| Footer rule | y=218 | 1px |
| Footer text baseline | 236 | Controller hint |

At 640x480 every value doubles: 24px margin, 24px text inset, 60px header label
baseline, 80px header rule, 128px list start, and so on.

## 5. Color system

The manifest supplies `bg`, `fg`, and `accent`. The runtime derives the rest
with a linear per-channel mix:

| Token | Formula | Current use |
| --- | --- | --- |
| `bg` | manifest | Screen background |
| `fg` | manifest | Primary text |
| `accent` | manifest | Selected row, headers, progress fill, lyric highlight |
| `panel` | 8% `fg` into `bg` | Cover backing, visualizer panel |
| `line` | 22% `fg` into `bg` | Rules, frames, progress track |
| `muted` | 62% `fg` into `bg` | Secondary text, footer hints |
| `dim` | 40% `fg` into `bg` | Empty/placeholder text |
| `on accent` | `#101014` if accent perceived luma > 0.32, else white | Text on accent fill |

Consequences:

- A release theme can be light or dark; the runtime has no separate light
  palette beyond the inversion of `bg` and `fg`.
- `accent` is used as a large solid field behind selected rows. Low-contrast
  accents can make selected labels unreadable. Design should specify a
  safe-accent rule or a contrast guard.
- Colors are opaque. There is no alpha, blur, gradient chrome, or drop shadow.
  Visualizer fills may interpolate between the two track palette colors.
- The editor's light/dark UI themes do not affect the ROM. ROM color comes only
  from `theme` in `release.json`.
- This is the current manual system. The art direction below proposes deriving
  the same tokens from the cover, with manual values as an override.

## 6. Typography and modern UI direction

The runtime now uses one 16px Fira Sans rasterized through `mkfont` (32px at
640x480). Fira Sans was chosen for its large x-height and clean rasterization
at small sizes. The system still uses one size only; a display size remains a
future option.

### 6.1 Font recommendation

The runtime now ships Fira Sans. Other OFL UI faces that fit N64 rasterization:

| Font | License | Why it works on N64 |
| --- | --- | --- |
| **Fira Sans** (recommended) | OFL | Large x-height, open counters, distinct letterforms at small sizes, many weights |
| Inter | OFL | Modern UI standard, excellent at UI sizes, wide language support |
| Space Grotesk | OFL | Character and modern geometry; good for electronic/artistic releases |
| Work Sans | OFL | Friendly, readable, slightly wide; good for long text |
| Manrope | OFL | Geometric, display friendly; works for titles |
| DM Sans | OFL | Compact, modern, good at small sizes |

Fira Sans is the safest first choice: it was designed for screen UI at small
sizes and rasterizes cleanly at 16px. Space Grotesk is the personality pick.

### 6.2 Type scale

The current build uses one size. Add a second display size for hierarchy:

| Token | 320x240 | 640x480 | Use |
| --- | --- | --- | --- |
| `display` | 24px | 48px | Screen titles, release title on menu |
| `body` | 16px | 32px | Track titles, body text, footer hints |
| `small` | 12px | 24px | Optional metadata, labels, durations |

`mkfont` supports `--size`, so each font size is a separate `font64` file. Two
sizes cost two textures in RAM and more ROM bytes. Start with `display` and
`body`; add `small` only if the design proves it is worth the cost.

### 6.3 Weight and style system

`mkfont` outputs one weight per file. Plan for:

- `body` regular for content.
- `body` medium or semibold for selected rows and labels.
- `display` semibold for screen titles and release title.

If the chosen font has only regular and bold, use bold at the smaller size for
selection and regular for the rest. Avoid faux-italic; libdragon `rdpq_font`
can skew but it looks cheap.

### 6.4 Modern UI moves

These changes make the interface feel current without breaking the hardware:

- **Less chrome.** Drop 1px frames around every box. Use solid fills and
  spacing to separate regions.
- **Pill selection.** Use a small accent pill, underline, or left rule for
  selected items instead of a full-width solid bar. The full-width bar is the
  most "old MP3 player" detail.
- **8px grid.** Every margin, gap, and row pitch should land on an 8px value
  in 320x240: 8, 16, 24, 32, 48. Hi-res doubles these.
- **Generous headers.** Give screen titles more air and a consistent top-left
  position. Do not reuse the screen title as release metadata.
- **Right-aligned meta.** Durations, counts, and page numbers sit at the right
  edge, not inside a meta bar.
- **Footer as a system line.** Keep controller hints small and at the bottom,
  separated by space rather than a full rule.
- **Iconography.** Add a small set of controller/action glyphs for play, back,
  page, and settings. Keep them 16x16 and single color.
- **Progress bar.** Use a 4px rounded or pill track with a small thumb, not a
  1px rule and block thumb.
- **Empty states.** Never use text placeholders like `NO COVER`. Use a
  designed typographic or pattern fallback.

### 6.5 What stays spartan for hardware reasons

- No drop shadows, blur, alpha overlays, or gradients rendered per frame.
- Gradients and scrims must be precomposed into sprites at build time.
- No more than two or three font sizes in RAM at once.
- No animated layout; motion is limited to visualizer, selection feedback, and
  page transitions.

## 7. Artwork-led direction

This is the core of the design pass. The runtime should stop looking like a
generic media player and start looking like a specific release.

### 7.1 What the artwork can drive

| Artwork input | Runtime use | Current support |
| --- | --- | --- |
| Cover | Full-bleed hero, palette source, motif | Boxed 96x96 thumbnail |
| Per-track artwork | Player stage, track-row identity | Packed, unused |
| Back cover | Track list and credits ground | Manifest field only |
| Note image | Full-bleed or split page | Boxed 100x100 |
| Extra icon | Row or card identity | 18x18, optional |
| Title and artist | Typographic fallback cover | Not rendered as artwork |

### 7.2 Build-time artwork recipe

Assume a small build-time pipeline, not runtime image processing. For each
image, packing can emit:

- A full-frame or bleed crop at 320x240, and the matching 640x480 version.
- A 1:1 thumbnail for the menu or rows.
- A scrimmed or dimmed variant for text legibility.
- A three-to-five color palette: dominant, contrast, accent, muted.
- An optional focal-point crop chosen by the author.

Manifest additions may be needed: `coverFocus`, real `back` support, per-track
focal points, and `palette: auto | manual`. Treat those as part of the design
proposal, not current behavior.

### 7.3 Crop and legibility rules

- The editor currently asks for a square cover, but a full-bleed ROM screen is
  4:3. The demo cover is already 320x240. Decide whether the system wants a
  1:1 sleeve image, a 4:3 stage image, or both.
- For a 1:1 source, require 640x640 or larger and test a 4:3 crop. Faces, logos,
  and type in the artwork must survive.
- Never stretch. Crop only with a stated focal point; otherwise use a square
  field with intentional negative space.
- Busy art needs a scrim or a quiet panel. Precompose scrims at build time; the
  runtime does not have budget for arbitrary alpha layers.
- Text over art must stay legible on a CRT, not only in the design file.

### 7.4 Three concept directions

**Cover-first (recommended default).** The cover is the stage on every screen.
The player lays the audio visualizer directly over the cover art. Text is tiny
and corner-placed, never boxed. The menu keeps the cover full-bleed and tucks
navigation into a bottom bar. The track list puts the cover behind the list and
highlights the selected track with a minimal marker. Best for releases where the
artwork is the identity.

**Sleeve.** The cover bleeds on the menu only; metadata sits in the quiet area
and navigation is a thin rail aligned to the art. The ROM feels like a record
sleeve. Works for releases that want a front-and-back experience.

**Signal.** The art is abstracted into palette and motion. The player stage
becomes the dominant surface and text sits on a scrim. Best for electronic,
chiptune, and abstract covers. Needs the strongest visualizer system.

**Back cover.** The layout behaves like the back of a sleeve: track list and
credits are the heroes, the cover is a small mark, and rules and type carry the
page. Best for compilations and notes-heavy releases.

Recommended default: **Cover-first**. It makes every ROM instantly recognizable
as its release, and the visualizer-over-cover treatment is the most distinctive
feature of the platform.

Concept frames for multiple directions are in `docs/design/`. The cover-first
variants are the primary target.

![ROM UI concept frames](design/contact-sheet.png)

A more modern UI direction with Fira Sans, 24px display type, pill selection,
rounded progress, and a cleaner footer is also in `docs/design/` as
`01-menu-modern.png`, `02-tracks-modern.png`, and `03-player-modern.png`.

![Modern menu](design/01-menu-modern.png)
![Modern tracks](design/02-tracks-modern.png)
![Modern player](design/03-player-modern.png)

### 7.5 What not to do

- Do not use a small square thumbnail as the only use of the cover.
- Do not put every element inside a rounded card or a 1px frame.
- Do not make the track list a spreadsheet of title and duration.
- Do not treat a full-width accent bar as the only selected state.
- Do not apply a fixed layout that ignores the cover's composition.
- Do not ship a `NO COVER` placeholder as the no-art design.

### 7.6 Worked example: the demo cover

`examples/test-release/art/cover.png` is a 320x240 dark field with a red ring
and a red/blue bar row. That is already a full-screen composition, but the
current menu shrinks it into a 94x94 box. A tailored pass could:

- Use the dark field and ring as the menu ground, crop the ring at the top
  right, and set title and navigation in its negative space.
- Let the bar row become the rhythm for the track list, with selection marked by
  a short blue underline rather than a full accent bar.
- Turn the player into the Signal screen: the ring is the visualizer frame, the
  bars rise from the artwork baseline, and the track's own art swaps the motif.
- Use the ring's negative space for credits.

This is one release, not a template. The point is to give each cover a layout
that could not be swapped onto another release unchanged.

## 8. Reusable components

These are visual patterns, not code components. Design should formalize them.

| Component | Current geometry | Notes |
| --- | --- | --- |
| Header | Full-width 40px band, accent bar, 16px label, right meta, 1px rule | No back icon; B is implied by footer |
| Footer | 1px rule at 218, hint at 236 | Hints are literal strings; no button glyphs |
| Selection bar | 300px wide, 20-21px tall, solid accent | Starts at x=10, extends to 310, outside the 12px margins |
| List row | Baseline at 64 + pitch; optional left number/icon; right-aligned time | No row dividers; no scroll indicator |
| Frame | 1px rectangle | Used around cover, visualizer, note image |
| Panel | Solid `panel` fill | Used behind cover and visualizer |
| Cover thumb | 96x96 including frame; 94x94 image fit | Aspect preserved, centered, may letterbox |
| Note image | 100x100 image fit inside 104x104 frame and panel | Same fit rule |
| Extra icon | 18x18 fit box | Optional; text shifts from x=14 to x=40 when present |
| Progress bar | 296x4 track, accent fill, 3x8 thumb | No time labels on the bar itself |
| Lyric line | 296px wrapped text | Current and next line only |

## 9. Screen specifications

All coordinates are 320x240. Double them for 640x480. Text `y` values are
baselines. Widths listed as `x..x` are inclusive of the start and exclusive of
the end, matching the drawing calls.

Each subsection first records the as-built layout, then states the art-directed
intent. The tables are the safety net and implementation reference; the
direction is the design target.

### 9.1 Main menu

Purpose: establish release identity and open one of five destinations.
Background is `bg`. Cover art is the only image.

| Element | Geometry | Style | Content |
| --- | --- | --- | --- |
| Cover panel | 12,12 96x96 | `panel` fill | Always drawn |
| Cover image | 13,13 94x94 fit | Sprite | Centered, aspect preserved |
| Cover frame | 12,12 96x96 | 1px `line` | |
| No-cover text | 37,52 | `dim` | `NO COVER` |
| Release title | 120,34 | `accent` | Up to 21 bytes |
| Artist | 120,54 | `fg` | Up to 21 bytes |
| Track count | 120,74 | `muted` | `N TRACK` / `N TRACKS` |
| Rule | 12..308 at y=120 | 1px `line` | |
| Menu item i | 20, 140 + 18i | `fg` | PLAY, TRACKS, LINER NOTES, EXTRAS, CREDITS |
| Selection bar | 10, y-15 300x20 | `accent` fill | Selected item only |
| Selected label | 20, y | `on accent` | |
| Footer rule | 12..308 at y=218 | 1px `line` | |
| Footer hint | 12,236 | `muted` | `D-PAD  SELECT      A  OPEN` |

Behavior: D-pad up/down moves with wrap. A opens. There is no B action on the
menu. Five items always fit; no scrolling.

Direction: replace the boxed thumbnail with a cover-led composition. Let the
cover bleed off one or two edges, or hold the full frame; set title, artist, and
navigation against a quiet crop or a solid scrim pulled from the cover. The
selected state should feel like type moving against the art, not a full-width
bar. With no cover, generate a typographic sleeve from title, artist, year, and
accent; `NO COVER` is not a design.

Design notes: the cover, metadata block, and menu occupy three vertical zones
but the selection bar is the only interactive state. There is no focus
animation, icon, or description. The menu title is the release title, not a
screen name, so the hierarchy is unusual.

### 9.2 Track list

Purpose: choose a track and show duration.

| Element | Geometry | Style | Content |
| --- | --- | --- | --- |
| Header | 0,0 320x40 | `bg` fill | Re-drawn over content |
| Accent bar | 12,12 3x22 | `accent` | |
| Header label | 20,30 | `accent` | `TRACKS` |
| Header meta | Right-aligned to 300,30 | `muted` | `N TRACK` / `N TRACKS` |
| Header rule | 0..320 at y=40 | 1px `line` | |
| Visible rows | 8 | | Scroll window follows selection |
| Row i | Baseline 64 + 21i | | |
| Selection bar | 10, y-16 300x21 | `accent` | |
| Track number | 14, y | `muted` or `on accent` | Two digits, `01` |
| Track title | 40, y | `fg` or `on accent` | Up to 25 bytes |
| Duration | Right-aligned to 300, y | `muted` or `on accent` | `M:SS` |
| Footer | Rule 218, hint 236 | | `A  PLAY      B  BACK` |

Behavior: D-pad up/down moves one row. A plays the selected track. B returns
to the menu. There is no page jump, no wrap, and no scroll indicator. Selection
scrolls in a window of eight.

Direction: treat this as the back of the sleeve. Use the cover or back cover as
a dim ground, or a strong type field derived from the cover. Keep the list
functional but break the spreadsheet: numbers can be display-scale, durations
can sit in a secondary column, and selection can use an accent rule or a small
art strip instead of a solid bar. If per-track art is available, use square
crops as identity anchors. Test eight rows over busy art; add a scrim or a
quiet side rail where needed.

Design notes: a full album can exceed eight tracks; the only cue that more
exist is that the selection has moved to the edge. Consider a scroll
affordance without adding much drawing cost.

### 9.3 Player

Purpose: playback, visualization, and timed lyrics. This is the most important
screen and the most constrained.

| Element | Geometry | Style | Content |
| --- | --- | --- | --- |
| Visualizer panel | 12,50 296x98 | `panel` fill | |
| Visualizer frame | 12,50 296x98 | 1px `line` | |
| Visualizer canvas | 16,52 288x96 | | Bars, wave, rings, or plugin |
| Header overlay | 0,0 320x46 | `bg` fill | Redrawn after visualization |
| Accent bar | 12,12 3x22 | `accent` | |
| Track title | 20,26 | `accent` | Up to 18 bytes; longer becomes 15 bytes plus `...` |
| Time | Right-aligned to 300,26 | `fg` | `elapsed/total`, `M:SS` |
| Volume | Right-aligned to 300,42 | `muted` | `VOL nn` |
| Header rule | 0..320 at y=46 | 1px `line` | |
| Progress track | 12,156 296x4 | `line` fill | |
| Progress fill | 12,156 width `296*pos/duration`, height 4 | `accent` | |
| Progress thumb | `12+pw-1`,154 3x8 | `fg` | |
| Rule | 12..308 at y=168 | 1px `line` | |
| Current lyric | 12,188 width 296 | `accent` | Wrapped |
| Next lyric | 12,210 width 296 | `muted` | Wrapped |
| Lyrics hidden | 12,188 | `muted` | `Lyrics hidden. Press START to show.` |
| No lyrics | 12,188 | `muted` | `No lyrics for this track.` |
| Footer rule | 12..308 at y=218 | 1px `line` | |
| Footer hint | 12,236 | `muted` | `B  BACK    L/R    START  LYRICS` |

Behavior: B returns to the track list. L/R restarts the previous/next track.
START toggles lyrics. C-up/C-down changes volume in steps of five. A does
nothing. There is no pause, seek, or visualizer cycling.

Direction: this is the Signal screen. Per-track artwork becomes the stage; the
visualizer is layered into or over it; header, progress, and lyrics sit on a
scrim. The boxed 288x96 panel is the fallback, not the target. Let the artwork's
palette drive the visualizer and let its motif suggest the shape. Keep the text
zones protected. A track with no art falls back to the cover, then to a
typographic field derived from title and accent.

Design notes:

- The current lyric is allowed to wrap but the next line starts at a fixed
  baseline. A two-line current lyric can collide with the next lyric and the
  footer. Specify a line budget and clipping rule.
- Visualizer output can be visually busy behind small text. The panel is
  bounded, but a plugin may draw outside it.
- The progress bar is the only playback state. There is no buffering or error
  state beyond a missing-visualizer message.
- Per-track artwork is packed and passed to the runtime but unused. A player
  background or inset art treatment is a plausible design direction, already
  supported by data.

### 9.4 Liner notes

Purpose: read one page of notes with optional artwork.

| Element | Geometry | Style | Content |
| --- | --- | --- | --- |
| Header | Standard | | `LINER NOTES`, meta `page / total` |
| Image panel | 12,50 104x104 | `panel` fill | Only when the page has an image |
| Note image | 14,52 100x100 fit | Sprite | Aspect preserved |
| Image frame | 12,50 104x104 | 1px `line` | |
| Text column with image | x=128, width=180 | | |
| Text column without image | x=14, width=292 | | |
| Note title | text x, y=66 | `accent` | Up to 20 bytes |
| Body start | text x, y=88 | `fg` | Wrapped; starts at y=64 when there is no title |
| Body clip | y=48..210 | Scissor | 122px of body height |
| Footer | Rule 218, hint 236 | | `L/R  PAGE      B  BACK` |

Behavior: L/R changes page and clamps at the first and last page. B returns to
the menu. There is no page transition, page number scrubber, or link.

Direction: make it a gatefold. Run the image full-bleed on one half or across
the page, and set body text in a quiet column or on a scrim built from the
image. A text-only page should use a back-cover field, pattern, or color rather
than an empty background. A simple page wipe is enough motion if the budget
allows it.

Design notes: body text is clipped, not paginated by the runtime. The editor
expects the author to split text across pages. A full page with an image is
narrow; designers should test long words, long titles, and pages with no
image. Empty pages print `This page is empty.` at the body position.

### 9.5 Extras

Purpose: launch app plugins.

| Element | Geometry | Style | Content |
| --- | --- | --- | --- |
| Header | Standard | | `EXTRAS`, meta `N APP` / `N APPS` |
| Visible rows | 7 | | Scroll window follows selection |
| Row i | Baseline 64 + 22i | | |
| Selection bar | 10, y-16 300x21 | `accent` | |
| Icon | 14, y-14 18x18 fit | Sprite | Optional |
| Title | 14 or 40, y | `fg` or `on accent` | x=40 when icon exists; up to 26 bytes |
| Error text | 12,208 | `accent` | Replaces footer when a plugin fails |
| Footer | Rule 218, hint 236 | | `A  RUN      B  BACK` |

Behavior: D-pad up/down, A runs the selected app plugin, B returns to the menu.
Only `app` extras appear; `visual` extras are selected per track in the editor
and never listed here. There is no launch animation or confirmation.

Direction: design it as an app shelf, not a settings list. Larger icons, cover-
or palette-derived ground, and a selected state driven by the art. The icon is
the identity; the row is secondary. Give plugin authors the same chrome kit so
their screens still feel like the same release.

Design notes: error states currently use one line at 208, above the footer
rule. A failed plugin returns to this list with a message. No icon fallback is
defined; a plugin without an icon shifts its title left.

### 9.6 Credits

Purpose: static credit roll.

| Element | Geometry | Style | Content |
| --- | --- | --- | --- |
| Header | Standard | | `CREDITS` |
| Accent tick | 12, y-12 2x15 | 35% accent into bg | One per entry |
| Entry i | text at 22, baseline 64 + 20i | | Single line |
| Role | 22, baseline | `muted` | Text through the first `:` |
| Name | `22 + role_bytes*9 + 6`, baseline | `fg` | Text after `: ` |
| Footer | Rule 218, hint 236 | | `B  BACK` |

Behavior: B returns. No scroll or wrap. Only the first eight entries are drawn.
Packer formats each entry as `Role: Name` when a role exists, otherwise the
name alone; entries without `: ` print as a single `fg` line at 22.

Direction: make it the back cover. Use editorial columns or a clear role/name
rhythm over the back cover or a derived field. The accent tick should stay only
if it earns its place. The page should feel like sleeve notes, not a settings
table. More than eight credits need paging or a slow scroll.

Design notes: role and name are split to give the role secondary emphasis.
The name position is computed from an estimated 9px per byte. If the role is
long enough to place the name past x=190, the runtime falls back to printing the
whole entry as one `fg` line at x=22. A name can still overrun the right margin.
Decide whether the design supports paging, a slower scroll, wrapping, or a hard
author limit.

### 9.7 App plugin surface

An app plugin draws the entire 320x240 frame and runs its own loop until it
returns. The host supplies ABI version, screen size, font ID, `bg`, `fg`,
`accent`, and optional 64-byte save read/write callbacks. The host draws no
chrome. The plugin must provide its own back affordance and controller legend.

This is where a design team can define a recommended plugin kit: header,
footer, list, selection, dialog, and error patterns that plugin authors copy.
The demo `Dodge` is deliberately minimal and is not a design reference.

### 9.8 Visualizer plugin surface

A visualizer plugin receives `screen_w`, `screen_h`, `bands`, `band_count`,
`level`, `beat`, `position`, `dt`, `color1`, and `color2` each frame. It may
draw anywhere. After it returns, the host redraws the player header, progress,
lyrics, and footer over the top. The demo `Orbit` draws a full-screen dot field
centered around y=104 and is visible behind the player chrome.

Design should specify a safe visual region (the 288x96 panel) and an allowed
bleed region (full frame behind host chrome, minus the header, lyrics, and
footer). Plugin visualizers are not required to respect the panel.

## 10. Visualizer design

### 10.1 Data and time

- 16 bands, log-spaced, 30 frames per second, one byte per band.
- Values normalized to 0..255 with AGC; silence is not guaranteed to be zero.
- `level` is the mean of the bands; `beat` is band 0.
- Playback position drives frame selection, so visuals are identical on
  emulator and hardware and survive restart.
- Visualizers are drawn inside the 288x96 canvas unless a plugin intentionally
  uses the full frame.
- The build can produce a 40-minute album in about 1.2 MB of spectrum data.

### 10.2 Current presets

| Preset | Current geometry | Visual character | Config |
| --- | --- | --- | --- |
| Bars | Baseline y=142; 16 bars; max height 82; 3px gaps; bar width `(288 - 15*3)/16`; gradient left to right | Upright equalizer, not mirrored | Palette only |
| Wave | Centerline y=100; symmetric filled envelope; max half-height 40; 15 quads across 288px | Static frame envelope, not a scrolling waveform | Palette only |
| Rings | Center 160,100; 16 radial wedges from r=16 to `20 + value*46/255`; 16-wedge accent hub at r=7 | Radial spectrum with a solid center | Palette only |
| Plugin | Full frame, callback per draw | Defined by plugin; Orbit is a dot field | Plugin |

All built-ins interpolate `color1` to `color2` across the horizontal axis or
around the circle. The baseline or centerline is drawn in `line`.

### 10.3 Art-driven visualizers

The current presets are generic shapes recolored by two manual colors. That is
why the player still reads as a media player no matter what the cover looks
like. The design pass should make the visualizer an extension of the release
art.

- **Palette from art.** Default the two visualizer colors to colors sampled
  from the track art or cover. Keep the manual palette as an override.
- **Art as a layer.** Use the cover or track art as a background, a masked
  field, or a cropped band. Build-time masks and silhouettes are cheaper than
  runtime compositing.
- **Motif as shape.** If the cover has a ring, a horizon, bars, or a grid, the
  visualizer should echo it. The example cover's red ring and bar row suggest a
  ring pulse or a bar horizon, not another generic equalizer.
- **At least one cover-stage preset.** Propose a built-in preset that is
  authored by the artwork: art field, beat-reactive scale, band-driven crop or
  pan, palette response. It does not need a new asset pipeline per track.
- **Protected text.** Header, progress, and lyrics sit on scrims or quiet art
  regions. The visualizer must not make the words unreadable.
- **Test matrix.** Photo, typographic, dark, light, and busy/abstract art. A
  preset that only works on one cover is not a system.

### 10.4 Configuration gap

`release.json` permits a `visualizer.params` object, and `docs/PLAN.md`
mentions sensitivity, smoothing, bar count, mirror, and background dim. The
packer does not emit params, the runtime does not read them, and the editor
does not expose them. Design either within the current fixed presets or
explicitly propose the parameter set as new runtime work.

### 10.5 Design deliverables for visualization

- A storyboard per preset at silence, low, medium, full, and beat accent,
  using a real 16-band sequence.
- Exact response curve: how a band value maps to height or radius, including
  minimum visible size and clipping.
- Palette behavior across the full theme range, including low-contrast themes.
- Motion rules at 30 fps: attack, release, smoothing, and whether frames may
  be dropped without visible harm.
- A text-safe overlay so lyrics remain readable over any visualizer.
- A plugin visualizer contract: canvas, bleed allowed, chrome-safe zone,
  palette inputs, and performance budget.

## 11. States to design

The following are real states in the runtime or obvious failure states that
currently have weak treatment:

- No cover art.
- No lyrics; lyrics hidden; current lyric wrapping to two lines.
- No liner notes; empty page; page with image vs. without.
- No app extras; more than seven extras.
- More than eight tracks.
- More than eight credits; long role/name pairs that overrun the line.
- Missing visualizer data.
- Visualizer plugin unavailable.
- Plugin load failure, ABI mismatch, and plugin nonzero exit.
- No EEPROM: volume and last track reset each session, with no visible notice.
- Long words and long titles at every truncation limit.
- Accent colors with poor contrast against white or near-black text.
- Light theme and dark theme from the same three manifest colors.
- Low-resolution and high-resolution variants.

## 12. Deliverables from the design team

1. **Source frames.** 320x240 artboards for all six screens plus app-plugin and
   visualizer-plugin reference frames. Each state above gets a frame or a
   clearly labeled variant.
2. **2x check.** 640x480 frames that are either an exact 2x export or a
   deliberate alternate layout. No accidental half-pixel geometry.
3. **Component sheet.** Header, footer, selection bar, list row, frame, panel,
   cover, icon, progress, lyric block, empty state, error state, and dialog.
4. **Tokens.** Background, foreground, accent, panel, line, muted, dim,
   on-accent, plus type size, baseline offsets, margins, row pitch, and hit
   or focus geometry. Map manifest tokens to design tokens explicitly.
5. **Artwork system.** Focal-point/crop rules, derived background and scrim
   recipes, auto-palette output, fallback cover, and a test matrix of at least
   five covers: photo, typographic, dark, light, and busy/abstract.
6. **Art-direction boards.** Sleeve, Signal, and Back cover applied to the same
   release across menu, track list, player, notes, and credits. Show why the
   chosen combination is the default.
7. **Visualizer package.** Three built-in presets plus plugin guidance:
   keyframes, response curves, palette behavior, safe zones, and 30 fps motion
   notes. Include at least one cover-stage preset driven by artwork.
8. **Icon set.** 18x18 extra icons, monochrome or two-tone, legible at 1x.
   Specify a fallback for plugins without icons.
9. **Copy deck.** All labels, empty states, error messages, and controller
   hints. Keep hints short enough for the 296px footer width.
10. **Interaction spec.** Focus movement, wrap rules, scroll behavior, page
    clamping, and the exact controller legend per screen.
11. **Redlines.** A table or annotated frames with x, y, width, height, color
    token, text limit, and baseline for every element.
13. **Acceptance pass.** A signed checklist against Section 13.

Recommended handoff naming: `rom-320x240/<screen>-<state>.png`,
`rom-640x480/<screen>-<state>.png`, and one `tokens.json` or equivalent table.
Keep the source editable; the runtime needs flat 1x icons and sprite-ready
images, not layered comps.

## 13. Acceptance checklist

- Critical text is legible at 320x240 on a CRT from normal viewing distance.
- Content survives the 12px margin and a reasonable CRT overscan crop.
- Every screen works with an arbitrary user theme, including light themes,
  low-contrast accents, and saturated accents.
- Selected and unselected states are distinguishable without relying on color
  alone where possible.
- Text limits are respected or the runtime truncation strategy is changed.
- Lyrics never collide with the progress bar or footer.
- Lists communicate overflow beyond eight tracks or seven extras.
- Credits either page, scroll, wrap, or explicitly limit the author to eight
  single-line entries.
- All empty, missing-asset, and plugin-error states are designed.
- A still frame is recognizably this release, not a generic media player.
- The five-cover artwork matrix does not break layout, contrast, or legibility.
- Full-bleed and cropped artwork keeps faces, logos, and artwork type intact.
- The no-cover release gets a designed typographic sleeve, not `NO COVER`.
- Palette extraction, manual override, and fallback behavior are specified.
- Visualizers use the artwork palette and at least one preset reacts to the
  artwork rather than only recoloring a generic shape.
- The 640x480 frames are exact 2x or documented alternates.
- No design depends on unavailable fonts, alpha, blur, or per-frame effects
  that exceed the CPU budget.
- Every image has a declared source size and a crop or fit rule.
- The controller hint on each screen matches the implemented input map.
- Plugin screens have a recommended chrome kit and a clear back action.

## 14. Implementation map

| Area | File |
| --- | --- |
| Layout constants, colors, all screen drawing | `runtime/src/main.c` |
| Runtime data model | `runtime/src/release.h` |
| Plugin ABI and host services | `runtime/include/rpm64.h` |
| Manifest, asset conversion, spectrum analysis | `tools/pack.py` |
| Intended product behavior | `docs/PLAN.md` |
| Current controls and authoring workflow | `docs/USER_GUIDE.md` |
| Example release and theme | `examples/test-release/release.json` |

The artwork direction needs pipeline and runtime work that does not exist yet:

- Generate crop, thumbnail, scrim, and 320x240 background variants during pack.
- Emit a per-release and per-track palette into `release.h`.
- Add a full-bleed/crop blit path; the current `draw_sprite_fit` letterboxes and
  never crops.
- Add editor fields for focal point, back cover, and auto versus manual palette.
- Decide whether a second font size is worth the ROM and code cost for display
  typography.
- Keep only one full-screen background resident at a time within 4 MB RDRAM.

Useful build flags for capturing states (runtime `make`):

- `AUTOPLAY=1` boots directly into the player.
- `START_MODE=1` track list, `2` liner notes, `3` credits, `4` extras, `5`
  first app plugin.
- Resolution comes from `build.resolution` in `release.json`, which writes
  `runtime/generated/build.mk`; do not force `HIRES` independently.
- The app's **Build ROM** and **Run in Ares** path is the normal way to review
  the real output.

Design review should happen against Ares output or hardware, not against the
desktop editor's preview, which does not emulate the N64 renderer.

## 15. Open decisions

These need a product or design owner before the visual system is locked.

1. Is 12px the real safe margin on target CRTs, or should the system move to
   16px and accept a smaller content area?
2. Is 320x240 the default for every release, with 640x480 only for lyric-heavy
   releases, or should the editor recommend one?
3. Does the default ROM derive its palette from artwork, or keep manual theme
   colors? If derived, what is the contrast guard and the override?
4. Is full-bleed artwork the default on the menu and player, or an opt-in
   layout? How much does that depend on the cover crop?
5. Should the player use per-track artwork, the cover, or no image behind the
   visualizer? What is the fallback chain?
6. Should the editor author a back cover, and do credits and track list share
   it?
7. Should the player show the release description or a track subtitle?
8. Should pause be implemented on A, and does the design need a pause overlay?
9. Should the runtime expose visualizer parameters, or keep presets fixed?
10. Should bars become mirrored and wave become scrolling to match the original
    plan, or should the current looks be the new baseline?
11. Should one visualizer preset be art-staged by default, or remain optional?
12. What is the plugin visualizer contract: panel-only, or full-frame with a
    protected chrome zone?
13. How should credits handle more than eight entries?
14. Is Z preset cycling still wanted, and what feedback confirms the change?
15. Do app plugins get a shared UI kit, or is each plugin fully custom?
16. Should the menu include a volume/options screen, or stay five items?
17. Is a display type size worth adding, or does one text size carry the
    design?

## 16. Implemented art-led system

The runtime now uses the opaque-plate system from Section 7. This is the
current implementation, not a concept. Captures are in `docs/design/runtime/`.

Global frame:

- Top bar 0..19, 1px rule at 19, text baseline 16. Left text is the screen name
  in primary ink; right text is meta: artist on the menu, count on lists, page
  on notes, time on the player. Right text is engine-aligned to 304, not
  estimated.
- Live area 20..215.
- Bottom bar 216..239, 1px rule at 216, text baseline 234. Left slot is always
  `B BACK` when back exists; right slot is every other hint.
- Type remains one size: 16px at 320x240, 32px at 640x480. Text advance is
  measured at 10px per byte at 1x for right alignment. The shipped face is
  Fira Sans.
- Ink plates use the theme background. Paper pages use the theme foreground
  with background-colored text. List selection uses a paper bar with ink text.

Art treatment:

- Track list, credits, notes, and extras share one art band: 20..95, showing
  the same top-of-cover crop. Ink or paper content begins at 96.
- Menu is the poster: cover offset into the right pane with a 152px ink plate
  at left, so the ring stays whole.
- Player is the stage: full cover with a visualizer dock.
- The cover is drawn at the same scale and origin on every screen. Windows only
  clip it; no screen applies a different transform.

Screens:

- **Menu.** 152px ink plate at left. Top bar left `MAIN MENU`, right artist.
  Title at 16,44; track count at 16,62; rule at 76; five items from 94 by 20.
  Selected item is a paper bar 8..139 with ink text.
- **Track list.** Art band 20..95, then a full ink list 96..215 with the visible
  row block vertically centered. Five rows visible, pitch 20. Selected row is a
  paper bar 16..304 with ink text. Scrollbar at x300..303.
- **Player.** Top bar carries title and elapsed/total; the played segment of
  the top-bar rule is accent red with a 2px playhead. The cover occupies
  20..170. The visualizer dock is 171..215:
  - `bars` (default): 16 contiguous 20px columns, baseline 215, max height 40,
    a 4px noise floor so the dock reads full width, alternating palette colors
    left to right. The dock replaces the cover's printed bar row.
  - `wave`: symmetric envelope in the same dock.
  - `rings`: radial wedges inside the cover's printed ring, no dock.
  - `plugin`: plugin draws the frame; host bars overlay.
  START toggles a lyric plate in the dock; the visualizer is hidden while
  lyrics are shown. Volume appears transiently in the bottom bar.
- **Liner notes.** Art band 20..95. Full-width paper page 96..216 with ink
  text at x16..304. Title, wrapped body, and an ink `MORE` badge with paper
  text when the body overflows.
- **Credits.** Art band 20..95, then a centered ink list. Five rows visible,
  pitch 20. Scrollbar at x300..303 when needed.
- **Extras.** Art band 20..95, then a centered ink list. Four rows visible,
  pitch 20. Selected row is a paper bar 16..304. Scrollbar at x300..303 when
  needed.

Known remaining work:

- Add build-time scrims only if a future layout puts text directly on art.
- Verify frame rate on hardware; static screens currently redraw every frame.
- Decide whether the player dock should remain the only visualizer treatment
  for bars and wave.
