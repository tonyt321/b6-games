/* Plumdrop engine: slide a basket with the click wheel to catch falling fruit and dodge rocks.
 * Plain C99, no libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef PLUMDROP_H
#define PLUMDROP_H
#include <stdint.h>

#define PD_W 320
#define PD_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define PD_CENTER 0x01  /* centre: select in menus (not used while playing) */
#define PD_LEFT   0x02  /* back (<<): pause; go back in menus */
#define PD_RIGHT  0x04  /* forward (>>): not used */
#define PD_PLAY   0x08  /* play/pause (bottom): confirm in menus (not used while playing) */
/* The top MENU button is not used. Playing only needs the wheel: slide the basket left and right; scroll menus.
 * Call pd_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is PD_WHEEL_TICKS. */
#define PD_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { PDSND_NONE, PDSND_MENU, PDSND_HIT, PDSND_BREAK, PDSND_GOOD, PDSND_GOLD, PDSND_BAD, PDSND_LOSE, PDSND_OVER, PDSND_BEST, PDSND_LEVEL, PDSND_READY };

void            pd_init(uint32_t seed);
void            pd_wheel(int ticks);            /* add wheel movement since the last tick */
void            pd_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *pd_framebuffer(void);          /* PD_W*PD_H palette indices, row major */
const uint32_t *pd_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *pd_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             pd_next_sound(void);           /* pops one cue, 0 when empty */
int             pd_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After pd_tick, pd_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after pd_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } PdRect;
int             pd_dirty_rects(PdRect *out, int max);
void            pd_force_full(void);
void            pd_set_lowfx(int on);          /* kept for the same host API; the game has no extra effects */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever pd_save_dirty() says so */
uint8_t        *pd_save_data(void);
uint32_t        pd_save_size(void);
int             pd_save_dirty(void);           /* returns 1 once after each change */
int             pd_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
