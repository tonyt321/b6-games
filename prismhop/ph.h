#ifndef PRISMHOP_H
#define PRISMHOP_H
#include <stdint.h>

#define PH_W 320
#define PH_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define PH_CENTER 0x01  /* centre: hop (the one button in play); select in menus */
#define PH_LEFT   0x02  /* back (<<): pause; go back in menus */
#define PH_RIGHT  0x04  /* forward (>>): not used */
#define PH_PLAY   0x08  /* play/pause (bottom): hop too; confirm in menus */
/* The top MENU button is not used.
 * The wheel: call ph_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is PH_WHEEL_TICKS. */
#define PH_WHEEL_TICKS 48

void            ph_init(uint32_t seed);
void            ph_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            ph_tick(uint32_t buttons, float dt);
const uint8_t  *ph_framebuffer(void);          /* PH_W*PH_H palette indices, row major */
const uint32_t *ph_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *ph_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             ph_next_sound(void);           /* pops one sound cue, 0 when empty:
                                                   1 click, 2 tick, 4 start, 5 chime, 6 bounce, 7 crash, 9 level up,
                                                   10 thud, 11 game over, 12 new best or cleared, 13 sparkle */
int             ph_music(void);                /* which tune fits now: 0 none, 1 title, 2.. play */

/* Partial screen updates. After ph_tick, ph_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after ph_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } PHRect;
int             ph_dirty_rects(PHRect *out, int max);
void            ph_force_full(void);

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever ph_save_dirty() says so */
uint8_t        *ph_save_data(void);
uint32_t        ph_save_size(void);
int             ph_save_dirty(void);           /* returns 1 once after each change */
int             ph_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
