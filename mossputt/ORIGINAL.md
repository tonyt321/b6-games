# Mossputt

An original pixel-art mini putting game for a 320x240 screen and an iPod-style click wheel.
Tuck the tortoise keeps three little gardens behind his house and has turned them into a putting course.
Putt across 18 holes, beat par, earn stars and unlock new balls.

Aiming and hitting are always separate steps, and nothing needs two inputs at once:
spin the wheel to aim, press once to start the power bar, press again to putt.

The whole game is one C file, `c/mp.c` (with `c/mp.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10).

## The game
- 18 holes in 3 gardens of 6: Clover Lawn (walls, corners, bumpers, a hill), Lily Bank (ponds, sand, slopes)
  and the Glasshouse (ice, sliding flower pots, burrows). Finish a round in one garden to open the next.
- Every hole fits on one still screen, so the ESP32 only redraws the ball, the aim line and the power bar.
- Bumpers kick the ball back, sand slows it, the pond costs one stroke, arrows are slopes, ice barely slows it,
  flower pots slide across gaps, and a burrow pops the ball out of its twin with the same speed.
- A round is 6 holes (a few minutes). Score names: hole in one, eagle, birdie, par, bogey. At most 8 putts per hole.
- Stars per hole (best score): under par 3, par 2, up to 2 over 1. 54 stars in all.
- Stars unlock 5 more balls (at 6, 14, 22, 32 and 44 stars), a longer aim line that shows the first bounce (9 stars)
  and a slower power bar (26 stars).
- Practice mode replays any hole of an open garden. Best score per hole and best round per garden are kept.
- Saves by itself, including a round in progress (hole, strokes so far, where the ball lies).

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | aim (1 degree a click, faster spins turn faster) | scroll |
| Play/pause or centre | first press starts the power bar, second press putts | select |
| Forward (>>) | fine aim on/off (a quarter degree a click) | sound on/off on the title |
| Back (<<) | cancel the power bar; pause | go back |

## Partial screen updates
`mp_dirty_rects()` compares 16x16 tiles with the previous frame and returns only the changed ones,
merged into rectangles. The ESP32 sketch sends only those. Measured with `./mptest dirty` on all 18 holes:
aiming 1-7% of the screen per frame, the power bar 0.5-2%, a rolling ball 0.7-2% (worst single frame 8%),
waiting 0-2%. A full-screen push happens only when a menu or a new hole appears.

## Pacing and tuning
`./mptest bot 3 0.08` plays every hole with an autopilot that misses its aim by about 3 degrees and its
power by about 8%: it scores about par over the 18 holes (52.8 against par 53). With 1.5 degrees and 4% it
scores about 39. The pars are in `HOLES[]` in `mp.c`; the hole layouts are the text grids above them.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/mossputt_esp32/mossputt_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `mp.c` and `mp.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 100 KB of RAM (76.8 KB is the framebuffer). The save is 76 bytes, written to flash at most every 5 seconds.
Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/mp.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb and tap its bottom or centre. On a computer: Left/Right aim,
Space, Up or Enter press, Tab fine aim, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DMP_TEST -O2 c/mp.c c/test/host.c -lm -o mptest`, then `./mptest shots` (screenshots as PPM),
`./mptest bot <aim error> <power error> <tries>` (autopilot plays every hole), `./mptest round` (plays the three gardens as rounds),
`./mptest dirty` (partial screen updates and a check that copying only those areas rebuilds the frame exactly).

## Changes for B6

- The palette, 18 holes, font, tortoise, star, ground tiles, help pages and ball
  names moved to `data.bin`, outside the 32,512-byte code slot. Edit them in
  `gendata.py` and run `python -I mossputt/gendata.py`. Its layout is `Data` in
  `mp.c`.
- Repeated text drawing shares small helpers, and some arrays live in the app's
  work memory.
- Nothing was cut. Screens, sounds and saves match the original frame for frame
  in scripted play of every garden, hole and menu.
