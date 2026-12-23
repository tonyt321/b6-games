# Prismhop

An original pixel-art one-button game for a 320x240 screen and an iPod-style click wheel.
Each press hops a coloured ball up. Turning gates of four colours stand in the way, and the ball can only pass
through the part that matches its own colour. A colour orb between gates changes the ball's colour.

The whole game is one C file, `c/ph.c` (with `c/ph.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, doubled for the score and titles).

## How it plays
- **Press the centre or play/pause to hop.** Let go and the ball falls. That is the only control in play; the wheel only scrolls menus.
- Gates: a turning ring, a sliding bar, a turning cross beside the path, two rings turning opposite ways, and two crosses.
- Touch another colour, or fall off the bottom, and the run is over. The first press starts the run; the first gate is placed so that press can never hit it.
- Each gate is a point, each gold star inside a ring one more. Every 10 gates is a new zone and the gates turn faster.
- A ball that only grazes a colour border is let through (the check uses 70% of the ball's size). Back (<<) pauses.

## Saved
Best score, best zone, number of runs and the sound setting.

## Partial screen updates
The still backdrop is drawn once and kept as a 4-bit copy (38.4 KB). Each frame starts from that copy, so only what moves
on top of it changes. `ph_dirty_rects()` hashes 16x16 tiles and returns the changed ones merged into rectangles; the
ESP32 sketch sends only those. Measured with the desktop test runner (`./phtest dirty`, an autopilot playing):

| Moment | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Title (rings turning) | 3.5% | 4.7% |
| Zone 1 (first 30 s) | 8.5% | 22.0% |
| Zone 5 | 11.9% | 64.0% |
| Zone 10 | 8.2% | 64.0% |

The background is plain, so only the gates, the ball and the orb are sent. The busiest frames in the zone 5 and 10 rows (64%) are the test jumping straight to a new zone, which does not happen in play.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play-testing
Three play-test loops with an autopilot that looks ahead with a copy of the rules:
1. The orb picked its new colour at random at the moment of touching; it is now fixed when the orb appears, so what you see is what
   you get. The very first press could hop straight into the first ring; that ring is now just out of reach.
2. The turning cross caused nearly all deaths, even for a perfect player; it now turns 20% slower, sits a little farther out, and its arms are 1 px thinner to the touch.
3. Frame-by-frame: the first tip covered the start pad; it moved up. A careful autopilot scores about 30 in 1.5 minutes; a sloppy one about 15.
All four test modes also ran under AddressSanitizer and UndefinedBehaviorSanitizer with no errors.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/prismhop_esp32/prismhop_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `ph.c` and `ph.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 120 KB of RAM (76.8 KB framebuffer + 38.4 KB backdrop copy). The save is 32 bytes (best score, best zone, mute).
Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/ph.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you tap the game screen, or the centre or bottom of the drawn wheel, to hop. On a computer: Space, Up or Enter hop, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DPH_TEST -O2 c/ph.c c/test/host.c -lm -o phtest`, then `./phtest shots` (PPM screenshots in `shots/`),
`./phtest dirty` (the table above), `./phtest bot 0.5 8` (autopilot runs: skill 0 to 1, number of runs, then a report of
odd events), `./phtest fuzz 1 40000` (random presses through every screen) and `./phtest seq 0.5 200` (16 frames in a row).
