/* Threadlight engine: keep the spark on the winding thread: spin the wheel to slide it.
 * Plain C99, no libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef TL_GAME_H
#define TL_GAME_H
#include <stdint.h>

#define TL_W 320
#define TL_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define TL_CENTER 0x01  /* centre: confirm in menus (not used while playing) */
#define TL_LEFT   0x02  /* back (<<): pause; go back in menus */
#define TL_RIGHT  0x04  /* forward (>>): not used */
#define TL_PLAY   0x08  /* play/pause (bottom): confirm in menus (not used while playing) */
/* The top MENU button is not used.
 * Playing uses the wheel only: spin to slide the spark left and right.
 * Call tl_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is TL_WHEEL_TICKS. */
#define TL_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { TLSND_NONE, TLSND_MENU, TLSND_POINT, TLSND_BONUS, TLSND_HIT, TLSND_OVER, TLSND_BEST, TLSND_START, TLSND_WARN, TLSND_GROW, NTLSND };

void            tl_init(uint32_t seed);
void            tl_wheel(int ticks);            /* add wheel movement since the last tick */
void            tl_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *tl_framebuffer(void);          /* TL_W*TL_H palette indices, row major */
const uint32_t *tl_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *tl_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             tl_next_sound(void);           /* pops one cue, TLSND_NONE when empty */
int             tl_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After tl_tick, tl_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after tl_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } TLRect;
int             tl_dirty_rects(TLRect *out, int max);
void            tl_force_full(void);
void            tl_set_lowfx(int on);          /* kept for the same host API */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever tl_save_dirty() says so */
uint8_t        *tl_save_data(void);
uint32_t        tl_save_size(void);
int             tl_save_dirty(void);           /* returns 1 once after each change */
int             tl_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
