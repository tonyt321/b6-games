# Curlworm

A smooth worm in a walled garden. It never stops moving.

The whole game is one C file, `c/cu.c` (with `c/cu.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, menus at double size).

## How it plays
- **Spin the wheel to turn the worm's head.** One full turn of the wheel turns it all the way round, so your thumb on the wheel points the way it goes. It turns at most about 300 degrees a second, so a quick spin is followed smoothly.
- Red berries are +1 and make it longer. Now and then a gold berry shows for 7 seconds: +5 and longer still.
- Bumping the hedge or biting your own body ends the run.
- The worm gets a little faster as it grows. Berries never appear right next to the hedge, on the worm or on top of each other.
- The best score is saved (and the longest worm).

## Controls (click wheel only; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | steers (see above) | scroll |
| Play/pause or centre | not used | pick |
| Back (<<) | pause | go back |

Playing uses only the wheel, so nothing ever needs two inputs at once.

## Partial screen updates
Each frame is drawn in full into the framebuffer, then `cu_dirty_rects()` compares 8x8 tiles with the last frame and
returns only the changed ones, merged into rectangles; the ESP32 sketch sends only those. Measured with `./cutest dirty`
(an autopilot playing at 60 frames a second):

| What is happening | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Playing, first 40 seconds | 0.7% | 4% |
| Longer worm | 0.6% | 4% (44% once, the game-over panel) |
| Title screen, idle | 0% | 0% |

A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play testing
Three rounds of autopilot play (a player model that replans every 0.12-0.25 s using the worm's real turning circle and aims off a little), with fixes after each:
1. Berries 16 px from the hedge were nasty to reach because of the turning circle: now at least 24 px away. The worm grew and sped up too quickly: eased. Pictures of every ending showed real bumps and bites, no false ones.
2. A gold berry could land on the red one: fixed.
3. Slow frames are split into short steps; checked at 20 fps too. Memory checker clean. Spinning nonstop just circles in place (no score, no harm).

Now: a typical run is 1-2 minutes, like most worm games.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/curlworm_esp32/curlworm_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `cu.c` and `cu.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes. A slow frame is played as several
short steps inside the engine, so a low frame rate can't make things pass through each other.
Not yet tried on real hardware; the sketch was only checked against stand-in headers.

## Web build
`sh build.sh` compiles `c/cu.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb. On a computer: Left/Right (or the mouse wheel) steer, Enter picks, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DCU_TEST -O2 c/cu.c c/test/host.c -lm -o cutest`, then (with a `shots` folder) `./cutest shots`,
`./cutest dirty` (the table above), `./cutest bot 0.5 10` (a player model with that much sloppiness plays 10 games),
`./cutest abuse` (no input, random mashing, spinning one way, swaying). `FPS=20` runs at a lower frame rate; `DEATHS=1` saves a picture of each ending.
