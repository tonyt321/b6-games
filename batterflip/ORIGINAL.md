# Batterflip

A simple flip-and-stack pancake game in plain flat shapes, for a 320x240 screen and an iPod-style click wheel.
A cook stands in the background. A pancake drops from the top onto a tilted pan on the left and slides down it.
Press to stop it, let go to flip it across onto the stack on the plate held up on the right.

One button does the playing. The wheel only scrolls the menus.

The whole game is one C file, `c/bf.c` (with `c/bf.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.

## The game
- Timing: where the pancake is on the pan when you press decides where it lands. Too late and it slides off the pan.
- Holding: the longer you hold before letting go (up to about 3/4 of a second), the harder the flip, but only by a little.
- Pancakes are floppy. Each one lies flat where it is held up and drapes down over the edge where it sticks out,
  as it lands. One that lands off centre flops a bit further that way, so the stack builds crooked.
  A pancake sticking out too far slides off. A stack that leans too far sways as a warning, then tips over; land the next
  ones a little to the other side to straighten it.
- Near the middle is a PERFECT (2 points), anything else on the stack is 1. 10 on the plate is a full plate (+5) and it starts again.
- The pancakes slide faster as your score goes up.
- One miss (slides off the pan, misses the plate, slides off the stack or tips it over) ends the game. The best score is saved.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Play/pause or centre | hold to stop the pancake, let go to flip it | confirm |
| Spin the wheel | not used | scroll |
| Back (<<) | pause | go back |

## Partial screen updates
The background never moves. Only the pancake, the pan, the stack and the score change, and the engine sends only
the 16x16 tiles that changed, merged into rectangles (`bf_dirty_rects`). Measured with `./bftest dirty` (60 frames a second):

| What is happening | Share of the screen sent per frame |
|---|---|
| Pancake falling and sliding | 2.0% on average |
| Playing, first 40 seconds | 2.2% on average (worst frame 13%) |
| Playing at score 60 and up | 2.3% on average (worst frame 17%) |

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/batterflip_esp32/batterflip_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `bf.c` and `bf.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Holding the button matters in this game. The click wheel reader treats a button as let go when no packet has
arrived for 80 ms, so if a hold breaks up on your wheel, set CW_DEBUG to 1 and check that packets keep coming while a button is held.
Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 28 bytes. Not yet tried on real hardware.

## Web build
`sh build.sh` compiles `c/bf.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you hold the centre of the drawn wheel and let go (the centre reacts at once; the ring buttons wait a moment in case you are spinning). On a computer: hold Space, Up or Enter; Esc pauses.

## Desktop test runner
`gcc -std=c99 -DBF_TEST -O2 c/bf.c c/test/host.c -lm -o bftest`, then (with a `shots` folder) `./bftest shots`,
`./bftest dirty` (partial screen updates and a check that the sent tiles rebuild the screen exactly),
`./bftest bot 4` (an autopilot that misses by up to 4 pixels plays 10 games).
