# Chipwall

A simple original brick-breaking game in flat shapes for a 320x240 screen and an iPod-style click wheel.
Spin the wheel to slide the paddle and bounce the ball into the wall of bricks.

The whole game is one C file, `c/ch.c` (with `c/ch.h`): no libc calls, no heap, an 8-bit 320x240 framebuffer and a
32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser. Text uses the big font
(scores and menus at twice or three times the size of the small print).

## How it plays
- **Spin the wheel to slide the paddle.** One full turn moves it most of the way across the screen.
- The ball serves itself from the paddle after a moment, so playing never needs a button.
- Where the ball hits the paddle sets its angle: the middle sends it straight up, the ends send it off sideways.
- Bricks are 10 points. Silver bricks (from wall 3) take two hits. Clearing a wall is a bonus and brings the next of eight
  layouts; after eight they repeat with more silver bricks.
- The ball speeds up a little with every brick. The paddle is a little shorter from wall 4 and again from wall 7.
- Three balls a game. The best score is saved.

## Controls (click wheel; the MENU and forward buttons are never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | the only control | scroll |
| Play/pause or centre | not used | confirm |
| Back (<<) | pause | go back |

Playing never needs a button and the wheel at the same time.

## Partial screen updates
Each frame is drawn in full into the framebuffer, then every 8x8 tile is compared with the last frame and only the changed
tiles are reported, merged into rectangles (`ch_dirty_rects`). The ESP32 sketch sends only those. Measured with
`./chtest dirty` (an autopilot playing at 60 frames a second):

| What is happening | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Playing | 0.4 to 0.5% |  |
| Frame where a new wall appears |  | 39% |
| Spinning the paddle fast | 1.0% | 7% |
| Title | 0.4% | 0.8% |

The first frame of a game and the switch between a menu and play send the whole screen once.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play-testing (three rounds)
- Edge cases (`./chtest self`): a brick's bottom, side and the seam between two bricks (breaks one, keeps its sideways
  direction), silver bricks take two hits, the paddle's very tip bounces, a paddle slid under a ball already below its face does
  not scoop it up, a lost ball costs a life and serves again, a ball squeezed between the end brick and the wall stays inside,
  the ceiling, and the last brick moving to the next wall.
- The ball can never go nearly flat (it always keeps at least a third of its speed up or down), and after four returns in a row
  that hit nothing it is nudged a few degrees so it cannot loop up an empty lane forever.
- Autopilot: 0.8 ticks a frame with 8 px aim error averages about 210 points; 1.2 ticks with 4 px about 2,100 (wall 5 to 7).
- Random input for 100,000+ frames (spins, presses, long frame gaps) with the engine's own checks every frame found no problems,
  also built with AddressSanitizer and UBSan.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/chipwall_esp32/chipwall_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `ch.c` and `ch.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 36 bytes. Not yet tried on real hardware: the sketch
was only syntax-checked against stand-in headers, for both inputs.

## Web build
`sh build.sh` compiles `c/ch.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb. On a computer: Left/Right (or the mouse wheel), Space or Enter to
select, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DCH_TEST -O2 c/ch.c c/test/host.c -lm -o chtest`, then (with a `shots` folder) `./chtest shots`,
`./chtest dirty`, `./chtest self`, `./chtest fuzz 200000`, and `./chtest bot 1.2 4 20 0.25`
(most wheel ticks a frame, aim error, number of games, reaction time in seconds).
