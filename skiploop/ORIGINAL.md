# Skiploop

A simple one-button jump rope game for a 320x240 screen and an iPod-style click wheel, in plain flat shapes.
One button does the playing. The wheel only scrolls the menus.

The whole game is one C file, `c/sq.c` (with `c/sq.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.

## How it plays
- Two friends turn the rope. Press to jump. Your feet have to be off the ground when the rope passes under them.
- Each jump over the rope is +1. Timed so the rope passes at the top of your jump: PERFECT, +2.
- The rope turns a little faster with every jump, from 1.25 s a turn down to 0.36 s.
- From 12 jumps, now and then the turners call SLOW... for one slower turn, and later QUICK! right after it. The call shows half a turn before it reaches your feet.
- A press up to 0.1 s before you land still counts, so fast jumps in a row work.
- One trip ends the game. The best score is saved.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Play/pause or centre | Press to jump | confirm |
| Spin the wheel | not used | scroll |
| Back (<<) | pause | go back |

## Partial screen updates
The background never moves. The engine compares 8x8 tiles with the previous frame and sends only the ones that
changed, merged into rectangles (`sq_dirty_rects`). Measured with `./sqtest dirty` at 60 frames a second:

| What is happening | Share of the screen sent per frame |
|---|---|
| Waiting while playing | 0.9% on average (worst frame 33.7%) |
| Playing, first 40 s | 5.5% on average (worst frame 38.7%) |
| Playing at score 40+ | 6.7% on average (worst frame 12.7%) |
| Title | 0.0% on average (worst frame 0.0%) |

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/skiploop_esp32/skiploop_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `sq.c` and `sq.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes. Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/sq.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you press the centre of the drawn wheel (it reacts at once). On a computer: Space, Up or Enter; Esc pauses.

## Desktop test runner
`gcc -std=c99 -DSQ_TEST -O2 c/sq.c c/test/host.c -lm -o sqtest`, then (with a `shots` folder) `./sqtest shots`,
`./sqtest dirty` (partial screen updates, and a check that the sent tiles rebuild the screen exactly),
`./sqtest bot 3 20` (an autopilot that is off by up to 3 frames plays 20 games), `./sqtest stress` (mashing, holding,
never pressing, random pausing) and `./sqtest extra` (how many frames of timing still work, by difficulty).
