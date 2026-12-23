# Puffrise

A balloon floats up while stones fall at it. A round shield circles the balloon.

The whole game is one C file, `c/pf.c` (with `c/pf.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, menus at double size).

## How it plays
- **Spin the wheel to move the shield round the balloon.** One turn of the wheel is once round. The shield follows the wheel at up to 1.5 turns a second.
- The shield pushes stones and flicks them away with its own speed. Flicked stones slow down in the air and fall again; ones flung off the top are gone.
- Anything touching the balloon pops it. Your score is the height in metres.
- Stone patterns get harder as you climb: one stone, a pair, a shower, a row with a hole, a clump, a sideways sweep, a stack. The sky turns to dusk and night every 400 m (one full redraw each time).
- The best score is saved.

## Controls (click wheel only; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | steers (see above) | scroll |
| Play/pause or centre | not used | pick |
| Back (<<) | pause | go back |

Playing uses only the wheel, so nothing ever needs two inputs at once.

## Partial screen updates
Each frame is drawn in full into the framebuffer, then `pf_dirty_rects()` compares 8x8 tiles with the last frame and
returns only the changed ones, merged into rectangles; the ESP32 sketch sends only those. Measured with `./pftest dirty`
(an autopilot playing at 60 frames a second):

| What is happening | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Playing, first 40 seconds | 1.9% | 12% |
| Later and faster | 5.9% | 12% (99% once, when the sky colour changes) |
| Title screen, idle | 0% | 0% |

A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play testing
Three rounds of autopilot play (a player model that picks the stone that will arrive first and puts the shield in its way, spinning at most about 1.5-2 turns a second), with fixes after each:
1. The hint ran off the screen; the title balloon covered the best score.
2. Sideways-sweep stones started off screen and were deleted at once, or the air stopped them before they arrived: they now keep their speed until something touches them. Stones flung off the top are removed instead of coming back 20 s later. Spinning nonstop did as well as careful play: the shield now follows the wheel at up to 1.5 turns a second, and careful play lasts about 3 times longer than nonstop spinning.
3. Slow frames are split into short steps (a flicked stone could otherwise pass through the balloon at a low frame rate); checked at 20 fps too. No stone ever hovers in place. Memory checker clean.

Now: a tidy player reaches about 1,000-2,000 m (3-5 minutes); a sloppy one about 500 m.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/puffrise_esp32/puffrise_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `pf.c` and `pf.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes. A slow frame is played as several
short steps inside the engine, so a low frame rate can't make things pass through each other.
Not yet tried on real hardware; the sketch was only checked against stand-in headers.

## Web build
`sh build.sh` compiles `c/pf.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb. On a computer: Left/Right (or the mouse wheel) steer, Enter picks, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DPF_TEST -O2 c/pf.c c/test/host.c -lm -o pftest`, then (with a `shots` folder) `./pftest shots`,
`./pftest dirty` (the table above), `./pftest bot 0.5 10` (a player model with that much sloppiness plays 10 games),
`./pftest abuse` (no input, random mashing, spinning one way, swaying). `FPS=20` runs at a lower frame rate; `DEATHS=1` saves a picture of each ending.
