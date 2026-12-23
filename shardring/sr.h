#ifndef SHARDRING_H
#define SHARDRING_H
#include <stdint.h>

#define SR_W 320
#define SR_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define SR_CENTER 0x01  /* centre: select in menus (not used in play) */
#define SR_LEFT   0x02  /* back (<<): pause; go back in menus */
#define SR_RIGHT  0x04  /* forward (>>): not used */
#define SR_PLAY   0x08  /* play/pause (bottom): confirm in menus (not used in play) */
/* The top MENU button is not used.
 * The wheel: call sr_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is SR_WHEEL_TICKS. */
#define SR_WHEEL_TICKS 48

void            sr_init(uint32_t seed);
void            sr_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            sr_tick(uint32_t buttons, float dt);
const uint8_t  *sr_framebuffer(void);          /* SR_W*SR_H palette indices, row major */
const uint32_t *sr_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *sr_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             sr_next_sound(void);           /* pops one sound cue, 0 when empty:
                                                   1 click, 2 tick, 4 start, 5 chime, 6 bounce, 7 crash, 9 level up,
                                                   10 thud, 11 game over, 12 new best or cleared, 13 sparkle */
int             sr_music(void);                /* which tune fits now: 0 none, 1 title, 2.. play */

/* Partial screen updates. After sr_tick, sr_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after sr_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } SRRect;
int             sr_dirty_rects(SRRect *out, int max);
void            sr_force_full(void);

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever sr_save_dirty() says so */
uint8_t        *sr_save_data(void);
uint32_t        sr_save_size(void);
int             sr_save_dirty(void);           /* returns 1 once after each change */
int             sr_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
