/* Linesong engine: an original fishing game for a 320x240 screen and an iPod-style click wheel.
 * Plain C99, whole numbers only, no libc needed, no heap. It draws into a 320x240 8-bit frame.
 * The host (B6 player, ESP32, web page, desktop) feeds buttons, wheel steps and time, and shows the frame. */
#ifndef LINESONG_H
#define LINESONG_H
#include <stdint.h>
#define LS_W 320
#define LS_H 240
/* Buttons, OR them together: */
#define LS_CENTER 0x01  /* cast, strike, net; choose in menus */
#define LS_LEFT   0x02  /* back (<<): pause; go back in menus */
#define LS_RIGHT  0x04  /* forward (>>): next page in menus */
#define LS_PLAY   0x08  /* same as centre */
/* The wheel: ls_wheel(n), positive = clockwise = wind line in. One full turn is LS_WHEEL_TICKS. */
#define LS_WHEEL_TICKS 48
enum { LSND_NONE, LSND_MENU, LSND_CAST, LSND_SPLASH, LSND_NIBBLE, LSND_BITE, LSND_HOOK, LSND_CLICK, LSND_SCREAM, LSND_SNAP,
       LSND_TEAR, LSND_ESCAPE, LSND_LAND, LSND_NEW, LSND_SHINY, LSND_READ, LSND_BUY, LSND_DENY, LSND_JUMP, LSND_THUD, NLSND };
void            ls_init(uint32_t seed);
void            ls_wheel(int ticks);
void            ls_tick(uint32_t buttons, float dt);        /* dt in seconds */
void            ls_tick_ms(uint32_t buttons, int ms);       /* the same, without floats */
const uint8_t  *ls_framebuffer(void);
const uint32_t *ls_palette(void);                           /* 64 entries 0xRRGGBB; changes with place, hour and weather */
const uint16_t *ls_palette565(void);
int             ls_next_sound(void);
int             ls_music(void);                             /* 0 none, 1 menus, 2.. one per water */
int             ls_tone(void);                              /* how hard the line sings now, 0..255 */
typedef struct { uint16_t x, y, w, h; } LsRect;
int             ls_dirty_rects(LsRect *out, int max);       /* what changed since the last call */
void            ls_force_full(void);
uint8_t        *ls_save_data(void);
uint32_t        ls_save_size(void);
int             ls_save_dirty(void);
int             ls_load(const uint8_t *data, uint32_t size);
#endif
