# Lanternloop · v1

An original pixel-art hoop toss game for a 320x240 screen and an iPod-style click wheel. Pim the possum spends every night of the travelling fair on an old crate, throwing glowing balls through the lantern hoops that float over the tents. Clear 12 nights in three fairs, then see how long you last in the Long Night.

Ported from the game pack. The engine is [ll.c](ll.c),
unchanged except that `tools/port.py` moved its large arrays into the app's
work memory. [main.c](main.c) connects it to B6 through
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
sh tools/games.sh lanternloop                      # package, desktop test, screenshots
sh tools/sim.sh 8063b45a36327f91 lanternloop       # firmware simulator, disposable card
```

The package is `dist/Apps/dev.lanternloop.b6dev` (ID `dev.lanternloop`).
