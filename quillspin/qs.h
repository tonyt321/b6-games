/* Quillspin engine: an original throw-at-a-spinning-target game in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef QUILLSPIN_H
#define QUILLSPIN_H
#include <stdint.h>

#define QS_W 320
#define QS_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define QS_CENTER 0x01  /* centre: throw; select in menus */
#define QS_LEFT   0x02  /* back (<<): pause; go back in menus */
#define QS_RIGHT  0x04  /* forward (>>): not needed in play; next page in help */
#define QS_PLAY   0x08  /* play/pause (bottom): throw; confirm in menus */
/* The top MENU button is not used.
 * The wheel only scrolls menus; playing needs one button.
 * Call qs_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is QS_WHEEL_TICKS. */
#define QS_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { QSND_NONE, QSND_MENU, QSND_THROW, QSND_STICK, QSND_CLANK, QSND_APPLE, QSND_CLEAR, QSND_BOSS, QSND_LOSE,
       QSND_BEST, QSND_UNLOCK, QSND_DENY, QSND_STAGE, NQSND };

void            qs_init(uint32_t seed);
void            qs_wheel(int ticks);            /* add wheel movement since the last tick */
void            qs_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *qs_framebuffer(void);          /* QS_W*QS_H palette indices, row major */
const uint32_t *qs_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *qs_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             qs_next_sound(void);           /* pops one cue, QSND_NONE when empty */
int             qs_music(void);                /* which tune fits now: 0 none, 1 menus, 2 a normal stage, 3 a boss stage */

/* Partial screen updates. After qs_tick, qs_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after qs_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } QsRect;
int             qs_dirty_rects(QsRect *out, int max);
void            qs_force_full(void);
void            qs_set_lowfx(int on);          /* no juice or wood chips, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever qs_save_dirty() says so */
uint8_t        *qs_save_data(void);
uint32_t        qs_save_size(void);
int             qs_save_dirty(void);           /* returns 1 once after each change */
int             qs_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
