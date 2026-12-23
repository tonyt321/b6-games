/* Hookloft engine: an original one-button rope swing game in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer.
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef HOOKLOFT_H
#define HOOKLOFT_H
#include <stdint.h>

#define HL_W 320
#define HL_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define HL_CENTER 0x01  /* centre: jump, throw the rope, let go; select in menus */
#define HL_LEFT   0x02  /* back (<<): pause; go back in menus */
#define HL_RIGHT  0x04  /* forward (>>): next page in menus */
#define HL_PLAY   0x08  /* play/pause (bottom): same as centre; confirm in menus */
/* The top MENU button is not used.
 * The wheel: call hl_wheel(n) with n ticks, positive = clockwise (climbs up the rope, which swings faster).
 * The wheel is optional in play: every stage can be finished with the button alone.
 * Scale ticks so one full turn of the wheel is HL_WHEEL_TICKS. */
#define HL_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { HSND_NONE, HSND_MENU, HSND_JUMP, HSND_GRAB, HSND_RELEASE, HSND_MISS, HSND_SEED, HSND_ACORN, HSND_LAND,
       HSND_CLEAR, HSND_FALL, HSND_CREAK, HSND_BREAK, HSND_CLIMB, HSND_OVER, HSND_BEST, HSND_UNLOCK, NHSND };

void            hl_init(uint32_t seed);
void            hl_wheel(int ticks);            /* add wheel movement since the last tick */
/* buttons = currently held buttons, dt = seconds since the last call (clamped inside) */
void            hl_tick(uint32_t buttons, float dt);
const uint8_t  *hl_framebuffer(void);          /* HL_W*HL_H palette indices, row major */
const uint32_t *hl_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *hl_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             hl_next_sound(void);           /* pops one cue, HSND_NONE when empty */
int             hl_music(void);                /* which tune fits now: 0 none, 1 menus, 2..5 the four lofts */

/* Partial screen updates. After hl_tick, hl_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after hl_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } HlRect;
int             hl_dirty_rects(HlRect *out, int max);
void            hl_force_full(void);
void            hl_set_lowfx(int on);          /* no dust motes or hook glow, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever hl_save_dirty() says so */
uint8_t        *hl_save_data(void);
uint32_t        hl_save_size(void);
int             hl_save_dirty(void);           /* returns 1 once after each change */
int             hl_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
