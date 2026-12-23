/* Lanternloop engine: an original side-view hoop toss game in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer.
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef LANTERNLOOP_H
#define LANTERNLOOP_H
#include <stdint.h>

#define LL_W 320
#define LL_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define LL_CENTER 0x01  /* centre: throw; select in menus */
#define LL_LEFT   0x02  /* back (<<): pause; go back in menus */
#define LL_RIGHT  0x04  /* forward (>>): switches fine aim */
#define LL_PLAY   0x08  /* play/pause (bottom): throw too; confirm in menus */
/* The top MENU button is not used.
 * The wheel: call ll_wheel(n) with n ticks, positive = clockwise (lowers the throw; anticlockwise raises it).
 * Scale ticks so one full turn of the wheel is LL_WHEEL_TICKS. */
#define LL_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { LSND_NONE, LSND_MENU, LSND_TICK, LSND_THROW, LSND_RIM, LSND_HOOP, LSND_SWISH, LSND_MOON, LSND_MISS,
       LSND_STREAK, LSND_WIN, LSND_LOSE, LSND_STAR, LSND_DENY, LSND_UNLOCK, LSND_LAST, NLSND };

void            ll_init(uint32_t seed);
void            ll_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            ll_tick(uint32_t buttons, float dt);
const uint8_t  *ll_framebuffer(void);          /* LL_W*LL_H palette indices, row major */
const uint32_t *ll_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *ll_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             ll_next_sound(void);           /* pops one cue, LSND_NONE when empty */
int             ll_music(void);                /* which tune fits now: 0 none, 1 title, 2..4 the three fairs, 5 the endless Long Night */

/* Partial screen updates. After ll_tick, ll_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after ll_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } LlRect;
int             ll_dirty_rects(LlRect *out, int max);
void            ll_force_full(void);

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever ll_save_dirty() says so */
uint8_t        *ll_save_data(void);
uint32_t        ll_save_size(void);
int             ll_save_dirty(void);           /* returns 1 once after each change */
int             ll_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
