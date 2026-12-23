# Cloudmason

An original pixel-art one-button tower stacking game for a 320x240 screen and an iPod-style click wheel.
Tuck the mole wants to see above the clouds. A stone slab slides back and forth with Tuck riding on it;
press to drop it. Whatever hangs past the floor below is trimmed off, so the next slab is smaller.

The whole game is one C file, `c/cm.c` (with `c/cm.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10).

## The game
- One button. A tower takes from under a minute to a few minutes.
- Perfect drops (within 3 pixels) snap into place. Three perfects in a row and the slabs grow wider again.
- The slab speeds up as you climb; from floor 26 it eases (slow at the ends, fast in the middle), and from floor 61 each slab has its own speed.
- The sky changes every page: The Meadow, High Hills, Cloud Line (20), Sunset Sky (40), Moonrise (60), Starlight (80), Edge of the Sky (100).
- Six stones wake with your best floor: Field Stone, Clay Brick (15), River Jade (30), Sunstone (50), Sky Glass (75), Moon Marble (100).
  Spin the wheel on the title to pick one.
- Best floor, perfect drops and runs are saved by themselves (28 bytes).

## Controls (click wheel; the MENU button is never used, and play never needs two inputs at once)
| Input | Building | Menus |
|---|---|---|
| Play/pause or centre | drop the slab | confirm |
| Spin the wheel | (not used) | pick a stone, scroll |
| Back (<<) | pause | go back |
| Forward (>>) | (not used) | how to play (title) |

## Partial screen updates
The view never scrolls. It jumps up one page every 10 floors, which is one full redraw. A slab looks the same at
every x (only rows change colour), so only its two ends and Tuck change while it slides. `cm_dirty_rects` compares
8x8 tiles with the last frame and merges them into rectangles; the ESP32 sketch sends only those.

Measured with `./cmtest dirty` (60 fps steps): about 1% of the screen per frame while the slab slides, at any height;
1.5% on average over 10 whole towers including drops, falling chunks and the result screen (10 full redraws in
18,583 frames, from page jumps and screen changes). No frame was ever wrong in the copy check. Not tried on real hardware yet.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/cloudmason_esp32/cloudmason_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `cm.c` and `cm.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). Sound effects play on the piezo; the music is in the web version only.

## Web build
`sh build.sh` compiles `c/cm.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone, tap the screen, the centre or the bottom of the drawn wheel to drop. On a computer: Space, Up or Enter drop,
Esc pauses, Left/Right pick a stone, Tab shows how to play.

## Desktop test runner
`gcc -std=c99 -DCM_TEST -O2 c/cm.c c/test/host.c -lm -o cmtest`, then `./cmtest shots <dir>` (screenshots as PPM),
`./cmtest bot x 9` (autopilot dropping up to 9 px off plays 40 towers), `./cmtest dirty` (partial updates and a copy check).
Autopilot results: up to 9 px off averages 27 floors, up to 14 px off averages 15.
