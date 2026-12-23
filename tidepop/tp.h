/* Tidepop engine: an original aim-and-pop colour matching game in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer.
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef TIDEPOP_H
#define TIDEPOP_H
#include <stdint.h>

#define TP_W 320
#define TP_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define TP_CENTER 0x01  /* centre: shoot; select in menus */
#define TP_LEFT   0x02  /* back (<<): pause; go back in menus */
#define TP_RIGHT  0x04  /* forward (>>): swap your pearl with the next one; next area on the map */
#define TP_PLAY   0x08  /* play/pause (bottom): shoot; confirm in menus */
/* The top MENU button is not used.
 * The wheel: call tp_wheel(n) with n ticks, positive = clockwise (aims to the right).
 * Scale ticks so one full turn of the wheel is TP_WHEEL_TICKS. */
#define TP_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { TSND_NONE, TSND_MENU, TSND_FIRE, TSND_BOUNCE, TSND_STICK, TSND_POP, TSND_BIGPOP, TSND_DROP, TSND_BABY,
       TSND_REEF, TSND_WARN, TSND_WIN, TSND_LOSE, TSND_STAR, TSND_RANK, TSND_SPARK, TSND_PRISM, TSND_SWAP,
       TSND_DENY, TSND_ICE, NTSND };

void            tp_init(uint32_t seed);
void            tp_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            tp_tick(uint32_t buttons, float dt);
const uint8_t  *tp_framebuffer(void);          /* TP_W*TP_H palette indices, row major */
const uint32_t *tp_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *tp_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             tp_next_sound(void);           /* pops one cue, TSND_NONE when empty */
int             tp_music(void);                /* which tune fits now: 0 none, 1 title, 2..7 the six areas, 8 deep tide */

/* Partial screen updates. After tp_tick, tp_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after tp_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } TpRect;
int             tp_dirty_rects(TpRect *out, int max);
void            tp_force_full(void);
void            tp_set_lowfx(int on);          /* no moving aim dots or bubbles, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever tp_save_dirty() says so */
uint8_t        *tp_save_data(void);
uint32_t        tp_save_size(void);
int             tp_save_dirty(void);           /* returns 1 once after each change */
int             tp_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
