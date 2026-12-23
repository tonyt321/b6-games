"""Write README.md for ported games from their ORIGINAL.md and main.c.

python -I tools/readme.py FOLDER [FOLDER ...]
"""
import re
import sys
from pathlib import Path

CHANGES = {
    'reelbrook': ' and `tools/packfont.py` packed its glyph strings into bit masks to fit the app slot',
    'shardring': ' and its ring drawing samples colours round the ring with an integer angle (`common/fastangle.h`), for speed',
    'prismhop': ' and its ring drawing samples colours round the ring with an integer angle (`common/fastangle.h`), for speed',
    'skimring': ', its backdrop noise reads a fixed-point sine table and its rings sample their gaps with an integer angle (`common/fastangle.h`), for speed',
    'twirldrop': ' and its platforms draw from per-pixel angle tables built once (`common/fastangle.h`), for speed',
}

ROOT = Path(__file__).resolve().parent.parent


def main():
    for name in sys.argv[1:]:
        folder = ROOT/name
        original = (folder/'ORIGINAL.md').read_text(encoding='utf-8')
        main_c = (folder/'main.c').read_text(encoding='utf-8')
        title = original.splitlines()[0].lstrip('# ').strip()
        paras = [p.strip() for p in original.split('\n\n')[1:] if p.strip() and not p.startswith('#')]
        about = ' '.join(paras[0].split()) if paras else ''
        play_to_game = 'G_PLAY_TO_GAME' in main_c
        screen = ('The game fills the whole 320 × 240 screen (B6 full-screen mode). '
                  'If the firmware refuses full screen, ' +
                  ('one row in twelve is left out to fit the 320 × 220 app area.' if 'G_SQUASH' in main_c else
                   'the bottom 20 rows are cut to fit the 320 × 220 app area.'))
        size = ROOT/'build'/'games'/name/'size.txt'
        size = size.read_text().strip() if size.exists() else ''
        fits = ('' if not size.startswith('FAILED') else
                '\n**Does not fit yet.** The code is ' + re.sub(r'\D', '', size) +
                ' bytes over the 32,512-byte app slot, so the kit builds no package. '
                'It passes the desktop test only.\n')
        text = f'''# {title} · v1

{about}

Ported from the game pack. The engine is [{next(folder.glob("*.h")).stem}.c]({next(folder.glob("*.h")).stem}.c),
unchanged except that `tools/port.py` moved its large arrays into the app's
work memory{CHANGES.get(name, '')}. [main.c](main.c) connects it to B6 through
[common/b6game.h](../common/b6game.h). The original notes are in
[ORIGINAL.md](ORIGINAL.md).
{fits}
| Control | Action |
| --- | --- |
| Wheel | As in the original (48 steps a turn) |
| Center | The original's centre button. Holding works: the game sees press and release |
| Previous | The original's Back (<<), usually pause |
| Next | The original's Forward (>>) |
| Play/Pause | {"The original's Play button" if play_to_game else "The original's Play button while no music plays; while music plays it pauses the music"} |
| Menu | Leave. Progress saves (record `save`) |

{screen}\n\nSound cues play as short buzzer tunes from `tools/sfx.py`. Background music\nstops when a game opens, as the firmware does for games.

## Build and test

From the native-apps root in Git Bash:

```sh
sh tools/games.sh {name}                      # package, desktop test, screenshots
sh tools/sim.sh 8063b45a36327f91 {name}       # firmware simulator, disposable card
```

The package is `dist/Apps/dev.{name}.b6dev` (ID `dev.{name}`).
'''
        (folder/'README.md').write_text(text, encoding='utf-8', newline='\n')
        print(folder.name)


if __name__ == '__main__':
    main()
