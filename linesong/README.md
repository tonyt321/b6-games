# Linesong · v1

An original fishing game for a 320x240 screen and a click wheel. Wind the wheel to reel, spin back to
give line, and read the bend of the rod and the way the line moves to know what the fish does next. Pull too
hard and either the line snaps or the hook tears out of the lip. 72 fish, 12 waters, 6 ways to fish.

This is the whole game, nothing cut. The engine is [ls.c](ls.c), one file with its tables in [ls_tables.h](ls_tables.h). It is too big for the 32,512-byte app slot, so it uses the method that Rackwood uses:
[gendata.py](gendata.py) puts the tables, the texts, the menus and the bookkeeping in `data.bin`, and
[vm.inc](vm.inc) runs the menus and bookkeeping from there. The drawing and the fight itself are native code.
[main.c](main.c) connects it to B6 through [common/b6game.h](../common/b6game.h). Notes on the game are in
[ORIGINAL.md](ORIGINAL.md).

| Control | Action |
| --- | --- |
| Wheel | Clockwise winds line in, back gives line (48 steps a turn). Moves through menus |
| Center | Cast, strike, net. Choose in menus |
| Previous | Pause. Go back in menus |
| Next | Next page in the journal and tackle |
| Play/Pause | The same as Center while no music plays; while music plays it pauses the music |
| Menu | Leave. Progress saves (record `save`, 424 bytes) |

## Build and test

From the repository root:

```sh
sh tools/games.sh linesong                      # package, desktop test, screenshots
```

The package is `dist/Apps/dev.linesong.b6dev` (ID `dev.linesong`).

After changing `ls.c` or a table in `ls_tables.h`, run `python3 linesong/gendata.py` first. It writes
`data.bin`, `ls_native.inc` and `ls_native_size.h`. It needs a RISC-V gcc and either its linker with
`-shared` or `ld.lld`.

## What was checked, and what was not

- Slot: about 28,500 of 32,512 bytes. Data: about 45 KB. Work memory: 256 KB, of which about 172 KB is used.
- The real RISC-V machine code from the package ran under an emulator next to the desktop build, on the same
  input: a robot fishing in all 12 waters, and random presses. Every compared frame was the same.
- `tools/games.sh linesong`: builds, and the desktop test finds 0 problems.
- **It has not run on a real B6, nor in the firmware simulator.** Frame rate, wheel feel and buzzer volume
  still need checking on the device.
