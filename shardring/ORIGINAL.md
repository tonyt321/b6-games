# Shardring

An original pixel-art game for a 320x240 screen and an iPod-style click wheel.
A ball bounces inside a round arena. Rings of coloured shards sit round a stone core in the middle. Spin the wheel to
swing a curved paddle round the rim, keep the ball in, and break every shard to clear the level.

The whole game is one C file, `c/sr.c` (with `c/sr.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, doubled for the score and titles).

## How it plays
- **Spin the wheel to swing the paddle.** One full turn of the wheel is one full turn of the paddle. That is the only control in play.
- Where the ball hits the paddle steers it: the middle sends it straight back in, the ends send it off at an angle.
- Grey shards take two hits. Gold shards make the paddle wider for 10 seconds.
- Shards broken before the ball comes back to the paddle score more (10, 20, 30... up to 80 each).
- From level 3 the rings turn, each the other way from its neighbour. Each level the ball is a little faster.
- When three shards are left they blink, and the paddle aims the ball at one of them after 5 quiet seconds, so a level never drags.
- Three balls; one more every third level (up to five). Back (<<) pauses.

## Saved
Best score, best level, number of runs and the sound setting.

## Partial screen updates
The still backdrop is drawn once and kept as a 4-bit copy (38.4 KB). Each frame starts from that copy, so only what moves
on top of it changes. `sr_dirty_rects()` hashes 16x16 tiles and returns the changed ones merged into rectangles; the
ESP32 sketch sends only those. Measured with the desktop test runner (`./srtest dirty`, an autopilot playing):

| Moment | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Title (demo rings turning) | 9.5% | 12.0% |
| Level 1 to 2 | 2.4% | 10.3% |
| Level 5 (rings turning) | 21.8% | 32.7% |
| Level 10 | 17.5% | 27.3% |
| Spinning the paddle fast | 4.4% | 13.0% |

Most of the cost is the turning rings; level 1 and 2 rings stand still.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play-testing
Three play-test loops with an autopilot (hundreds of levels) found and fixed:
1. A paddle that swung onto the ball just behind its face let it through; it now catches it. Turning rings jumped once per
   frame and could swallow the ball; they now turn in small steps and push the ball along. The last few shards took 14 s on average.
2. The serve started the ball overlapping the inner ring. A loss could still look covered by the paddle; the catch zone now reaches the loss line.
3. Frame-by-frame look at bounces and serves: nothing odd found. 0 balls lost while the paddle covered them, longest rally inside the rings 12 s (then a gentle outward nudge).
All four test modes also ran under AddressSanitizer and UndefinedBehaviorSanitizer with no errors.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/shardring_esp32/shardring_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `sr.c` and `sr.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 120 KB of RAM (76.8 KB framebuffer + 38.4 KB backdrop copy). The save is 32 bytes (best score, best level, mute).
Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/sr.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb. On a computer: Left/Right (or the mouse wheel) swing the paddle, Enter picks in menus, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DSR_TEST -O2 c/sr.c c/test/host.c -lm -o srtest`, then `./srtest shots` (PPM screenshots in `shots/`),
`./srtest dirty` (the table above), `./srtest bot 0.5 8` (autopilot runs: skill 0 to 1, number of runs, then a report of
odd events), `./srtest fuzz 1 40000` (random presses through every screen) and `./srtest seq 0.5 200` (16 frames in a row).
