// SPDX-License-Identifier: MIT
#ifndef RPM64_RELEASE_H
#define RPM64_RELEASE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *title;
    const char *body;
    const char *image; // rom:/noteNN.sprite, or NULL
} rpm64_note_t;

typedef struct {
    const char *title;
    const char *wav; // rom:/trackNN.wav64
    const char *vis; // rom:/vis/trackNN.vis
    const char *art; // rom:/trackNNart.sprite, or NULL
    float duration;  // seconds
    int lyric_count;
    const float *lyric_times; // seconds
    const char *const *lyric_lines;
    int visual; // 0=bars, 1=wave, 2=rings, 3=plugin
    uint32_t color1;
    uint32_t color2;
    const char *visual_dso; // rom:/extras/....dso, or NULL
} rpm64_track_t;

typedef struct {
    const char *id;
    const char *title;
    const char *dso;  // rom:/extras/....dso
    const char *type; // "app" or "visual"
    const char *icon; // rom:/extras/.../icon.sprite, or NULL
} rpm64_extra_t;

typedef struct {
    const char *title;
    const char *artist;
    const char *cover; // rom:/cover.sprite, or NULL
    const char *bg;    // rom:/bg.sprite, or NULL
    uint32_t bg_color; // 0xRRGGBBAA
    uint32_t fg;
    uint32_t accent;
    int track_count;
    const rpm64_track_t *tracks;
    int note_count;
    const rpm64_note_t *notes;
    int extra_count;
    const rpm64_extra_t *extras;
    int credit_count;
    const char *const *credits;
} rpm64_release_t;

extern const rpm64_release_t rpm64_release;

#endif
