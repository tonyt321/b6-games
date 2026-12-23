/* Chipwall engine: slide a paddle with the click wheel to bounce a ball into a wall of bricks.
 * Plain C99, no libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef CHIPWALL_H
#define CHIPWALL_H
#include <stdint.h>

#define CH_W 320
#define CH_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define CH_CENTER 0x01  /* centre: select in menus (not used while playing) */
#define CH_LEFT   0x02  /* back (<<): pause; go back in menus */
#define CH_RIGHT  0x04  /* forward (>>): not used */
#define CH_PLAY   0x08  /* play/pause (bottom): confirm in menus (not used while playing) */
/* The top MENU button is not used. Playing only needs the wheel: slide the paddle left and right; scroll menus.
 * Call ch_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is CH_WHEEL_TICKS. */
#define CH_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { CHSND_NONE, CHSND_MENU, CHSND_HIT, CHSND_BREAK, CHSND_GOOD, CHSND_GOLD, CHSND_BAD, CHSND_LOSE, CHSND_OVER, CHSND_BEST, CHSND_LEVEL, CHSND_READY };

void            ch_init(uint32_t seed);
void            ch_wheel(int ticks);            /* add wheel movement since the last tick */
void            ch_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *ch_framebuffer(void);          /* CH_W*CH_H palette indices, row major */
const uint32_t *ch_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *ch_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             ch_next_sound(void);           /* pops one cue, 0 when empty */
int             ch_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After ch_tick, ch_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after ch_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } ChRect;
int             ch_dirty_rects(ChRect *out, int max);
void            ch_force_full(void);
void            ch_set_lowfx(int on);          /* kept for the same host API; the game has no extra effects */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever ch_save_dirty() says so */
uint8_t        *ch_save_data(void);
uint32_t        ch_save_size(void);
int             ch_save_dirty(void);           /* returns 1 once after each change */
int             ch_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
