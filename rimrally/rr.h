/* Rimrally engine: keep the ball inside the ring with a paddle you swing round it with the click wheel.
 * Plain C99, no libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef RIMRALLY_H
#define RIMRALLY_H
#include <stdint.h>

#define RR_W 320
#define RR_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define RR_CENTER 0x01  /* centre: select in menus (not used while playing) */
#define RR_LEFT   0x02  /* back (<<): pause; go back in menus */
#define RR_RIGHT  0x04  /* forward (>>): not used */
#define RR_PLAY   0x08  /* play/pause (bottom): confirm in menus (not used while playing) */
/* The top MENU button is not used. Playing only needs the wheel: swing the paddle round the ring (one turn of the wheel = one turn of the ring); scroll menus.
 * Call rr_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is RR_WHEEL_TICKS. */
#define RR_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { RRSND_NONE, RRSND_MENU, RRSND_HIT, RRSND_BREAK, RRSND_GOOD, RRSND_GOLD, RRSND_BAD, RRSND_LOSE, RRSND_OVER, RRSND_BEST, RRSND_LEVEL, RRSND_READY };

void            rr_init(uint32_t seed);
void            rr_wheel(int ticks);            /* add wheel movement since the last tick */
void            rr_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *rr_framebuffer(void);          /* RR_W*RR_H palette indices, row major */
const uint32_t *rr_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *rr_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             rr_next_sound(void);           /* pops one cue, 0 when empty */
int             rr_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After rr_tick, rr_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after rr_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } RrRect;
int             rr_dirty_rects(RrRect *out, int max);
void            rr_force_full(void);
void            rr_set_lowfx(int on);          /* kept for the same host API; the game has no extra effects */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever rr_save_dirty() says so */
uint8_t        *rr_save_data(void);
uint32_t        rr_save_size(void);
int             rr_save_dirty(void);           /* returns 1 once after each change */
int             rr_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
