// SPDX-License-Identifier: MIT
// Dodge: M4 demo app plugin. Survive falling blocks; high score uses host save.
#include <libdragon.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <rpm64.h>

const uint32_t rpm64_plugin_abi = RPM64_ABI_VERSION;

#define SAVE_MAGIC 0x44444745u
#define NB 10

typedef struct {
    uint32_t magic;
    uint32_t best;
} plugin_save_t;

typedef struct {
    float x, y, vy;
    bool active;
    bool blue;
} block_t;

static const rpm64_host_t *H;
static float scale = 1.0f;
static block_t blocks[NB];
static float player_x;
static float spawn_timer;
static float elapsed;
static uint32_t best;
static bool playing;
static bool game_over;
static uint32_t last_ms;

#define PX(v) ((int)((v) * scale))

static color_t col(uint32_t c)
{
    return (color_t){c >> 24, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF};
}

static void rect(float x0, float y0, float x1, float y1, uint32_t c)
{
    rdpq_set_mode_fill(col(c));
    rdpq_fill_rectangle(PX(x0), PX(y0), PX(x1), PX(y1));
}

static void text(float x, float y, const char *s)
{
    rdpq_text_print(NULL, H->font_id, PX(x), PX(y), s);
}

static void start_game(void)
{
    playing = true;
    game_over = false;
    elapsed = 0;
    spawn_timer = 0.35f;
    player_x = 160;
    for (int i = 0; i < NB; i++)
        blocks[i].active = false;
}

static void finish_game(void)
{
    playing = false;
    game_over = true;
    int score = (int)(elapsed * 10.0f);
    if (score > (int)best) {
        best = score;
        plugin_save_t save = {SAVE_MAGIC, best};
        if (H->save_available) H->save_write(&save, sizeof save);
    }
}

static void update(float dt)
{
    elapsed += dt;
    if (elapsed > 300) elapsed = 300;

    if (dt > 0.05f) dt = 0.05f;
    joypad_buttons_t held = joypad_get_buttons_held(JOYPAD_PORT_1);
    float speed = 185.0f;
    if (held.d_left) player_x -= speed * dt;
    if (held.d_right) player_x += speed * dt;
    if (player_x < 16) player_x = 16;
    if (player_x > 304) player_x = 304;

    spawn_timer -= dt;
    if (spawn_timer <= 0) {
        spawn_timer = 0.52f - (elapsed < 20 ? elapsed * 0.008f : 0.16f);
        if (spawn_timer < 0.24f) spawn_timer = 0.24f;
        for (int i = 0; i < NB; i++) {
            if (!blocks[i].active) {
                blocks[i].active = true;
                blocks[i].x = 14 + rand() % 292;
                blocks[i].y = -14;
                blocks[i].vy = 58 + (elapsed < 40 ? elapsed * 1.1f : 44);
                blocks[i].blue = rand() & 1;
                break;
            }
        }
    }

    for (int i = 0; i < NB; i++) {
        if (!blocks[i].active) continue;
        blocks[i].y += blocks[i].vy * dt;
        if (blocks[i].y > 244) {
            blocks[i].active = false;
            continue;
        }
        if (blocks[i].y + 12 > 206 && blocks[i].y < 224 && fabsf(blocks[i].x - player_x) < 20) {
            finish_game();
            return;
        }
    }
}

static void draw(void)
{
    uint32_t blue = 0x0A84FFFF;
    uint32_t bg = H->bg;
    uint32_t fg = H->fg;
    uint32_t accent = H->accent;

    rect(0, 0, 320, 240, bg);

    text(10, 10, "DODGE");
    char line[64];
    snprintf(line, sizeof line, "%d", (int)(elapsed * 10.0f));
    text(280, 10, line);

    snprintf(line, sizeof line, "BEST %lu", (unsigned long)best);
    text(10, 30, line);

    if (playing && !game_over) {
        for (int i = 0; i < NB; i++) {
            if (!blocks[i].active) continue;
            rect(blocks[i].x - 6,
                 blocks[i].y,
                 blocks[i].x + 6,
                 blocks[i].y + 12,
                 blocks[i].blue ? blue : accent);
        }
        rect(player_x - 14, 210, player_x + 14, 220, fg);
        text(10, 226, "D-PAD MOVE   B EXIT");
    } else if (!game_over) {
        text(10, 96, "Dodge the falling blocks.");
        text(10, 118, "A START   B EXIT");
    } else {
        text(10, 92, "GAME OVER");
        snprintf(line, sizeof line, "SCORE %d", (int)(elapsed * 10.0f));
        text(10, 116, line);
        text(10, 138, "A RETRY   B EXIT");
    }
}

int rpm64_entry(const rpm64_host_t *host)
{
    if (!host || host->abi_version != RPM64_ABI_VERSION) return 1;
    H = host;
    scale = host->screen_w / 320.0f;
    if (scale <= 0) scale = 1.0f;

    memset(blocks, 0, sizeof blocks);
    best = 0;
    plugin_save_t save;
    if (host->save_available && host->save_read(&save, sizeof save) && save.magic == SAVE_MAGIC)
        best = save.best;

    playing = false;
    game_over = false;
    elapsed = 0;
    player_x = 160;
    srand(get_ticks());
    last_ms = get_ticks_ms();

    while (true) {
        joypad_poll();
        joypad_buttons_t pressed = joypad_get_buttons_pressed(JOYPAD_PORT_1);
        if (pressed.b) break;
        if (!playing && pressed.a) start_game();

        uint32_t now = get_ticks_ms();
        float dt = (now - last_ms) / 1000.0f;
        last_ms = now;
        if (dt <= 0) dt = 1.0f / 60.0f;
        if (playing) update(dt);

        surface_t *disp = display_get();
        rdpq_attach_clear(disp, NULL);
        draw();
        rdpq_detach_show();
    }
    return 0;
}
