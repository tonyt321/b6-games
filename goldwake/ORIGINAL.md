# Goldwake

An original pixel-art river gold dredge game for a 320x240 screen and an iPod-style click wheel.
Mossy the beaver inherits the Patience, an old wooden bucket-line dredge, from Aunt Wren. The dredge
digs on its own; you swing its bucket line with the wheel. It floats slowly down the Amberlee river,
past rock bars and log jams, to Saltmouth Bay and the sea.

The whole game is one C file, `c/gw.c` (with `c/gw.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.

## How it plays
- The bucket line always runs. Spin the wheel to swing it; it digs the first ground it touches.
  If nothing is in reach it dredges the riverbed for a trickle of fine gold.
- The banks get harder away from the water: silt, sand, gravel, clay, cobbles, hardpan, old terrace,
  boulders and bedrock. At first the tin scoops and short boom only reach the soft mud at the water's edge.
- Upgrades buy themselves. The bar along the top shows the next one and what is still missing
  (gold, iron, timber or garnets). The upgrade path is fixed: faster chain, longer boom, harder buckets,
  a better trommel (more gold per load) and the winch, which comes about 10 minutes in.
- The dredge drifts downriver by itself. Centre drops the anchor to stay and dig. Once the winch is built,
  play hauls the dredge back upriver, for example to dig the far banks that were too hard on the way down.
- Each of the 8 reaches ends at a gate across the river (rock bar, log jam, old weir, granite narrows,
  boulder bar, ironstone ledge, sunken bridge). The dredge stops there until its buckets can cut through.
- Resources: gold (money) from everything, iron from silt, sand and riverbed, timber from trees and from
  floating logs you catch with the buckets, garnets from clay and harder ground. Sparkles mark rich spots;
  sunken chests sit in the riverbed.
- Saltmouth Bay at the end has soft islands to keep dredging. A new river starts over with +25% gold.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | In menus |
|---|---|---|
| Spin the wheel | swing the bucket line (2 turns of the wheel = 1 turn of the boom) | scroll |
| Centre | drop or lift the anchor | select |
| Play/pause | start or stop the winch, once it is built | confirm |
| Back (<<) | pause: map, upgrades, help, stats, sound, new river | go back |
| Forward (>>) | river map | |

Nothing needs two inputs at once: aiming is the wheel, and the buttons are single presses.

## Random and light
- Each river is made from a random seed: its bends, widths, banks, trees, boulders, rich spots and chests.
- No map is kept in RAM. Each ground cell is rebuilt from the seed when needed; only dug cells are stored,
  one bit each (4.1 KB for the whole river).
- Memory on the ESP32: about 86 KB in total (76.8 KB framebuffer, 4.2 KB save, 3.5 KB ground textures).

## Saving
The engine exposes its whole state as one block of bytes (`gw_save_data`, `gw_save_size`, `gw_load`).
`gw_save_dirty()` says when it changed, `gw_save_urgent()` says when an upgrade, gate or pause just happened.
The ESP32 sketch writes it to flash (NVS) at most every 10 seconds, or 2 seconds after an urgent moment.
The web page writes it to the browser's localStorage every 2 seconds and when the page is hidden.

## Pacing
Tuned with the desktop autopilot, which digs everything it can reach: it reaches Saltmouth Bay after
about 2 hours 20 minutes (137 to 142 minutes over several random rivers).

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/goldwake_esp32/goldwake_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `gw.c` and `gw.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

## Web build
`sh build.sh` compiles `c/gw.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb, tap its centre for the anchor and its bottom for the winch.
On a computer: Left/Right swing the buckets, Space anchors, Enter winches, Esc pauses, Tab opens the map.

## Desktop test runner
`gcc -std=c99 -DGW_TEST -O2 c/gw.c c/test/host.c -lm -o gwtest`, then `./gwtest shots` (18 screenshots as PPM),
`./gwtest dirty` (how much of the screen changes per frame, and a check of the partial updates),
`./gwtest bot 200` (autopilot plays until the bay; `./gwtest bot 200 <seed>` for another river).

## Changes for B6

The code slot holds 32,512 bytes, so everything constant moved to `data.bin`,
written with `gwdata.h` by `gendata.py` (run `python -I goldwake/gendata.py`
after editing text, tables or art). It holds the text, material tables, upgrade
costs, smoothed font, ground textures, dredge and icon sprites and the still
title picture. The save and other state live in the app's work memory. A scripted
9,000-frame comparison draws and saves exactly what the original does. Upgrade
costs come from a table of 256 steps; from step 100 a few differ by one garnet,
and later steps cost the same as the last. `test/host.c` predates `data.bin`;
use `sh tools/games.sh goldwake`.
The ground (material, glint, depth) is worked out once per column and kept, which
took the river scene from about 67 ms an update to 33.
