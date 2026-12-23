/* Reelbrook engine: an original cast-and-reel fishing game in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer.
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef REELBROOK_H
#define REELBROOK_H
#include <stdint.h>

#define RB_W 320
#define RB_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define RB_CENTER 0x01  /* centre: cast, strike; select in menus */
#define RB_LEFT   0x02  /* back (<<): pause; go back in menus */
#define RB_RIGHT  0x04  /* forward (>>): next page in the journal */
#define RB_PLAY   0x08  /* play/pause (bottom): cast, strike; confirm in menus */
/* The top MENU button is not used.
 * The wheel: call rb_wheel(n) with n ticks, positive = clockwise (reels in).
 * Scale ticks so one full turn of the wheel is RB_WHEEL_TICKS. */
#define RB_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { RSND_NONE, RSND_MENU, RSND_CAST, RSND_SPLASH, RSND_NIBBLE, RSND_BITE, RSND_HOOK, RSND_CLICK, RSND_STRAIN,
       RSND_SNAP, RSND_ESCAPE, RSND_CATCH, RSND_NEW, RSND_RECORD, RSND_LEVEL, RSND_DAYEND, RSND_DENY, NRSND };

void            rb_init(uint32_t seed);
void            rb_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            rb_tick(uint32_t buttons, float dt);
const uint8_t  *rb_framebuffer(void);          /* RB_W*RB_H palette indices, row major */
const uint32_t *rb_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *rb_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             rb_next_sound(void);           /* pops one cue, RSND_NONE when empty */
int             rb_music(void);                /* which tune fits now: 0 none, 1 menus, 2..5 the four fishing spots */

/* Partial screen updates. After rb_tick, rb_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after rb_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } RbRect;
int             rb_dirty_rects(RbRect *out, int max);
void            rb_force_full(void);
void            rb_set_lowfx(int on);          /* no swimming background fish, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever rb_save_dirty() says so */
uint8_t        *rb_save_data(void);
uint32_t        rb_save_size(void);
int             rb_save_dirty(void);           /* returns 1 once after each change */
int             rb_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
