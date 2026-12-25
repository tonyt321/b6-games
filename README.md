# B6 game pack

37 small games made elsewhere for a 320 × 240 click-wheel player, ported to B6
native apps. Each folder holds the game's engine, its notes (`ORIGINAL.md`), a
generated `README.md` and a `main.c` that joins it to B6 through
[common/b6game.h](common/b6game.h).

## Install

On B6 firmware with the App Store: **Apps → App Store**, pick a game, **Get**.
Another address can be added under **App Store → Sources → Add Source**. These
games are unsigned native code with full access to the player, so only add
sources you trust.

On older firmware, turn on **Settings → Developer Apps** and copy the `.b6dev`
files from the [latest release](https://github.com/tonyt321/b6-games/releases/latest)
to `/Apps` on the card.

## Make your own game or app

**[The guide](sdk/README.md) has everything you need**: the kit, a preview that runs on your
PC, five small examples and how to publish in the App Store from your own GitHub repository.

```sh
python sdk/play.py sdk/examples/rally/main.c --game     # play it in a window
python sdk/kit.py dev sdk/examples/rally/main.c --name Rally --id dev.yourname-rally --game
```

## Games

Tested on simulator image `adbdc4f748078b88`, not on a real board.

* **Size**: bytes used of the 32,512-byte app slot. **Data**: bytes of art, text
  and tables kept outside it.
* **Desktop**: `sh tools/games.sh`, about 40 seconds of scripted and random play
  under AddressSanitizer, checking every draw against the engine's own frame.
* **Simulator**: `sh tools/sim.sh IMAGE FOLDER`, which installs, opens, plays,
  leaves with Menu and reopens.
* **ms**: median time between 33 ms updates in a separate timing build
  (`sh tools/perf.sh`), with the highest reading when it is well above that.

| Game | ID | Version | Size | Data | Desktop | Simulator | ms |
| --- | --- | --- | --- | --- | --- | --- | --- |
| [Batterflip](batterflip/README.md) | `dev.batterflip` | 2 | 16,020 | — | pass | pass | 33 |
| [Burrowlight](burrowlight/README.md) | `dev.burrowlight` | 1 | 14,648 | 98,712 | pass | pass | 33 |
| [Chipwall](chipwall/README.md) | `dev.chipwall` | 2 | 15,276 | — | pass | pass | 33 |
| [Cloudmason](cloudmason/README.md) | `dev.cloudmason` | 2 | 18,252 | — | pass | pass | 33 |
| [Curlworm](curlworm/README.md) | `dev.curlworm` | 2 | 14,208 | — | pass | pass | 33 |
| [Dingpost](dingpost/README.md) | `dev.dingpost` | 2 | 14,280 | — | pass | pass | 33 |
| [Flurry Run](flurryrun/README.md) | `dev.flurryrun` | 2 | 16,408 | — | pass | pass | 33 |
| [Glowmoth](glowmoth/README.md) | `dev.glowmoth` | 2 | 22,148 | — | pass | pass | 33 |
| [Goldwake](goldwake/README.md) | `dev.goldwake` | 1 | 28,304 | 92,800 | pass | pass | 33 |
| [Hookloft](hookloft/README.md) | `dev.hookloft` | 2 | 26,404 | — | pass | pass | 33 (max 37) |
| [Hoopdrift](hoopdrift/README.md) | `dev.hoopdrift` | 2 | 17,368 | — | pass | pass | 33 |
| [Hopbox](hopbox/README.md) | `dev.hopbox` | 2 | 14,820 | — | pass | pass | 33 |
| [Kindlekeep](kindlekeep/README.md) | `dev.kindlekeep` | 2 | 24,228 | — | pass | pass | 33 (max 69) |
| [Laneshift](laneshift/README.md) | `dev.laneshift` | 2 | 13,344 | — | pass | pass | 33 |
| [Lanternloop](lanternloop/README.md) | `dev.lanternloop` | 2 | 26,328 | — | pass | pass | 33 |
| [Linesong](linesong/README.md) | `dev.linesong` | 1 | 28,512 | 45,208 | pass | not run | — |
| [Mazewhirl](mazewhirl/README.md) | `dev.mazewhirl` | 2 | 19,276 | — | pass | pass | 33 (max 43) |
| [Mossputt](mossputt/README.md) | `dev.mossputt` | 1 | 27,688 | 10,496 | pass | pass | 33 |
| [Plumdrop](plumdrop/README.md) | `dev.plumdrop` | 2 | 13,756 | — | pass | pass | 33 |
| [Prismhop](prismhop/README.md) | `dev.prismhop` | 2 | 20,072 | — | pass | pass | 33 (max 44) |
| [Puffrise](puffrise/README.md) | `dev.puffrise` | 2 | 15,888 | — | pass | pass | 33 |
| [Quillspin](quillspin/README.md) | `dev.quillspin` | 2 | 22,380 | — | pass | pass | 33 |
| [Rackwood](rackwood/README.md) | `dev.rackwood` | 1 | 27,128 | 44,176 | pass | pass | 33 |
| [Reelbrook](reelbrook/README.md) | `dev.reelbrook` | 2 | 28,100 | — | pass | pass | 33 |
| [Rimrally](rimrally/README.md) | `dev.rimrally` | 2 | 14,216 | — | pass | pass | 35 (max 39) |
| [Rotorhop](rotorhop/README.md) | `dev.rotorhop` | 2 | 14,204 | — | pass | pass | 33 |
| [Scrapwing](scrapwing/README.md) | `dev.scrapwing` | 1 | 12,716 | 88,082 | pass | pass | 33 |
| [Shardring](shardring/README.md) | `dev.shardring` | 2 | 21,884 | — | pass | pass | 33 (max 76) |
| [Skimring](skimring/README.md) | `dev.skimring` | 2 | 25,100 | — | pass | pass | 33 (max 60) |
| [Skiploop](skiploop/README.md) | `dev.skiploop` | 2 | 14,128 | — | pass | pass | 33 |
| [Springstep](springstep/README.md) | `dev.springstep` | 1 | 30,888 | 1,536 | pass | pass | 33 |
| [Switchback](switchback/README.md) | `dev.switchback` | 2 | 12,144 | — | pass | pass | 33 |
| [Threadlight](threadlight/README.md) | `dev.threadlight` | 2 | 12,984 | — | pass | pass | 33 |
| [Tickstep](tickstep/README.md) | `dev.tickstep` | 2 | 13,228 | — | pass | pass | 33 |
| [Tidepop](tidepop/README.md) | `dev.tidepop` | 1 | 21,656 | 142,100 | pass | pass | 33 |
| [Twirldrop](twirldrop/README.md) | `dev.twirldrop` | 2 | 19,588 | — | pass | pass | 33 |
| [Upright](upright/README.md) | `dev.upright` | 2 | 19,068 | — | pass | pass | 33 |

The timing runs are short. Known slower moments: Burrowlight while digging makes
the screen scroll (about 47 ms), Rackwood for about two seconds while a rival
plans a shot (about 68 ms), and Kindlekeep, Shardring and Skimring for a moment
after opening.

Linesong has not been run in the simulator or timed yet.

In some games, leaving with Menu in the middle of a run drops that run's score.

## Controls

| Control | Action |
| --- | --- |
| Wheel, Center | As in the original; holding Center works |
| Previous / Next | The original's Back (usually pause) and Forward |
| Play/Pause | The original's Play while no music plays, otherwise pauses the music |
| Menu | Leave; progress is saved |

## Build

[Set up the compilers](sdk/README.md#set-up) first.

```sh
python sdk/play.py batterflip/main.c --game     # play one on the PC
sh tools/games.sh                               # packages in dist/Apps, desktop test
python sdk/kit.py source OUT dist/Apps          # App Store files
```

Burrowlight, Goldwake, Linesong, Mossputt, Rackwood, Scrapwing, Springstep and Tidepop also need their
data, for example `--data goldwake/data.bin`. `tools/sim.sh` and `tools/perf.sh` run the
firmware's simulator, which is not public.

Raise `version.txt` when a game changes; the App Store only offers higher versions.

## License

Everything here, the games and the kit, is free to use, change, share and sell under the
[MIT License](LICENSE). Keep the license text with copies of the code.
