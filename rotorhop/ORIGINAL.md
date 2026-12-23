# Rotorhop

An original one-button game in flat shapes for a 320x240 screen and an iPod-style click wheel.
A tiny yellow copter climbs on its own and keeps speeding up sideways the way it leans.
Each press flips the lean. Slip through the gap in each beam while a hammer swings from each side of the gap.

The whole game is one C file, `c/rh.c` (with `c/rh.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, score at triple size).

## How it plays
- **Centre or play/pause flips the drift.** The first press starts it, drifting right.
- The side posts, the beams and the hammers all end the run. The copter's touch circle is a little smaller than it looks.
- Back (<<) pauses. The wheel only scrolls menus.
- Score: 1 per beam. The sky changes every 20 beams.
- An autopilot that reacts up to 0.1 s late averages about 25 beams; up to 0.15 s late, about 10.

## Test-play loops
Each loop: autopilot runs over many seeds, a random-press fuzzer (looks for stuck or never-ending runs and broken
state), screenshots, then fixes.
- Loop 1: with the first settings even a good autopilot (0.1 s reaction) lasted 6 seconds. Gaps are now wider (100 px,
  narrowing to 84), hammers swing less and slower, the climb is slower and the copter turns a little gentler.
- Loop 2: hammer hits now match the drawn head (a 14x10 block) instead of a smaller circle; the first drift is always
  to the right instead of random.
- Loop 3: a looking-ahead autopilot runs 10 minutes on every seed, so no gap is impossible; random presses and the copy
  check all clean.

## Partial screen updates
Every frame is drawn into the framebuffer, then `rh_dirty_rects()` compares 8x8 tiles with the last frame and
returns only the changed ones, merged into rectangles (if there are too many pieces it sends one band per changed row
instead). The ESP32 sketch pushes only those. Measured with `./rhtest dirty` (autopilot playing, 60 frames a second):

| Moment | Share of the screen sent per frame (average) |
|---|---|
| Playing, first 20 s | 11.0% |
| Playing, 20 to 60 s | 11.6% |
| Playing, 1 to 2 minutes | 12.2% |
| Title | 0.9% |

The first frame of a run and the frame where the colours change send most of the screen once.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/rotorhop_esp32/rotorhop_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `rh.c` and `rh.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes (best score, games played, sound).
The sketch was syntax-checked against stand-in headers for both inputs; it has not been tried on real hardware.

## Web build
`sh build.sh` compiles `c/rh.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone, tap the game screen or the centre of the drawn wheel (both react at once). On a computer: Space, Up or
Enter; Esc pauses.

## Desktop test runner
`gcc -std=c99 -DRH_TEST -O2 c/rh.c c/test/host.c -lm -o rhtest`, then (with a `shots` folder) `./rhtest shots`,
`./rhtest dirty`, `./rhtest bot <timing error in seconds> <runs>`, `./rhtest fuzz`.
