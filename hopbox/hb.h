/* Hopbox engine: a one-button runner in plain C99. A little box slides on by itself; press to jump
 * spikes, pits and blocks, hold to keep jumping. No libc needed, no heap. Renders into a 320x240
 * 8-bit indexed framebuffer (32 colours). The host (ESP32, web, desktop) feeds buttons and time. */
#ifndef HOPBOX_H
#define HOPBOX_H
#include <stdint.h>

#define HB_W 320
#define HB_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define HB_CENTER 0x01  /* centre: the one game button; select in menus */
#define HB_LEFT   0x02  /* back (<<): pause; go back in menus */
#define HB_RIGHT  0x04  /* forward (>>): not used */
#define HB_PLAY   0x08  /* play/pause (bottom): the same game button; confirm in menus */
/* The top MENU button is not used. The wheel only scrolls menus; playing needs one button.
 * Call hb_wheel(n) with n ticks, positive = clockwise. Scale ticks so one full turn is HB_WHEEL_TICKS. */
#define HB_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { HBSND_NONE, HBSND_MENU, HBSND_ACT, HBSND_LAND, HBSND_SCORE, HBSND_GEM, HBSND_CRASH, HBSND_OVER, HBSND_BEST, HBSND_STAGE, HBSND_TICK, NHBSND };

void            hb_init(uint32_t seed);
void            hb_wheel(int ticks);            /* add wheel movement since the last tick */
void            hb_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *hb_framebuffer(void);          /* HB_W*HB_H palette indices, row major */
const uint32_t *hb_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *hb_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             hb_next_sound(void);           /* pops one cue, HBSND_NONE when empty */
int             hb_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After hb_tick, hb_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call or after hb_force_full(). If the changes
 * need more than max rectangles it sends one band per changed tile row instead. */
typedef struct { uint16_t x, y, w, h; } HbRect;
int             hb_dirty_rects(HbRect *out, int max);
void            hb_force_full(void);
void            hb_set_lowfx(int on);          /* kept for the same host API */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever hb_save_dirty() says so */
uint8_t        *hb_save_data(void);
uint32_t        hb_save_size(void);
int             hb_save_dirty(void);           /* returns 1 once after each change */
int             hb_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
