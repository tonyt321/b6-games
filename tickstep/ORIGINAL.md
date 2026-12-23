# Tickstep

An original one-button game in flat shapes for a 320x240 screen and an iPod-style click wheel.
A little climber stands on a zigzag staircase. An arrow over its head flips left and right on a steady
beat (with a bar showing the time to the next flip). Press to step up onto the next stair the way the arrow points.
The stairs crumble from below, so you can't wait forever. The beat and the crumbling speed up as you climb.

The whole game is one C file, `c/ts.c` (with `c/ts.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, score at triple size).

## How it plays
- **Centre or play/pause steps the way the arrow points.** The wrong way is a fall and ends the run.
- Fair at the flip: a press up to 0.08 s after the arrow flips still counts for the way it pointed before,
  and one just before a flip counts for the new way.
- The green blocks at the top left show how many stairs are left between you and the crumbling (pink when 2 or fewer).
- Back (<<) pauses. The wheel only scrolls menus. Score: 1 per stair; the sky changes every 50.
- An autopilot with a 0.2 s reaction and 6.5 taps a second averages about 2 minutes and 430 stairs; with a 0.4 s reaction, about 90 seconds.

## Test-play loops
Each loop: autopilot runs over many seeds, a random-press fuzzer (looks for stuck or never-ending runs and broken
state), screenshots, then fixes.
- Loop 1: the title screen's stairs ran out after a few seconds; it now loops.
- Loop 2: random button mashing could climb 200 stairs because a wrong step only cost a short wobble. A wrong step
  is now a fall (as in the games this is modelled on), with a fair window at each arrow flip.
- Loop 3: 150 runs of random presses now all end within 2 minutes; nothing stuck; copy check clean.

## Partial screen updates
Every frame is drawn into the framebuffer, then `ts_dirty_rects()` compares 8x8 tiles with the last frame and
returns only the changed ones, merged into rectangles (if there are too many pieces it sends one band per changed row
instead). The ESP32 sketch pushes only those. Measured with `./tstest dirty` (autopilot playing, 60 frames a second):

| Moment | Share of the screen sent per frame (average) |
|---|---|
| Playing, first 20 s | 8.9% |
| Playing, 20 to 60 s | 9.2% |
| Playing, 1 to 2 minutes | 9.2% |
| Title | 4.8% |

The first frame of a run and the frame where the colours change send most of the screen once.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/tickstep_esp32/tickstep_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `ts.c` and `ts.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes (best score, games played, sound).
The sketch was syntax-checked against stand-in headers for both inputs; it has not been tried on real hardware.

## Web build
`sh build.sh` compiles `c/ts.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone, tap the game screen or the centre of the drawn wheel (both react at once). On a computer: Space, Up or
Enter; Esc pauses.

## Desktop test runner
`gcc -std=c99 -DTS_TEST -O2 c/ts.c c/test/host.c -lm -o tstest`, then (with a `shots` folder) `./tstest shots`,
`./tstest dirty`, `./tstest bot <timing error in seconds> <runs>`, `./tstest fuzz`.
