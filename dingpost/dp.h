/* Dingpost engine: press when the sweeping marker is at the top to ring the bell. Plain C99, no libc, no heap.
 * Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef DP_GAME_H
#define DP_GAME_H
#include <stdint.h>

#define DP_W 320
#define DP_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define DP_CENTER 0x01  /* centre: press to swing the mallet; select in menus */
#define DP_LEFT   0x02  /* back (<<): pause; go back in menus */
#define DP_RIGHT  0x04  /* forward (>>): not used */
#define DP_PLAY   0x08  /* play/pause (bottom): same as centre; confirm in menus */
/* The top MENU button is not used. The wheel only scrolls menus; playing needs one button.
 * Call dp_wheel(n) with n ticks, positive = clockwise. Scale ticks so one full turn is DP_WHEEL_TICKS. */
#define DP_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { DPS_NONE, DPS_MENU, DPS_TOSS, DPS_CATCH, DPS_PERFECT, DPS_GOOD, DPS_WRONG, DPS_SPLAT, DPS_SERVE,
       DPS_WIN, DPS_LOSE, DPS_STAR, DPS_UNLOCK, DPS_POUR, DPS_DENY, DPS_CLEAR, NDPS };

void            dp_init(uint32_t seed);
void            dp_wheel(int ticks);
void            dp_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *dp_framebuffer(void);          /* DP_W*DP_H palette indices, row major */
const uint32_t *dp_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *dp_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             dp_next_sound(void);           /* pops one cue, DPS_NONE when empty */
int             dp_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After dp_tick, dp_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after dp_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } DPRect;
int             dp_dirty_rects(DPRect *out, int max);
void            dp_force_full(void);
void            dp_set_lowfx(int on);          /* kept for the same host API */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever dp_save_dirty() says so */
uint8_t        *dp_save_data(void);
uint32_t        dp_save_size(void);
int             dp_save_dirty(void);           /* returns 1 once after each change */
int             dp_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
