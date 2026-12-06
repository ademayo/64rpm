// SPDX-License-Identifier: MIT
#ifndef RPM64_H
#define RPM64_H

#include <libdragon.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RPM64_ABI_VERSION 1
#define RPM64_ENTRY_NAME "rpm64_entry"
#define RPM64_VISUAL_SYMBOL "rpm64_visual"
#define RPM64_ABI_SYMBOL "rpm64_plugin_abi"

typedef struct rpm64_host_s {
    uint32_t abi_version;
    uint32_t screen_w;
    uint32_t screen_h;
    uint8_t font_id;
    uint8_t reserved[3];
    uint32_t bg;
    uint32_t fg;
    uint32_t accent;
    bool save_available;
    bool (*save_read)(void *dst, size_t len);
    bool (*save_write)(const void *src, size_t len);
} rpm64_host_t;

typedef int (*rpm64_entry_fn)(const rpm64_host_t *host);

/** Per-frame data for visualizer plugins. Valid only during frame(). */
typedef struct rpm64_visual_s {
    uint32_t screen_w;
    uint32_t screen_h;
    const uint8_t *bands;   // 16 values, 0..255
    int band_count;
    float level;            // 0..1
    float beat;             // 0..1, low-band accent
    double position;        // track seconds
    float dt;
    uint32_t color1;
    uint32_t color2;
} rpm64_visual_t;

typedef struct rpm64_visual_desc_s {
    uint32_t abi_version;
    void *(*create)(const rpm64_host_t *host);
    void (*frame)(void *state, const rpm64_host_t *host, const rpm64_visual_t *vis);
    void (*destroy)(void *state);
} rpm64_visual_desc_t;

/** Plugins must define this symbol and check host->abi_version. */
extern const uint32_t rpm64_plugin_abi;

#endif
