# Burrowlight · v1

An original pixel-art dig-down mining game for a 320x240 screen and an iPod-style click wheel. Pell the hedgehog tinker drives a little drill crawler called the Lantern under the hill village of Thimblewick, digs up ore, sells it, upgrades the rig and digs about 1,000 m down to ring the silent Deep Bell. The ring cracks the floor open, and below it the endless deep goes on forever.

Ported from the game pack. The engine is [bl.c](bl.c),
unchanged except that `tools/port.py` moved its large arrays into the app's
work memory. [main.c](main.c) connects it to B6 through
[common/b6game.h](../common/b6game.h). The original notes are in
[ORIGINAL.md](ORIGINAL.md).

**Does not fit yet.** The code is 43116 bytes over the 32,512-byte app slot, so the kit builds no package. It passes the desktop test only.

| Control | Action |
| --- | --- |
| Wheel | As in the original (48 steps a turn) |
| Center | The original's centre button. Holding works: the game sees press and release |
| Previous | The original's Back (<<), usually pause |
| Next | The original's Forward (>>) |
| Play/Pause | The original's Play button while no music plays; while music plays it pauses the music |
| Menu | Leave. Progress saves (record `save`) |

The game fills the whole 320 × 240 screen (B6 full-screen mode). If the firmware refuses full screen, the bottom 20 rows are cut to fit the 320 × 220 app area.

Sound cues play as short buzzer tunes from `tools/sfx.py`. Background music
stops when a game opens, as the firmware does for games.

## Build and test

From the native-apps root in Git Bash:

```sh
sh tools/games.sh burrowlight                      # package, desktop test, screenshots
sh tools/sim.sh 8063b45a36327f91 burrowlight       # firmware simulator, disposable card
```

The package is `dist/Apps/dev.burrowlight.b6dev` (ID `dev.burrowlight`).
