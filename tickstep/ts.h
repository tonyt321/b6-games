/* Tickstep engine: a one-button stair climbing game in plain C99. An arrow over the climber flips left
 * and right on a steady beat; press to step up onto the next stair the way it points, before the
 * stairs crumble away from below. No libc needed, no heap. 320x240 8-bit framebuffer, 32 colours. */
#ifndef TICKSTEP_H
#define TICKSTEP_H
#include <stdint.h>

#define TS_W 320
#define TS_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define TS_CENTER 0x01  /* centre: the one game button; select in menus */
#define TS_LEFT   0x02  /* back (<<): pause; go back in menus */
#define TS_RIGHT  0x04  /* forward (>>): not used */
#define TS_PLAY   0x08  /* play/pause (bottom): the same game button; confirm in menus */
/* The top MENU button is not used. The wheel only scrolls menus; playing needs one button.
 * Call ts_wheel(n) with n ticks, positive = clockwise. Scale ticks so one full turn is TS_WHEEL_TICKS. */
#define TS_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { TSSND_NONE, TSSND_MENU, TSSND_ACT, TSSND_LAND, TSSND_SCORE, TSSND_GEM, TSSND_CRASH, TSSND_OVER, TSSND_BEST, TSSND_STAGE, TSSND_TICK, NTSSND };

void            ts_init(uint32_t seed);
void            ts_wheel(int ticks);            /* add wheel movement since the last tick */
void            ts_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *ts_framebuffer(void);          /* TS_W*TS_H palette indices, row major */
const uint32_t *ts_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *ts_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             ts_next_sound(void);           /* pops one cue, TSSND_NONE when empty */
int             ts_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After ts_tick, ts_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call or after ts_force_full(). If the changes
 * need more than max rectangles it sends one band per changed tile row instead. */
typedef struct { uint16_t x, y, w, h; } TsRect;
int             ts_dirty_rects(TsRect *out, int max);
void            ts_force_full(void);
void            ts_set_lowfx(int on);          /* kept for the same host API */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever ts_save_dirty() says so */
uint8_t        *ts_save_data(void);
uint32_t        ts_save_size(void);
int             ts_save_dirty(void);           /* returns 1 once after each change */
int             ts_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
