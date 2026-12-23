# Dingpost

A simple one-button strength tester game for a 320x240 screen and an iPod-style click wheel, in plain flat shapes.
One button does the playing. The wheel only scrolls the menus.

The whole game is one C file, `c/dp.c` (with `c/dp.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.

## How it plays
- The white marker on the meter goes up and down at an even speed. Press when it is in the gold band at the top.
- The mallet comes down and the puck shoots up the post. In the gold band it rings the bell: +1. In the pale top of the band: PERFECT, +2.
- Below the band the puck only gets as high as you hit (WEAK, OK, STRONG, HERO marks on the post) and that is a miss.
- Every 3 points the marker speeds up and the gold band gets smaller. From 12 points the marker also changes speed on each trip up.
- Three misses end the game. The best score is saved.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Play/pause or centre | Press to swing the mallet | confirm |
| Spin the wheel | not used | scroll |
| Back (<<) | pause | go back |

## Partial screen updates
The background never moves. The engine compares 8x8 tiles with the previous frame and sends only the ones that
changed, merged into rectangles (`dp_dirty_rects`). Measured with `./dptest dirty` at 60 frames a second:

| What is happening | Share of the screen sent per frame |
|---|---|
| Waiting while playing | 0.9% on average (worst frame 0.9%) |
| Playing, first 40 s | 1.7% on average (worst frame 7.0%) |
| Playing at score 40+ | 1.8% on average (worst frame 6.2%) |
| Title | 0.0% on average (worst frame 0.0%) |

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/dingpost_esp32/dingpost_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `dp.c` and `dp.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes. Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/dp.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you press the centre of the drawn wheel (it reacts at once). On a computer: Space, Up or Enter; Esc pauses.

## Desktop test runner
`gcc -std=c99 -DDP_TEST -O2 c/dp.c c/test/host.c -lm -o dptest`, then (with a `shots` folder) `./dptest shots`,
`./dptest dirty` (partial screen updates, and a check that the sent tiles rebuild the screen exactly),
`./dptest bot 3 20` (an autopilot that is off by up to 3 frames plays 20 games), `./dptest stress` (mashing, holding,
never pressing, random pausing) and `./dptest extra` (how many frames of timing still work, by difficulty).
