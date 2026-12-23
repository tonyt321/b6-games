# Skimring

An original pixel-art dodge game for a 320x240 screen and an iPod-style click wheel.
Skeet the water strider skates round the rim of a still pond. Drops fall from a willow twig into the middle,
and each drop sends a ripple ring out toward the rim. Every ring has gaps. Spin the wheel to slide Skeet round
the rim and meet each ring at a gap.

The whole game is one C file, `c/sk.c` (with `c/sk.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10).

## How it plays
- **Spin the wheel to slide round the rim.** One full turn of the wheel is one lap of the pond.
- **Centre or play/pause hops** over one ripple, if you have a hop. Catch 3 fireflies on the rim for a hop (hold up to 3).
- Back (<<) pauses. Nothing ever needs two inputs at once.
- Three bumps end the run. A run lasts about 30 seconds to a few minutes.
- Every 20 seconds the pond changes (Still Water, Sunset, Fireflies, Dusk, Moonrise, Midnight, Wind, Storm, then
  Storm +1...), the rings come faster and the gaps get narrower. Ring patterns: single gaps, two gaps, half rings,
  spirals, zigzags, side swaps and teeth.
- Every pattern is spaced so a careful player can reach each gap: an autopilot with no aim error survived
  10 minutes (stage 29) on every seed tried.
- Score: time survived, rings passed, fireflies and a bonus per new stage.

## Progression (saved)
- Best score and longest run.
- Start points: reaching Fireflies, Moonrise or Wind lets you start a run there.
- Six looks for Skeet unlocked by lifetime fireflies: Amber, Jade (15), Plum (40), Frost (80), Gold (140), Ember (220).

## Partial screen updates
The pond is drawn once and kept as a 4-bit copy (38.4 KB). Each frame starts from that copy, so only the ripple
rings, Skeet, the firefly and the top bar change. The rings are the costly part: they span the pond, so every
ring on screen touches a band of tiles. The pond backdrop is redrawn only when it changes mood (every 40 seconds).
Measured with the desktop test runner (`./sktest dirty`, an autopilot playing):

| Moment | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Title (Skeet circling) | 1.7% | 2.3% |
| First 20 seconds | 12.6% | 27% |
| Dusk | 16.7% | 42% |
| Storm | 17.8% | 38% |
| Spinning fast | 6.2% | 15% |
| The frame where the pond changes mood | | 75% (once) |

A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/skimring_esp32/skimring_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `sk.c` and `sk.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 120 KB of RAM (76.8 KB framebuffer + 38.4 KB backdrop copy). The save is 40 bytes.
Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/sk.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb and tap its bottom or centre to hop.
On a computer: Left/Right slide (or the mouse wheel), Space, Up or Enter hop, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DSK_TEST -O2 c/sk.c c/test/host.c -lm -o sktest`, then `./sktest shots` (PPM screenshots in `shots/`),
`./sktest dirty` (the table above), `./sktest bot 3 6 8` (autopilot runs: max wheel ticks per frame, aim error in degrees, runs).
