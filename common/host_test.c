// Desktop test for a ported game. Build from the native-apps folder:
//   gcc -std=c11 -O1 -g -fsanitize=address,undefined (one line)
//       -DGAME='"../batterflip/main.c"' common/host_test.c -o build/games/batterflip_test
//   ./build/games/batterflip_test OUTDIR "wait:1500 select shot:title rand:20000 shot:end"
// Script words: wait:MS, select, centerhold, next, prev, play, menu, a signed wheel
// step count (as for shelf_lab), rand:MS (random input), shot:NAME (writes OUTDIR/NAME.ppm).
// Checks every draw call, compares the screen built from partial draws with the
// engine's own frame after every update, and counts saves.
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include GAME

static uint16_t screen[240][320];
static int grant_full = 1, rows_shown = 240;
static int draws, frames, saves, problems, frame_open, game_frames;
static char saved_key[64];
static unsigned char saved_data[65536];
static int saved_size = -1;
static const char *outdir = ".";

static void problem(const char *what)
{
    if (problems++ < 20) fprintf(stderr, "PROBLEM: %s (frame %d)\n", what, frames);
}

static int tones;
static int service(int op, int value)
{
    if (op == B6_PLAY_TONE && value) {
        int hz = value & 0xffff, ms = value >> 16;
        if (hz < 100 || hz > 8000 || ms < 1 || ms > 2000) problem("tone out of range");
        tones++;
    }
    if (op == B6_GAME_FRAME && value) game_frames++;
    if (op == B6_WHEEL_UNIT) return value;
    if (op == B6_FULL_SCREEN) { rows_shown = grant_full ? 240 : 220; return grant_full; }
    (void)value;
    return 0;
}

static void list(const char *const *items, unsigned count, unsigned selected)
{
    (void)selected;
    for (unsigned i = 0; i < count; ++i) fprintf(stderr, "list: %s\n", items[i]);
}

static void draw(int x, int y, int w, int h, const uint16_t *t_px, int last)
{
    draws++;
    if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > 320 || y + h > rows_shown) { problem("draw outside the screen"); return; }
    if (w * h > 1920) problem("draw larger than 1920 pixels");
    for (int r = 0; r < h; ++r) memcpy(&screen[y + r][x], t_px + r * w, w * 2);
    frame_open = !last;
}

static int load(const char *key, void *data, unsigned capacity)
{
    if (saved_size < 0 || strcmp(key, saved_key)) return -1;
    if (!data) return saved_size;
    unsigned n = (unsigned)saved_size < capacity ? (unsigned)saved_size : capacity;
    memcpy(data, saved_data, n);
    return (int)n;
}

static int save(const char *key, const void *data, unsigned size)
{
    if (strlen(key) > 40 || size > sizeof saved_data) { problem("bad save"); return -1; }
    snprintf(saved_key, sizeof saved_key, "%s", key);
    memcpy(saved_data, data, size);
    saved_size = (int)size;
    saves++;
    return (int)size;
}

static int open_app(const char *id) { (void)id; return B6_CLOSE; }

static void shot(const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", outdir, name);
    FILE *f = fopen(path, "wb");
    if (!f) { problem("cannot write shot"); return; }
    fprintf(f, "P6 320 %d 255\n", rows_shown);
    for (int y = 0; y < rows_shown; ++y)
        for (int x = 0; x < 320; ++x) {
            uint16_t c = screen[y][x];
            unsigned char rgb[3] = { (unsigned char)((c >> 11) * 255 / 31), (unsigned char)((c >> 5 & 63) * 255 / 63),
                                     (unsigned char)((c & (G_COLORS - 1)) * 255 / 31) };
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
    snprintf(path, sizeof path, "%s/%s_full.ppm", outdir, name);
    f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6 320 240 255\n");
    const uint8_t *frame = B6G(framebuffer)();
    const uint32_t *pal = B6G(palette)();
    for (int i = 0; i < 320 * 240; ++i) {
        uint32_t c = pal[frame[i] & (G_COLORS - 1)];
        unsigned char rgb[3] = { (unsigned char)(c >> 16), (unsigned char)(c >> 8), (unsigned char)c };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static void compare(void)
{
    const uint8_t *frame = B6G(framebuffer)();
    const uint16_t *pal = B6G(palette565)();
    for (int y = 0; y < rows_shown; ++y)
        for (int x = 0; x < 320; ++x)
            if (screen[y][x] != pal[frame[b6g_src_row(y) * 320 + x] & (G_COLORS - 1)]) { problem("screen differs from engine frame"); return; }
}

static b6_event_t ev;
static uint32_t now = 1000, due;
static int closed;

static void send(int key, int delta)
{
    ev.ms = now; ev.key = key; ev.delta = delta;
    int before = draws;
    int r = b6_event(&ev);
    if (draws != before) frames++;
    if (frame_open) problem("frame ended without last");
    if (draws != before && B6G(framebuffer)()) compare();
    if (r < 0) { closed = 1; return; }
    due = r > 0 ? now + (uint32_t)r : 0xffffffffu;
}

static void run_for(uint32_t ms, int random);

// Press a button for `ms`, as the firmware reports it: held changes at once,
// the key arrives on release (Center: or B6_HOLD_CENTER after 650 ms).
static void press(int button, uint32_t ms)
{
    ev.held |= (uint32_t)button;
    send(0, 0);
    if (button == B6_CENTER && ms >= 650) {
        run_for(650, 0);
        send(B6_HOLD_CENTER, 0);
        run_for(ms - 650, 0);
        ev.held &= ~(uint32_t)button;
        send(0, 0);
        return;
    }
    run_for(ms, 0);
    ev.held &= ~(uint32_t)button;
    send(button, 0);
}

static void run_for(uint32_t ms, int random)
{
    uint32_t end = now + ms;
    static uint32_t seed = 99;
    while (!closed && (int32_t)(end - now) > 0) {
        uint32_t next = due == 0xffffffffu ? end : due;
        if (random) {
            seed = seed * 1103515245u + 12345u;
            uint32_t at = now + 20 + (seed >> 16) % 400;
            if ((int32_t)(at - next) < 0) {
                now = at;
                seed = seed * 1103515245u + 12345u;
                int pick = (seed >> 16) % 12;
                static const int keys[] = { B6_CENTER, B6_CENTER, B6_CENTER, B6_CENTER, B6_NEXT, B6_PREVIOUS, B6_CENTER };
                if (pick < 7) press(keys[pick], pick == 6 ? 700 + (seed >> 22) % 600 : 30 + (seed >> 24) % 200);
                else send(0, (int)((seed >> 20) % 9) - 4);
                continue;
            }
        }
        if ((int32_t)(next - end) > 0) { now = end; break; }
        now = next;
        send(0, 0);
    }
}

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: test OUTDIR SCRIPT\n"); return 2; }
    outdir = argv[1];
    if (getenv("NO_FULL_SCREEN")) grant_full = 0;  // test the 320 x 220 fallback
    ev.service = service; ev.list = list; ev.draw = draw; ev.load = load; ev.save = save; ev.open = open_app;
    ev.memory = calloc(1, B6_APP_MEMORY); ev.memory_size = B6_APP_MEMORY;
#ifdef GAME_DATA   // the game's data.bin, exactly sized so ASan sees overruns
    {
        FILE *t_file = fopen(GAME_DATA, "rb");
        if (!t_file) { printf("no %s\n", GAME_DATA); return 1; }
        fseek(t_file, 0, SEEK_END); long t_size = ftell(t_file); rewind(t_file);
        void *t_data = NULL;
        if (posix_memalign(&t_data, 64, (size_t)t_size)) return 1;
        if (fread(t_data, 1, (size_t)t_size, t_file) != (size_t)t_size) return 1;
        fclose(t_file);
        ev.data = t_data; ev.data_size = (unsigned)t_size;
    }
#endif
    send(0, 0);
    char *script = strdup(argv[2]);
    for (char *w = strtok(script, " "); w && !closed; w = strtok(NULL, " ")) {
        if (!strncmp(w, "wait:", 5)) run_for((uint32_t)atoi(w + 5), 0);
        else if (!strncmp(w, "rand:", 5)) run_for((uint32_t)atoi(w + 5), 1);
        else if (!strncmp(w, "shot:", 5)) shot(w + 5);
        else if (!strcmp(w, "select")) press(B6_CENTER, 80);
        else if (!strcmp(w, "centerhold")) press(B6_CENTER, 800);
        else if (!strcmp(w, "next")) press(B6_NEXT, 80);
        else if (!strcmp(w, "prev")) press(B6_PREVIOUS, 80);
        else if (!strcmp(w, "play")) press(B6_PLAY, 80);
        else if (!strcmp(w, "menu")) send(B6_LEAVE, 0);
        else send(0, atoi(w) / 2);
        run_for(1, 0);
    }
    if (!closed) send(B6_LEAVE, 0);
    if (!closed) problem("Menu did not close the app");
    printf("frames %d, draw calls %d, game frames %d, tones %d, saves %d, save bytes %d, problems %d\n",
           frames, draws, game_frames, tones, saves, saved_size, problems);
    return problems != 0;
}
