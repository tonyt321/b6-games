# Scrapwing

A pixel-art launch-and-upgrade flying game for a 320x240 screen. Bandit the raccoon launches a junkyard
contraption off a ramp, flies for distance, and spends the cash on better parts.

The whole game is one C file, `sw.c` (with `sw.h`). It has no libc calls, no heap, and draws into a
320x240 8-bit framebuffer with a 32-colour palette. The same file runs on an ESP32 and, compiled to
WebAssembly, in a browser.

## What is in the game
- 7 core parts and 6 gadgets with 4 to 10 tiers each: ramp, cart frame, wings, nose cone, booster, fuel, tail fins,
  nitro, grapple hook, nut magnet, scrap scanner, bounce kit, solar cells. Gadget slots and 8 combos.
- Skill: ramp angle and a launch timing meter before you slide down the ramp, nose control with stalls,
  ground skips (perfect skips under 7 degrees), loops that fill a hype bar, Overdrive, nitro timing, fuel management.
- Odd stuff in the sky: grapple swings on balloons, gravity-flip portals, wormholes, jelly clouds, storm clouds
  that zap you but give nitro, sky whales, thermals, geese, rings, fuel cans, satellites in space.
- 14 run cards (from day 4) such as Moon day, Mirror day, Glass cannon, Beat the ghost.
- A ghost of your best run, daily wind, 9 ground zones and 5 sky layers up to space at 50 km.
- 44 goals with cash rewards, records, and Rebuild: trade upgrades for stars that raise all cash and buy perks.

## Controls: an iPod-style click wheel
The MENU button is never used.

| Input | Menus | Flight |
|---|---|---|
| Spin the wheel | scroll (16 lines per turn) | tilt the ramp, then steer; the nose turns as far as the wheel turns, one full turn is a loop |
| Play/pause (bottom) | enter / confirm, buy in the workshop | launch, then use your gadget: nitro, or hold it near a balloon to swing on the hook |
| Centre | select; equip or remove a gadget in the workshop | hold to boost |
| Back (<<) | go back | pause |
| Forward (>>) | next page in long lists | |

The first flights show one tip at a time ("Spin the wheel to turn the nose", "Hold center to boost"...).

## Strategy: gadget slots and combos
Your cart frame decides how many gadgets you can equip at once (1 to 3). The six gadgets are nitro,
grapple hook, nut magnet, scrap scanner, bounce kit and solar cells. Eight combos reward parts that work
together, for example Rocket glider (booster 3+ and wings 4+: more lift while boosting) or Treasure hunter
(magnet and scanner equipped: nuts worth 50% more). The Combos page shows what each needs and which are active.

## Pacing
Cash per metre, per metre of height, per nut, per stunt and per goal is set by the `PAY_` values near the
top of `sw.c`. They are tuned so reaching space takes about two hours.

## Faster screen updates
`sw_dirty_rects()` compares the frame with the previous one in 16x16 tiles and returns only the
rectangles that changed. The ESP32 sketch sends just those. In the desktop test, menus change about
2 to 12% of the screen per frame, aiming 3%, and a fast flight about 22% with `sw_set_lowfx(1)`
(which drops the full-screen speed streaks) or 49% without it. A test copies only those rectangles
into a second buffer every frame and checks it matches the real frame.

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/scrapwing_esp32/scrapwing_esp32.ino` and pick the input at the top:
   - `INPUT_IPOD_WHEEL`: a real iPod click wheel on its 2-wire bus (clock on pin 18, data on 19, 3.3 V).
     The packet reading follows public notes from Jason Garr's and Gigahawk's click wheel projects,
     confirmed there on a 4th gen / Photo wheel. Other generations may differ: set `CW_DEBUG 1` to print
     raw packets, and set `CW_POSITIONS` to the number of wheel positions in one turn.
   - `INPUT_ENCODER`: a rotary encoder plus centre, back, forward and play buttons (each to GND).
   Optional piezo on PIN_BUZZER.
4. Upload. Progress saves to flash (NVS), at most once every 5 seconds.

Memory: about 90 KB of RAM (76.8 KB is the framebuffer), no PSRAM needed. The screen is pushed
line by line as RGB565 from the palette.

## Web build
`./build.sh` compiles `c/sw.c` to WebAssembly with clang (`--target=wasm32`) and writes a single
`web/index.html` with the engine inside it. The page draws a click wheel you spin with your thumb;
on a computer, Up/Down or the mouse wheel spin it, Enter is play, Space is centre, Left/Right are back
and forward. Progress saves in the browser.

## Desktop test runner
`gcc -std=c99 -DSW_TEST c/sw.c c/test/host.c -lm -o swtest && ./swtest shots` plays scripted input and
writes frames as PPM images; `./swtest bot` lets a simple autopilot play many runs, and `./swtest dirty` measures how much of the
screen changes per frame and checks the partial updates.

## Changes for B6

The original is about 56 KB of code, more than the 32,512-byte app slot. Nothing
was cut. The maths, drawing and per-pixel loops of `sw.c` are native; the rules,
menus and scenes (`vm.c`) are compiled to RV32IM code in `data.bin`, which the
small interpreter in `vm.h` runs. After changing `sw.c`, `vm.c` or `vmcalls.h`,
run `python -B scrapwing/gendata.py`, then `sh tools/games.sh scrapwing`.

The desktop test compiles all of `sw.c` directly. `test/vm.c` checks the
interpreted build against it: every frame, sound cue and save byte must match.

For speed, the hill noise uses a sine table and the craft rotation uses
fixed-point steps. An edge pixel can differ from the original here and there.
