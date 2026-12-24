#pragma once
#include <stdint.h>

// B6 SD app ABI v2. All callbacks run inside one foreground Tactility task.
// Menu is reserved by the host. Positive return = next timer in milliseconds,
// zero = wait for input, negative = leave the app.
enum { B6_CENTER=1, B6_NEXT=2, B6_PREVIOUS=4, B6_PLAY=8, B6_LEAVE=16, B6_HOLD_CENTER=32 };
enum { B6_CLOSE=-1, B6_SHOW_PLAYER=-2, B6_OPEN_APP=-3 };
enum { B6_IS_PLAYING, B6_IS_PAUSED, B6_VOLUME, B6_ELAPSED, B6_SET_PAUSE, B6_SET_VOLUME, B6_WHEEL_UNIT,
       B6_GAME_FRAME, // Call after a completed animation tick with 30/60, or 0 when paused.
       // Start a tone and return at once: service(B6_PLAY_TONE,B6_NOTE(hz,ms)). 100 to
       // 8000 Hz, up to 2000 ms. A new tone replaces the last one and 0 stops it.
       // Returns 1 if it sounds, 0 if the volume is off or there is no buzzer.
       B6_PLAY_TONE,
       // Games only: service(B6_FULL_SCREEN,1) gives draw() the title bar too, so
       // y=0..239 is the whole LCD. It lasts until the app closes. Returns 1, or
       // 0 or less where it is not available: keep to y=0..219 then.
       B6_FULL_SCREEN };
#define B6_NOTE(hz,ms) ((hz)|(ms)<<16)
typedef struct {
    uint32_t ms;                   // Monotonic time, wraps at 2^32 ms
    int key, delta;                // Both zero on start and timer ticks
    int (*service)(int op,int value);
    void (*list)(const char *const *items,unsigned count,unsigned selected);
    // Native RGB565, x=0..319, y=0..219 below the B6 title bar (see B6_FULL_SCREEN).
    // Mark the last rectangle of each frame. The data is copied before return.
    void (*draw)(int x,int y,int w,int h,const uint16_t *pixels,int last);
    // Per-app binary records. Return byte count, or a negative value on error.
    // load(key,NULL,0) asks for size. save(key,NULL,0) deletes the record.
    int (*load)(const char *key,void *data,unsigned capacity);
    int (*save)(const char *key,const void *data,unsigned size);
    // Return open(id) from the event handler to switch apps.
    int (*open)(const char *id);
    // Zeroed work memory that keeps its contents until the app closes. NULL
    // when the player has none to spare. It can never hold code.
    void *memory;
    uint32_t memory_size;          // B6_APP_MEMORY or what the package asks for, or 0
    // The file given to kit.py --data, checked with the app. 64-byte aligned.
    const void *data;
    uint32_t data_size;
    // Buttons down right now: B6_CENTER, B6_NEXT, B6_PREVIOUS and B6_PLAY bits.
    // Every change brings an event, with key and delta zero for a release. A
    // button that opened the app counts only once it has been released. Taps
    // also arrive as keys. Center sends its key on release, or B6_HOLD_CENTER
    // after 650 ms, but shows here at once.
    uint32_t held;
    // The file given to kit.py --assets stays on the card and can be far larger
    // than the memory. fetch() asks for a part of it and returns at once: 1, 0
    // when B6_FETCHES are waiting already (ask again later), or -1 for a bad
    // request. The bytes arrive in the background, in the order asked, in into:
    // work memory or a static variable, never the stack. *state is 0 until
    // then, 1 when they are there and -1 if the card or the file is damaged.
    // Look at it with b6_fetched(). Music gets the card first, so ask early.
    uint32_t assets_size;
    int (*fetch)(uint32_t offset,void *into,uint32_t size,int *state);
} b6_event_t;
enum { B6_APP_MEMORY=256*1024, // or up to 4 MiB with kit.py --memory
       B6_FETCHES=16 };
static inline int b6_fetched(const int *state) { return __atomic_load_n(state,__ATOMIC_ACQUIRE); }
#ifdef __cplusplus
extern "C"
#endif
int b6_event(const b6_event_t *event);
