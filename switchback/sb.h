/* Switchback engine: a one-button path runner in plain C99. A marble rolls along a narrow zigzag
 * walkway of blocks; each press swaps it between the two diagonal directions. No libc needed, no heap.
 * Renders into a 320x240 8-bit indexed framebuffer (32 colours). The host feeds buttons and time. */
#ifndef SWITCHBACK_H
#define SWITCHBACK_H
#include <stdint.h>

#define SB_W 320
#define SB_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define SB_CENTER 0x01  /* centre: the one game button; select in menus */
#define SB_LEFT   0x02  /* back (<<): pause; go back in menus */
#define SB_RIGHT  0x04  /* forward (>>): not used */
#define SB_PLAY   0x08  /* play/pause (bottom): the same game button; confirm in menus */
/* The top MENU button is not used. The wheel only scrolls menus; playing needs one button.
 * Call sb_wheel(n) with n ticks, positive = clockwise. Scale ticks so one full turn is SB_WHEEL_TICKS. */
#define SB_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { SBSND_NONE, SBSND_MENU, SBSND_ACT, SBSND_LAND, SBSND_SCORE, SBSND_GEM, SBSND_CRASH, SBSND_OVER, SBSND_BEST, SBSND_STAGE, SBSND_TICK, NSBSND };

void            sb_init(uint32_t seed);
void            sb_wheel(int ticks);            /* add wheel movement since the last tick */
void            sb_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *sb_framebuffer(void);          /* SB_W*SB_H palette indices, row major */
const uint32_t *sb_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *sb_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             sb_next_sound(void);           /* pops one cue, SBSND_NONE when empty */
int             sb_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After sb_tick, sb_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call or after sb_force_full(). If the changes
 * need more than max rectangles it sends one band per changed tile row instead. */
typedef struct { uint16_t x, y, w, h; } SbRect;
int             sb_dirty_rects(SbRect *out, int max);
void            sb_force_full(void);
void            sb_set_lowfx(int on);          /* kept for the same host API */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever sb_save_dirty() says so */
uint8_t        *sb_save_data(void);
uint32_t        sb_save_size(void);
int             sb_save_dirty(void);           /* returns 1 once after each change */
int             sb_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
