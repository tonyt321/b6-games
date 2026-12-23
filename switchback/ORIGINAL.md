# Switchback

An original one-button game in flat shapes for a 320x240 screen and an iPod-style click wheel.
A red marble rolls along a narrow zigzag walkway of flat-shaded blocks that climbs the screen.
Each press turns it to the other diagonal. Roll off the edge and the run ends. Blocks fall away behind you,
gems give 3 points, and it rolls faster as the score climbs.

The whole game is one C file, `c/sb.c` (with `c/sb.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, score at triple size).

## How it plays
- **Centre or play/pause turns the marble.** The first press starts it rolling.
- Turn anywhere inside the corner block. The marble is checked by its centre, like a real marble on a narrow beam.
- Back (<<) pauses. The wheel only scrolls menus.
- Score: 1 per block, 3 per gem. The colours change every 150 points.
- An autopilot with 0.08 s of timing error at each corner keeps going for 10 minutes; with 0.1 s it averages about 75 seconds.

## Test-play loops
Each loop: autopilot runs over many seeds, a random-press fuzzer (looks for stuck or never-ending runs and broken
state), screenshots, then fixes.
- Loop 1: the title screen lost its walkway after a game (it reused the last run's path); it now builds its own.
- Loop 2: the autopilot was "saving" late turns; rewritten to aim at each corner with real timing error, then the
  speed curve was tuned (2.4 to 5 blocks a second, reached at 300 points).
- Loop 3: random-press runs and the copy check all clean; a run with nobody pressing
  always ends (the marble rolls off).

## Partial screen updates
Every frame is drawn into the framebuffer, then `sb_dirty_rects()` compares 8x8 tiles with the last frame and
returns only the changed ones, merged into rectangles (if there are too many pieces it sends one band per changed row
instead). The ESP32 sketch pushes only those. Measured with `./sbtest dirty` (autopilot playing, 60 frames a second):

| Moment | Share of the screen sent per frame (average) |
|---|---|
| Playing, first 20 s | 7.1% |
| Playing, 20 to 60 s | 8.9% |
| Playing, 1 to 2 minutes | 11.1% |
| Title | 0.6% |

The first frame of a run and the frame where the colours change send most of the screen once.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/switchback_esp32/switchback_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `sb.c` and `sb.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes (best score, games played, sound).
The sketch was syntax-checked against stand-in headers for both inputs; it has not been tried on real hardware.

## Web build
`sh build.sh` compiles `c/sb.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone, tap the game screen or the centre of the drawn wheel (both react at once). On a computer: Space, Up or
Enter; Esc pauses.

## Desktop test runner
`gcc -std=c99 -DSB_TEST -O2 c/sb.c c/test/host.c -lm -o sbtest`, then (with a `shots` folder) `./sbtest shots`,
`./sbtest dirty`, `./sbtest bot <timing error in seconds> <runs>`, `./sbtest fuzz`.
