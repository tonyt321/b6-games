# Goldwake · v1

An original pixel-art river gold dredge game for a 320x240 screen and an iPod-style click wheel. Mossy the beaver inherits the Patience, an old wooden bucket-line dredge, from Aunt Wren. The dredge digs on its own; you swing its bucket line with the wheel. It floats slowly down the Amberlee river, past rock bars and log jams, to Saltmouth Bay and the sea.

Ported from the game pack. The engine is [gw.c](gw.c),
unchanged except that `tools/port.py` moved its large arrays into the app's
work memory. [main.c](main.c) connects it to B6 through
[common/b6game.h](../common/b6game.h). The original notes are in
[ORIGINAL.md](ORIGINAL.md).

**Does not fit yet.** The code is 18272 bytes over the 32,512-byte app slot, so the kit builds no package. It passes the desktop test only.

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
sh tools/games.sh goldwake                      # package, desktop test, screenshots
sh tools/sim.sh 8063b45a36327f91 goldwake       # firmware simulator, disposable card
```

The package is `dist/Apps/dev.goldwake.b6dev` (ID `dev.goldwake`).
