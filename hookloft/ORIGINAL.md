# Hookloft

An original one-button pixel-art rope swing game for a 320x240 screen and an iPod-style click wheel.
Tilly the mouse acrobat crosses the rafters of old lofts. One button does everything: jump off the bale,
throw your rope to the nearest hook, let go at the right moment, and catch the next one. Reach the flag to cross.

The whole game is one C file, `c/hl.c` (with `c/hl.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10).

## The game
- Each stage is one still screen: a start bale on the left, a flag bale on the right, hooks on the beam between.
  The screen is drawn fresh only between stages; during play only Tilly, her rope and the moving hooks change.
- A run is a short session: three hearts, one back every 5 stages. Score comes from stages, seeds and golden acorns,
  with a bonus for crossing quickly. Best score and furthest stage are kept.
- Four lofts, five stages each, then they come round again harder: Barn Loft, Clock Attic, Mill Tower, Moonlit Rafters.
- New things as you go: rusty hooks that give way a second after you grab them (from stage 4), sliding hooks
  (from stage 7), a middle bale to land on, narrower and higher flags.
- While you fly, little corners show the hook a press would catch.
- The wardrobe unlocks looks by how far you get: Blue cap (stage 8), Star suit (16), Night cape (24), Golden bow (40).
- Every stage is checked before it is shown: a solver tries letting go at every 1/30 s and pressing at every 1/30 s,
  and only accepts a stage when each step can be done from several different moments (6 frames at first, 4 later),
  so no stage needs frame-perfect timing, and none needs the wheel.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Play/pause or centre | jump, throw the rope, let go | confirm |
| Spin the wheel (optional) | climb up or down the rope: shorter swings faster | scroll |
| Back (<<) | pause | go back |
| Forward (>>) | | next help page |

## Tuning
`./hltest solve` builds stages and reports how many layouts pass the check and how long it takes (about 1 ms on a PC,
7.7 ms worst). `./hltest bot` plays whole runs with an autopilot that aims for the middle of each working window:
with no timing error it averages about 25 stages per run; with up to 3 frames (0.1 s) of error about 16.
Layout knobs are in `stage_layout()`; physics in the defines at the top (gravity, rope reach, jump).

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/hookloft_esp32/hookloft_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `hl.c` and `hl.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 36 bytes.
The stage check runs once per stage, between stages; expect a short pause there on the ESP32 (not measured on hardware).

## Partial screen updates
Each frame the engine compares 16x16 tiles with the last frame and `hl_dirty_rects()` returns only the changed ones,
merged into rectangles; the sketch sends only those. Measured with `./hltest dirty`:

| Moment | Share of the screen per frame |
|---|---|
| Standing on the bale | 0.4% |
| Swinging and flying (stage 13, with sliding hooks) | 2.4% |
| Ten stages in a row, including new stages being drawn | 1.8% average |
| Title screen | 2.4% |

A new stage redraws the whole screen once. The test also copies just the reported rectangles into a second screen
and checks it always matches: 0 mismatches. Sound effects play on the piezo; the music is in the web version only.

## Web build
`sh build.sh` compiles `c/hl.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone, tap the bottom or centre of the drawn wheel; spin it to climb. On a computer: Space or Enter, Left/Right
to climb, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DHL_TEST -O2 c/hl.c c/test/host.c -lm -o hltest`, then `./hltest shots` (screenshots as PPM in
`/home/user/shots/hl`), `./hltest solve`, `./hltest bot`, `./hltest dirty`.
