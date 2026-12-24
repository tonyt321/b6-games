// The PC side of play.py: gives an app the callbacks of the player and checks
// how it uses them. Compiled together with the app into one library.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "b6_app.h"
#include "font.h"

#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
enum { W = 320, H = 240, BAR = 20, TILE = 1920, ROW = 22, GUARD = 4096, BLOCK = 4096 };

typedef int (*load_t)(const char *, void *, unsigned);
typedef int (*save_t)(const char *, const void *, unsigned);
typedef void (*say_t)(const char *);

static struct { uint32_t offset, size, ready; uint8_t *into; int *state; } queue[B6_FETCHES];
static unsigned asked, done;
static uint32_t card_free, rate;
static uint8_t rgb[W * H * 3], *room;
static uint32_t room_size;
static const uint8_t *assets;
static b6_event_t event;
static const char *title;
static int game, top, unit, volume, broken, open_frame, tone, frames, full_allowed;
static say_t say;

static void problem(const char *text) { say(text); }

// ---- picture

static void dot(int x, int y, uint32_t c)
{
    if (x < 0 || x >= W || y < 0 || y >= H) return;
    uint8_t *p = rgb + (y * W + x) * 3;
    p[0] = (uint8_t)(c >> 16); p[1] = (uint8_t)(c >> 8); p[2] = (uint8_t)c;
}
static void box(int x, int y, int w, int h, uint32_t c)
{
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) dot(i, j, c);
}
static void text(int x, int y, const char *s, uint32_t c)
{
    for (; *s && x < W - 8; s++, x += 8) {
        const unsigned char ch = (unsigned char)*s;
        const uint8_t *g = font[ch >= 32 && ch < 127 ? ch - 32 : '?' - 32];
        for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) if (g[j] >> i & 1) dot(x + i, y + j, c);
    }
}
static void header(void)
{
    int n = 0;
    while (title[n]) n++;
    box(0, 0, W, BAR, 0xd8dce2);
    text((W - n * 8) / 2, 6, title, 0x202020);
}

// ---- callbacks

static void list(const char *const *items, unsigned count, unsigned selected)
{
    if (!items || !count || selected >= count) {
        problem("list(): needs at least one item and a selected row below count. The player closes the app.");
        broken = 1;
        return;
    }
    const unsigned rows = (H - BAR) / ROW, first = selected < rows ? 0 : selected - rows + 1;
    header();
    box(0, BAR, W, H - BAR, 0xffffff);
    for (unsigned i = first; i < count && i < first + rows; i++) {
        const int y = BAR + (int)(i - first) * ROW, on = i == selected;
        if (on) box(0, y, W, ROW, 0x2f7fd6);
        text(8, y + 7, items[i] ? items[i] : "(null)", on ? 0xffffff : 0x202020);
    }
    frames++;
}

static void draw(int x, int y, int w, int h, const uint16_t *p, int last)
{
    const int rows = H - top;
    if (!p || x < 0 || w <= 0 || x + w > W || y < 0 || h <= 0 || y + h > rows || w * h > TILE) {
        char out[200];
        snprintf(out, sizeof out, "draw(%d,%d,%d,%d): outside 320 x %d, or more than %d pixels. The player closes the app.", x, y, w, h, rows, TILE);
        problem(out);
        broken = 1;
        return;
    }
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        const unsigned c = *p++, r = c >> 11, g = c >> 5 & 63, b = c & 31;
        dot(x + i, y + top + j, (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2));
    }
    open_frame = !last;
    if (last) frames++;
}

static int service(int op, int value)
{
    switch (op) {
    case B6_IS_PLAYING: case B6_IS_PAUSED: case B6_ELAPSED: case B6_SET_PAUSE: return 0; // no song here
    case B6_VOLUME: return volume;
    case B6_SET_VOLUME: return volume = value < 0 ? 0 : value > 100 ? 100 : value;
    case B6_WHEEL_UNIT: if (value >= 1 && value <= 12) unit = value; return unit;
    case B6_GAME_FRAME:
        if (value && value != 30 && value != 60) problem("B6_GAME_FRAME takes 30, 60 or 0.");
        return 0;
    case B6_PLAY_TONE: {
        const unsigned hz = value & 0xffff, ms = (unsigned)value >> 16;
        if (hz && ms && (hz < 100 || hz > 8000 || ms > 2000)) { problem("B6_PLAY_TONE: 100 to 8000 Hz, up to 2000 ms."); return -1; }
        tone = ms ? (int)hz : 0;
        return volume > 0;
    }
    case B6_FULL_SCREEN:
        if (!game) { problem("B6_FULL_SCREEN needs --game."); return 0; }
        if (value && full_allowed) top = 0;
        return !top;
    }
    problem("service(): unknown number.");
    return -1;
}

static load_t py_load;
static save_t py_save;
static int named(const char *key)
{
    int n = 0, good = key != 0;
    for (; good && key[n]; n++)
        good = n < 40 && ((key[n] >= 'a' && key[n] <= 'z') || (key[n] >= '0' && key[n] <= '9') || key[n] == '_' || key[n] == '-');
    if (good && n) return 1;
    problem("load/save: a key has 1 to 40 lowercase letters, digits, _ or -.");
    return 0;
}
static int load(const char *key, void *data, unsigned size) { return named(key) ? py_load(key, data, size) : -1; }
static int save(const char *key, const void *data, unsigned size)
{
    if (!named(key)) return -1;
    if (size > 65536 || (!data && size)) { problem("save(): up to 65,536 bytes."); return -1; }
    return py_save(key, data, size);
}
static int open(const char *id) { (void)id; return B6_OPEN_APP; }

static int inside(const void *p, uint32_t size) // the work memory only
{
    const uintptr_t at = (uintptr_t)p, base = (uintptr_t)room;
    return room_size && at >= base && size <= room_size && at - base <= room_size - size;
}
static int on_stack(const void *p)
{
    char here;
    const uintptr_t a = (uintptr_t)p, b = (uintptr_t)&here;
    return (a > b ? a - b : b - a) < 1u << 18;
}
static int fetch(uint32_t offset, void *into, uint32_t size, int *state)
{
    const uintptr_t at = (uintptr_t)into, base = (uintptr_t)room;
    if (!size || offset >= event.assets_size || size > event.assets_size - offset) { problem("fetch(): outside the --assets file."); return -1; }
    if (!into || !state || (uintptr_t)state % sizeof *state || on_stack(into) || on_stack(state)) {
        problem("fetch(): the buffer and the state must be static or in e->memory, not on the stack.");
        return -1;
    }
    if (room_size && at >= base && at < base + room_size && !inside(into, size)) { problem("fetch(): the buffer runs past the end of e->memory."); return -1; }
    if (asked - done >= B6_FETCHES) return 0;
    // One request after the other, whole blocks, and a few milliseconds to find each.
    const uint32_t first = offset / BLOCK, blocks = (offset + size - 1) / BLOCK - first + 1;
    if ((int32_t)(card_free - event.ms) < 0) card_free = event.ms;
    card_free += 3 + blocks * BLOCK / rate;
    *state = 0;
    const unsigned i = asked++ % B6_FETCHES;
    queue[i].offset = offset; queue[i].size = size; queue[i].into = into; queue[i].state = state; queue[i].ready = card_free;
    return 1;
}

// ---- for play.py

API int host_open(const char *name, int is_game, uint32_t memory, const void *data, uint32_t data_size, const void *far,
                  uint32_t far_size, uint32_t kb_per_second, int allow_full, load_t l, save_t s, say_t report)
{
    title = name; game = is_game; top = BAR; unit = 6; volume = 60; say = report; full_allowed = allow_full;
    py_load = l; py_save = s;
    assets = far;
    rate = kb_per_second ? kb_per_second * 1024 / 1000 + 1 : 1;
    room_size = memory;
    if (memory) {
        uint8_t *all = calloc(1, memory + GUARD + 64);
        if (!all) return 0;
        room = (uint8_t *)(((uintptr_t)all + 63) & ~(uintptr_t)63);
        for (int i = 0; i < GUARD; i++) room[memory + i] = 0xa5;
    }
    event = (b6_event_t){ .service = service, .list = list, .draw = draw, .load = load, .save = save, .open = open,
                          .memory = room, .memory_size = memory, .data = data_size ? data : 0, .data_size = data_size,
                          .assets_size = far_size, .fetch = fetch };
    box(0, 0, W, H, 0xffffff);
    header();
    return 1;
}

// One event. Returns what the app returned, or -100 where the player would close it.
API int host_event(uint32_t ms, int key, int delta, uint32_t held)
{
    for (; done != asked && (int32_t)(ms - queue[done % B6_FETCHES].ready) >= 0; done++) {
        const unsigned i = done % B6_FETCHES;
        for (uint32_t k = 0; k < queue[i].size; k++) queue[i].into[k] = assets[queue[i].offset + k];
        __atomic_store_n(queue[i].state, 1, __ATOMIC_RELEASE);
    }
    event.ms = ms; event.key = key; event.delta = delta; event.held = held;
    const int result = b6_event(&event);
    if (open_frame) problem("draw(): the last tile of the frame needs last = 1."), open_frame = 0;
    for (int i = 0; room && i < GUARD; i++) if (room[room_size + i] != 0xa5) {
        problem("The app wrote past the end of e->memory.");
        broken = 1;
        break;
    }
    return broken ? -100 : result;
}
API const uint8_t *host_picture(void) { return rgb; }
API int host_unit(void) { return unit; }
API int host_frames(void) { return frames; }
API int host_tone(void) { const int hz = tone; tone = 0; return hz; }
