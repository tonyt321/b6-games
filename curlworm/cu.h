/* Curlworm engine: a smooth worm in a garden: spin the wheel to turn its head.
 * Plain C99, no libc needed, no heap. Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef CU_GAME_H
#define CU_GAME_H
#include <stdint.h>

#define CU_W 320
#define CU_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define CU_CENTER 0x01  /* centre: confirm in menus (not used while playing) */
#define CU_LEFT   0x02  /* back (<<): pause; go back in menus */
#define CU_RIGHT  0x04  /* forward (>>): not used */
#define CU_PLAY   0x08  /* play/pause (bottom): confirm in menus (not used while playing) */
/* The top MENU button is not used.
 * Playing uses the wheel only: spin to turn the worm's head (one wheel turn = one full turn).
 * Call cu_wheel(n) with n ticks, positive = clockwise.
 * Scale ticks so one full turn of the wheel is CU_WHEEL_TICKS. */
#define CU_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { CUSND_NONE, CUSND_MENU, CUSND_POINT, CUSND_BONUS, CUSND_HIT, CUSND_OVER, CUSND_BEST, CUSND_START, CUSND_WARN, CUSND_GROW, NCUSND };

void            cu_init(uint32_t seed);
void            cu_wheel(int ticks);            /* add wheel movement since the last tick */
void            cu_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *cu_framebuffer(void);          /* CU_W*CU_H palette indices, row major */
const uint32_t *cu_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *cu_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             cu_next_sound(void);           /* pops one cue, CUSND_NONE when empty */
int             cu_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After cu_tick, cu_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after cu_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } CURect;
int             cu_dirty_rects(CURect *out, int max);
void            cu_force_full(void);
void            cu_set_lowfx(int on);          /* kept for the same host API */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever cu_save_dirty() says so */
uint8_t        *cu_save_data(void);
uint32_t        cu_save_size(void);
int             cu_save_dirty(void);           /* returns 1 once after each change */
int             cu_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
