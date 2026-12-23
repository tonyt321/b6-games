/* Puffrise engine: guard a rising balloon: spin the wheel to move the shield round it.
 * Plain C99, no libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef PF_GAME_H
#define PF_GAME_H
#include <stdint.h>

#define PF_W 320
#define PF_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define PF_CENTER 0x01  /* centre: confirm in menus (not used while playing) */
#define PF_LEFT   0x02  /* back (<<): pause; go back in menus */
#define PF_RIGHT  0x04  /* forward (>>): not used */
#define PF_PLAY   0x08  /* play/pause (bottom): confirm in menus (not used while playing) */
/* The top MENU button is not used.
 * Playing uses the wheel only: spin to move the shield round the balloon (one wheel turn = once round).
 * Call pf_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is PF_WHEEL_TICKS. */
#define PF_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { PFSND_NONE, PFSND_MENU, PFSND_POINT, PFSND_BONUS, PFSND_HIT, PFSND_OVER, PFSND_BEST, PFSND_START, PFSND_WARN, PFSND_GROW, NPFSND };

void            pf_init(uint32_t seed);
void            pf_wheel(int ticks);            /* add wheel movement since the last tick */
void            pf_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *pf_framebuffer(void);          /* PF_W*PF_H palette indices, row major */
const uint32_t *pf_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *pf_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             pf_next_sound(void);           /* pops one cue, PFSND_NONE when empty */
int             pf_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After pf_tick, pf_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after pf_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } PFRect;
int             pf_dirty_rects(PFRect *out, int max);
void            pf_force_full(void);
void            pf_set_lowfx(int on);          /* kept for the same host API */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever pf_save_dirty() says so */
uint8_t        *pf_save_data(void);
uint32_t        pf_save_size(void);
int             pf_save_dirty(void);           /* returns 1 once after each change */
int             pf_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
