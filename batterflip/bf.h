/* Batterflip engine: a simple flip-and-stack pancake game in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef BATTERFLIP_H
#define BATTERFLIP_H
#include <stdint.h>

#define BF_W 320
#define BF_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define BF_CENTER 0x01  /* centre: hold to stop the pancake, let go to flip it; select in menus */
#define BF_LEFT   0x02  /* back (<<): pause; go back in menus */
#define BF_RIGHT  0x04  /* forward (>>): not used */
#define BF_PLAY   0x08  /* play/pause (bottom): same as centre; confirm in menus */
/* The top MENU button is not used.
 * The wheel only scrolls menus; playing needs one button.
 * Call bf_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is BF_WHEEL_TICKS. */
#define BF_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { BSND_NONE, BSND_MENU, BSND_TOSS, BSND_CATCH, BSND_PERFECT, BSND_GOOD, BSND_WRONG, BSND_SPLAT, BSND_SERVE,
       BSND_WIN, BSND_LOSE, BSND_STAR, BSND_UNLOCK, BSND_POUR, BSND_DENY, BSND_CLEAR, NBSND };

void            bf_init(uint32_t seed);
void            bf_wheel(int ticks);            /* add wheel movement since the last tick */
void            bf_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *bf_framebuffer(void);          /* BF_W*BF_H palette indices, row major */
const uint32_t *bf_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *bf_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             bf_next_sound(void);           /* pops one cue, BSND_NONE when empty */
int             bf_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After bf_tick, bf_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after bf_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } BfRect;
int             bf_dirty_rects(BfRect *out, int max);
void            bf_force_full(void);
void            bf_set_lowfx(int on);          /* kept for the same host API; the game has no extra effects */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever bf_save_dirty() says so */
uint8_t        *bf_save_data(void);
uint32_t        bf_save_size(void);
int             bf_save_dirty(void);           /* returns 1 once after each change */
int             bf_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
