/* Glowmoth engine: an original one-button flap-through-the-gaps flyer in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer.
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef GLOWMOTH_H
#define GLOWMOTH_H
#include <stdint.h>

#define GM_W 320
#define GM_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define GM_CENTER 0x01  /* centre: flap; select in menus */
#define GM_LEFT   0x02  /* back (<<): pause; go back in menus */
#define GM_RIGHT  0x04  /* forward (>>): how to play on the title screen */
#define GM_PLAY   0x08  /* play/pause (bottom): flap; confirm in menus */
/* The top MENU button is not used. During play only one button is ever needed.
 * The wheel: call gm_wheel(n) with n ticks, positive = clockwise. It scrolls menus and picks your moth colour.
 * Scale ticks so one full turn of the wheel is GM_WHEEL_TICKS. */
#define GM_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { GSND_NONE, GSND_MENU, GSND_FLAP, GSND_POINT, GSND_MOTE, GSND_HIT, GSND_SPLASH, GSND_BEST, GSND_STAGE, GSND_UNLOCK, GSND_DENY, NGSND };

void            gm_init(uint32_t seed);
void            gm_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            gm_tick(uint32_t buttons, float dt);
const uint8_t  *gm_framebuffer(void);          /* GM_W*GM_H palette indices, row major */
const uint32_t *gm_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *gm_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             gm_next_sound(void);           /* pops one cue, GSND_NONE when empty */
int             gm_music(void);                /* which tune fits now: 0 none, 1 title, 2..5 the four marsh stages */

/* Partial screen updates. After gm_tick, gm_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after gm_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } GmRect;
int             gm_dirty_rects(GmRect *out, int max);
void            gm_force_full(void);
void            gm_set_lowfx(int on);
int             gm_quick_press(void);         /* 1 while the one-button action is live: a touch host may treat any touch as PLAY */          /* fewer glowing effects, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever gm_save_dirty() says so */
uint8_t        *gm_save_data(void);
uint32_t        gm_save_size(void);
int             gm_save_dirty(void);           /* returns 1 once after each change */
int             gm_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
