// SPDX-License-Identifier: MIT
#include <libdragon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <rpm64.h>
#include "release.h"

#define CH_MUSIC 0
#define FONT_UI 1
#define VIS_FPS 30
#define SAVE_MAGIC 0x52503634u

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint8_t version;
    uint8_t volume;
    uint8_t last_track;
    uint8_t reserved;
} save_data_t;

static save_data_t save_data = {SAVE_MAGIC, 1, 80, 0, 0};
static bool save_ok;

static void save_write_data(void);
static void apply_volume(void);
static void visual_open(const char *path);
static void visual_close(void);
static void visual_frame(const rpm64_track_t *t, const uint8_t *bands, int n, double pos);

static const eepfs_entry_t save_entries[] = {
    {.path = "settings.dat", .size = sizeof(save_data_t), .checksum = true, .backup = true},
    {.path = "plugin.dat", .size = 64, .checksum = true, .backup = true},
};

#ifndef RPM64_AUTOPLAY
#define RPM64_AUTOPLAY 0
#endif

#ifndef RPM64_START_MODE
#define RPM64_START_MODE -1
#endif

#ifndef RPM64_HIRES
#define RPM64_HIRES 0
#endif

#define UIS (RPM64_HIRES ? 2 : 1)
#define S(v) ((v) * UIS)

typedef struct __attribute__((packed)) {
    char magic[8];
    uint16_t fps;
    uint16_t bands;
    uint32_t frames;
} vis_header_t;

enum { MODE_MENU, MODE_TRACKS, MODE_PLAYER, MODE_NOTES, MODE_EXTRAS, MODE_CREDITS };

static const rpm64_release_t *rel = &rpm64_release;
static rdpq_font_t *font;
static sprite_t *cover;
static sprite_t *bg;

static int mode = MODE_MENU;
static int menu_sel;
static int track_sel;
static int track_scroll;
static int credit_scroll;
static bool show_lyrics = true;
static int note_page;
static sprite_t *note_img;
static int extra_sel;
static int extra_scroll;
static const char *extra_error;
static void *visual_handle;
static const rpm64_visual_desc_t *visual_desc;
static void *visual_state;
static rpm64_host_t visual_host;
static double visual_last_pos;

static wav64_t wav;
static bool wav_open;
static int play_sel;
static int play_frames;
static int vol_timer;
static sprite_t *player_bg;

static uint8_t *vis;
static int vis_bands;
static int vis_frames;
static float vis_fps = VIS_FPS;
static int vis_err;

#define SCR_W 320
#define SCR_H 240
#define DOCK_Y S(171)
#define DOCK_BASE S(215)
#define DOCK_H S(44)

static color_t col(uint32_t c)
{
    return (color_t){c >> 24, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF};
}

static void rect(int x0, int y0, int x1, int y1, uint32_t c)
{
    rdpq_set_mode_fill(col(c));
    rdpq_fill_rectangle(x0, y0, x1, y1);
}

static void text(int x, int y, const char *s, uint32_t c)
{
    rdpq_font_style(font, 0, &(rdpq_fontstyle_t){.color = col(c)});
    rdpq_text_print(NULL, FONT_UI, x, y, s);
}

static void text_trim(int x, int y, int max, const char *s, uint32_t c)
{
    if (!s) return;
    if ((int)strlen(s) <= max) {
        text(x, y, s, c);
        return;
    }
    char buf[96];
    int n = max > 3 ? max - 3 : 0;
    snprintf(buf, sizeof buf, "%.*s...", n, s);
    text(x, y, buf, c);
}

static rdpq_textmetrics_t text_wrapped(int x, int y, int width, const char *s, uint32_t c)
{
    rdpq_font_style(font, 0, &(rdpq_fontstyle_t){.color = col(c)});
    return rdpq_text_print(&(rdpq_textparms_t){.width = width, .wrap = WRAP_WORD}, FONT_UI, x, y, s);
}

static uint32_t c_bg, c_fg, c_accent, c_line, c_muted;

static uint32_t mixc(uint32_t a, uint32_t b, float t)
{
    int ar = a >> 24, ag = (a >> 16) & 0xFF, ab = (a >> 8) & 0xFF;
    int br = b >> 24, bg = (b >> 16) & 0xFF, bb = (b >> 8) & 0xFF;
    int r = (int)(ar + (br - ar) * t);
    int g = (int)(ag + (bg - ag) * t);
    int bl = (int)(ab + (bb - ab) * t);
    return ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)bl << 8) | 0xFFu;
}

static void theme_init(void)
{
    c_bg = rel->bg_color;
    c_fg = rel->fg;
    c_accent = rel->accent;
    c_line = mixc(c_bg, c_fg, 0.22f);
    c_muted = mixc(c_bg, c_fg, 0.48f);
}

static void hline(int x0, int x1, int y, uint32_t c)
{
    rect(x0, y, x1, y + S(1), c);
}

static void text_right(int right, int y, const char *s, uint32_t c)
{
    rdpq_font_style(font, 0, &(rdpq_fontstyle_t){.color = col(c)});
    rdpq_text_print(
        &(rdpq_textparms_t){.width = right, .align = ALIGN_RIGHT, .wrap = WRAP_NONE}, FONT_UI, 0, y, s);
}

static void draw_topbar(const char *left, const char *right)
{
    rect(0, 0, S(SCR_W), S(20), c_bg);
    hline(0, S(SCR_W), S(19), c_line);
    text(S(16), S(16), left, c_fg);
    if (right && right[0]) text_right(S(304), S(16), right, c_muted);
}

static void draw_bottombar(const char *left, const char *right)
{
    rect(0, S(216), S(SCR_W), S(SCR_H), c_bg);
    hline(0, S(SCR_W), S(216), c_line);
    text(S(16), S(234), left, c_muted);
    if (right && right[0]) text_right(S(304), S(234), right, c_muted);
}

static void tri_draw(float x0, float y0, float x1, float y1, float x2, float y2)
{
    float v0[] = {x0, y0};
    float v1[] = {x1, y1};
    float v2[] = {x2, y2};
    rdpq_triangle(&TRIFMT_FILL, v0, v1, v2);
}

static void
quad_fill(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t c)
{
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
    rdpq_set_prim_color(col(c));
    tri_draw(x0, y0, x1, y1, x2, y2);
    tri_draw(x0, y0, x2, y2, x3, y3);
}

static void draw_sprite_full(int x, int y, int w, int h, sprite_t *s)
{
    if (!s) return;
    float sx = (float)w / s->width;
    float sy = (float)h / s->height;
    float sc = sx > sy ? sx : sy;
    float dw = s->width * sc;
    float dh = s->height * sc;
    rdpq_set_mode_copy(false);
    rdpq_sprite_blit(
        s, x + (w - dw) / 2, y + (h - dh) / 2, &(rdpq_blitparms_t){.scale_x = sc, .scale_y = sc});
}

static void player_close(void)
{
    if (wav_open) {
        mixer_ch_stop(CH_MUSIC);
        wav64_close(&wav);
        wav_open = false;
    }
    visual_close();
    free(vis);
    vis = NULL;
    vis_bands = vis_frames = 0;
    if (player_bg) {
        sprite_free(player_bg);
        player_bg = NULL;
    }
}

static void player_start(int idx)
{
    player_close();
    play_sel = idx;
    play_frames = 0;
    show_lyrics = false;

    const rpm64_track_t *t = &rel->tracks[idx];
    player_bg = t->art ? sprite_load(t->art) : NULL;
    wav64_open(&wav, t->wav);
    wav64_play(&wav, CH_MUSIC);
    wav_open = true;
    apply_volume();
    if (t->visual == 3) visual_open(t->visual_dso);

    save_data.last_track = (uint8_t)idx;
    save_write_data();

    FILE *f = fopen(t->vis, "rb");
    vis_err = f ? 0 : 1;
    if (f) {
        vis_header_t h;
        if (fread(&h, 1, sizeof h, f) == sizeof h && !memcmp(h.magic, "RPMVIS1", 8) && h.bands > 0 &&
            h.frames > 0) {
            size_t bytes = (size_t)h.frames * h.bands;
            vis = malloc(bytes);
            vis_err = vis ? 0 : 3;
            if (vis) {
                if (fread(vis, 1, bytes, f) == bytes) {
                    vis_bands = h.bands;
                    vis_frames = h.frames;
                    vis_fps = h.fps ? h.fps : VIS_FPS;
                } else {
                    vis_err = 4;
                    free(vis);
                    vis = NULL;
                }
            }
        } else {
            vis_err = 2;
        }
        fclose(f);
    }
}

static void format_time(char *buf, size_t len, double sec)
{
    int s = (int)(sec + 0.5);
    snprintf(buf, len, "%d:%02d", s / 60, s % 60);
}

static void save_write_data(void)
{
    if (!save_ok) return;
    save_data.magic = SAVE_MAGIC;
    save_data.version = 1;
    if (eepfs_write(save_entries[0].path, &save_data, sizeof save_data) == EEPFS_ESUCCESS) eeprom_wait_idle();
}

static uint8_t plugin_save_blob[64];

static bool plugin_save_read(void *dst, size_t len)
{
    if (!save_ok || len > sizeof plugin_save_blob) return false;
    if (eepfs_read(save_entries[1].path, plugin_save_blob, sizeof plugin_save_blob) != EEPFS_ESUCCESS)
        return false;
    memcpy(dst, plugin_save_blob, len);
    return true;
}

static bool plugin_save_write(const void *src, size_t len)
{
    if (!save_ok || len > sizeof plugin_save_blob) return false;
    memset(plugin_save_blob, 0, sizeof plugin_save_blob);
    memcpy(plugin_save_blob, src, len);
    if (eepfs_write(save_entries[1].path, plugin_save_blob, sizeof plugin_save_blob) != EEPFS_ESUCCESS)
        return false;
    eeprom_wait_idle();
    return true;
}

static void save_init_data(void)
{
    if (eeprom_present() == EEPROM_NONE) {
        debugf("save: no EEPROM\n");
        return;
    }
    if (eepfs_init(save_entries, 2) != EEPFS_ESUCCESS) {
        debugf("save: eepfs init failed\n");
        return;
    }
    if (!eepfs_verify_signature()) {
        debugf("save: wiping invalid filesystem\n");
        eepfs_wipe();
    }
    if (eepfs_read(save_entries[0].path, &save_data, sizeof save_data) != EEPFS_ESUCCESS ||
        save_data.magic != SAVE_MAGIC) {
        save_data = (save_data_t){SAVE_MAGIC, 1, 80, 0, 0};
        save_ok = true;
        save_write_data();
    } else {
        save_ok = true;
        if (save_data.volume > 100) save_data.volume = 80;
    }
    debugf("save: %s, volume %d, last track %d\n",
           save_ok ? "ok" : "none",
           save_data.volume,
           save_data.last_track);
}

static void apply_volume(void)
{
    if (!wav_open) return;
    float v = save_data.volume / 100.0f;
    mixer_ch_set_vol(CH_MUSIC, v, v);
}

static void draw_menu(void)
{
    rect(0, 0, S(SCR_W), S(SCR_H), c_bg);
    draw_sprite_full(S(76), 0, S(320), S(240), bg);

    char meta[32];
    if (strlen(rel->artist) > 13) snprintf(meta, sizeof meta, "%.10s...", rel->artist);
    else snprintf(meta, sizeof meta, "%.13s", rel->artist);
    draw_topbar("MAIN MENU", meta);

    rect(0, S(20), S(152), S(216), c_bg);
    rect(S(151), S(20), S(152), S(216), c_line);

    text_trim(S(16), S(44), 13, rel->title, c_fg);
    snprintf(meta, sizeof meta, "%d TRACK%s", rel->track_count, rel->track_count == 1 ? "" : "S");
    text(S(16), S(62), meta, c_muted);
    hline(S(16), S(136), S(76), c_line);

    static const char *items[] = {"PLAY", "TRACKS", "LINER NOTES", "EXTRAS", "CREDITS"};
    for (int i = 0; i < 5; i++) {
        int y = S(94 + i * 20);
        if (i == menu_sel) rect(S(8), y - S(5), S(139), y + S(14), c_fg);
        text(S(16), y + S(8), items[i], i == menu_sel ? c_bg : c_fg);
    }

    draw_bottombar("D-PAD SELECT", "A OPEN");
}

static void draw_tracks(void)
{
    rect(0, 0, S(SCR_W), S(SCR_H), c_bg);
    draw_sprite_full(0, 0, S(320), S(240), bg);

    char meta[32];
    snprintf(meta, sizeof meta, "%d TRACK%s", rel->track_count, rel->track_count == 1 ? "" : "S");
    draw_topbar("TRACKS", meta);

    const int visible = 5;
    int rows = rel->track_count < visible ? rel->track_count : visible;
    if (rows < 1) rows = 1;
    int first_y = 96 + (120 - rows * 20) / 2 + 13;
    rect(0, S(96), S(SCR_W), S(216), c_bg);
    rect(0, S(95), S(SCR_W), S(96), c_line);

    if (track_sel < track_scroll) track_scroll = track_sel;
    if (track_sel >= track_scroll + visible) track_scroll = track_sel - visible + 1;

    char line[80], tm[16];
    for (int i = 0; i < visible && track_scroll + i < rel->track_count; i++) {
        int idx = track_scroll + i;
        int y = S(first_y + i * 20);
        int selected = idx == track_sel;
        if (selected) rect(S(16), y - S(13), S(304), y + S(6), c_fg);

        snprintf(line, sizeof line, "%02d", idx + 1);
        text(S(24), y, line, selected ? c_bg : c_muted);
        text_trim(S(56), y, 19, rel->tracks[idx].title, selected ? c_bg : c_fg);
        format_time(tm, sizeof tm, rel->tracks[idx].duration);
        text_right(S(296), y, tm, selected ? c_bg : c_muted);
    }

    if (rel->track_count > visible) {
        int th = S(104);
        int kh = th * visible / rel->track_count;
        if (kh < S(16)) kh = S(16);
        int ky = S(100) + (th - kh) * track_scroll / (rel->track_count - visible);
        rect(S(300), S(100), S(303), S(204), c_line);
        rect(S(300), ky, S(303), ky + kh, c_fg);
    }

    draw_bottombar("B BACK", "A PLAY");
}

static void draw_credits(void)
{
    rect(0, 0, S(SCR_W), S(SCR_H), c_bg);
    draw_sprite_full(0, 0, S(320), S(240), bg);

    char meta[32];
    snprintf(meta, sizeof meta, "%d CREDIT%s", rel->credit_count, rel->credit_count == 1 ? "" : "S");
    draw_topbar("CREDITS", meta);

    const int visible = 5;
    int rows = rel->credit_count < visible ? rel->credit_count : visible;
    if (rows < 1) rows = 1;
    int first_y = 96 + (120 - rows * 20) / 2 + 13;
    rect(0, S(96), S(SCR_W), S(216), c_bg);
    rect(0, S(95), S(SCR_W), S(96), c_line);

    if (credit_scroll > rel->credit_count - visible) credit_scroll = rel->credit_count - visible;
    if (credit_scroll < 0) credit_scroll = 0;

    char role[64];
    for (int i = 0; i < visible && credit_scroll + i < rel->credit_count; i++) {
        int y = S(first_y + i * 20);
        const char *s = rel->credits[credit_scroll + i];
        const char *sep = strstr(s, ": ");
        if (!sep) {
            text(S(16), y, s, c_fg);
            continue;
        }
        int n = (int)(sep - s);
        if (n > 12) n = 12;
        snprintf(role, sizeof role, "%.*s", n, s);
        text_trim(S(16), y, 12, role, c_muted);
        text(S(144), y, sep + 2, c_fg);
    }
    if (rel->credit_count <= 0) text(S(16), S(120), "NO CREDITS", c_muted);

    if (rel->credit_count > visible) {
        int th = S(104);
        int kh = th * visible / rel->credit_count;
        if (kh < S(16)) kh = S(16);
        int ky = S(100) + (th - kh) * credit_scroll / (rel->credit_count - visible);
        rect(S(300), S(100), S(303), S(204), c_line);
        rect(S(300), ky, S(303), ky + kh, c_fg);
        draw_bottombar("B BACK", "D-PAD SCROLL");
    } else {
        draw_bottombar("B BACK", NULL);
    }
}

static void notes_close_image(void)
{
    if (note_img) {
        sprite_free(note_img);
        note_img = NULL;
    }
}

static void notes_open_page(int page)
{
    if (rel->note_count <= 0) return;
    if (page < 0) page = 0;
    if (page >= rel->note_count) page = rel->note_count - 1;
    note_page = page;
    notes_close_image();
    const rpm64_note_t *n = &rel->notes[note_page];
    if (n->image) note_img = sprite_load(n->image);
}

static void notes_enter(void)
{
    note_page = 0;
    notes_open_page(0);
    mode = MODE_NOTES;
    show_lyrics = true;
}

static void notes_leave(void)
{
    notes_close_image();
    mode = MODE_MENU;
}

static void draw_notes(void)
{
    rect(0, 0, S(SCR_W), S(SCR_H), c_bg);
    draw_sprite_full(0, 0, S(SCR_W), S(SCR_H), note_img ? note_img : bg);

    draw_topbar("LINER NOTES", "64RPM");

    rect(0, S(96), S(SCR_W), S(216), c_fg);
    rect(0, S(95), S(SCR_W), S(96), c_line);

    char meta[64];
    if (rel->note_count <= 0) {
        text(S(16), S(116), "NO LINER NOTES", c_bg);
        text(S(16), S(136), "Add pages in the editor.", c_bg);
        draw_bottombar("B BACK", NULL);
        return;
    }

    snprintf(meta, sizeof meta, "%d/%d", note_page + 1, rel->note_count);
    draw_topbar("LINER NOTES", meta);

    const rpm64_note_t *n = &rel->notes[note_page];
    int body_y = S(116);
    if (n->title && n->title[0]) {
        text_trim(S(16), S(114), 28, n->title, c_bg);
        body_y = S(136);
    }

    rdpq_textmetrics_t m = {0};
    rdpq_set_scissor(S(16), S(100), S(304), S(208));
    if (n->body && n->body[0]) {
        m = text_wrapped(S(16), body_y, S(288), n->body, c_bg);
    } else {
        text(S(16), body_y, "This page is empty.", c_bg);
    }
    rdpq_set_scissor(0, 0, S(SCR_W), S(SCR_H));
    if (m.advance_y > S(208) - body_y) {
        rect(S(264), S(196), S(304), S(212), c_bg);
        text_right(S(304), S(208), "MORE", c_fg);
    }

    draw_bottombar("B BACK", "L/R PAGE");
}

static int app_extra_count(void)
{
    int n = 0;
    for (int i = 0; i < rel->extra_count; i++)
        if (rel->extras[i].type && !strcmp(rel->extras[i].type, "app")) n++;
    return n;
}

static const rpm64_extra_t *app_extra(int index)
{
    for (int i = 0; i < rel->extra_count; i++) {
        if (rel->extras[i].type && !strcmp(rel->extras[i].type, "app")) {
            if (index-- == 0) return &rel->extras[i];
        }
    }
    return NULL;
}

static void extra_run(int index)
{
    const rpm64_extra_t *extra = app_extra(index);
    if (!extra) return;
    extra_error = NULL;
    void *handle = dlopen(extra->dso, RTLD_LOCAL);
    if (!handle) {
        extra_error = "Could not load plugin.";
        return;
    }
    const uint32_t *abi = (const uint32_t *)dlsym(handle, RPM64_ABI_SYMBOL);
    rpm64_entry_fn entry = (rpm64_entry_fn)dlsym(handle, RPM64_ENTRY_NAME);
    if (!abi || *abi != RPM64_ABI_VERSION || !entry) {
        extra_error = "Plugin ABI mismatch.";
        dlclose(handle);
        return;
    }

    rpm64_host_t host = {
        .abi_version = RPM64_ABI_VERSION,
        .screen_w = S(320),
        .screen_h = S(240),
        .font_id = FONT_UI,
        .bg = rel->bg_color,
        .fg = rel->fg,
        .accent = rel->accent,
        .save_available = save_ok,
        .save_read = plugin_save_read,
        .save_write = plugin_save_write,
    };
    int rc = entry(&host);
    dlclose(handle);
    if (rc != 0) extra_error = "Plugin exited with an error.";
    mode = MODE_EXTRAS;
}

static void visual_close(void)
{
    if (visual_state && visual_desc && visual_desc->destroy) visual_desc->destroy(visual_state);
    visual_state = NULL;
    visual_desc = NULL;
    if (visual_handle) dlclose(visual_handle);
    visual_handle = NULL;
}

static void visual_open(const char *path)
{
    visual_close();
    if (!path) return;
    visual_handle = dlopen(path, RTLD_LOCAL);
    if (!visual_handle) return;
    const uint32_t *abi = (const uint32_t *)dlsym(visual_handle, RPM64_ABI_SYMBOL);
    visual_desc = (const rpm64_visual_desc_t *)dlsym(visual_handle, RPM64_VISUAL_SYMBOL);
    if (!abi || *abi != RPM64_ABI_VERSION || !visual_desc || visual_desc->abi_version != RPM64_ABI_VERSION ||
        !visual_desc->frame) {
        visual_close();
        return;
    }
    visual_host = (rpm64_host_t){
        .abi_version = RPM64_ABI_VERSION,
        .screen_w = S(320),
        .screen_h = S(240),
        .font_id = FONT_UI,
        .bg = rel->bg_color,
        .fg = rel->fg,
        .accent = rel->accent,
        .save_available = save_ok,
        .save_read = plugin_save_read,
        .save_write = plugin_save_write,
    };
    if (visual_desc->create) visual_state = visual_desc->create(&visual_host);
    visual_last_pos = 0;
}

static void visual_frame(const rpm64_track_t *t, const uint8_t *bands, int n, double pos)
{
    if (!visual_state || !visual_desc) return;
    float dt = (float)(pos - visual_last_pos);
    visual_last_pos = pos;
    if (dt <= 0 || dt > 0.2f) dt = 1.0f / 60.0f;
    int sum = 0;
    for (int i = 0; i < n; i++)
        sum += bands ? bands[i] : 0;
    rpm64_visual_t v = {
        .screen_w = S(320),
        .screen_h = S(240),
        .bands = bands,
        .band_count = n,
        .level = n ? (sum / (float)n) / 255.0f : 0,
        .beat = (bands && n) ? bands[0] / 255.0f : 0,
        .position = pos,
        .dt = dt,
        .color1 = t->color1,
        .color2 = t->color2,
    };
    visual_desc->frame(visual_state, &visual_host, &v);
}

static void extras_leave(void)
{
    mode = MODE_MENU;
}

static void extras_enter(void)
{
    extras_leave();
    extra_sel = 0;
    extra_scroll = 0;
    mode = MODE_EXTRAS;
}

static void draw_extras(void)
{
    rect(0, 0, S(SCR_W), S(SCR_H), c_bg);
    draw_sprite_full(0, 0, S(320), S(240), bg);

    const int total = app_extra_count();
    char meta[32];
    snprintf(meta, sizeof meta, "%d APP%s", total, total == 1 ? "" : "S");
    draw_topbar("EXTRAS", meta);

    const int visible = 4;
    int rows = total < visible ? total : visible;
    if (rows < 1) rows = 1;
    int first_y = 96 + (120 - rows * 20) / 2 + 13;
    rect(0, S(96), S(SCR_W), S(216), c_bg);
    rect(0, S(95), S(SCR_W), S(96), c_line);

    if (total <= 0) {
        text(S(16), S(116), "NO APP EXTRAS", c_muted);
        draw_bottombar("B BACK", NULL);
        return;
    }

    if (extra_sel < extra_scroll) extra_scroll = extra_sel;
    if (extra_sel >= extra_scroll + visible) extra_scroll = extra_sel - visible + 1;

    char line[64];
    for (int i = 0; i < visible && extra_scroll + i < total; i++) {
        int idx = extra_scroll + i;
        const rpm64_extra_t *extra = app_extra(idx);
        int y = S(first_y + i * 20);
        int selected = idx == extra_sel;

        if (selected) rect(S(16), y - S(13), S(304), y + S(6), c_fg);
        snprintf(line, sizeof line, "%.24s", extra->title);
        text(S(24), y, line, selected ? c_bg : c_fg);
    }

    if (total > visible) {
        int th = S(104);
        int kh = th * visible / total;
        if (kh < S(16)) kh = S(16);
        int ky = S(100) + (th - kh) * extra_scroll / (total - visible);
        rect(S(300), S(100), S(303), S(204), c_line);
        rect(S(300), ky, S(303), ky + kh, c_fg);
    }

    if (extra_error) {
        draw_bottombar("B BACK", "PLUGIN ERROR");
    } else {
        draw_bottombar("B BACK", "A RUN");
    }
}

static void draw_visualizer(const rpm64_track_t *t, const uint8_t *bands, int n)
{
    if (n <= 0) n = 16;
    uint32_t c1 = t->color1 ? t->color1 : c_accent;
    uint32_t c2 = t->color2 ? t->color2 : c_accent;

    if (t->visual == 2) {
        const float cx = S(160), cy = S(94);
        const float r0 = S(42);
        const float maxlen = S(21);
        const float seg = 6.2831853f / n;
        for (int i = 0; i < n; i++) {
            float a = i * seg - 1.5707963f;
            float h = seg * 0.30f;
            int v = bands ? bands[i] : 0;
            float r1 = r0 + S(2) + v * maxlen / 255.0f;
            float ca0 = cosf(a - h), sa0 = sinf(a - h);
            float ca1 = cosf(a + h), sa1 = sinf(a + h);
            uint32_t c = mixc(c1, c2, n > 1 ? (float)i / (n - 1) : 0);
            quad_fill(cx + ca0 * r0,
                      cy + sa0 * r0,
                      cx + ca1 * r0,
                      cy + sa1 * r0,
                      cx + ca1 * r1,
                      cy + sa1 * r1,
                      cx + ca0 * r1,
                      cy + sa0 * r1,
                      c);
        }
        return;
    }

    if (t->visual == 1) {
        const float cy = DOCK_Y + DOCK_H / 2;
        const float maxh = S(19);
        const float step = (float)S(320) / (n > 1 ? n - 1 : 1);
        for (int i = 0; i < n - 1; i++) {
            float h0 = (bands ? bands[i] : 0) * maxh / 255.0f;
            float h1 = (bands ? bands[i + 1] : 0) * maxh / 255.0f;
            float x0 = i * step, x1 = (i + 1) * step;
            uint32_t c = mixc(c1, c2, n > 2 ? (float)i / (n - 2) : 0);
            quad_fill(x0, cy - h0, x1, cy - h1, x1, cy + h1, x0, cy + h0, c);
        }
        hline(0, S(320), (int)cy, c_line);
        return;
    }

    const int bw = S(SCR_W) / n;
    const int maxh = S(40);
    hline(0, S(SCR_W), DOCK_BASE, c_line);
    for (int i = 0; i < n; i++) {
        int v = bands ? bands[i] : 0;
        int h = v * maxh / 255;
        if (h < S(4)) h = S(4);
        int x = i * bw;
        rect(x, DOCK_BASE - h, x + bw, DOCK_BASE, (i & 1) ? c1 : c2);
    }
}

static void draw_player(double pos)
{
    const rpm64_track_t *t = &rel->tracks[play_sel];

    char line[96], tm[16], total[16], meta[40];
    int n = vis_bands ? vis_bands : 16;
    int frame = (int)(pos * vis_fps);
    if (frame >= vis_frames) frame = vis_frames - 1;
    const uint8_t *bands = vis && frame >= 0 ? vis + (size_t)frame * vis_bands : NULL;

    rect(0, 0, S(SCR_W), S(SCR_H), c_bg);
    draw_sprite_full(0, 0, S(SCR_W), S(SCR_H), player_bg ? player_bg : bg);

    if (!show_lyrics) {
        if (t->visual == 3) {
            if (visual_state) visual_frame(t, bands, n, pos);
            else draw_visualizer(t, bands, n);
        } else {
            if (t->visual == 0 || t->visual == 1) {
                rect(0, DOCK_Y, S(SCR_W), DOCK_BASE, c_bg);
                rect(0, DOCK_Y, S(SCR_W), DOCK_Y + S(1), c_line);
            }
            draw_visualizer(t, bands, n);
        }
    } else {
        rect(0, DOCK_Y, S(SCR_W), DOCK_BASE, c_bg);
        rect(0, DOCK_Y, S(SCR_W), DOCK_Y + S(1), c_line);
    }

    if (strlen(t->title) > 17) snprintf(line, sizeof line, "%.14s...", t->title);
    else snprintf(line, sizeof line, "%.17s", t->title);
    /* text_trim cannot be used here because the top bar owns the color. */
    double dur = t->duration > 0 ? t->duration : 1;
    format_time(tm, sizeof tm, pos);
    format_time(total, sizeof total, dur);
    snprintf(meta, sizeof meta, "%s / %s", tm, total);
    draw_topbar(line, meta);

    int pw = (int)(S(320) * pos / dur);
    if (pw < 0) pw = 0;
    if (pw > S(320)) pw = S(320);
    rect(0, S(19), pw, S(20), c_accent);
    if (pw > 0) rect(pw - S(1), S(18), pw + S(1), S(21), c_fg);

    if (show_lyrics) {
        if (t->lyric_count > 0) {
            int cur = -1;
            for (int i = 0; i < t->lyric_count; i++)
                if (t->lyric_times[i] <= pos) cur = i;
            if (cur >= 0) {
                text_wrapped(S(16), S(190), S(288), t->lyric_lines[cur], c_fg);
                if (cur + 1 < t->lyric_count)
                    text_wrapped(S(16), S(210), S(288), t->lyric_lines[cur + 1], c_muted);
            }
        } else {
            text(S(16), S(190), "NO LYRICS FOR THIS TRACK", c_muted);
        }
    }

    if (vol_timer > 0) {
        snprintf(meta, sizeof meta, "VOL %d", save_data.volume);
        draw_bottombar("B BACK   L/R TRACK", meta);
    } else {
        draw_bottombar("B BACK   L/R TRACK", show_lyrics ? "START VIZ" : "START LYRICS");
    }
}

static void handle_input(joypad_buttons_t b, double pos)
{
    switch (mode) {
    case MODE_MENU:
        if (b.d_up) menu_sel = (menu_sel + 4) % 5;
        if (b.d_down) menu_sel = (menu_sel + 1) % 5;
        if (b.a) {
            if (menu_sel == 0) {
                player_start(track_sel);
                mode = MODE_PLAYER;
            } else if (menu_sel == 1) {
                track_sel = save_data.last_track;
                if (track_sel >= rel->track_count) track_sel = 0;
                mode = MODE_TRACKS;
            } else if (menu_sel == 2) {
                notes_enter();
            } else if (menu_sel == 3) {
                extras_enter();
            } else {
                credit_scroll = 0;
                mode = MODE_CREDITS;
            }
        }
        break;

    case MODE_TRACKS:
        if (b.d_up && track_sel > 0) track_sel--;
        if (b.d_down && track_sel + 1 < rel->track_count) track_sel++;
        if (b.a) {
            player_start(track_sel);
            mode = MODE_PLAYER;
        }
        if (b.b) mode = MODE_MENU;
        break;

    case MODE_PLAYER:
        if (b.b) {
            player_close();
            mode = MODE_TRACKS;
        }
        if (b.l && play_sel > 0) player_start(play_sel - 1);
        if (b.r && play_sel + 1 < rel->track_count) player_start(play_sel + 1);
        if (b.start) show_lyrics = !show_lyrics;
        if (b.c_up && save_data.volume < 100) {
            save_data.volume += 5;
            if (save_data.volume > 100) save_data.volume = 100;
            apply_volume();
            save_write_data();
            vol_timer = 90;
        }
        if (b.c_down && save_data.volume > 0) {
            save_data.volume = save_data.volume >= 5 ? save_data.volume - 5 : 0;
            apply_volume();
            save_write_data();
            vol_timer = 90;
        }
        (void)pos;
        break;

    case MODE_CREDITS:
        if (b.d_up && credit_scroll > 0) credit_scroll--;
        if (b.d_down && credit_scroll + 5 < rel->credit_count) credit_scroll++;
        if (b.b) mode = MODE_MENU;
        break;

    case MODE_NOTES:
        if (b.b) {
            notes_leave();
        } else if (b.l && rel->note_count > 0) {
            notes_open_page(note_page - 1);
        } else if (b.r && rel->note_count > 0) {
            notes_open_page(note_page + 1);
        }
        break;

    case MODE_EXTRAS:
        if (b.b) {
            extras_leave();
        } else if (b.d_up && extra_sel > 0) {
            extra_sel--;
        } else if (b.d_down && extra_sel + 1 < app_extra_count()) {
            extra_sel++;
        } else if (b.a && app_extra_count() > 0) {
            extra_run(extra_sel);
        }
        break;
    }
}

int main(void)
{
    debug_init_emulog();
    debug_init_usblog();

    dfs_init(DFS_DEFAULT_LOCATION);
    joypad_init();
#if RPM64_HIRES
    display_init(RESOLUTION_640x480, DEPTH_16_BPP, 2, GAMMA_NONE, FILTERS_RESAMPLE);
#else
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_RESAMPLE);
#endif
    rdpq_init();

    audio_init(48000, 4);
    mixer_init(16);
    wav64_init_compression(3);
    save_init_data();
    if (save_data.last_track < rel->track_count) track_sel = save_data.last_track;

    font = rdpq_font_load("rom:/font.font64");
    if (!font) font = rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_VAR);
    rdpq_text_register_font(FONT_UI, font);

    cover = rel->cover ? sprite_load(rel->cover) : NULL;
    bg = rel->bg ? sprite_load(rel->bg) : NULL;
    theme_init();

    if (RPM64_AUTOPLAY) {
        player_start(0);
        mode = MODE_PLAYER;
    } else if (RPM64_START_MODE == 1) {
        mode = MODE_TRACKS;
    } else if (RPM64_START_MODE == 2) {
        notes_enter();
    } else if (RPM64_START_MODE == 3) {
        mode = MODE_CREDITS;
    } else if (RPM64_START_MODE == 4) {
        extras_enter();
    } else if (RPM64_START_MODE == 5) {
        extra_run(0);
    }

    while (1) {
        joypad_poll();
        joypad_buttons_t pressed = joypad_get_buttons_pressed(JOYPAD_PORT_1);

        double pos = 0;
        if (wav_open) {
            pos = mixer_ch_get_pos(CH_MUSIC) / wav.wave.frequency;
            if (++play_frames > 30 && !mixer_ch_playing(CH_MUSIC)) {
                if (play_sel + 1 < rel->track_count) {
                    player_start(play_sel + 1);
                    pos = 0;
                } else {
                    player_close();
                    mode = MODE_TRACKS;
                }
            }
        }

        if (vol_timer > 0) vol_timer--;
        handle_input(pressed, pos);

        surface_t *disp = display_get();
        rdpq_attach_clear(disp, NULL);

        switch (mode) {
        case MODE_MENU: draw_menu(); break;
        case MODE_TRACKS: draw_tracks(); break;
        case MODE_PLAYER: draw_player(pos); break;
        case MODE_NOTES: draw_notes(); break;
        case MODE_EXTRAS: draw_extras(); break;
        case MODE_CREDITS: draw_credits(); break;
        }

        rdpq_detach_show();
        mixer_try_play();
    }
}
