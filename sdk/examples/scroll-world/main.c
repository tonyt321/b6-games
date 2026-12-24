// A landscape of 4 MB that stays on the card and scrolls through 224 KB of memory.
//
//   python make_world.py          (writes world.bin)
//   python ../../play.py main.c --game --assets world.bin
//
// The world is 1024 columns of 16 x 128 pixels. A column is 4096 bytes, exactly
// one block of the card file, so each request costs one block and no more.
// Turn the wheel to change the speed.
#include "b6_app.h"

enum { W = 320, TOP = 40, WIDE = 16, HIGH = 128, COLUMNS = 1024, BYTES = WIDE * HIGH * 2,
       SLOTS = 56,             // columns in memory: 21 on the screen, the rest ahead
       AHEAD = 48, ROWS = 6 }; // 320 x 6 pixels is the largest tile draw() takes

static struct { int column, state; } slot[SLOTS]; // column + 1, 0 is empty
static int at, speed = 4, started, broken;
static uint32_t due;
static uint16_t strip[W * ROWS];

static uint16_t *pixels(const b6_event_t *e, int i) { return (uint16_t *)((uint8_t *)e->memory + i * BYTES); }

// Ask for the columns on the screen and the ones that come next. A slot that is
// still being filled must be left alone until its state changes.
static void load(const b6_event_t *e)
{
    for (int k = 0; k < AHEAD; k++) {
        const int column = (at / WIDE + k) % COLUMNS, i = column % SLOTS;
        if (slot[i].column == column + 1) continue;
        if (slot[i].column && !b6_fetched(&slot[i].state)) continue;
        if (e->fetch(column * BYTES, pixels(e, i), BYTES, &slot[i].state) != 1) return; // 16 are waiting
        slot[i].column = column + 1;
    }
}

static void paint(const b6_event_t *e)
{
    for (int y = 0; y < HIGH; y += ROWS) {
        const int rows = HIGH - y < ROWS ? HIGH - y : ROWS;
        for (int x = 0; x < W;) {
            const int column = (at + x) / WIDE % COLUMNS, from = (at + x) % WIDE, i = column % SLOTS;
            const int n = WIDE - from < W - x ? WIDE - from : W - x;
            const int there = slot[i].column == column + 1 && b6_fetched(&slot[i].state) == 1;
            for (int r = 0; r < rows; r++)
                for (int c = 0; c < n; c++) // plain sky until the picture is here
                    strip[r * W + x + c] = there ? pixels(e, i)[(y + r) * WIDE + from + c] : 0x7e7d;
            x += n;
        }
        e->draw(0, TOP + y, W, rows, strip, y + rows == HIGH);
    }
}

int b6_event(const b6_event_t *e)
{
    if (e->key == B6_LEAVE) return B6_CLOSE; // requests that still wait are dropped
    if (!started) {
        started = 1;
        due = e->ms;
        if (!e->memory || e->assets_size != COLUMNS * BYTES) {
            static const char *const text[] = { "Not enough memory" };
            e->list(text, 1, 0);
            broken = 1;
        } else {
            for (int i = 0; i < W * ROWS; i++) strip[i] = 0x18e3; // once, round the picture
            for (int y = 0; y < 220; y += 4) e->draw(0, y, W, 4, strip, y == 216);
        }
    }
    if (broken) return 0;
    speed += e->delta;
    if (speed < 0) speed = 0;
    if (speed > 12) speed = 12;
    if ((int32_t)(e->ms - due) >= 0) { // a wheel step can come between two frames
        at = (at + speed) % (COLUMNS * WIDE);
        load(e);
        paint(e);
        e->service(B6_GAME_FRAME, 30);
        due += 33;
        if ((int32_t)(e->ms - due) >= 0) due = e->ms + 1;
    }
    return (int32_t)(due - e->ms);
}
