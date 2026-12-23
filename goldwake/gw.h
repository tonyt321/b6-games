/* Goldwake engine: an original river gold dredge game in plain C99.
 * No libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer.
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef GOLDWAKE_H
#define GOLDWAKE_H
#include <stdint.h>

#define GW_W 320
#define GW_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define GW_CENTER 0x01  /* centre: drop or lift the anchor; select in menus */
#define GW_LEFT   0x02  /* back (<<): pause; go back in menus */
#define GW_RIGHT  0x04  /* forward (>>): river map */
#define GW_PLAY   0x08  /* play/pause (bottom): start or stop the winch once it is built; confirm in menus */
/* The top MENU button is not used.
 * The wheel: call gw_wheel(n) with n ticks, positive = clockwise (swings the buckets clockwise).
 * Scale ticks so one full turn of the wheel is GW_WHEEL_TICKS. */
#define GW_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { GSND_NONE, GSND_MENU, GSND_SCOOP, GSND_CLANK, GSND_COIN, GSND_UPGRADE, GSND_LOG, GSND_CHEST, GSND_ANCHOR,
       GSND_WINCH, GSND_GATE, GSND_DENY, GSND_GLINT, GSND_TOAST, GSND_BAY, NGSND };

void            gw_init(uint32_t seed);
void            gw_wheel(int ticks);            /* add wheel movement since last tick */
/* buttons = currently held buttons, dt = seconds since last call (clamped inside) */
void            gw_tick(uint32_t buttons, float dt);
const uint8_t  *gw_framebuffer(void);          /* GW_W*GW_H palette indices, row major */
const uint32_t *gw_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *gw_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             gw_next_sound(void);           /* pops one cue, GSND_NONE when empty */

/* Partial screen updates. After gw_tick, gw_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (16x16 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after gw_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } GwRect;
int             gw_dirty_rects(GwRect *out, int max);
void            gw_force_full(void);
void            gw_set_lowfx(int on);          /* fewer sparkles and particles, for slow displays */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever gw_save_dirty() says so */
uint8_t        *gw_save_data(void);
uint32_t        gw_save_size(void);
int             gw_save_dirty(void);           /* returns 1 once after each change */
int             gw_save_urgent(void);          /* returns 1 once at a good moment to save right away (pause, upgrade, gate) */
int             gw_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
