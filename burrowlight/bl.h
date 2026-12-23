/* Burrowlight engine: an original dig-down mining and upgrade game in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer.
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef BURROWLIGHT_H
#define BURROWLIGHT_H
#include <stdint.h>

#define BL_W 320
#define BL_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define BL_CENTER 0x01  /* centre: hold to drill down; enter a building at its door; select in menus */
#define BL_LEFT   0x02  /* back (<<): pause; go back in menus */
#define BL_RIGHT  0x04  /* forward (>>): open your items; next tab in menus */
#define BL_PLAY   0x08  /* play/pause (bottom): hold to fly up; confirm or buy in menus */
/* The top MENU button is not used.
 * The wheel: call bl_wheel(n) with n ticks, positive = clockwise (drives right).
 * Scale ticks so one full turn of the wheel is BL_WHEEL_TICKS. */
#define BL_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { BSND_NONE, BSND_MENU, BSND_BUY, BSND_DIG, BSND_ORE, BSND_RARE, BSND_CHEST, BSND_THUD, BSND_HURT, BSND_GAS,
       BSND_SPLASH, BSND_SIZZLE, BSND_ROCK, BSND_SELL, BSND_DENY, BSND_WARN, BSND_RELIC, BSND_BELL, BSND_BALLOON,
       BSND_GOAL, BSND_POST, BSND_BLAST, NBSND };

void            bl_init(uint32_t seed);
void            bl_wheel(int ticks);            /* add wheel movement since last tick */
/* buttons = currently held buttons, dt = seconds since last call (clamped inside) */
void            bl_tick(uint32_t buttons, float dt);
const uint8_t  *bl_framebuffer(void);          /* BL_W*BL_H palette indices, row major */
const uint32_t *bl_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *bl_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             bl_next_sound(void);           /* pops one cue, BSND_NONE when empty */

/* Partial screen updates. After bl_tick, bl_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after bl_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } BlRect;
int             bl_dirty_rects(BlRect *out, int max);
void            bl_force_full(void);
void            bl_set_lowfx(int on);          /* fewer particles and no flicker, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever bl_save_dirty() says so */
uint8_t        *bl_save_data(void);
uint32_t        bl_save_size(void);
int             bl_save_dirty(void);           /* returns 1 once after each change */
int             bl_save_urgent(void);          /* returns 1 once when the player just paused or went into a building: save now */
int             bl_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
