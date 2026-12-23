/* Hoopdrift engine: press to shoot when the swinging arrow points the ball into the hoop. Plain C99, no libc, no heap.
 * Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef HD_GAME_H
#define HD_GAME_H
#include <stdint.h>

#define HD_W 320
#define HD_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define HD_CENTER 0x01  /* centre: press to shoot; select in menus */
#define HD_LEFT   0x02  /* back (<<): pause; go back in menus */
#define HD_RIGHT  0x04  /* forward (>>): not used */
#define HD_PLAY   0x08  /* play/pause (bottom): same as centre; confirm in menus */
/* The top MENU button is not used. The wheel only scrolls menus; playing needs one button.
 * Call hd_wheel(n) with n ticks, positive = clockwise. Scale ticks so one full turn is HD_WHEEL_TICKS. */
#define HD_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { HDS_NONE, HDS_MENU, HDS_TOSS, HDS_CATCH, HDS_PERFECT, HDS_GOOD, HDS_WRONG, HDS_SPLAT, HDS_SERVE,
       HDS_WIN, HDS_LOSE, HDS_STAR, HDS_UNLOCK, HDS_POUR, HDS_DENY, HDS_CLEAR, NHDS };

void            hd_init(uint32_t seed);
void            hd_wheel(int ticks);
void            hd_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *hd_framebuffer(void);          /* HD_W*HD_H palette indices, row major */
const uint32_t *hd_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *hd_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             hd_next_sound(void);           /* pops one cue, HDS_NONE when empty */
int             hd_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After hd_tick, hd_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after hd_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } HDRect;
int             hd_dirty_rects(HDRect *out, int max);
void            hd_force_full(void);
void            hd_set_lowfx(int on);          /* kept for the same host API */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever hd_save_dirty() says so */
uint8_t        *hd_save_data(void);
uint32_t        hd_save_size(void);
int             hd_save_dirty(void);           /* returns 1 once after each change */
int             hd_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
