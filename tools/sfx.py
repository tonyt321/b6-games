"""Write a buzzer tune for each of a game's sound cues into its main.c.

python -I tools/sfx.py FOLDER [FOLDER ...]

Reads the engine header's sound enum (XSND_NONE, XSND_MENU, ...) and picks a
short tune by what each name suggests. The table goes between the
`// sfx begin` and `// sfx end` lines, before the adapter include.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
# First match wins. Each tune is up to three (hz, ms) notes.
KINDS = [
    (r'NONE', []),
    (r'MENU|MOVE|TICK|SCROLL|NAV|CLICK|SELECT|TURN|ROTATE|SPIN|AIM|SWAP|CURSOR', [(1400, 12)]),
    (r'DENY|WRONG|BAD|BUMP|ERR|BLOCKED|NOPE|CANT', [(220, 50), (160, 70)]),
    (r'LOSE|OVER|DIE|DEATH|DEAD|CRASH|SPLAT|HURT|FAIL|BURN|EXPLO|BOOM|GAMEOVER|LIFE|DROWN',
     [(440, 70), (300, 90), (180, 160)]),
    (r'WIN|CLEAR|LEVEL|UNLOCK|RECORD|BEST|STAR|PERFECT|FULL|GOAL|DONE|COMPLETE|FLARE|COMBO|STREAK|NEW',
     [(784, 50), (1047, 50), (1568, 100)]),
    (r'COIN|GEM|BONUS|PICK|COLLECT|GOOD|CATCH|SCORE|POINT|GOLD|ORE|SELL|BUY|CASH|MONEY|SPARK|BEAD|GRAB|GET|FISH|HOOK|RING|HOOP|NET|SINKS|CUP',
     [(1319, 35), (1760, 55)]),
    (r'JUMP|FLAP|HOP|TOSS|THROW|SHOOT|SHOT|FIRE|SWING|CAST|LAUNCH|FLIP|PUTT|HIT|STRIKE|KICK|BOUNCE|BOOST|DASH|FLY|RISE|DROP|FALL',
     [(620, 25), (930, 30)]),
    (r'BREAK|SMASH|LAND|THUD|STEP|PLACE|STACK|SERVE|POUR|SET|LOCK|SNAP|PLOP|POP|SPLASH|DIG|DRILL|TAP|DING|BELL|CHIME',
     [(330, 30)]),
    (r'WARN|ALARM|DANGER|LOW|TIME|BEEP|COUNT|READY|GO', [(990, 40)]),
]


def tune_for(name):
    for pattern, notes in KINDS:
        if re.search(pattern, name):
            return notes
    return [(880, 25)]


def sounds(header: Path):
    text = header.read_text(encoding='utf-8')
    for body in re.findall(r'enum\s*\{([^}]*)\}', text, re.S):
        names = [n.strip().split('=')[0].strip() for n in body.split(',') if n.strip()]
        if names and names[0].endswith('_NONE') and 'SND' in names[0]:
            prefix = names[0][:-len('NONE')]
            return [n[len(prefix):] for n in names if n.startswith(prefix)]
    return None


def main():
    for folder in sys.argv[1:]:
        folder = ROOT/folder
        main_c = folder/'main.c'
        code = main_c.read_text(encoding='utf-8')
        header = next(p for p in folder.glob('*.h'))
        names = sounds(header)
        if not names:
            print(f'{folder.name}: no sound enum found')
            continue
        rows = []
        for name in names:
            notes = tune_for(name)
            cells = ', '.join(f'{hz}, {ms}' for hz, ms in notes) or '0'
            rows.append(f'    {{ {cells} }}, /* {name} */')
        block = '// sfx begin: written by tools/sfx.py\n#define G_SFX { \\\n' + ' \\\n'.join(rows) + ' \\\n}\n// sfx end\n'
        if '// sfx begin' in code:
            code = re.sub(r'// sfx begin.*?// sfx end\n', lambda _: block, code, flags=re.S)
        else:
            code = code.replace('#include "../common/b6game.h"', block + '#include "../common/b6game.h"')
        main_c.write_text(code, encoding='utf-8', newline='\n')
        print(f'{folder.name}: {len(names)} cues')


if __name__ == '__main__':
    main()
