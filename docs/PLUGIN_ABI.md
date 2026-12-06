# Plugin ABI

64RPM extras are C DSO overlays. They are built from a release's `extras/`
sources and loaded from the ROM at runtime. They are not sandboxed: a plugin runs
with full control of the console, the same as the ROM itself. Only build and run
trusted plugin source.

## Contract

Header: `runtime/include/rpm64.h`.

```c
#define RPM64_ABI_VERSION 1
#define RPM64_ENTRY_NAME   "rpm64_entry"
#define RPM64_VISUAL_SYMBOL "rpm64_visual"
#define RPM64_ABI_SYMBOL   "rpm64_plugin_abi"

const uint32_t rpm64_plugin_abi = RPM64_ABI_VERSION;
```

**App plugins** export `rpm64_entry`. The host loads the DSO, verifies the ABI
symbol, and calls the entry point once. The plugin owns display and input until it
returns. Return 0 on a normal exit. B should return to the menu.

```c
int rpm64_entry(const rpm64_host_t *host);
```

**Visualizer plugins** export a descriptor. The player drives them once per frame:

```c
typedef struct {
    uint32_t abi_version;
    void *(*create)(const rpm64_host_t *host);
    void (*frame)(void *state, const rpm64_host_t *host,
                  const rpm64_visual_t *vis);
    void (*destroy)(void *state);
} rpm64_visual_desc_t;

const rpm64_visual_desc_t rpm64_visual = { ... };
```

`rpm64_visual_t` carries the 16 precomputed bands, level, low-band beat, track
position, `dt`, and the track palette. The host draws the title, progress,
lyrics, and volume after the plugin frame. Draw only the visualization and leave
the UI areas clear.

```c
typedef struct rpm64_host_s {
    uint32_t abi_version;
    uint32_t screen_w;
    uint32_t screen_h;
    uint8_t  font_id;
    uint8_t  reserved[3];
    uint32_t bg;
    uint32_t fg;
    uint32_t accent;       // 0xRRGGBBAA
    bool save_available;
    bool (*save_read)(void *dst, size_t len);
    bool (*save_write)(const void *src, size_t len);
} rpm64_host_t;
```

`save_read` and `save_write` provide one 64-byte blob shared by plugins. It lives
in the same 4K EEPROM filesystem as volume and the last track. Keep your save
struct at 64 bytes or less and version it with a magic value. If
`save_available` is false, keep scores for the session only.

`font_id` is the registered runtime font: 16px at 320x240 and 32px at 640x480.
Coordinates are real screen pixels. The demo scales a virtual 320x240 canvas by
`screen_w / 320.0f`.

## Manifest

```json
"extras": [
  {
    "id": "dodge",
    "title": "Dodge",
    "type": "app",
    "source": "extras/dodge.c",
    "icon": "art/dodge_icon.png",
    "assets": ["extras/dodge_assets"]
  },
  {
    "id": "orbit",
    "title": "Orbit",
    "type": "visual",
    "source": "extras/orbit.c"
  }
]
```

`id` must be filename-safe. `source` is copied into the generated build and
compiled as a DSO. `type` is `app` (shown in the EXTRAS menu) or `visual`
(selectable per track with `"visualizer": { "preset": "plugin", "plugin":
"<id>" }`). `icon` and `assets` are optional.

PNG and JPG icons or assets become sprites under `rom:/extras/<id>/`. Other files
are copied raw. A directory asset is copied recursively. For example,
`assets: ["extras/orbit_assets"]` makes `extras/orbit_assets/foo.png` available
as `rom:/extras/orbit/foo.sprite`. Plugins can open raw files with
`fopen("rom:/extras/<id>/data.bin", "rb")`.

## Build and run

The Extras page edits this list, copies `.c` files into `extras/`, and imports
icons and assets. The build compiles `extras/<id>.c` to
`filesystem/extras/<id>.dso` with `n64.mk`, links the main ELF through
`rpm64.externs` and `rpm64.msym`, and includes DSOs and converted assets in the
ROM filesystem.

Examples: `examples/test-release/extras/dodge.c` (an app plugin with a
save-backed high score) and `orbit.c` (a visualizer plugin).

## Rules

- App plugins return to the menu and leave no display state behind.
- Visual plugins draw only the visualization area. Do not clear or overwrite the
  host UI.
- Do not assume audio state. The host stops audio at the menu.
- Keep allocations bounded and free sprites and buffers before returning.
- A crashed plugin has no recovery path.
- ABI changes that break layout or meaning must bump `RPM64_ABI_VERSION`.
