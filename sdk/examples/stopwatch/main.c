#include "b6_app.h"

enum { MAX_LAPS = 99, MAX_MS = 100 * 3600000 - 10, REFRESH_MS = 100 };

static uint32_t elapsed, last_ms, splits[MAX_LAPS];
static int running, count, selected;

static void reset(void)
{
    elapsed = 0;
    running = count = selected = 0;
}

static void pair(char *out, unsigned value)
{
    out[0] = (char)('0' + value / 10);
    out[1] = (char)('0' + value % 10);
}

static void show_time(char *out, uint32_t ms)
{
    pair(out, ms / 3600000);
    pair(out + 3, ms / 60000 % 60);
    pair(out + 6, ms / 1000 % 60);
    pair(out + 9, ms / 10 % 100);
}

static void display(const b6_event_t *e)
{
    static char total[] = "Elapsed   00:00:00.00";
    static char lap[]   = "Lap 00    00:00:00.00";
    show_time(total + 10, elapsed);
    if (count) {
        uint32_t start = selected ? splits[selected - 1] : 0;
        pair(lap + 4, selected + 1);
        show_time(lap + 10, splits[selected] - start);
    }

    const char *center = "Center   Start";
    const char *side = "Next   Lap when running";
    if (running) {
        center = "Center   Stop";
        side = count == MAX_LAPS ? "99 laps recorded" : "Next   Lap";
    } else if (elapsed || count) {
        center = elapsed == MAX_MS ? "Time limit reached" : "Center   Resume";
        side = "Prev   Reset";
    }
    const char *items[] = {
        total, count ? lap : "No laps yet", center, side,
        count > 1 ? "Wheel   Laps    Menu   Exit" : "Menu   Exit"
    };
    e->list(items, 5, elapsed == MAX_MS ? 3 : 2);
}

int b6_event(const b6_event_t *e)
{
    if (e->key & B6_LEAVE) {
        reset();
        return B6_CLOSE;
    }

    if (running) {
        // Unsigned subtraction includes time across a wrap of the host clock.
        uint32_t delta = e->ms - last_ms;
        if (delta >= MAX_MS - elapsed) {
            elapsed = MAX_MS;
            running = 0;
        } else {
            elapsed += delta;
        }
    }
    last_ms = e->ms;

    if (e->key == B6_CENTER && elapsed < MAX_MS) {
        running = !running;
    } else if (e->key == B6_NEXT && running && count < MAX_LAPS) {
        selected = count;
        splits[count++] = elapsed;
    } else if (e->key == B6_PREVIOUS && !running) {
        reset();
    } else if (count && e->delta) {
        if (e->delta < -selected) selected = 0;
        else if (e->delta >= count - selected) selected = count - 1;
        else selected += e->delta;
    }

    display(e);
    return running ? REFRESH_MS - (int)(elapsed % REFRESH_MS) : 0;
}
