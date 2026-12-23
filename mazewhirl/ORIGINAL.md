# Mazewhirl

An original pixel-art game for a 320x240 screen and an iPod-style click wheel.
A marble sits in the middle of a round maze. Spin the wheel to turn the whole maze; gravity always pulls the marble down
the screen, so it rolls along the passages. Roll it out through the gold gap in the rim before the clock runs out.

The whole game is one C file, `c/mw.c` (with `c/mw.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, doubled for the score and titles).

## How it plays
- **Spin the wheel to turn the maze.** One full turn of the wheel is one full turn of the maze. That is the only control in play.
- Every maze is new (a random maze on a round grid, with the exit placed far from the start). Three rings at first, up to six.
- The clock starts at 45 seconds. Each escape adds time (less as the mazes grow), and each blue gem in a dead end adds 3 s and 25 points.
- A quick escape scores more. The run ends when the clock reaches 0. Back (<<) pauses.

## Saved
Best score, best maze count, number of runs and the sound setting.

## Partial screen updates
The still backdrop is drawn once and kept as a 4-bit copy (38.4 KB). Each frame starts from that copy, so only what moves
on top of it changes. `mw_dirty_rects()` hashes 16x16 tiles and returns the changed ones merged into rectangles; the
ESP32 sketch sends only those. Measured with the desktop test runner (`./mwtest dirty`, an autopilot playing):

| Moment | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Title | 0.0% | 0.0% |
| Mazes 1 to 2 (small) | 17.3% | 41.7% |
| Maze 5 (six rings) | 34.2% | 55.7% |
| Maze 10 | 34.5% | 54.0% |
| Spinning the maze fast (small maze) | 14.1% | 17.0% |

Turning the maze moves every wall, so while the wheel turns the maze area is sent (up to about half the screen). When the wheel is still only the marble moves. The autopilot turns the wheel almost all the time, so a person will usually send less.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play-testing
Three play-test loops with an autopilot that knows the way out:
1. The clock added too much time, so runs never ended; it now starts at 45 s and adds 22 to 28 s per maze, falling slowly.
2. The marble could balance on the very tip of a wall; it now rolls off to one side. In 400+ escaped mazes the marble never went through a wall,
   never sat stuck in one cell for 12 s, and never sank more than 0.7 px into a wall.
3. The title maze turned slowly and cost 23% of the screen per frame for nothing; it now stands still (0%).
All four test modes also ran under AddressSanitizer and UndefinedBehaviorSanitizer with no errors.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/mazewhirl_esp32/mazewhirl_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `mw.c` and `mw.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 135 KB of RAM (76.8 KB framebuffer + 38.4 KB backdrop copy + 18 KB of maze walls). The save is 32 bytes (best score, best maze count, mute).
Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/mw.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb. On a computer: Left/Right (or the mouse wheel) turn the maze, Enter picks in menus, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DMW_TEST -O2 c/mw.c c/test/host.c -lm -o mwtest`, then `./mwtest shots` (PPM screenshots in `shots/`),
`./mwtest dirty` (the table above), `./mwtest bot 0.5 8` (autopilot runs: skill 0 to 1, number of runs, then a report of
odd events), `./mwtest fuzz 1 40000` (random presses through every screen) and `./mwtest seq 0.5 200` (16 frames in a row).
