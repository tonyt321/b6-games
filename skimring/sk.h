#ifndef SKIMRING_H
#define SKIMRING_H
#include <stdint.h>

#define SK_W 320
#define SK_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define SK_CENTER 0x01  /* centre: hop over one ripple when you have a hop; select in menus */
#define SK_LEFT   0x02  /* back (<<): pause; go back in menus */
#define SK_RIGHT  0x04  /* forward (>>): not used */
#define SK_PLAY   0x08  /* play/pause (bottom): hop too; confirm in menus */
/* The top MENU button is not used.
 * The wheel: call sk_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is SK_WHEEL_TICKS. */
#define SK_WHEEL_TICKS 48

void            sk_init(uint32_t seed);
void            sk_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            sk_tick(uint32_t buttons, float dt);
const uint8_t  *sk_framebuffer(void);          /* SK_W*SK_H palette indices, row major */
const uint32_t *sk_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *sk_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             sk_next_sound(void);           /* pops one sound cue (see SOUNDS below), 0 when empty */
int             sk_music(void);                /* which tune fits now: 0 none, 1 title, 2.. play */

/* Partial screen updates. After sk_tick, sk_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after sk_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } SkRect;
int             sk_dirty_rects(SkRect *out, int max);
void            sk_force_full(void);
void            sk_set_lowfx(int on);          /* fewer flickers and twinkles, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever sk_save_dirty() says so */
uint8_t        *sk_save_data(void);
uint32_t        sk_save_size(void);
int             sk_save_dirty(void);           /* returns 1 once after each change */
int             sk_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
