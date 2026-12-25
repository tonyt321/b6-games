"""Write GAMES.md from the latest test results: python -I tools/overview.py IMAGE"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TEXT = '''# B6 game pack

{count} small games made elsewhere for a 320 × 240 click-wheel player, ported to B6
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

Tested on simulator image `{image}`, not on a real board.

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
{rows}

The timing runs are short. Known slower moments: Burrowlight while digging makes
the screen scroll (about 47 ms), Rackwood for about two seconds while a rival
plans a shot (about 68 ms), and Kindlekeep, Shardring and Skimring for a moment
after opening.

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
'''


def main():
    rows = []
    for o in sorted(ROOT.glob('*/ORIGINAL.md')):
        g, out = o.parent.name, ROOT/'build'/'games'/o.parent.name
        name = o.read_text(encoding='utf-8').splitlines()[0].lstrip('# ').strip()
        read = lambda p: p.read_text(encoding='utf-8').strip() if p.exists() else ''
        size = read(out/'size.txt')
        fits = size.isdigit()
        data = o.parent/'data.bin'
        ms = [int(v) for v in read(ROOT/'build'/'perf'/f'{g}.txt').split()[1:] if v.isdigit() and int(v)]
        mid = sorted(ms)[len(ms)//2] if ms else 0
        rows.append('| ' + ' | '.join([
            f'[{name}]({g}/README.md)', f'`dev.{g}`', read(o.parent/'version.txt'),
            f'{int(size):,}' if fits else 'too big: +' + re.sub(r'\D', '', size),
            f'{data.stat().st_size:,}' if data.exists() else '—',
            'pass' if read(out/'summary.txt').endswith('problems 0') else 'FAIL',
            'pass' if '| PASS' in read(out/'sim.txt') and sys.argv[1] in read(out/'sim.txt') else 'FAIL',
            (f'{mid}' + (f' (max {max(ms)})' if max(ms) > mid + 3 else '')) if ms else '—']) + ' |')
    (ROOT/'GAMES.md').write_text(TEXT.format(count=len(rows), image=sys.argv[1], rows='\n'.join(rows)),
                                 encoding='utf-8', newline='\n')
    print(len(rows), 'games;', sum('FAIL' in r or 'too big' in r for r in rows), 'with a problem')


if __name__ == '__main__':
    main()
