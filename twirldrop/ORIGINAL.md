# Twirldrop

An original pixel-art game for a 320x240 screen and an iPod-style click wheel.
A ball keeps bouncing on a tall tower of round platforms. Each platform has a gap, and some have red hot patches.
Spin the wheel to turn the tower so the ball drops through the gaps, all the way down to the gold goal.

The whole game is one C file, `c/td.c` (with `c/td.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10, doubled for the score and titles).

## How it plays
- **Spin the wheel to turn the tower.** One full turn of the wheel is one full turn of the tower. That is the only control in play.
- The ball never stops bouncing, so it never sits on an edge. When it comes down over a gap it drops to the next platform.
- Landing on red costs a ball (three, plus one every fourth tower). The red patch then cools so the run carries on.
- Three drops in a row light the ball on fire: the next platform it lands on is smashed, red or not.
- Drops in a row score more. Each tower is taller; from tower 6 some platforms turn by themselves.
- Fair by design: under every gap, the platform below has no red, so a plain drop never lands on red.
- A sliver at the border of a red patch counts as safe. Back (<<) pauses.

## Saved
Best score, best tower, number of runs and the sound setting.

## Partial screen updates
The still backdrop is drawn once and kept as a 4-bit copy (38.4 KB). Each frame starts from that copy, so only what moves
on top of it changes. `td_dirty_rects()` hashes 16x16 tiles and returns the changed ones merged into rectangles; the
ESP32 sketch sends only those. Measured with the desktop test runner (`./tdtest dirty`, an autopilot playing):

| Moment | Share of the screen sent per frame (average) | Busiest frame |
|---|---|---|
| Title (tower turning behind the menu) | 2.8% | 4.3% |
| Towers 1 to 3 | 25.6% | 51.7% |
| Tower 5 | 28.9% | 47.7% |
| Tower 10 | 32.5% | 48.3% |
| Spinning the tower fast | 21.9% | 40.0% |

Turning the tower changes every visible platform, and the camera scrolls down after each drop, so this game sends more than the others. The pole and sky never change, so they are never sent.
A copy check (apply only the rectangles to a second buffer and compare) found 0 wrong frames.

## Play-testing
Three play-test loops with an autopilot:
1. Gaps never let the ball through (the game compared the gap's number instead of its type). Fixed; runs were then far too easy.
2. Retuned: narrower gaps and more red from tower 5, some self-turning platforms from tower 6, lives every 4 towers. A careful
   autopilot now reaches tower 7 to 11 in about 1 to 1.5 minutes.
3. Frame-by-frame: the gold goal used to break under the ball, leaving it floating in mid air. It now stays and the ball sits on it.
   Bounces happen on the frame of landing; there is no resting state, so nothing can stick.
All four test modes also ran under AddressSanitizer and UndefinedBehaviorSanitizer with no errors.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/twirldrop_esp32/twirldrop_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `td.c` and `td.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 120 KB of RAM (76.8 KB framebuffer + 38.4 KB backdrop copy). The save is 32 bytes (best score, best tower, mute).
Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/td.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb. On a computer: Left/Right (or the mouse wheel) turn the tower, Enter picks in menus, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DTD_TEST -O2 c/td.c c/test/host.c -lm -o tdtest`, then `./tdtest shots` (PPM screenshots in `shots/`),
`./tdtest dirty` (the table above), `./tdtest bot 0.5 8` (autopilot runs: skill 0 to 1, number of runs, then a report of
odd events), `./tdtest fuzz 1 40000` (random presses through every screen) and `./tdtest seq 0.5 200` (16 frames in a row).
