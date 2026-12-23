/* Rackwood engine: an original pixel-art 8-ball pool game in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer (64 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef RACKWOOD_H
#define RACKWOOD_H
#include <stdint.h>

#define RW_W 320
#define RW_H 240
#define RW_NCOLORS 64   /* palette entries; framebuffer values are 0..63 */

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define RW_CENTER 0x01  /* centre: confirm; while aiming, jump to your next ball */
#define RW_LEFT   0x02  /* back (<<): go back one step; pause */
#define RW_RIGHT  0x04  /* forward (>>): next page in menus */
#define RW_PLAY   0x08  /* play/pause (bottom): confirm each step, and time the shot */
/* The top MENU button is not used.
 * The wheel: call rw_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is RW_WHEEL_TICKS. */
#define RW_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { RSND_NONE, RSND_MENU, RSND_TICK, RSND_CUE, RSND_CLACK, RSND_SOFT, RSND_RAIL, RSND_POCKET, RSND_FOUL,
       RSND_PURE, RSND_TURN, RSND_WINFRAME, RSND_LOSEFRAME, RSND_WINMATCH, RSND_BUY, RSND_DENY, RSND_GROUP,
       RSND_MISCUE, RSND_LOCK, NRSND };

void            rw_init(uint32_t seed);
void            rw_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            rw_tick(uint32_t buttons, float dt);
const uint8_t  *rw_framebuffer(void);          /* RW_W*RW_H palette indices, row major */
const uint32_t *rw_palette(void);              /* RW_NCOLORS entries, 0xRRGGBB */
const uint16_t *rw_palette565(void);           /* RW_NCOLORS entries, RGB565 for TFT displays */
int             rw_next_sound(void);           /* pops one cue, RSND_NONE when empty */
int             rw_music(void);                /* which tune fits now: 0 none, 1 menus, 2..9 the eight venues */

/* Partial screen updates. After rw_tick, rw_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after rw_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } RwRect;
int             rw_dirty_rects(RwRect *out, int max);
void            rw_force_full(void);
void            rw_set_lowfx(int on);          /* fewer moving effects, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever rw_save_dirty() says so */
uint8_t        *rw_save_data(void);
uint32_t        rw_save_size(void);
int             rw_save_dirty(void);           /* returns 1 once after each change */
int             rw_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
