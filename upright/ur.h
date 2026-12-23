/* Upright engine: hold to charge, let go to flip a bottle onto tables and shelves so it lands standing. Plain C99, no libc, no heap.
 * Renders into a 320x240 8-bit indexed framebuffer (32 colours).
 * The host (ESP32, web, desktop) feeds buttons, wheel ticks and time, and shows the frame. */
#ifndef UR_GAME_H
#define UR_GAME_H
#include <stdint.h>

#define UR_W 320
#define UR_H 240

/* Controls are an iPod-style click wheel. Buttons, OR them together: */
#define UR_CENTER 0x01  /* centre: hold to charge the flick, let go to flip the bottle; select in menus */
#define UR_LEFT   0x02  /* back (<<): pause; go back in menus */
#define UR_RIGHT  0x04  /* forward (>>): not used */
#define UR_PLAY   0x08  /* play/pause (bottom): same as centre; confirm in menus */
/* The top MENU button is not used. The wheel only scrolls menus; playing needs one button.
 * Call ur_wheel(n) with n ticks, positive = clockwise. Scale ticks so one full turn is UR_WHEEL_TICKS. */
#define UR_WHEEL_TICKS 48

/* sound cues the host may play (optional) */
enum { URS_NONE, URS_MENU, URS_TOSS, URS_CATCH, URS_PERFECT, URS_GOOD, URS_WRONG, URS_SPLAT, URS_SERVE,
       URS_WIN, URS_LOSE, URS_STAR, URS_UNLOCK, URS_POUR, URS_DENY, URS_CLEAR, NURS };

void            ur_init(uint32_t seed);
void            ur_wheel(int ticks);
void            ur_tick(uint32_t buttons, float dt); /* buttons = currently held, dt = seconds since the last call */
const uint8_t  *ur_framebuffer(void);          /* UR_W*UR_H palette indices, row major */
const uint32_t *ur_palette(void);              /* 32 entries, 0xRRGGBB */
const uint16_t *ur_palette565(void);           /* 32 entries, RGB565 for TFT displays */
int             ur_next_sound(void);           /* pops one cue, URS_NONE when empty */
int             ur_music(void);                /* which tune fits now: 0 none, 1 title, 2 playing */

/* Partial screen updates. After ur_tick, ur_dirty_rects fills out[] with the screen areas that
 * changed since the previous call (8x8 tiles, merged into rectangles) and returns how many.
 * It returns one full-screen rectangle on the first call, after ur_force_full(), or when more
 * than max rectangles would be needed. */
typedef struct { uint16_t x, y, w, h; } URRect;
int             ur_dirty_rects(URRect *out, int max);
void            ur_force_full(void);
void            ur_set_lowfx(int on);          /* kept for the same host API */

/* saving: the host stores these bytes (NVS, localStorage, a file) whenever ur_save_dirty() says so */
uint8_t        *ur_save_data(void);
uint32_t        ur_save_size(void);
int             ur_save_dirty(void);           /* returns 1 once after each change */
int             ur_load(const uint8_t *data, uint32_t size); /* 1 if accepted */
#endif
