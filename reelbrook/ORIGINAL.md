# Reelbrook

An original pixel-art fishing game for a 320x240 screen and an iPod-style click wheel.
Tansy the frog fishes from her dock. Press to cast, wait for a bite, press to strike, then spin the
wheel to reel the fish in while keeping the line tension in the safe band: too tight and it snaps,
too slack and the fish spits the hook. Nothing ever needs two inputs at once.

The whole game is one C file, `c/rb.c` (with `c/rb.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10).

## The game
- A fishing day is a short session: 5 casts at first (up to 8 with levels). The day's catch value is your score,
  and the best day is kept.
- Four waters, opened by how many kinds of fish you have caught: Lily Pond, Willow River (4 kinds),
  Misty Lake (8), Moon Pool (12). Each has its own sky and look.
- Twenty fish, five per water, each with its own depth, size range, strength and pattern. The fifth fish of each
  water is a legend that only shows up once you have caught the other four there.
- The journal fills by itself: best size and count for every fish, and hints (near the top, middle water, down deep)
  for the ones still missing.
- Angler level rises with the value of what you catch, and each level gives something by itself:
  stronger line, a faster reel, longer bite time, extra casts per day.
- Saves by itself, including a fishing day in progress.

## How a cast works
1. **Cast:** a power bar swings back and forth; press to cast. Far casts reach the bigger fish.
2. **Wait:** the lure sinks. Spinning clockwise pulls it in and up (and tempts fish), so you can fish shallow or deep.
   A fish swims up, may nibble, then bites: a `!` shows over it. Press then to strike. Too early and it swims off.
3. **Reel:** spin clockwise to reel. The needle shows line tension. When the fish runs, stop or spin back to give it line.
   The pink bar shows how tired the fish is; tired fish pull less. Bring it to the dock to land it.

## Controls (click wheel; the MENU button is never used)
| Input | Fishing | Menus |
|---|---|---|
| Spin clockwise | reel in, pull the lure up | scroll |
| Spin back | give the fish line | scroll |
| Play/pause or centre | cast, strike | confirm |
| Forward (>>) | | journal, next page |
| Back (<<) | pause | go back |

## Tuning
`./rbtest fight` lands every fish 20 times with an autopilot that reacts a quarter of a second late:
at level 1 ordinary fish land almost every time in 4-14 s, legends about 1 in 5; by level 8 legends land about
half the time or better. `./rbtest days` plays whole days, always at the newest water: it opens Moon Pool after
about 12 days (15 minutes) and reaches level 12 after about 40 days (under an hour). A person is slower than the autopilot. Tension, reel speed and fish strength are in `play_tick`
(`PS_FIGHT`) and the `FISH[]` table.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/reelbrook_esp32/reelbrook_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `rb.c` and `rb.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 80 KB of RAM (76.8 KB is the framebuffer). The save is 132 bytes, written to flash at most every 5 seconds.

## Partial screen updates
The scenery never moves: no scrolling, no animated water. Each frame the engine compares 16x16 tiles with the last
frame and `rb_dirty_rects()` returns only the changed ones, merged into rectangles; the sketch sends only those.
Measured with `./rbtest dirty` (share of the screen sent per frame):

| Moment | Average | 
|---|---|
| Power bar swinging | 1.2% |
| Cast in the air | 2.8% |
| Lure sinking, waiting for a bite | 1.5% |
| Fighting a fish | 5.3% |
| A whole day of play | 4.1% |
| Waiting with low effects (`rb_set_lowfx(1)`, no background fish) | 0.9% |

Only the catch card and the menus redraw large areas, once when they open. The test also copies just the
reported rectangles into a second screen and checks it always matches: 0 mismatches.
Sound effects play on the piezo; the music is in the web version only.

## Web build
`sh build.sh` compiles `c/rb.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb and tap its bottom or centre to cast and strike.
On a computer: hold Right to reel, Left to give line, Space or Enter to cast and strike, Tab for the journal, Esc pauses.

## Desktop test runner
`gcc -std=c99 -DRB_TEST -O2 c/rb.c c/test/host.c -lm -o rbtest`, then `./rbtest shots` (screenshots as PPM in
`/home/user/shots/rb`), `./rbtest fight`, `./rbtest days`, `./rbtest dirty`.
