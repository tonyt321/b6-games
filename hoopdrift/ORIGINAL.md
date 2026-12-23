# Hoopdrift

A simple one-button basketball shooting game for a 320x240 screen and an iPod-style click wheel, in plain flat shapes.
One button does the playing. The wheel only scrolls the menus.

The whole game is one C file, `c/hd.c` (with `c/hd.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.

## How it plays
- The arrow at the ball swings up and down on its own. Press to shoot at that angle. The ball speed is set for the hoop, so only the angle matters.
- A dotted line shows where the ball will go. It reaches the hoop at first, then gets shorter as you score, and is gone from 30 points.
- A basket is 2 points, a swish (nothing touched) 3. Three in a row or more: +1 on each (HOT HAND).
- After each basket the hoop moves to a new spot. From 6 points it starts to drift up and down, later side to side, later both, a bit faster each time. The arrow swings faster too.
- The arrow only swings over high arcs, so a flat shot that would clip the front of the rim is never offered.
- You have 3 balls: each miss loses one. A ball that sits on the rim gets a small push off. The best score is saved.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Play/pause or centre | Press to shoot | confirm |
| Spin the wheel | not used | scroll |
| Back (<<) | pause | go back |

## Partial screen updates
The background never moves. The engine compares 8x8 tiles with the previous frame and sends only the ones that
changed, merged into rectangles (`hd_dirty_rects`). Measured with `./hdtest dirty` at 60 frames a second:

| What is happening | Share of the screen sent per frame |
|---|---|
| Waiting while playing | 1.8% on average (worst frame 2.7%) |
| Playing, first 40 s | 2.1% on average (worst frame 12.8%) |
| Playing at score 40+ | 2.4% on average (worst frame 13.0%) |
| Title | 0.0% on average (worst frame 0.0%) |

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/hoopdrift_esp32/hoopdrift_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `hd.c` and `hd.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 32 bytes. Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/hd.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you press the centre of the drawn wheel (it reacts at once). On a computer: Space, Up or Enter; Esc pauses.

## Desktop test runner
`gcc -std=c99 -DHD_TEST -O2 c/hd.c c/test/host.c -lm -o hdtest`, then (with a `shots` folder) `./hdtest shots`,
`./hdtest dirty` (partial screen updates, and a check that the sent tiles rebuild the screen exactly),
`./hdtest bot 3 20` (an autopilot that is off by up to 3 frames plays 20 games), `./hdtest stress` (mashing, holding,
never pressing, random pausing) and `./hdtest extra` (how many frames of timing still work, by difficulty).
