# Quillspin

An original pixel-art one-button throwing game for a 320x240 screen and an iPod-style click wheel.
Bristle the porcupine throws quills at a target that hangs from a branch and spins. Each quill sticks where
the target is when it arrives. Hit a quill that is already stuck and yours bounces off: the run is over.

Playing needs one button only. The wheel scrolls the menus.

The whole game is one C file, `c/qs.c` (with `c/qs.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10).

## The game
- Throw every quill in your pile to clear the stage. The pile grows from 6 to 12 quills.
- Five targets, five stages each: a log, a mushroom cap, an orange slice, a sunflower and a moon rock.
- The spin changes as you go: steady, pulsing, swinging back and forth, stop and go, reversing, and jerky.
- Grey thorns are already stuck in later targets. Apples on the rim are worth hitting.
- Every 5th stage is a boss (Old Oak, Toadstool Tom, Citrus Sam, Sunny Sue, Moon Rock) with more quills and a
  trickier spin. Beat one and you can start from the stage after it next time, plus 3 apples.
- 10 apples buy one continue per run. Apples collected over time unlock quill colours: Berry (15), Sky (40), Gold (80), Ember (150).
- A run is a few minutes. Best stage and best score are saved, along with apples and quill colour.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Play/pause | throw | confirm |
| Centre | throw | select |
| Spin the wheel | not used | scroll |
| Back (<<) | pause | go back |
| Forward (>>) | not used | next help page |

## Partial screen updates
The forest is drawn the same every frame. The target is small and fixed in the middle, and its centre is drawn
from rings that look the same at any angle, so as it spins only the ring of tiles around its rim changes.
The engine sends only the 16x16 tiles that changed, merged into rectangles (`qs_dirty_rects`).
Measured with `./qstest dirty` (60 frames a second):

| What is happening | Share of the screen sent per frame |
|---|---|
| Stage 1, target spinning | 2.4% (worst frame 4%) |
| Stages 1 to 4, throwing | 6.8% on average (worst 23%, when a cleared target bursts) |
| Stages 11 to 14, throwing | 10.9% on average (worst 29%) |
| Sunflower target spinning (petals all round the rim) | 7.8% |
| Stages 1 to 4 with low effects | 4.6% |

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/quillspin_esp32/quillspin_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `qs.c` and `qs.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 36 bytes, written to flash at most every 5 seconds.
Sound effects play on the piezo; the music is in the web version only. Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/qs.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you tap the bottom or centre of the drawn wheel to throw. On a computer: Space, Up or Enter throw, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DQS_TEST -O2 c/qs.c c/test/host.c -lm -o qstest`, then (with a `shots` folder) `./qstest shots` (18 screenshots as PPM),
`./qstest dirty` (partial screen updates and a check that the sent tiles rebuild the screen exactly),
`./qstest bot 14` (an autopilot that waits for 14 degrees of clear space plays 20 runs).
