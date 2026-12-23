/* Mossputt engine: an original top-down mini putting game in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer.
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef MOSSPUTT_H
#define MOSSPUTT_H
#include <stdint.h>

#define MP_W 320
#define MP_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define MP_CENTER 0x01  /* centre: start the power meter, then strike; select in menus */
#define MP_LEFT   0x02  /* back (<<): pause; cancels the power meter; go back in menus */
#define MP_RIGHT  0x04  /* forward (>>): look at the whole hole for a moment; next page in menus */
#define MP_PLAY   0x08  /* play/pause (bottom): same as centre */
/* The top MENU button is not used.
 * The wheel: call mp_wheel(n) with n ticks, positive = clockwise (turns the aim clockwise).
 * Scale ticks so one full turn of the wheel is MP_WHEEL_TICKS. */
#define MP_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { MSND_NONE, MSND_MENU, MSND_TICK, MSND_PUTT, MSND_WALL, MSND_BUMP, MSND_CUP, MSND_SPLASH, MSND_SAND,
       MSND_WARP, MSND_ACE, MSND_GOOD, MSND_BAD, MSND_ROUND, MSND_STAR, MSND_DENY, MSND_UNLOCK, NMSND };

void            mp_init(uint32_t seed);
void            mp_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            mp_tick(uint32_t buttons, float dt);
const uint8_t  *mp_framebuffer(void);          /* MP_W*MP_H palette indices, row major */
const uint32_t *mp_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *mp_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             mp_next_sound(void);           /* pops one cue, MSND_NONE when empty */
int             mp_music(void);                /* which tune fits now: 0 none, 1 title, 2..4 the three gardens */

/* Partial screen updates. After mp_tick, mp_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after mp_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } MpRect;
int             mp_dirty_rects(MpRect *out, int max);
void            mp_force_full(void);

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever mp_save_dirty() says so */
uint8_t        *mp_save_data(void);
uint32_t        mp_save_size(void);
int             mp_save_dirty(void);           /* returns 1 once after each change */
int             mp_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
