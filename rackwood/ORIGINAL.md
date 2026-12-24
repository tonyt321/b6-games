# Rackwood

An original pixel-art 8-ball pool game for a 320x240 screen and an iPod-style click wheel.
June the otter plays eight animal rivals in pool halls around the woods, from Moss the toad at the
Lily Pad Diner up to Old Grizz the bear at the Hollow Crown.

Every shot is built one step at a time, and each step has one job. The wheel aims or sets something;
one press confirms it. Nothing ever needs two things at once.

The whole game is one C file, `c/rw.c` (with `c/rw.h`): no libc calls, no heap, an 8-bit 320x240
framebuffer and a 64-colour palette. The same file runs on an ESP32 and, compiled to WebAssembly, in a browser.
Text uses the large font (3x5 glyphs smoothed up to 6x10) from the start.

## A shot, step by step
1. **Ball in hand** (only after a foul, or to place the cue ball for the break): spin to move the cue ball
   left/right, press, then up/down, press. It starts on a good spot already.
2. **Aim**: spin to aim (a fast spin turns faster). The centre button jumps to your next ball. The guide shows the
   ghost ball, where the object ball goes and where the cue ball glances off; a better cue makes it longer.
3. **Roll**: spin to set top spin (the cue ball follows on) or back spin (it draws back).
4. **Side spin**: spin to set left or right spin, which bends the ball off the cushions.
5. **Power**: a meter swings up and down; press to set the power.
6. **Strike**: a needle sweeps across a bar; press when it is in the green. Green is a pure strike (no aim error,
   bonus coins). Early or late pushes the shot off line; let the needle run off the end and you miscue.

Back (<<) always goes back one step, or pauses.

## The game
- Real spin physics: each ball has a velocity and a 3D spin. Sliding friction turns spin into motion, so stun,
  follow and draw shots happen on their own; side spin changes the angle off a cushion; side spin also pushes the
  cue ball off line a little.
- 8-ball rules: open table after the break, the first ball potted picks your group, then the 8 ball.
  Fouls give ball in hand anywhere: the cue ball going in, hitting no ball, hitting the wrong ball first, or no ball
  reaching a rail after contact. Sinking the 8 early, or on a foul, loses the frame. The 8 on the break goes back on its spot.
- The ladder: 8 rivals, each with their own hall and felt colour, race to 1, 2 or 3 frames, getting sharper as you climb.
  The computer player tries its candidate shots in the physics and picks the one that pots and leaves the best next
  shot; each rival has their own aim and power error.
- Coins for frames, pots, pure strikes and beating rivals (double the first time). The cue shop has 8 cues with
  4 stats: aim (guide length), power, spin (how far off centre you can hit) and touch (a slower needle and a smaller error).
- Two players on one wheel, and practice (a single player clearing racks).
- Saves by itself after every shot, including a match in the middle of a frame.

## Controls (click wheel; the MENU button is never used)
| Input | Playing | Menus |
|---|---|---|
| Spin the wheel | aim; set roll or side spin; move the cue ball | scroll |
| Play/pause | confirm the step; set power; strike | confirm |
| Centre | confirm too; while aiming, jump to your next ball | select |
| Back (<<) | back one step; pause | go back |
| Forward (>>) | | next help page |

## ESP32 build (Arduino IDE)
1. Install the ESP32 board package and the TFT_eSPI library.
2. In TFT_eSPI's `User_Setup.h`, pick your driver (ILI9341 or ST7789, 320x240) and your SPI pins.
3. Open `esp32/rackwood_esp32/rackwood_esp32.ino` and pick the input at the top
   (`INPUT_IPOD_WHEEL` on clock pin 18 / data pin 19, or `INPUT_ENCODER` with buttons to GND). Optional piezo on PIN_BUZZER.
4. Upload. `rw.c` and `rw.h` in the sketch folder are copies of `c/`; copy them again after changing the engine.

Memory: about 86 KB of RAM (76.8 KB is the framebuffer). The save is 204 bytes, written to flash at most every 5 seconds.
Only the changed parts of the screen are sent: about 5% of the screen per frame while aiming, 3 to 7% while balls roll.
The computer player spends a few thousand physics steps (well under a second on an ESP32) planning a shot, spread over frames.
Sound effects play on the piezo; the music is in the web version only.

## Web build
`sh build.sh` compiles `c/rw.c` to WebAssembly with clang and writes a single `web/index.html` with the engine inside.
On a phone you spin the drawn wheel with your thumb and tap its bottom (play), centre or left side.
On a computer: Left/Right spin the wheel, Enter or Up is play, Space is the centre, Esc is back. Sound and music have their own buttons.

## Desktop test runner
`gcc -std=c99 -DRW_TEST -O2 c/rw.c c/test/host.c -lm -o rwtest`, then `./rwtest shots` (screenshots as PPM),
`./rwtest physics` (roll distances, side spin off a rail, draw and follow), `./rwtest matches 0.8 3` (an autopilot with
0.8 degrees of aim error plays every rival), `./rwtest trace` (prints every banner of one match), `./rwtest modes`
(two players and practice), `./rwtest dirty` (partial screen updates and a check of them).

## Changes for B6

- The game's code is larger than the 32,512-byte app slot. `rw.c` is still the
  whole game and the desktop test runs it as is. For the player, `gendata.py`
  splits it: physics, drawing and shot search become native code in
  `rw_native.inc`; menus, rules, the rival's planning and the character art are
  compiled as RV32IM into `data.bin` and run by the small interpreter in
  `vm.inc`. Run `python -B -S rackwood/gendata.py` after changing any of them.
- `tab_step` skips balls and rails that are too far apart to touch before doing
  float maths. Results are the same; the rival thinks about three times faster.
- 64 palette entries, so `main.c` sets `G_COLORS 64` for the shared adapter.
