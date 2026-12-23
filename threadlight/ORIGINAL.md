# Threadlight

A glowing thread winds down the screen. A spark sits near the bottom; keep it on the thread.

The whole game is one C file, `c/tl.c` (with `c/tl.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, menus at double size).

## How it plays
- **Spin the wheel to slide the spark** left and right, 5 pixels a tick (one turn of the wheel = 240 pixels).
- Off the thread the spark's glow drains (empty after about a second); back on it, it fills up again. Empty glow ends the run.
- Gaps in the thread are safe to cross. They only come on straight stretches and always end before the next bend.
- Gold beads on the thread are +5. You also score a point per metre.
- The thread speeds up, narrows and bends harder the further you go.
- The best score is saved (and the furthest metres).

## Controls (click wheel only; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | steers (see above) | scroll |
| Play/pause or centre | not used | pick |
| Back (<<) | pause | go back |

Playing uses only the wheel, so nothing ever needs two inputs at once.

## Partial screen updates
Each frame is drawn in full into the framebuffer, then `tl_dirty_rects()` compares 8x8 tiles with the last frame and
returns only the changed ones, merged into rectangles; the ESP32 sketch sends only those. Measured with `./tltest dirty`
(an autopilot playing at 60 frames a second):

| What is happening | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Playing, first 40 seconds | 9.3% | 14% |
| Later and faster | 7.3% | 11% |
| Title screen, idle | 0% | 0% |

A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play testing
Three rounds of autopilot play (a player model that eases toward the thread a little late and a little off, and spins at most about 1.2-1.8 turns a second), with fixes after each:
1. The glow ran out in 0.6 s off the thread, which felt instant: now about 1 s. Beads were too many. A near-perfect player never lost: speed, bends and sideways speed keep rising later on.
2. A gap could carry on into a bend, so the thread came back somewhere you couldn't see: gaps now only sit on long straight stretches and end with them.
3. Slow frames are split into short steps; checked at 20 fps too. Memory checker clean.

Now: a tidy player lasts about 3-5 minutes; a sloppy one about 1.5 minutes. A very steady player can go a long time, since the speed tops out.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/threadlight_esp32/threadlight_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `tl.c` and `tl.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes. A slow frame is played as several
short steps inside the engine, so a low frame rate can't make things pass through each other.
Not yet tried on real hardware; the sketch was only checked against stand-in headers.

## Web build
`sh build.sh` compiles `c/tl.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb. On a computer: Left/Right (or the mouse wheel) steer, Enter picks, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DTL_TEST -O2 c/tl.c c/test/host.c -lm -o tltest`, then (with a `shots` folder) `./tltest shots`,
`./tltest dirty` (the table above), `./tltest bot 0.5 10` (a player model with that much sloppiness plays 10 games),
`./tltest abuse` (no input, random mashing, spinning one way, swaying). `FPS=20` runs at a lower frame rate; `DEATHS=1` saves a picture of each ending.
