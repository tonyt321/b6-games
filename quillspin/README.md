# Quillspin · v1

An original pixel-art one-button throwing game for a 320x240 screen and an iPod-style click wheel. Bristle the porcupine throws quills at a target that hangs from a branch and spins. Each quill sticks where the target is when it arrives. Hit a quill that is already stuck and yours bounces off: the run is over.

Ported from the game pack. The engine is [qs.c](qs.c),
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
sh tools/games.sh quillspin                      # package, desktop test, screenshots
sh tools/sim.sh 8063b45a36327f91 quillspin       # firmware simulator, disposable card
```

The package is `dist/Apps/dev.quillspin.b6dev` (ID `dev.quillspin`).
