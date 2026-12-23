# Hopbox

An original one-button game in flat shapes for a 320x240 screen and an iPod-style click wheel.
A little yellow box slides right on its own over flat coloured ground. Press to jump spikes, pits and
block steps. Hold the button to keep jumping each time it lands. It speeds up as the score climbs, and the colours
change every 200 points.

The whole game is one C file, `c/hb.c` (with `c/hb.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, score at triple size).

## How it plays
- **Centre or play/pause jumps.** Hold it and the box jumps again the moment it lands. A press up to 0.12 s
  before landing is remembered, and a jump just after running off an edge still counts.
- Back (<<) pauses. The wheel only scrolls menus.
- Score is distance. One hit or a fall into a pit ends the run; the best score is saved.
- Every jump covers 4 tiles and rises 42 pixels whatever the speed, so a pattern you learned slow still works fast.
- An autopilot with about 0.06 s of timing error averages 20 seconds and about 100 points; 0.03 s error, about 40 seconds.

## Test-play loops
Each loop: autopilot runs over many seeds, a random-press fuzzer (looks for stuck or never-ending runs and broken
state), screenshots, then fixes.
- Loop 1: an autopilot that plans its jumps with the game's own physics found spots it could not get past
  (a spike right after a drop, a double step right after landing). The course builder now always leaves enough
  flat ground after drops, steps and pillars. The perfect autopilot now runs 10 minutes on every seed tried.
- Loop 2: the autopilot was ignoring "just walk off the ledge" as an option; fixed, so it only reports real dead ends
  (0 left). Jump arc checked at 25, 60 and 144 frames a second: same length and height within 2 pixels.
- Loop 3: a gentler first stretch (no double spikes or big steps for the first ~10 seconds), the crash pieces no
  longer sink into the ground, game-over panel spaced out. 150 runs of random presses: nothing stuck, every run ends.

## Partial screen updates
Every frame is drawn into the framebuffer, then `hb_dirty_rects()` compares 8x8 tiles with the last frame and
returns only the changed ones, merged into rectangles (if there are too many pieces it sends one band per changed row
instead). The ESP32 sketch pushes only those. Measured with `./hbtest dirty` (autopilot playing, 60 frames a second):

| Moment | Share of the screen sent per frame (average) |
|---|---|
| Playing, first 20 s | 11.7% |
| Playing, 20 to 60 s | 14.2% |
| Playing, 1 to 2 minutes | 14.7% |
| Title | 0.8% |

The first frame of a run and the frame where the colours change send most of the screen once.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/hopbox_esp32/hopbox_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `hb.c` and `hb.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes (best score, games played, sound).
The sketch was syntax-checked against stand-in headers for both inputs; it has not been tried on real hardware.

## Web build
`sh build.sh` compiles `c/hb.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone, tap the game screen or the centre of the drawn wheel (both react at once). On a computer: Space, Up or
Enter; Esc pauses.

## Desktop test runner
`gcc -std=c99 -DHB_TEST -O2 c/hb.c c/test/host.c -lm -o hbtest`, then (with a `shots` folder) `./hbtest shots`,
`./hbtest dirty`, `./hbtest bot <timing error in seconds> <runs>`, `./hbtest fuzz`.
