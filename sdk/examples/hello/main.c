// The smallest useful app: a list, the wheel, a button and a saved number.
#include "b6_app.h"

static int count, row, started;

int b6_event(const b6_event_t *e)
{
    // Menu, or the player wants the app to end. This is always the last event.
    if (e->key == B6_LEAVE) {
        if (started) e->save("count", &count, sizeof count);
        return B6_CLOSE;
    }
    if (!started) {  // the first event has no key
        if (e->load("count", &count, sizeof count) != sizeof count) count = 0;
        started = 1;
    }

    row += e->delta;  // steps of the wheel, negative is counterclockwise
    if (row < 0) row = 0;
    if (row > 2) row = 2;
    if (e->key == B6_CENTER) {
        if (row == 0 && count < 999) count++;
        if (row == 1) count = 0;
        if (row == 2) return B6_CLOSE;
    }

    // There is no printf. Write digits into a text of fixed length.
    static char add[] = "Add one      000";
    add[13] = (char)('0' + count / 100);
    add[14] = (char)('0' + count / 10 % 10);
    add[15] = (char)('0' + count % 10);
    const char *items[] = { add, "Start over", "Quit" };
    e->list(items, 3, row);
    return 0;  // sleep until the next button or wheel step
}
