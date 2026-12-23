/* Skiploop engine: press to jump each time the turning rope comes round under your feet. Plain C99, no libc, no heap.
 * Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef SQ_GAME_H
#define SQ_GAME_H
#include <stdint.h>

#define SQ_W 320
#define SQ_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define SQ_CENTER 0x01  /* centre: press to jump; select in menus */
#define SQ_LEFT   0x02  /* back (<<): pause; go back in menus */
#define SQ_RIGHT  0x04  /* forward (>>): not used */
#define SQ_PLAY   0x08  /* play/pause (bottom): same as centre; confirm in menus */
/* The top MENU button is not used. The wheel only scrolls menus; playing needs one button.
 * Call sq_wheel(n) with n ticks, positive = clockwise. Scale ticks so one full turn is SQ_WHEEL_TICKS. */
#define SQ_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { SQS_NONE, SQS_MENU, SQS_TOSS, SQS_CATCH, SQS_PERFECT, SQS_GOOD, SQS_WRONG, SQS_SPLAT, SQS_SERVE,
       SQS_WIN, SQS_LOSE, SQS_STAR, SQS_UNLOCK, SQS_POUR, SQS_DENY, SQS_CLEAR, NSQS };

void            sq_init(uint32_t seed);
void            sq_wheel(int ticks);
void            sq_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *sq_framebuffer(void);          /* SQ_W*SQ_H palette indices, row major */
const uint32_t *sq_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *sq_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             sq_next_sound(void);           /* pops one cue, SQS_NONE when empty */
int             sq_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After sq_tick, sq_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after sq_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } SQRect;
int             sq_dirty_rects(SQRect *out, int max);
void            sq_force_full(void);
void            sq_set_lowfx(int on);          /* kept for the same host API */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever sq_save_dirty() says so */
uint8_t        *sq_save_data(void);
uint32_t        sq_save_size(void);
int             sq_save_dirty(void);           /* returns 1 once after each change */
int             sq_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
