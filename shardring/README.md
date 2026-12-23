# Shardring · v1

An original pixel-art game for a 320x240 screen and an iPod-style click wheel. A ball bounces inside a round arena. Rings of coloured shards sit round a stone core in the middle. Spin the wheel to swing a curved paddle round the rim, keep the ball in, and break every shard to clear the level.

Ported from the game pack. The engine is [sr.c](sr.c),
unchanged except that `tools/port.py` moved its large arrays into the app's
work memory and its ring drawing samples colours round the ring with an integer angle (`common/fastangle.h`), for speed. [main.c](main.c) connects it to B6 through
[common/b6game.h](../common/b6game.h). The original notes are in
[ORIGINAL.md](ORIGINAL.md).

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
sh tools/games.sh shardring                      # package, desktop test, screenshots
sh tools/sim.sh 8063b45a36327f91 shardring       # firmware simulator, disposable card
```

The package is `dist/Apps/dev.shardring.b6dev` (ID `dev.shardring`).
