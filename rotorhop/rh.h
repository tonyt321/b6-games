/* Rotorhop engine: a one-button climbing copter game in plain C99. A tiny copter rises on its own and
 * drifts sideways; each press flips the drift. Slip through the gaps in the beams past swinging hammers.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer (32 colours). */
#ifndef ROTORHOP_H
#define ROTORHOP_H
#include <stdint.h>

#define RH_W 320
#define RH_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define RH_CENTER 0x01  /* centre: the one game button; select in menus */
#define RH_LEFT   0x02  /* back (<<): pause; go back in menus */
#define RH_RIGHT  0x04  /* forward (>>): not used */
#define RH_PLAY   0x08  /* play/pause (bottom): the same game button; confirm in menus */
/* The top MENU button is not used. The wheel only scrolls menus; playing needs one button.
 * Call rh_wheel(n) with n ticks, positive = clockwise. Scale ticks so one full turn is RH_WHEEL_TICKS. */
#define RH_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { RHSND_NONE, RHSND_MENU, RHSND_ACT, RHSND_LAND, RHSND_SCORE, RHSND_GEM, RHSND_CRASH, RHSND_OVER, RHSND_BEST, RHSND_STAGE, RHSND_TICK, NRHSND };

void            rh_init(uint32_t seed);
void            rh_wheel(int ticks);            /* add wheel movement since the last tick */
void            rh_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *rh_framebuffer(void);          /* RH_W*RH_H palette indices, row major */
const uint32_t *rh_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *rh_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             rh_next_sound(void);           /* pops one cue, RHSND_NONE when empty */
int             rh_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After rh_tick, rh_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call or after rh_force_full(). If the changes
 * need more than max rectangles it sends one band per changed tile row instead. */
typedef struct { uint16_t x, y, w, h; } RhRect;
int             rh_dirty_rects(RhRect *out, int max);
void            rh_force_full(void);
void            rh_set_lowfx(int on);          /* kept for the same host API */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever rh_save_dirty() says so */
uint8_t        *rh_save_data(void);
uint32_t        rh_save_size(void);
int             rh_save_dirty(void);           /* returns 1 once after each change */
int             rh_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
