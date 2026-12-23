/* Scrapwing engine: a launch-and-upgrade flying game in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer.
 * The host (ESP32, web, desktop) feeds buttons and time, and shows the frame. */
#ifndef SCRAPWING_H
#define SCRAPWING_H
#include <stdint.h>

#define SW_W 320
#define SW_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define SW_CENTER 0x01  /* centre button: select; hold to boost in flight */
#define SW_LEFT   0x02  /* back / rewind:  go back; hold for slow motion in flight */
#define SW_RIGHT  0x04  /* forward:        next page; hold the grapple hook in flight */
#define SW_PLAY   0x08  /* play/pause (bottom): enter/confirm; nitro in flight */
/* The top MENU button is not used. Left + right together pauses a flight.
 * The wheel: call sw_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is SW_WHEEL_TICKS. */
#define SW_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { SND_NONE, SND_MENU, SND_BUY, SND_LAUNCH, SND_PERFECT, SND_NUT, SND_RING, SND_SKIP, SND_THUD,
       SND_LOOP, SND_HONK, SND_BOING, SND_ZAP, SND_PORTAL, SND_WORM, SND_WHALE, SND_HOOK, SND_FLING,
       SND_NITRO, SND_OVERDRIVE, SND_FUEL, SND_POP, SND_CLANG, SND_CRASH, SND_GHOST, SND_DENY };

void            sw_init(uint32_t seed);
/* buttons = currently held buttons, dt = seconds since last call (clamped inside) */
void            sw_wheel(int ticks);            /* add wheel movement since last tick */
void            sw_tick(uint32_t buttons, float dt);
const uint8_t  *sw_framebuffer(void);          /* SW_W*SW_H palette indices, row major */
const uint32_t *sw_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *sw_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             sw_next_sound(void);           /* pops one cue, SND_NONE when empty */

/* Partial screen updates. After sw_tick, sw_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * Send only those to the display. It returns one full-screen rectangle on the first call,
 * after sw_force_full(), or when more than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } SwRect;
int             sw_dirty_rects(SwRect *out, int max);
void            sw_force_full(void);
/* Low effects: drops the full-screen speed streaks so fewer tiles change each frame (use on slow displays). */
void            sw_set_lowfx(int on);

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever sw_save_dirty() says so */
uint8_t        *sw_save_data(void);
uint32_t        sw_save_size(void);
int             sw_save_dirty(void);           /* returns 1 once after each change */
int             sw_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
