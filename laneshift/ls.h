/* Laneshift engine: slide a car across four lanes with the click wheel to dodge traffic.
 * Plain C99, no libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef LANESHIFT_H
#define LANESHIFT_H
#include <stdint.h>

#define LS_W 320
#define LS_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define LS_CENTER 0x01  /* centre: select in menus (not used while playing) */
#define LS_LEFT   0x02  /* back (<<): pause; go back in menus */
#define LS_RIGHT  0x04  /* forward (>>): not used */
#define LS_PLAY   0x08  /* play/pause (bottom): confirm in menus (not used while playing) */
/* The top MENU button is not used. Playing only needs the wheel: slide the car one lane left or right per eighth of a turn; scroll menus.
 * Call ls_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is LS_WHEEL_TICKS. */
#define LS_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { LSSND_NONE, LSSND_MENU, LSSND_HIT, LSSND_BREAK, LSSND_GOOD, LSSND_GOLD, LSSND_BAD, LSSND_LOSE, LSSND_OVER, LSSND_BEST, LSSND_LEVEL, LSSND_READY };

void            ls_init(uint32_t seed);
void            ls_wheel(int ticks);            /* add wheel movement since the last tick */
void            ls_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *ls_framebuffer(void);          /* LS_W*LS_H palette indices, row major */
const uint32_t *ls_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *ls_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             ls_next_sound(void);           /* pops one cue, 0 when empty */
int             ls_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After ls_tick, ls_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after ls_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } LsRect;
int             ls_dirty_rects(LsRect *out, int max);
void            ls_force_full(void);
void            ls_set_lowfx(int on);          /* kept for the same host API; the game has no extra effects */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever ls_save_dirty() says so */
uint8_t        *ls_save_data(void);
uint32_t        ls_save_size(void);
int             ls_save_dirty(void);           /* returns 1 once after each change */
int             ls_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
