// Runs one of the 320 x 240 indexed-colour game engines as a B6 native app.
// Include after the engine. The engine's API is reached through B6B6G(name),
// for example `#define B6G(x) bf_##x`, and its rectangle type through G_RECT.
//
// Optional settings, defined before including:
//   G_TOP      without full screen: first engine row shown in the 220-row
//              app area (default 0)
//   G_SQUASH   without full screen: show all 240 rows by leaving out every
//              12th one instead
// Games ask for the full 320 x 240 screen first (B6_FULL_SCREEN) and use
// G_TOP or G_SQUASH only on players that refuse it.
//   G_COLORS   palette entries, a power of two (default 32)
//   G_MS       milliseconds per game update (default 33, about 30 fps)
//   G_SFX      per-cue notes, { {hz, ms, hz, ms, hz, ms}, ... } indexed by cue
//              (tools/sfx.py writes one from the engine's sound names)
//   G_DATA_SIZE  bytes in the game's data.bin (constants kept outside the code
//              slot). The game defines `static void b6_data(const unsigned char *)`,
//              called after b6_bind and before init; the bytes are 64-byte
//              aligned, read only and stay put until the app closes
//   G_MUSIC    cues 1000 + midi are melody notes, played between other cues;
//              higher ones (bass, drums) are dropped, as the buzzer has one voice
//   G_PLAY_TO_GAME  send Play/Pause to the game even while music plays
#pragma once
#include "b6_app.h"

#ifndef G_TOP
#define G_TOP 0
#endif
#ifndef G_MS
#define G_MS 33
#endif
#ifndef G_COLORS
#define G_COLORS 32
#endif
#ifndef G_RECTS
#define G_RECTS 48
#endif

enum { G_W = 320, G_H = 220, G_STRIP = 1920, G_SAVE_GAP = 4000, G_NOTES = 3 };

typedef struct {
    int open, failed, unsaved;
    int full, rows;                 // full screen granted; app rows to fill (240 or 220)
    uint32_t due, last, saved_at;
    uint32_t down, latched;         // engine button bits: 1 centre, 2 back, 4 forward, 8 play
    const uint16_t *tune;           // notes still to play, as hz/ms pairs
    int notes, rank;
    uint32_t note_end;
    uint16_t *strip;
    G_RECT *rects;
} b6g_state;
static b6g_state b6g;

unsigned b6_bind(unsigned char *memory);  // written by tools/port.py

#ifndef G_SFX
#define G_SFX { { 0 }, { 880, 30 } }
#endif
static const uint16_t b6g_sfx[][G_NOTES * 2] = G_SFX;

// A cue replaces the tune that is playing unless that one has more notes.
static void b6g_cue(const b6_event_t *e, int cue)
{
    if (cue <= 0) return;
#ifdef G_MUSIC
    if (cue >= 1000) {
        static const uint16_t g_top[12] = { 8372, 8870, 9397, 9956, 10548, 11175, 11840, 12544, 13290, 14080, 14917, 15804 };
        int g_midi = cue - 1000;
        if (g_midi < 44 || g_midi > 107 || b6g.notes || (int32_t)(e->ms - b6g.note_end) < 0) return;
        e->service(B6_PLAY_TONE, B6_NOTE(g_top[g_midi % 12] >> (10 - g_midi / 12), 110));
        return;
    }
#endif
    const uint16_t *t = b6g_sfx[(unsigned)cue < sizeof b6g_sfx / sizeof *b6g_sfx ? cue : 1];
    int n = 0;
    while (n < G_NOTES && t[n * 2]) n++;
    if (!n || (b6g.notes && n < b6g.rank)) return;
    b6g.tune = t;
    b6g.notes = b6g.rank = n;
    b6g.note_end = e->ms;
}

static void b6g_music(const b6_event_t *e)
{
    if (!b6g.notes || (int32_t)(e->ms - b6g.note_end) < 0) return;
    e->service(B6_PLAY_TONE, B6_NOTE(b6g.tune[0], b6g.tune[1]));
    b6g.note_end = e->ms + b6g.tune[1];
    b6g.tune += 2;
    b6g.notes--;
}

// Play/Pause is the game's Play button unless music is playing (games stop
// it by default), in which case it pauses the music as elsewhere on B6.
static int b6g_music_owns_play(const b6_event_t *e)
{
#ifdef G_PLAY_TO_GAME
    (void)e;
    return 0;
#else
    return e->service(B6_IS_PLAYING, 0) > 0;
#endif
}

static uint32_t b6g_bits(const b6_event_t *e, uint32_t held)
{
    uint32_t g_bits = (held & B6_CENTER ? 1u : 0) | (held & B6_PREVIOUS ? 2u : 0) | (held & B6_NEXT ? 4u : 0);
    if ((held & B6_PLAY) && !b6g_music_owns_play(e)) g_bits |= 8;
    return g_bits;
}
static void b6g_save(const b6_event_t *e, int now)
{
    if (B6G(save_dirty)()) b6g.unsaved = 1;
    if (!b6g.unsaved || (!now && e->ms - b6g.saved_at < G_SAVE_GAP)) return;
    if (e->save("save", B6G(save_data)(), B6G(save_size)()) >= 0) b6g.unsaved = 0;
    b6g.saved_at = e->ms;
}

// Engine row shown on app row `o`, and the first app row showing engine row `s`.
static int b6g_src_row(int o)
{
    if (b6g.full) return o;
#ifdef G_SQUASH
    return o + o / 11;
#else
    return o + G_TOP;
#endif
}

static int b6g_out_row(int s)
{
    if (b6g.full) return s;
#ifdef G_SQUASH
    return s - s / 12;
#else
    s -= G_TOP;
    return s < 0 ? 0 : s > b6g.rows ? b6g.rows : s;
#endif
}

// Send the changed parts of the frame, cut or squashed to the visible rows.
static void b6g_paint(const b6_event_t *e)
{
    int n = B6G(dirty_rects)(b6g.rects, G_RECTS);
    const uint8_t *g_fb = B6G(framebuffer)();
    const uint16_t *g_pal = B6G(palette565)();
    int g_last = -1;
    for (int i = 0; i < n; ++i)
        if (b6g.rects[i].w && b6g_out_row(b6g.rects[i].y) < b6g_out_row(b6g.rects[i].y + b6g.rects[i].h)) g_last = i;
    for (int i = 0; i <= g_last; ++i) {
        int x = b6g.rects[i].x, w = b6g.rects[i].w;
        int y = b6g_out_row(b6g.rects[i].y), g_end = b6g_out_row(b6g.rects[i].y + b6g.rects[i].h);
        if (x + w > G_W) w = G_W - x;
        int g_rows = G_STRIP / w;
        while (y < g_end) {
            int h = g_end - y < g_rows ? g_end - y : g_rows;
            uint16_t *g_out = b6g.strip;
            for (int r = 0; r < h; ++r) {
                const uint8_t *g_in = g_fb + b6g_src_row(y + r) * G_W + x;
                for (int c = 0; c < w; ++c) *g_out++ = g_pal[g_in[c] & (G_COLORS - 1)];
            }
            e->draw(x, y, w, h, b6g.strip, i == g_last && y + h >= g_end);
            y += h;
        }
    }
}

#ifdef G_PERF
// Debug: average milliseconds between updates over the last 32, top left.
static void b6g_perf(const b6_event_t *e)
{
    static const uint16_t digit[10] = { 0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF };
    static uint32_t first, count, shown;
    if (!count) first = e->ms;
    if (++count == 33) { shown = (e->ms - first) / 32; count = 0; }
    uint16_t *g_px = b6g.strip;
    for (int i = 0; i < 16 * 7; ++i) g_px[i] = 0;
    for (int d = 0, v = (int)shown; d < 4; ++d, v /= 10) {
        uint16_t g_bits = digit[v % 10];
        for (int r = 0; r < 5; ++r)
            for (int c = 0; c < 3; ++c)
                if (g_bits >> (14 - r * 3 - c) & 1) g_px[(r + 1) * 16 + (3 - d) * 4 + c] = 0xffff;
    }
    e->draw(0, 0, 16, 7, g_px, 1);
}
#endif

static int b6g_close(const b6_event_t *e)
{
    if (b6g.open) {
        b6g_save(e, 1);
        e->service(B6_PLAY_TONE, 0);
        e->service(B6_GAME_FRAME, 0);
    }
    b6g.open = 0;
    return B6_CLOSE;
}

static int b6g_start(const b6_event_t *e)
{
    static const char *const g_message[] = { "Not enough memory", "Close other apps and try again" };
    unsigned g_need = 0;
    if (e->memory && e->memory_size >= 4096) {
        g_need = b6_bind((unsigned char *)e->memory);
        g_need = (g_need + 15) & ~15u;
    }
#ifdef G_DATA_SIZE
    static const char *const g_damaged[] = { "This app is damaged", "Install it again" };
    if (!e->data || e->data_size != G_DATA_SIZE) {
        e->list(g_damaged, 2, 0);
        b6g.failed = 1;
        return 0;
    }
    if (g_need) b6_data((const unsigned char *)e->data);
#endif
    unsigned g_save = B6G(save_size)();
    if (!e->memory || g_need + G_STRIP * 2 + sizeof(G_RECT) * G_RECTS + g_save > e->memory_size) {
        e->list(g_message, 2, 0);
        b6g.failed = 1;
        return 0;
    }
    unsigned char *g_base = (unsigned char *)e->memory;
    b6g.strip = (uint16_t *)(g_base + g_need);
    b6g.rects = (G_RECT *)(g_base + g_need + G_STRIP * 2);
    unsigned char *g_record = (unsigned char *)(b6g.rects + G_RECTS);
    B6G(init)(e->ms * 2654435761u ^ 0x9e3779b9u);
    if (e->load("save", g_record, g_save) == (int)g_save) B6G(load)(g_record, g_save);
    B6G(force_full)();
    b6g.full = e->service(B6_FULL_SCREEN, 1) == 1;
    b6g.rows = b6g.full ? 240 : G_H;
    e->service(B6_WHEEL_UNIT, 2);   // 48 steps a turn, as the engines expect
    b6g.open = 1;
    b6g.last = b6g.due = b6g.saved_at = e->ms;
    return 1;
}

int b6_event(const b6_event_t *e)
{
    if (e->key & B6_LEAVE) return b6g_close(e);
    if (b6g.failed) return 0;
    if (!b6g.open && !b6g_start(e)) return 0;
    // Buttons come from e->held, so the games see holds and releases. A
    // press shorter than one update is latched so it is never missed.
    uint32_t g_down = b6g_bits(e, e->held);
    b6g.latched |= g_down & ~b6g.down;
    b6g.down = g_down;
    if ((e->key & B6_PLAY) && b6g_music_owns_play(e)) e->service(B6_SET_PAUSE, !e->service(B6_IS_PAUSED, 0));
    if (e->delta) B6G(wheel)(e->delta);
    if ((int32_t)(e->ms - b6g.due) < 0) return (int)(b6g.due - e->ms);

    uint32_t g_step = e->ms - b6g.last;
    if (g_step > 100) g_step = 100;
    b6g.last = e->ms;
    B6G(tick)(b6g.down | b6g.latched, (float)(int)g_step * 0.001f);
    b6g.latched = 0;
    for (int g_cue, k = 0; (g_cue = B6G(next_sound)()) && k < 8; ++k) b6g_cue(e, g_cue);
    b6g_music(e);
    b6g_save(e, 0);
#if defined(G_PERF_MODE) && G_PERF_MODE == 1
    // Debug: engine update only.
#elif defined(G_PERF_MODE) && G_PERF_MODE == 2
    B6G(dirty_rects)(b6g.rects, G_RECTS);  // Debug: update and change detection.
#else
    b6g_paint(e);
#endif
#ifdef G_PERF
    b6g_perf(e);
#endif
    e->service(B6_GAME_FRAME, 1000 / G_MS >= 45 ? 60 : 30);
    b6g.due += G_MS;
    if ((int32_t)(b6g.due - e->ms) <= 0) b6g.due = e->ms + 1;
    return (int)(b6g.due - e->ms);
}
