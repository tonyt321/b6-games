#ifndef TWIRLDROP_H
#define TWIRLDROP_H
#include <stdint.h>

#define TD_W 320
#define TD_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define TD_CENTER 0x01  /* centre: select in menus (not used in play) */
#define TD_LEFT   0x02  /* back (<<): pause; go back in menus */
#define TD_RIGHT  0x04  /* forward (>>): not used */
#define TD_PLAY   0x08  /* play/pause (bottom): confirm in menus (not used in play) */
/* The top MENU button is not used.
 * The wheel: call td_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is TD_WHEEL_TICKS. */
#define TD_WHEEL_TICKS 48

void            td_init(uint32_t seed);
void            td_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            td_tick(uint32_t buttons, float dt);
const uint8_t  *td_framebuffer(void);          /* TD_W*TD_H palette indices, row major */
const uint32_t *td_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *td_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             td_next_sound(void);           /* pops one sound cue, 0 when empty:
                                                   1 click, 2 tick, 4 start, 5 chime, 6 bounce, 7 crash, 9 level up,
                                                   10 thud, 11 game over, 12 new best or cleared, 13 sparkle */
int             td_music(void);                /* which tune fits now: 0 none, 1 title, 2.. play */

/* Partial screen updates. After td_tick, td_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after td_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } TDRect;
int             td_dirty_rects(TDRect *out, int max);
void            td_force_full(void);

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever td_save_dirty() says so */
uint8_t        *td_save_data(void);
uint32_t        td_save_size(void);
int             td_save_dirty(void);           /* returns 1 once after each change */
int             td_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
