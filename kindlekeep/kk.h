#ifndef KINDLEKEEP_H
#define KINDLEKEEP_H
#include <stdint.h>

#define KK_W 320
#define KK_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define KK_CENTER 0x01  /* centre: fire a Flare when charged; select in menus */
#define KK_LEFT   0x02  /* back (<<): pause; go back in menus */
#define KK_RIGHT  0x04  /* forward (>>): not used */
#define KK_PLAY   0x08  /* play/pause (bottom): fire a Flare too; confirm in menus */
/* The top MENU button is not used.
 * The wheel: call kk_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is KK_WHEEL_TICKS. */
#define KK_WHEEL_TICKS 48

void            kk_init(uint32_t seed);
void            kk_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            kk_tick(uint32_t buttons, float dt);
const uint8_t  *kk_framebuffer(void);          /* KK_W*KK_H palette indices, row major */
const uint32_t *kk_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *kk_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             kk_next_sound(void);           /* pops one sound cue (see SOUNDS below), 0 when empty */
int             kk_music(void);                /* which tune fits now: 0 none, 1 title, 2.. play */

/* Partial screen updates. After kk_tick, kk_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after kk_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } KkRect;
int             kk_dirty_rects(KkRect *out, int max);
void            kk_force_full(void);
void            kk_set_lowfx(int on);          /* fewer flickers and twinkles, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever kk_save_dirty() says so */
uint8_t        *kk_save_data(void);
uint32_t        kk_save_size(void);
int             kk_save_dirty(void);           /* returns 1 once after each change */
int             kk_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
