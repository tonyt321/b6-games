/* Cloudmason engine: an original one-button drop-and-stack tower builder in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer.
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef CLOUDMASON_H
#define CLOUDMASON_H
#include <stdint.h>

#define CM_W 320
#define CM_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define CM_CENTER 0x01  /* centre: drop the slab; select in menus */
#define CM_LEFT   0x02  /* back (<<): pause; go back in menus */
#define CM_RIGHT  0x04  /* forward (>>): how to play on the title screen */
#define CM_PLAY   0x08  /* play/pause (bottom): drop the slab; confirm in menus */
/* The top MENU button is not used. During play only one button is ever needed.
 * The wheel: call cm_wheel(n) with n ticks, positive = clockwise. It scrolls menus and picks your stone.
 * Scale ticks so one full turn of the wheel is CM_WHEEL_TICKS. */
#define CM_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { CSND_NONE, CSND_MENU, CSND_DROP, CSND_TRIM, CSND_PERFECT, CSND_GROW, CSND_FALL, CSND_BEST, CSND_BAND, CSND_UNLOCK, CSND_DENY, NCSND };

void            cm_init(uint32_t seed);
void            cm_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            cm_tick(uint32_t buttons, float dt);
const uint8_t  *cm_framebuffer(void);          /* CM_W*CM_H palette indices, row major */
const uint32_t *cm_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *cm_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             cm_next_sound(void);           /* pops one cue, CSND_NONE when empty */
int             cm_music(void);                /* which tune fits now: 0 none, 1 title, 2..8 the seven heights of the sky */

/* Partial screen updates. After cm_tick, cm_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after cm_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } CmRect;
int             cm_dirty_rects(CmRect *out, int max);
void            cm_force_full(void);
void            cm_set_lowfx(int on);
int             cm_quick_press(void);         /* 1 while the one-button action is live: a touch host may treat any touch as PLAY */          /* fewer glowing effects, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever cm_save_dirty() says so */
uint8_t        *cm_save_data(void);
uint32_t        cm_save_size(void);
int             cm_save_dirty(void);           /* returns 1 once after each change */
int             cm_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
