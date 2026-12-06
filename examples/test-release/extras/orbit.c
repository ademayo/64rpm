// SPDX-License-Identifier: MIT
// Orbit: M4 demo visualizer plugin. Draws band-driven dots around the player.
#include <libdragon.h>
#include <math.h>
#include <stdlib.h>

#include <rpm64.h>

const uint32_t rpm64_plugin_abi = RPM64_ABI_VERSION;

typedef struct {
    float angle;
} orbit_state_t;

static color_t col(uint32_t c)
{
    return (color_t){c >> 24, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF};
}

static void *orbit_create(const rpm64_host_t *host)
{
    (void)host;
    orbit_state_t *s = calloc(1, sizeof *s);
    return s;
}

static void orbit_frame(void *state, const rpm64_host_t *host, const rpm64_visual_t *vis)
{
    (void)host;
    orbit_state_t *s = state;
    if (!s || !vis) return;
    float scale = vis->screen_w / 320.0f;
    float cx = 160.0f * scale;
    float cy = 104.0f * scale;
    s->angle += vis->dt * (0.5f + vis->level * 2.2f);

    for (int ring = 0; ring < 3; ring++) {
        float radius = (34.0f + ring * 18.0f + vis->level * 34.0f) * scale;
        int count = 14 + ring * 4;
        for (int i = 0; i < count; i++) {
            float a = s->angle * (1.0f + ring * 0.22f) + (float)i / count * 6.2831853f;
            float dot = vis->bands ? vis->bands[(i * 3 + ring) % vis->band_count] / 255.0f : 0.0f;
            int size = (int)((2.0f + dot * 5.0f) * scale);
            if (size < 1) size = 1;
            int x = (int)(cx + cosf(a) * radius);
            int y = (int)(cy + sinf(a) * radius * 0.62f);
            rdpq_set_mode_fill(col((i + ring) & 1 ? vis->color2 : vis->color1));
            rdpq_fill_rectangle(x - size / 2, y - size / 2, x + size / 2, y + size / 2);
        }
    }
}

static void orbit_destroy(void *state)
{
    free(state);
}

const rpm64_visual_desc_t rpm64_visual = {
    .abi_version = RPM64_ABI_VERSION,
    .create = orbit_create,
    .frame = orbit_frame,
    .destroy = orbit_destroy,
};
