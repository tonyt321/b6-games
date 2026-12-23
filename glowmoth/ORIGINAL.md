# Glowmoth

An original pixel-art one-button flying game for a 320x240 screen and an iPod-style click wheel.
Wick the glowmoth flies home across Hush Marsh at night. Press to flap, let go to sink, and slip through
the gaps between giant reeds. Each reed you pass is a point.

The whole game is one C file, `c/gm.c` (with `c/gm.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10).

## The game
- One button. Flights last from a few seconds to a few minutes.
- Four stages in one flight: Dusk Shallows, Deep Night (10), Mistway (25, the reeds start to sway) and Starfall (50).
  The gaps narrow and the reeds speed up as you go.
- Glow motes float in some gaps. Glow is kept forever and wakes six moth colours:
  Ember (start), Rosehip (20), Frost (50), Nightshade (100), Lagoon (180), Moonlit (300). Spin the wheel on the title to pick one.
- Best score, total glow, runs and reeds passed are saved by themselves (28 bytes).

## Controls (click wheel; the MENU button is never used, and play never needs two inputs at once)
| Input | Flying | Menus |
|---|---|---|
| Play/pause or centre | flap | confirm |
| Spin the wheel | (not used) | pick a moth colour, scroll |
| Back (<<) | pause | go back |
| Forward (>>) | (not used) | how to play (title) |

## Partial screen updates
The sky never scrolls. Reeds slide over a still backdrop and are drawn so that their inside looks the same at
every x, so only their edges and tips change as they move. Reed joints sit at fixed screen rows, so a swaying
reed only changes near its tip. `gm_dirty_rects` compares 8x8 tiles with the last frame and merges them into
rectangles; the ESP32 sketch sends only those.

Measured with `./gmtest dirty` (60 fps steps): about 10% of the screen per frame flying in Dusk Shallows,
11% in Deep Night, 12% in Mistway, 13% in Starfall (worst frame 17%), 1% waiting to start, 2% on the title.
No frame was ever wrong in the copy check. Not tried on real hardware yet.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/glowmoth_esp32/glowmoth_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `gm.c` and `gm.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). Sound effects play on the piezo; the music is in the web version only.

## Web build
`sh build.sh` compiles `c/gm.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone, tap the screen, the centre or the bottom of the drawn wheel to flap. On a computer: Space, Up or Enter flap,
Esc pauses, Left/Right pick a moth, Tab shows how to play.

## Desktop test runner
`gcc -std=c99 -DGM_TEST -O2 c/gm.c c/test/host.c -lm -o gmtest`, then `./gmtest shots <dir>` (14 screenshots as PPM),
`./gmtest bot x 14` (autopilot with 14 px of aim error plays 40 flights), `./gmtest dirty` (partial updates and a copy check).
Autopilot results: 14 px error averages 51 points, 25 px error averages 17.
