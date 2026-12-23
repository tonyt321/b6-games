# Rimrally

A simple original game in flat shapes for a 320x240 screen and an iPod-style click wheel.
A ball bounces inside a ring. Spin the wheel to swing the orange paddle round the ring and keep the ball in.

The whole game is one C file, `c/rr.c` (with `c/rr.h`): no libc calls, no heap, an 8-bit 320x240 framebuffer and a
32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser. Text uses the big font
(scores and menus at twice or three times the size of the small print).

## How it plays
- **Spin the wheel to swing the paddle.** One full turn of the wheel is one full turn round the ring, so where your thumb is
  on the wheel is where the paddle is.
- Where the ball hits the paddle decides where it goes: the middle sends it straight back across, the tips send it off at an angle.
- Every return is a point and speeds the ball up a little; the paddle gets a little shorter as the rally grows.
- A teal gem sits inside the ring. Bounce the ball through it for 3 points; a new one appears somewhere else.
- One miss ends the game. The best score is saved.

## Controls (click wheel; the MENU and forward buttons are never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | the only control | scroll |
| Play/pause or centre | not used | confirm |
| Back (<<) | pause | go back |

Playing never needs a button and the wheel at the same time.

## Partial screen updates
Each frame is drawn in full into the framebuffer, then every 8x8 tile is compared with the last frame and only the changed
tiles are reported, merged into rectangles (`rr_dirty_rects`). The ESP32 sketch sends only those. Measured with
`./rrtest dirty` (an autopilot playing at 60 frames a second):

| What is happening | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Playing, first 20 seconds | 0.9% |  |
| Playing, 20 to 80 seconds | 1.4% | 7.6% |
| Whole games | 1.6% | 12% |
| Title | 0.4% | 0.7% |

The first frame of a game and the switch between a menu and play send the whole screen once.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play-testing (three rounds)
- Edge cases (`./rrtest self`): straight return, off-centre return turns the ball, a ball where the paddle is not gets past,
  a paddle swept onto a ball just touching its face still saves it, a ball already past the face is not pulled back,
  no double bounce, ten seconds of perfect returns with one bounce per contact.
- Autopilot (turning speed in ticks per frame, aim error in degrees, reaction time): 0.8 / 8 / 0.35 s scores about 39 (32 s);
  1.2 / 4 / 0.25 s about 80 (57 s); a superhuman 2 / 2 / 0.1 s plays on forever.
- Random input for 100,000+ frames (spins, presses, long frame gaps) with the engine's own checks every frame found no problems,
  also built with AddressSanitizer and UBSan.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/rimrally_esp32/rimrally_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `rr.c` and `rr.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 36 bytes. Not yet tried on real hardware: the sketch
was only syntax-checked against stand-in headers, for both inputs.

## Web build
`sh build.sh` compiles `c/rr.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb. On a computer: Left/Right (or the mouse wheel), Space or Enter to
select, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DRR_TEST -O2 c/rr.c c/test/host.c -lm -o rrtest`, then (with a `shots` folder) `./rrtest shots`,
`./rrtest dirty`, `./rrtest self`, `./rrtest fuzz 200000`, and `./rrtest bot 1.2 4 20 0.25`
(most wheel ticks a frame, aim error, number of games, reaction time in seconds).
