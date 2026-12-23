# Flurry Run

A simple downhill slalom in flat shapes. The skier stays near the top of the screen while the slope slides up past.

The whole game is one C file, `c/fr.c` (with `c/fr.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, menus at double size).

## How it plays
- **Spin the wheel to turn the skis**, 5 degrees a tick (a quarter turn of the wheel is about 60 degrees). Straight down is fastest; across the hill is slower but moves you sideways.
- Pass between each pair of flags for a point. Every 5 gates in a row adds a streak bonus (up to +5 a gate); 15 in a row gives back a heart.
- Missing a gate, hitting a flag pole, a tree or a rock costs one of 3 hearts. After a crash you blink for 2 seconds and can ski through things.
- The deep snow at the edges slows you a little; at the fence the skis turn back downhill and you slide down it.
- It gets faster and the gates narrower as you go; after about 50 gates trees start creeping closer to the line between gates.
- The best score is saved (and the most gates in one run).

## Controls (click wheel only; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | steers (see above) | scroll |
| Play/pause or centre | not used | pick |
| Back (<<) | pause | go back |

Playing uses only the wheel, so nothing ever needs two inputs at once.

## Partial screen updates
Each frame is drawn in full into the framebuffer, then `fr_dirty_rects()` compares 8x8 tiles with the last frame and
returns only the changed ones, merged into rectangles; the ESP32 sketch sends only those. Measured with `./frtest dirty`
(an autopilot playing at 60 frames a second):

| What is happening | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Skiing, first 40 seconds | 5.3% | 9.4% |
| Skiing later and faster | 10.8% | 17% |
| Title screen, idle | 0% | 0% |

A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play testing
Three rounds of autopilot play (a player model that looks again every 0.15-0.3 s, aims off, and turns at most 2 ticks a frame), with fixes after each:
1. A near-perfect player never lost (15 minutes): added a late ramp (gates narrow to 18 px, trees nearer the line, speed up to 240). The streak bonus is capped. The title menu text ran past its panel.
2. Spinning one way pinned the skier on the fence, crawling (3 gates in 2 minutes): the fence now turns the skis downhill and you slide down it. A fast skier could pass through a flag pole between frames: pole hits are now worked out where the skier crossed the gate line.
3. Slow frames are split into short steps; checked at 20 fps too. Memory checker clean.

Now: a tidy player lasts about 3-5 minutes; a sloppy one about 1 minute.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/flurryrun_esp32/flurryrun_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `fr.c` and `fr.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes. A slow frame is played as several
short steps inside the engine, so a low frame rate can't make things pass through each other.
Not yet tried on real hardware; the sketch was only checked against stand-in headers.

## Web build
`sh build.sh` compiles `c/fr.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb. On a computer: Left/Right (or the mouse wheel) steer, Enter picks, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DFR_TEST -O2 c/fr.c c/test/host.c -lm -o frtest`, then (with a `shots` folder) `./frtest shots`,
`./frtest dirty` (the table above), `./frtest bot 0.5 10` (a player model with that much sloppiness plays 10 games),
`./frtest abuse` (no input, random mashing, spinning one way, swaying). `FPS=20` runs at a lower frame rate; `DEATHS=1` saves a picture of each ending.
