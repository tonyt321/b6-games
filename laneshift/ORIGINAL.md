# Laneshift

A simple original driving game in flat shapes for a 320x240 screen and an iPod-style click wheel.
Spin the wheel to slide your red car across four lanes and dodge the traffic coming up the road.

The whole game is one C file, `c/ls.c` (with `c/ls.h`): no libc calls, no heap, an 8-bit 320x240 framebuffer and a
32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser. Text uses the big font
(scores and menus at twice or three times the size of the small print).

## How it plays
- **Spin the wheel to change lanes.** About an eighth of a turn (5 of the wheel's 48 ticks) moves one lane. A stray part-turn
  is forgotten after a moment, and spinning past the last lane does not pile up.
- Each row of traffic you pass is a point; coins are 5.
- Cars, long trucks and barriers. Every row leaves at least one lane open, and that lane is always close enough to reach in the
  time the gap gives you.
- The road gets faster and the rows come closer and fuller as you go. One crash ends the game. The best score is saved.

## Controls (click wheel; the MENU and forward buttons are never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | the only control | scroll |
| Play/pause or centre | not used | confirm |
| Back (<<) | pause | go back |

Playing never needs a button and the wheel at the same time.

## Partial screen updates
Each frame is drawn in full into the framebuffer, then every 8x8 tile is compared with the last frame and only the changed
tiles are reported, merged into rectangles (`ls_dirty_rects`). The ESP32 sketch sends only those. Measured with
`./lstest dirty` (an autopilot playing at 60 frames a second):

| What is happening | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Playing, first 20 seconds | 8.1% |  |
| Playing, 20 to 80 seconds | 10.2% | 17% |
| Whole games | 11.2% | 19% |
| Title | 3.0% | 3.8% |

The first frame of a game and the switch between a menu and play send the whole screen once.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play-testing (three rounds)
- The lane lines scroll, so this game sends more of the screen than the other three: three 8-pixel columns of lane lines
  are most of it.
- Edge cases (`./lstest self`): five ticks move one lane, a stray part-turn is forgotten, the last lane stops the car, a car in the
  next lane passes by, a coin is picked up, a barrier in your lane is a crash, and a perfect autopilot drives 6 runs of
  5 minutes without a crash (every row can be got through).
- Autopilot: 0.8 ticks a frame and 0.35 s reaction scores about 90 (45 s); 1.2 ticks and 0.25 s about 340 (100 s).
- Random input for 100,000+ frames (spins, presses, long frame gaps) with the engine's own checks every frame found no problems,
  also built with AddressSanitizer and UBSan.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/laneshift_esp32/laneshift_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `ls.c` and `ls.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 36 bytes. Not yet tried on real hardware: the sketch
was only syntax-checked against stand-in headers, for both inputs.

## Web build
`sh build.sh` compiles `c/ls.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb. On a computer: Left/Right (or the mouse wheel), Space or Enter to
select, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DLS_TEST -O2 c/ls.c c/test/host.c -lm -o lstest`, then (with a `shots` folder) `./lstest shots`,
`./lstest dirty`, `./lstest self`, `./lstest fuzz 200000`, and `./lstest bot 1.2 4 20 0.25`
(most wheel ticks a frame, aim error, number of games, reaction time in seconds).
