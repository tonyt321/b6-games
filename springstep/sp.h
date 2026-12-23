/* Springstep engine: an original one-button rhythm runner in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer.
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef SPRINGSTEP_H
#define SPRINGSTEP_H
#include <stdint.h>

#define SP_W 320
#define SP_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define SP_CENTER 0x01  /* centre: jump (hold to keep jumping); select in menus */
#define SP_LEFT   0x02  /* back (<<): pause; go back in menus */
#define SP_RIGHT  0x04  /* forward (>>): start a song in practice mode */
#define SP_PLAY   0x08  /* play/pause (bottom): jump too; confirm in menus */
/* The top MENU button is not used.
 * The wheel only scrolls menus: call sp_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is SP_WHEEL_TICKS. */
#define SP_WHEEL_TICKS 48

/* Sound. sp_next_sound() returns one of these cues, or a music note:
 *   1000 + midi  melody note (a music-box pluck; a piezo can play just these)
 *   2000 + midi  bass note
 *   3000 kick drum, 3001 hi-hat tick */
enum { SSND_NONE, SSND_MENU, SSND_OK, SSND_BACK, SSND_CRASH, SSND_PAD, SSND_RING, SSND_PORTAL, SSND_COG,
       SSND_CLEAR, SSND_FLAG, SSND_UNLOCK, SSND_DENY, NSSND };

void            sp_init(uint32_t seed);
void            sp_wheel(int ticks);            /* add wheel movement since last tick */
/* buttons = currently held buttons, dt = seconds since last call (clamped inside) */
void            sp_tick(uint32_t buttons, float dt);
const uint8_t  *sp_framebuffer(void);          /* SP_W*SP_H palette indices, row major */
const uint32_t *sp_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *sp_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             sp_next_sound(void);           /* pops one cue, SSND_NONE when empty */
int             sp_playing(void);              /* 1 while a song is being played (the wheel is not needed then) */

/* Partial screen updates: after sp_tick, sp_dirty_rects fills out[] with the screen areas that changed
 * since the previous call (16x16 tiles merged into rectangles) and returns how many. It returns one
 * full-screen rectangle on the first call, after sp_force_full(), or when more than max would be needed. */
typedef struct { uint16_t x, y, w, h; } SpRect;
int             sp_dirty_rects(SpRect *out, int max);
void            sp_force_full(void);
void            sp_set_lowfx(int on);          /* fewer particles, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever sp_save_dirty() says so */
uint8_t        *sp_save_data(void);
uint32_t        sp_save_size(void);
int             sp_save_dirty(void);           /* returns 1 once after each change */
int             sp_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
