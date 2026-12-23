# Plumdrop

A simple original catching game in flat shapes for a 320x240 screen and an iPod-style click wheel.
Fruit drops from the leaves. Spin the wheel to slide the basket under it.

The whole game is one C file, `c/pd.c` (with `c/pd.h`): no libc calls, no heap, an 8-bit 320x240 framebuffer and a
32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser. Text uses the big font
(scores and menus at twice or three times the size of the small print).

## How it plays
- **Spin the wheel to slide the basket.** One full turn moves it most of the way across the screen.
- Plums and pears are 1 point. Gold apples (after 8 fruits) fall faster and are 5 points; missing one costs nothing.
- Grey rocks (after 4 fruits) cost a heart if they land in the basket. Letting a plum or pear hit the grass also costs a heart.
- Three hearts. Every 30 points gives one back.
- Fruit falls faster and more often as you go, and there are more rocks later.
- Fruit that clips the basket's rim is knocked off to the side. The best score is saved.

## Controls (click wheel; the MENU and forward buttons are never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | the only control | scroll |
| Play/pause or centre | not used | confirm |
| Back (<<) | pause | go back |

Playing never needs a button and the wheel at the same time.

## Partial screen updates
Each frame is drawn in full into the framebuffer, then every 8x8 tile is compared with the last frame and only the changed
tiles are reported, merged into rectangles (`pd_dirty_rects`). The ESP32 sketch sends only those. Measured with
`./pdtest dirty` (an autopilot playing at 60 frames a second):

| What is happening | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Playing, first 20 seconds | 1.7% |  |
| Playing, 20 to 80 seconds | 1.7% | 9.7% |
| Whole games | 2.2% | 10% |
| Title | 1.3% | 2.2% |

The first frame of a game and the switch between a menu and play send the whole screen once.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play-testing (three rounds)
- The planner that drops things checks every pair of fruits in the air: both can always be caught at the slide speed it
  allows for (it allows more speed as you go), and no rock lands on a fruit's spot within 0.45 s of it.
- Edge cases (`./pdtest self`): the middle and the very edge of the basket catch, clipping the rim knocks fruit aside, a basket slid
  under a fruit already below the rim does not scoop it up, rocks and gold apples count as described, and spinning past the
  screen's edge does not pile up.
- Autopilot: 0.8 ticks a frame and 0.35 s reaction scores about 66 (1 minute); 1.2 ticks and 0.25 s about 260 (2.5 minutes).
- Random input for 100,000+ frames (spins, presses, long frame gaps) with the engine's own checks every frame found no problems,
  also built with AddressSanitizer and UBSan.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/plumdrop_esp32/plumdrop_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `pd.c` and `pd.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 36 bytes. Not yet tried on real hardware: the sketch
was only syntax-checked against stand-in headers, for both inputs.

## Web build
`sh build.sh` compiles `c/pd.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb. On a computer: Left/Right (or the mouse wheel), Space or Enter to
select, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DPD_TEST -O2 c/pd.c c/test/host.c -lm -o pdtest`, then (with a `shots` folder) `./pdtest shots`,
`./pdtest dirty`, `./pdtest self`, `./pdtest fuzz 200000`, and `./pdtest bot 1.2 4 20 0.25`
(most wheel ticks a frame, aim error, number of games, reaction time in seconds).
