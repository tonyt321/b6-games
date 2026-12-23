# Game pack

36 small games made elsewhere for a 320 × 240 click-wheel player, ported to B6
native apps. Each folder holds the original engine, its notes (`ORIGINAL.md`),
a generated `README.md` and a `main.c` that joins it to B6 through
[common/b6game.h](common/b6game.h). Tools are in [tools/](tools/).

Checked on 2026-12-23 against simulator image `8063b45a36327f91` (code slot
32,512 bytes, full screen, games list up to 1,024). Not tried on a board.

* **Size** is the app slot use in bytes, or how far over the slot it is.
* **Desktop** is `sh tools/games.sh`: the adapter under AddressSanitizer with a
  fake OS, checking every draw against the engine's own frame, about 40 s of
  scripted and random input per game.
* **Simulator** is `sh tools/sim.sh 8063b45a36327f91 <folder>`: install on a
  disposable card, open from Apps → Games, wheel, Center, Previous, hold
  Center, Menu back to the list. Captures in `build/games/<folder>/sim.png`.
* **ms** is milliseconds per 33 ms game update read from the adapter's debug
  overlay (`sh tools/perf.sh`), median over the run; 33 is full speed. A single high
  maximum is a scene change (a title or backdrop being drawn).

| Game | ID | Size | Desktop | Simulator | ms |
| --- | --- | --- | --- | --- | --- |
| [Batterflip](batterflip/README.md) | `dev.batterflip` | 17,796 | pass | pass | 33 |
| [Burrowlight](burrowlight/README.md) | `dev.burrowlight` | too big: +43116 | pass | — | — |
| [Chipwall](chipwall/README.md) | `dev.chipwall` | 16,912 | pass | pass | 33 |
| [Cloudmason](cloudmason/README.md) | `dev.cloudmason` | 20,104 | pass | pass | 33 |
| [Curlworm](curlworm/README.md) | `dev.curlworm` | 15,664 | pass | pass | 33 |
| [Dingpost](dingpost/README.md) | `dev.dingpost` | 15,756 | pass | pass | 33 |
| [Flurry Run](flurryrun/README.md) | `dev.flurryrun` | 18,380 | pass | pass | 33 |
| [Glowmoth](glowmoth/README.md) | `dev.glowmoth` | 24,904 | pass | pass | 33 |
| [Goldwake](goldwake/README.md) | `dev.goldwake` | too big: +18272 | pass | — | — |
| [Hookloft](hookloft/README.md) | `dev.hookloft` | 30,048 | pass | pass | 33 |
| [Hoopdrift](hoopdrift/README.md) | `dev.hoopdrift` | 19,660 | pass | pass | 33 |
| [Hopbox](hopbox/README.md) | `dev.hopbox` | 16,424 | pass | pass | 33 |
| [Kindlekeep](kindlekeep/README.md) | `dev.kindlekeep` | 26,912 | pass | pass | 33 (max 142) |
| [Laneshift](laneshift/README.md) | `dev.laneshift` | 14,572 | pass | pass | 33 |
| [Lanternloop](lanternloop/README.md) | `dev.lanternloop` | 29,280 | pass | pass | 33 |
| [Mazewhirl](mazewhirl/README.md) | `dev.mazewhirl` | 21,776 | pass | pass | 33 (max 44) |
| [Mossputt](mossputt/README.md) | `dev.mossputt` | too big: +6636 | pass | — | — |
| [Plumdrop](plumdrop/README.md) | `dev.plumdrop` | 15,048 | pass | pass | 33 |
| [Prismhop](prismhop/README.md) | `dev.prismhop` | 22,416 | pass | pass | 33 (max 44) |
| [Puffrise](puffrise/README.md) | `dev.puffrise` | 17,908 | pass | pass | 33 |
| [Quillspin](quillspin/README.md) | `dev.quillspin` | 24,980 | pass | pass | 33 |
| [Rackwood](rackwood/README.md) | `dev.rackwood` | too big: +23564 | pass | — | — |
| [Reelbrook](reelbrook/README.md) | `dev.reelbrook` | 31,532 | pass | pass | 33 |
| [Rimrally](rimrally/README.md) | `dev.rimrally` | 15,884 | pass | pass | 33 (max 40) |
| [Rotorhop](rotorhop/README.md) | `dev.rotorhop` | 15,768 | pass | pass | 33 |
| [Scrapwing](scrapwing/README.md) | `dev.scrapwing` | too big: +45060 | pass | — | — |
| [Shardring](shardring/README.md) | `dev.shardring` | 24,532 | pass | pass | 33 (max 79) |
| [Skimring](skimring/README.md) | `dev.skimring` | 28,116 | pass | pass | 33 |
| [Skiploop](skiploop/README.md) | `dev.skiploop` | 15,680 | pass | pass | 33 |
| [Springstep](springstep/README.md) | `dev.springstep` | too big: +6592 | pass | — | — |
| [Switchback](switchback/README.md) | `dev.switchback` | 13,120 | pass | pass | 33 |
| [Threadlight](threadlight/README.md) | `dev.threadlight` | 14,180 | pass | pass | 33 |
| [Tickstep](tickstep/README.md) | `dev.tickstep` | 14,400 | pass | pass | 33 |
| [Tidepop](tidepop/README.md) | `dev.tidepop` | too big: +10476 | pass | — | — |
| [Twirldrop](twirldrop/README.md) | `dev.twirldrop` | 21,608 | pass | pass | 33 |
| [Upright](upright/README.md) | `dev.upright` | 21,556 | pass | pass | 33 |

## Controls

| Control | Action |
| --- | --- |
| Wheel | As in the original (48 steps a turn) |
| Center | The original's centre button, press and release both reach the game |
| Previous / Next | The original's Back and Forward |
| Play/Pause | The original's Play while no music plays, otherwise pauses the music |
| Menu | Leave; progress saves to the app's `save` record |

Sound cues play as short buzzer tunes (`tools/sfx.py` picks them by cue name).

## The seven that do not fit

Springstep, Mossputt, Tidepop, Goldwake, Rackwood, Burrowlight and Scrapwing
pass the desktop test but their code is 6–45 KB over the slot, so the kit makes
no package. They need a deeper rewrite (or a bigger slot) to ship.

## Install on the player

Download the `.b6dev` files from the latest
[Release](../../releases/latest). On the player, turn on **Settings → Developer
Apps**, copy the files to `/Apps` on the card, then open **Apps → Games**.
These are unsigned developer packages: only install builds you trust. Store
(signed `sd.`) versions are planned separately.

## Rebuild

Building needs the B6 firmware checkout next to this repo (`../firmware`, for
`apps/kit.py`, `b6_app.h` and the simulator) and the ESP-IDF RISC-V compiler.

```sh
sh tools/games.sh                 # all games: packages to dist/Apps, desktop test
sh tools/sim.sh 8063b45a36327f91 batterflip chipwall   # simulator, four at a time
python -I tools/readme.py batterflip                    # regenerate a README
```
