# Springstep

An original one-button rhythm runner for a 320x240 screen and an iPod-style click wheel.
Tock, a wind-up tin mouse who lives in an old music box, runs by himself to the beat of each song.
You only jump. Six songs, three hidden cogs in each, eight looks for Tock to unlock, and an endless mode.

The whole game is one C file, `c/sp.c` (with `c/sp.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.

## How it plays
- Tock runs on his own. **Centre or play/pause jumps; hold it to keep jumping.** Nothing else to hold or steer.
- Springs launch a big jump. Brass rings: press again in the air to jump off them.
- Pink kite gate: hold to rise, let go to sink. Blue flip gate: press to swap floor and ceiling. Orange gate: back to running.
- Spikes and walls send you back to the start (or to the last flag in practice), after a short pause, with a try counter.
- Progress bar, percent and cogs at the top. Best percent, tries and cogs are saved per song.

## Songs (each about 55 to 72 seconds)
1. Attic Lullaby (easy: jumps, steps, pits, springs)
2. Clockwork Tick (rings, block hops, spring ledges)
3. Paper Garden (kite sections)
4. Gutter Rag (flip sections)
5. Moon Waltz (everything mixed)
6. Midnight Chime (faster, everything mixed)
Plus Wind-Down, an endless random run that speeds up, with your best distance saved.

Clearing a song opens the next. Practice (>> on a song) drops a flag every 2 seconds and restarts you there;
clearing a song in practice opens the next too. Cogs and cleared songs unlock Tock's looks
(Tin, Copper, Brass, Jade, Ruby, Night, Gold, Starlight), with a "next look" progress bar on the song list.

## Music
Each song has its own tune, written by the engine from a chord progression and a seed, and it follows
Tock's position, so the obstacles land on the beat (4 tiles per beat; faster songs have a faster tempo).
The web page plays a music-box melody with bass and drums. On the ESP32 a piezo plays the melody.

## Light on memory and the screen
- Levels are short pattern strings ("s" spike, "r" ring over a pit, "k" kite gate...). The world is built
  column by column into a 128-column ring buffer (1.9 KB), so no level maps are stored.
- The background never scrolls; only the obstacles and Tock move. `sp_dirty_rects()` returns the 16x16 tiles
  that changed. In the desktop test the songs change 3 to 10% of the screen per frame on average.
- RAM on the ESP32: about 80 KB (76.8 KB framebuffer). The save is 76 bytes.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Centre or play/pause | jump (hold to keep jumping) | select |
| Back (<<) | pause (resume, restart, practice on/off, songs, sound) | go back |
| Forward (>>) | | start the song in practice mode |
| Spin the wheel | not needed | scroll |

## Tested
The desktop test runs a search over every way to press the button and proves that each song can be finished,
also when presses only change every 1/12 second at four different offsets (so no frame-perfect timing is needed),
that all 18 cogs can be collected and the song still finished, and that 16 random endless runs can last 150 seconds.
It also replays the found presses through the real game loop.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/springstep_esp32/springstep_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER (22).
4. Upload. `sp.c` and `sp.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

## Web build
`sh build.sh` compiles `c/sp.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone, press the wheel's centre or tap the game screen to jump. While a song plays, any touch on the wheel
jumps at once (except <<, which pauses). In menus, spin the wheel to scroll.
On a computer: Space or Up jumps, arrow keys scroll menus, Enter selects, Esc pauses, Tab is >>.

## Desktop test runner
`gcc -std=c99 -DSP_TEST -O2 c/sp.c c/test/host.c -lm -o sptest`, then `./sptest solve` (every song beatable),
`./sptest cogs`, `./sptest endless 16`, `./sptest dirty` (screen change per frame and a check of the partial updates),
`./sptest shots` (screenshots as PPM), `./sptest lens` (song lengths), `./sptest map 2 300` (text map of a song).

The engine source is kept in four parts (`prelude.c`, `game.c`, `game2.c`, `game3.c`) that are joined into `sp.c`:
`cat c/prelude.c c/game.c c/game2.c c/game3.c > c/sp.c`.

## Changes for B6

The code slot holds 32,512 bytes, so the font, the six song patterns and the
help text live in `data.bin`, written by `gendata.py` and read through
`b6_data()` in `sp.c`. `main.c` makes the assembler use 4-byte calls in place of
8-byte ones. The game itself, its songs and its looks are unchanged.
