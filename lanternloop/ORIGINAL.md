# Lanternloop

An original pixel-art hoop toss game for a 320x240 screen and an iPod-style click wheel.
Pim the possum spends every night of the travelling fair on an old crate, throwing glowing balls
through the lantern hoops that float over the tents. Clear 12 nights in three fairs, then see how long
you last in the Long Night.

Aiming and timing are always separate steps, and nothing needs two inputs at once:
spin the wheel to aim the arc, then press once to throw at the moment a moving hoop will meet the ball.

The whole game is one C file, `c/ll.c` (with `c/ll.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10).

## The game
- 12 nights in 3 fairs: Meadow Fair (still and gently swaying hoops), Harbour Fair (wind pushes the ball),
  Moon Fair (fast hoops, circles and figure eights). Each night is 10 balls; reach the goal to open the next night.
- Hoops: big orange hoop 2 points, small pink hoop 3 (drop the ball down through these), blue loop 2 (throw
  straight through it), moon lantern 3 (pops when hit). Through a hoop without touching the rim: swish, +1.
- Streaks: score on 3 throws in a row and every hoop gives +1, on 6 in a row +2.
- Stars per night at the goal, goal +40% and goal +80%. 36 stars in all.
- Charms unlocked by stars: longer aim dots (4), an 11th ball every night (10), swish worth +2 (18),
  a gold ball and one more miss in the Long Night (27).
- The Long Night (opens after night 4): two hoops at a time, a new one appears each time you score, a little
  quicker each time. 3 misses end it; every 12 points wins a miss back. Best score kept.
- Saves by itself, including the night in progress.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | aim the arc: anticlockwise throws higher (1 degree a click) | scroll |
| Play/pause or centre | throw | select |
| Forward (>>) | fine aim on/off (a quarter degree a click) | sound on/off on the title |
| Back (<<) | pause | go back |

## Partial screen updates
The fair behind the hoops (sky, stars, moon, big wheel, tents, grass) never moves. `ll_dirty_rects()` compares
16x16 tiles with the previous frame and returns only the changed ones, merged into rectangles; the ESP32 sketch
sends only those. Measured with the test runner: waiting 2-3% of the screen per frame, aiming 4-5%,
a ball in flight 4-6% (worst single frame about 7%). A full-screen push happens only when a menu appears.

## Pacing and tuning
The goals in `NIGHTS[]` in `ll.c` come from an autopilot that misses its aim by about 2.5 degrees and its
timing by about 0.12 seconds (`./lltest bot 2.5 0.12 3`): the goal is 60% of its average score on night 1,
rising to 87% on night 12. With 1.2 degrees and 0.06 seconds it reaches 3 stars on most nights.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/lanternloop_esp32/lanternloop_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `ll.c` and `ll.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 85 KB of RAM (76.8 KB is the framebuffer). The save is 120 bytes, written to flash at most every 5 seconds.
Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/ll.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb and tap its bottom or centre to throw. On a computer:
Left/Right aim, Space, Up or Enter throw, Tab fine aim, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DLL_TEST -O2 c/ll.c c/test/host.c -lm -o lltest`, then `./lltest shots` (screenshots as PPM),
`./lltest bot <aim error> <timing error> <tries>` (autopilot plays every night), `./lltest endless` (Long Night runs),
`./lltest dirty` (partial screen updates and a check that copying only those areas rebuilds the frame exactly).
