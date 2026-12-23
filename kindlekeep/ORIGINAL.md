# Kindlekeep

An original pixel-art guard game for a 320x240 screen and an iPod-style click wheel.
The last ember of a winter hearth sits in a ring of stones in a snowy clearing at night. Rain, snow, ice and
hail fly in from every side. Spin the wheel to swing the curved copper guard round the ember and block them.
Golden sparks feed the ember: let those through. Four sparks charge a Flare that clears the sky.

The whole game is one C file, `c/kk.c` (with `c/kk.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10).

## How it plays
- **Spin the wheel to swing the guard.** One full turn of the wheel is one full turn of the guard, so where
  your thumb is on the wheel is where the guard points.
- **Centre or play/pause fires the Flare** once four sparks have reached the ember. That is the only button in play.
- Back (<<) pauses. Nothing ever needs two inputs at once.
- What flies in: rain (slow), snow (drifts sideways as it falls), ice (fast), hail (two blocks), gold sparks (let them in).
  From wave 7 some things curve in on the wind.
- The ember has 3 flames. Each hit puts one out; it grows one back every 5 waves.
- Blocks in a row raise a score multiplier (up to x5). Each cleared wave gives a bonus.
- A run lasts about 2 to 4 minutes for a steady player.

## Progression (saved)
- Best score and best wave.
- Start points: reaching wave 6, 11, 16... lets you start a run there.
- Six guard looks unlocked by lifetime blocks: Copper, Birch (120), Holly (350), Frost (700), Gold (1200), Starfire (2000).

## Partial screen updates
The snowy backdrop is drawn once and kept as a 4-bit copy (38.4 KB). Each frame starts from that copy, so only
the guard, the ember's flame, what flies in and the top bar change. `kk_dirty_rects()` hashes 16x16 tiles and
returns the changed ones merged into rectangles; the ESP32 sketch sends only those.
Measured with the desktop test runner (`./kktest dirty`, an autopilot playing):

| Moment | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Title, idle | 0.2% | 0.7% |
| Waves 1-3 | 2.5% | 14% |
| Waves 6-8 | 4.2% | 10% |
| Waves 16+ | 4.8% | 11% |
| Spinning the guard fast | 2.6% | 6% |
| A Flare going off (under a second) | 13% | 29% |

A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/kindlekeep_esp32/kindlekeep_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `kk.c` and `kk.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 120 KB of RAM (76.8 KB framebuffer + 38.4 KB backdrop copy). The save is 36 bytes.
Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/kk.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb and tap its bottom or centre for the Flare.
On a computer: Left/Right swing the guard (or the mouse wheel), Space, Up or Enter fire, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DKK_TEST -O2 c/kk.c c/test/host.c -lm -o kktest`, then `./kktest shots` (PPM screenshots in `shots/`),
`./kktest dirty` (the table above), `./kktest bot 3 6 8` (autopilot runs: max wheel ticks per frame, aim error in degrees, runs).
