# Tidepop

An original pixel-art aim-and-pop colour matching game for a 320x240 screen and an iPod-style click wheel.
Nib the hermit crab lives in a tide pool. A reef of sea glass pearls grows down from an old raft above,
with baby crabs stuck inside. Shoot pearls, match 3 of a colour to pop them, drop whatever is left
hanging, free the babies and keep the reef above the line.

You only ever aim and shoot: spin the wheel to aim, press one button to shoot. Nothing needs two
things at once.

The whole game is one C file, `c/tp.c` (with `c/tp.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10) from the start.

## The game
- 60 levels in 6 areas: Sunny Shallows, Kelp Forest, Coral Garden, Shipwreck Bay, Glow Grotto, Moon Trench.
  Each area has its own look. Plus Deep Tide, an endless mode where a new row pushes in every few shots.
- 6 pearl colours, each with its own symbol (heart, star, drop, leaf, moon, ring) so they are easy to tell apart.
- Goals: pop every pearl, or free every baby crab (pods pop with their colour, or fall when cut loose).
- New things by area: baby pods (area 2), grey rocks that never pop and must be dropped (area 3),
  frozen pearls that crack when a neighbour pops (area 4).
- Each miss uses one dot of the reef meter; when it runs out the whole reef drops a row.
- Pops fill the tide meter. A full meter puts a Prism pearl (pops whatever colour it touches) in your queue,
  and later a Spark pearl that blasts everything near it.
- Streaks: popping on shots in a row multiplies the score up to x3.
- 3 stars for finishing within the shot target shown on the level card and in the side panel.
- Shell rank: every level gives XP and the rank bar fills by itself. Ranks unlock rewards automatically:
  long aim line with bounces and landing spot (rank 2), quick tide (3), Spark pearls (4), patient reef (5),
  second sight (6), lucky draw (7), rescue bonus (8), full tide start (10).
- Saves by itself, including the level you are in the middle of.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | aim (a fast spin turns faster) | scroll |
| Play/pause | shoot | confirm |
| Centre | shoot | select |
| Forward (>>) | swap your pearl with the next one | next area on the level map |
| Back (<<) | pause | go back |

## Pacing and tuning
The 3-star shot targets (`PAR[]` in `tp.c`) are the average shots of an autopilot that aims with about
5 degrees of error (`./tptest par`). That autopilot wins about 95% of levels on the first try; one with
10 degrees of error wins about 74%. Played in order, it reaches Shell rank 10 around the end of area 3.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/tidepop_esp32/tidepop_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `tp.c` and `tp.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 82 KB of RAM (76.8 KB is the framebuffer). The save is 548 bytes, written to flash at most every 5 seconds.
Only the changed parts of the screen are sent: about 3% of the screen per frame while aiming, 6% while shooting.
Sound effects play on the piezo; the music is in the web version only.

## Web build
`sh build.sh` compiles `c/tp.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb, tap its bottom or centre to shoot, its right side to swap.
On a computer: Left/Right aim, Space, Up or Enter shoot, Tab swaps, Esc pauses. Sound and music have their own buttons.

## Desktop test runner
`gcc -std=c99 -DTP_TEST -O2 c/tp.c c/test/host.c -lm -o tptest`, then `./tptest shots` (26 screenshots as PPM),
`./tptest bot 5` (autopilot plays every level 6 times), `./tptest campaign 5` (plays 1-1 to 6-10 in order),
`./tptest endless 5`, `./tptest dirty` (partial screen updates and a check of them), `./tptest par` (rebuilds the star targets).

## Changes for B6

The original engine was 10 KB over the 32,512-byte app slot. Same game, rearranged:

- Text, font, sprites, sine table, backdrops and the 60 starting reefs are in
  `data.bin`, made by `python -I gendata.py` along with `tp_data.h`. Run it
  after changing any of them.
- All changing state is in the app's work memory. The last backdrop is kept
  there instead of being redrawn every frame.
- Repeated drawing, text and menu code is shared. The save format is the same.
- Fixed: "CLEAN SWEEP +1000" in Deep Tide overflowed its buffer and never showed.
- Aim dots and rings can differ from the original by a pixel (rounding).
