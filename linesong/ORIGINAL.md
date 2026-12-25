# Linesong

An original fishing game for a 320x240 screen and a click wheel. The wheel is the reel: clockwise winds line in,
back gives line. The middle button casts, strikes and nets. You never need the wheel and a button at once.
Every name, fish, picture and tune in it was made for this game.

## What is in it

- **72 fish** in 12 waters: common, uncommon, rare, very rare, and one legend per water. The journal keeps the best size of
  each kind, with bronze, silver, gold and giant medals.
- **Shiny fish** (about 1 in 100 at first, up to about 1 in 10 if you keep catching the same kind) and **prism** fish, which are rarer still.
- **6 ways to fish:** float, fly, bottom, lure, ice, and trolling from a boat. Each has its own way of getting a bite.
- **12 waters by land, ice and boat**, opened by how many kinds you have caught, the right boat and the right rod.
- **78 pieces of tackle:** 16 rods, 8 reels, 12 lines, 24 baits and lures, 12 gadgets and 6 boats, and 8 sets that work together.
- **Weather, season, time of day, air pressure and water temperature at depth** all change what bites.
- **Wanted fish** to deliver, **Guess the fish** (name it from the fight before you see it), and a **Rod school**
  that shows every move slowly.

## How to read a fight

Each move shows in the rod tip and the line before it happens. Do the right thing early and it counts as a read:
the fish tires faster and pays more.

| Move | What you see first | What to do |
|---|---|---|
| Rest | Slow, even nods | Wind it in |
| Run | Nods get quick and deep, then the tip bends hard and the line slides away | Stop winding, or spin back |
| Jump | The line lifts and moves out, the tip eases up, the water bulges | Spin back to give slack |
| Dive | The nods stop, the tip is drawn smoothly down, the line comes in close | Wind hard at once |
| Shake | The tip rattles from side to side | Slow and steady |
| Charge | The tip springs up and the line sags | Wind as fast as you can |
| Sulk | No nods at all, the line hums | Wind, pause, wind, pause |
| Circle | The line draws slow loops and the bend comes and goes | Wind as it comes, ease as it goes |
| Roll | The line twists like a corkscrew and the tip pulses | Hold still until it stops |

Each kind also has its own tail beat, its own way of drifting and its own order of moves, so you learn to tell what is on the line.

### Two ways to lose it by pulling too hard

- **LINE** is how close the line is to breaking. Stronger line raises it. Rocks, teeth, ice and rolling wear it down.
- **HOOK** is how well the hook is holding. Every lip has its own limit. Pull past it, or wind through a jump or a head shake, and the
  hook tears out even when the line is fine. A soft rod, mono line, sharper hooks and the Silk touch set all spare it.

They pull against each other: braid is strong but tears lips, and a stiff rod stops a dive but costs you hook. A slack line can also let
the fish throw the hook, and a long run can take all the line on a small reel.
Turning the bars off in the options pays a quarter more for every fish.

## Controls

| | Fishing | Menus |
|---|---|---|
| Wheel | Clockwise reels in, back gives line | Move |
| Centre or Play | Cast, strike, net | Choose |
| Back (<<) | Pause | Go back |
| Forward (>>) | | Next page |

On a computer, in the web page: Right reels, Shift and Right reels fast, Left gives line, Space or Enter presses, Tab turns the page, Esc pauses or goes back.

## What testing found, and what changed

Three kinds of robot played it. All see the screen a quarter of a second late, like a person. One only watches the bars, one follows the
coach words, one reads the rod.

- **Round 1.** Slack after a charge never ended, winding through a jump barely hurt, and lure fish came too late. All three were fixed.
  The rod was moved so that more of the line shows, and N and M were redrawn to be readable.
- **Round 2.** Common fish in the far waters tore off too often for anyone who does not read the rod, so their mouths hold better now. Legends start
  further out. The two big boats cost less, the clock runs slower, and the message after a loss says what went wrong.
- **Round 3.** Random presses, 144,000 steps with memory checks: no crash, no dead end, the changed areas always match the full picture,
  saves come back the same, and damaged saves do not break it.

| 30 tries at each fish | Bars only | Coach words | Reads the rod |
|---|---|---|---|
| First 6 waters, tackle that fits, legends left out | 76% | 99% | 100% |
| Last 6 waters, tackle that fits, legends left out | 37% | 74% | 98% |
| The 12 legends with the best tackle | 0 to 95% | 0 to 100% | 95 to 100% |

- **Are the signs readable?** A simple program that sees only the tip and the line tells the 8 moves apart 98 to 100% of the time from the warning alone, and
  names the fish (out of the 6 in that water) in the first 12 seconds about 4 times in 5. Guessing would be 1 in 6.
- **Pace** for the robot that reads the rod: a second water after 4 minutes, 6 waters after about 45 minutes, 8 after about
  1 hour 40, all 12 after about 4 hours 40. It had 67 to 70 of 72 fish after 9 hours, and every fish can be caught. The robots play without breaks, so a person will be slower.

These are robots, not people. Whether it feels right in the hand is still yours to judge.

## Changing things

All numbers are rows in `c/ls_tables.h`: fish, waters, rods, reels, lines, lures, gadgets, boats, sets, moves, weather, texts. The layouts are in
`c/ls_data.h`. A new fish, rod or lure is a new row and a higher count there. New rows also need the matching bait bits and the save's lists to have room
(80 kinds of fish, 32 of each kind of tackle).

## The three builds

- `web/index.html`: one file, opens in any browser. `sh build.sh` rebuilds it (clang with wasm32).
- `esp32/linesong_esp32/`: Arduino sketch for ESP32, TFT_eSPI and a click wheel or an encoder. About 82 KB of memory; an S3 uses 64 KB more to draw faster.
- `b6/linesong/`: the folder for the B6 repository, and `b6/dev.linesong.b6dev`, the built package. The whole game fits: about 28,500 of the slot's 32,512 bytes, with
  45 KB in `data.bin`. See its README.

While you fish, 1 to 2% of the screen changes per frame. The music and the steady hum of the line are in the web page only; the ESP32 sketch chirps instead, and the B6 plays short buzzer cues.

## Not checked

- It has **not run on real hardware**, neither the B6 nor an ESP32. The B6 machine code did run in an emulator with the same pictures as the desktop build. The
  ESP32 sketch only had its code checked against stand-in libraries, not with the Arduino tools.
- Wheel feel, buzzer volume and frame rate need a look on the device. If the reel feels too fast or slow, the wheel steps per turn are the place to start.

## Tests

From `c/`: `gcc -std=gnu99 -w -DLS_TEST -O2 -I. test/host.c -lm -o lt`, then `./lt fight WATER TRIES`, `./lt legends`, `./lt play SKILL SEED HOURS`, `./lt shots FOLDER`.
Random input: `gcc -std=gnu99 -w -fsanitize=address,undefined -DLS_TEST -O1 -I. test/fuzz.c -lm -o fuzz && ./fuzz 1 20000 all`.
