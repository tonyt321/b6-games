# Burrowlight

An original pixel-art dig-down mining game for a 320x240 screen and an iPod-style click wheel.
Pell the hedgehog tinker drives a little drill crawler called the Lantern under the hill village of
Thimblewick, digs up ore, sells it, upgrades the rig and digs about 1,000 m down to ring the silent
Deep Bell. The ring cracks the floor open, and below it the endless deep goes on forever.

The whole game is one C file, `c/bl.c` (with `c/bl.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 32-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.

## Random, endless and light
- Every new game rolls a random seed, so each hill is different: caves, ore, rocks, hazards, chests and the
  hiding spots of the 8 relics all come from the seed. The deep's biome order changes per world too.
- No tile map is kept in RAM. Every tile is rebuilt from the seed when it is needed; only dug tiles are stored,
  one bit each (2.6 KB for the hill, 0.96 KB for a 192-row window of the deep).
- The deep never ends. A camp every 200 m has a Pit stop, Market, Workshop and a lift to the village.
  Old tunnels more than 240 m above your deepest point cave in (that is what keeps memory fixed), so the
  camp lifts are the way home. Ore is worth more the deeper it sits, danger grows, and the drill, hull,
  battery, fan and cargo keep upgrading past their named tiers (+1, +2 ...).

Memory on the ESP32: about 88 KB of RAM in total (76.8 KB framebuffer, 4.8 KB lighting, 3.8 KB game state).
The save is 3,784 bytes.

## Saving
The engine exposes its whole state as one block of bytes (`bl_save_data`, `bl_save_size`, `bl_load`).
`bl_save_dirty()` says when it changed, `bl_save_urgent()` says when the player just paused or went into a
building. The ESP32 sketch writes it to flash (NVS) at most every 10 seconds, or 2 seconds after an urgent
moment. The web page writes it to the browser's localStorage every 2 seconds and when the page is hidden.
It saves your exact position, cargo, charge and hull too, so you continue where you stopped.

## The game
- 8 hill layers: Topsoil, Clay beds, Rootwood, Sunken caves, Glowworm grotto, Fossil deep, Ember vents, Bell hollow.
  Then the deep: Crystal roots, Mirror caves, Starfall seam, Hollow hum, repeating deeper and richer.
- 9 ores from Copper bead ($15) to Starglass ($4,000) and, in the deep only, Echo crystal ($9,000+).
- Darkness: your lamp lights a circle around you; glowworms and magma glow. Ore sense shows ore in the dark.
- Hazards: falling rocks, gas pockets, water pockets, magma, heat in the Ember vents and the deep, fall damage.
- Rig: drill (decides how deep you can dig), hull, battery, fan, cargo, lamp, chassis (module slots).
- Modules: ore sense, cooler, springs, seal, ore press, recycler. 8 combos (for example Prospector, Steam engine).
- Items: spare cell, patch kit, blast charge, lift balloon, way post (the Lift then takes you back down to it).
- Village: Pit stop (refill and repair in one go, free top-up if you are broke), Market (sells everything at once),
  Workshop, Store, Notice board (3 jobs at a time), Lift, Home (relics, records, sound, new season).
- Modern touches: cash every 50 m, jobs, a new random event most days from day 3, a goal line at the bottom of the
  screen, tips on first play, full cargo swaps out your cheapest ore, a tow team instead of game over,
  corner help that slides you into tunnels, autosave, new seasons with +25% ore value each.

## Controls (click wheel; the MENU button is never used)
| Input | In the mine | In menus |
|---|---|---|
| Spin the wheel | drive left or right (4 clicks = 1 tile); drive into a wall to drill sideways | scroll |
| Centre (hold) | drill down; at a door, go in | select |
| Play/pause (hold) | fly up with the fan (also slows a fall) | confirm or buy |
| Back (<<) | pause: map, help, sound | go back |
| Forward (>>) | items | next tab in the Workshop |

## Pacing
Tuned with the desktop autopilot: it rings the Bell after about 2 hours of play (124 minutes in the last run).

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/burrowlight_esp32/burrowlight_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `bl.c` and `bl.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

## Web build
`sh build.sh` compiles `c/bl.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb and hold its bottom (play) to fly or its centre to drill.
On a computer: Left/Right drive, Space or Down drills, Up or Enter flies, Esc pauses, Tab opens items.

## Desktop test runner
`gcc -std=c99 -DBL_TEST -O2 c/bl.c c/test/host.c -lm -o bltest`, then `./bltest shots` (38 screenshots as PPM),
`./bltest dirty` (how much of the screen changes per frame, and a check of the partial updates),
`./bltest bot 150` (autopilot plays until the Bell), `./bltest bot 300 endless` (keeps going into the deep).

## Changes for B6

The engine was 43 KB over the app's code slot. No features were removed.

- `bl.c` has two halves. Drawing, tiles and light (`BL_HOT`) run natively. The
  rules, menus, shops and screens (`BL_COLD`) are compiled by `gendata.py` into
  RV32IM bytecode in `data.bin`, and the interpreter in `vm.h` runs them from
  the app's work memory. The CPU never executes `data.bin` itself.
- After changing `bl.c` or the import list in `main.c`, run
  `python -I burrowlight/gendata.py`. It writes `data.bin` and `vm_gen.h`.
- Desktop tests compile both halves as ordinary C, so test the interpreter in
  the firmware simulator.
- Generated tiles and the hill outline are cached, and the lamp light uses
  whole numbers. A few pixels at the edge of the light can differ.
