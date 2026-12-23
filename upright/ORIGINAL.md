# Upright

A simple one-button bottle flip game for a 320x240 screen and an iPod-style click wheel, in plain flat shapes.
One button does the playing. The wheel only scrolls the menus.

The whole game is one C file, `c/ur.c` (with `c/ur.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.

## How it plays
- A bottle stands on a table. Hold the button: the meter at the side fills up and down. Let go to flick the bottle across the room.
- More meter, further flick. The bottle always spins one full turn on the way, so landing in the middle of the target also lands it standing. Land short or long and it comes down tilted; too tilted and it falls over.
- Land standing: +1. Almost dead straight: PERFECT, +2. The next target appears on the other side of the room: a table, a stool, a wall shelf or a crate.
- Every 4 points the targets get narrower and further away. From 12 points some shelves say 2 FLIPS: the bottle spins twice, worth 2 more.
- Landing back on the table it left is no point and no miss: try again.
- One fall (on the floor, off an edge or over on its side) ends the game. The best score is saved.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Play/pause or centre | Hold to charge, let go to flip | confirm |
| Spin the wheel | not used | scroll |
| Back (<<) | pause | go back |

## Partial screen updates
The background never moves. The engine compares 8x8 tiles with the previous frame and sends only the ones that
changed, merged into rectangles (`ur_dirty_rects`). Measured with `./urtest dirty` at 60 frames a second:

| What is happening | Share of the screen sent per frame |
|---|---|
| Waiting while playing | 0.0% on average (worst frame 0.0%) |
| Playing, first 40 s | 1.1% on average (worst frame 12.2%) |
| Playing at score 40+ | 1.1% on average (worst frame 12.4%) |
| Title | 0.0% on average (worst frame 0.0%) |

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/upright_esp32/upright_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `ur.c` and `ur.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes. Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/ur.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you press the centre of the drawn wheel (it reacts at once). On a computer: Space, Up or Enter; Esc pauses.

## Desktop test runner
`gcc -std=c99 -DUR_TEST -O2 c/ur.c c/test/host.c -lm -o urtest`, then (with a `shots` folder) `./urtest shots`,
`./urtest dirty` (partial screen updates, and a check that the sent tiles rebuild the screen exactly),
`./urtest bot 3 20` (an autopilot that is off by up to 3 frames plays 20 games), `./urtest stress` (mashing, holding,
never pressing, random pausing) and `./urtest extra` (how many frames of timing still work, by difficulty).
