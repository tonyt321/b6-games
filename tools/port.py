"""Bring one of the 320 x 240 game engines into this workspace as a B6 app.

python -I tools/port.py SOURCE_GAME_DIR FOLDER

Copies the engine, its header, desktop test and README into FOLDER, then moves
every large zeroed static array out of the 24 KiB code slot: each becomes a
pointer into the app's work memory, bound by a generated b6_bind(). Writes a
starter main.c when there is none. Running it again on a ported engine only
reports sizes.
"""
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GCC = Path('C:/Espressif/b6tools/tools/riscv32-esp-elf/esp-15.2.0_20251204/riscv32-esp-elf/bin/riscv32-esp-elf-gcc.exe')
NM = GCC.with_name('riscv32-esp-elf-nm.exe')
FLAGS = ['-Os', '-ffreestanding', '-march=rv32imac', '-mabi=ilp32', '-msmall-data-limit=0', '-mno-relax',
         '-fno-pic', '-fno-common', '-ffunction-sections', '-fdata-sections']
LIMIT = 256          # arrays at least this big leave the code slot


def large_statics(source: Path, prefix: str):
    out = ROOT/'build/games'/(source.stem + '.o')
    out.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([GCC, *FLAGS, f'-D{prefix.upper()}_FREESTANDING', '-c', source, '-o', out], check=True)
    rows = subprocess.run([NM, '-S', '--size-sort', out], check=True, capture_output=True, text=True).stdout
    found = []
    for line in rows.splitlines():
        parts = line.split()
        if len(parts) == 4 and parts[2] in 'bB' and int(parts[1], 16) >= LIMIT:
            found.append((parts[3], int(parts[1], 16)))
    return found


def split_top(text: str):
    """Split a declaration on commas outside brackets."""
    parts, depth, start = [], 0, 0
    for i, ch in enumerate(text):
        if ch in '([{':
            depth += 1
        elif ch in ')]}':
            depth -= 1
        elif ch == ',' and depth == 0:
            parts.append(text[start:i])
            start = i + 1
    parts.append(text[start:])
    return parts


def relocate(code: str, names):
    moved = []
    for name in names:
        m = re.search(r'(?m)^[ \t]*static\s[^;(]*?\b' + re.escape(name) + r'\s*\[[^;]*;', code)
        if not m:
            print(f'  ! {name}: no file-scope declaration found, left in the slot')
            continue
        statement = m.group(0)
        lead = statement[:statement.index('static')]
        body = statement[statement.index('static') + len('static'):-1]
        pieces = split_top(body)
        first = re.match(r'\s*((?:[A-Za-z_]\w*\s+)+?)([A-Za-z_]\w*\s*(?:\[.*)?)$', pieces[0], re.S)
        if not first:
            print(f'  ! {name}: unusual declaration, left in the slot')
            continue
        kind = first.group(1).strip()
        if kind.startswith('const'):
            continue
        decls = [first.group(2)] + pieces[1:]
        lines = []
        for decl in decls:
            d = decl.strip()
            dm = re.match(r'([A-Za-z_]\w*)\s*((?:\[[^\]]*\]\s*)+)(.*)$', d, re.S)
            if dm and dm.group(1) == name and '=' not in dm.group(3):
                lines.append(f'static {kind} (*{name}__p){dm.group(2).strip()};\n#define {name} (*{name}__p)')
                moved.append(name)
            else:
                lines.append(f'static {kind} {d};')
        code = code[:m.start()] + lead + '\n'.join(lines) + ('\n' if any('#define' in l for l in lines) else '') + code[m.end():]
    # Structs initialised with a moved array's address, e.g. { fb, W, H }:
    # clear the pointer (their first member) and set it when binding.
    fixups = []
    for name in moved:
        for fm in list(re.finditer(r'(static\s+\w+\s+(\w+)\s*=\s*\{\s*)' + re.escape(name) + r'(\s*,)', code)):
            fixups.append((fm.group(2), name))
        code = re.sub(r'(static\s+\w+\s+\w+\s*=\s*\{\s*)' + re.escape(name) + r'(\s*,)', r'\g<1>0\2', code)
    return code, moved, fixups


def main():
    source_dir, folder = Path(sys.argv[1]), ROOT/sys.argv[2]
    engine = [p for p in (source_dir/'c').glob('*.c') if p.stem not in ('game', 'game2', 'game3', 'prelude')]
    assert len(engine) == 1, engine
    engine = engine[0]
    prefix = engine.stem
    folder.mkdir(exist_ok=True)
    target = folder/engine.name
    if not target.exists():
        shutil.copy2(engine, target)
        shutil.copy2(engine.with_suffix('.h'), folder/(prefix + '.h'))
        (folder/'test').mkdir(exist_ok=True)
        shutil.copy2(source_dir/'c/test/host.c', folder/'test/host.c')
        shutil.copy2(source_dir/'README.md', folder/'ORIGINAL.md')
    code = target.read_text(encoding='utf-8')
    if 'b6_bind' not in code:
        big = large_statics(target, prefix)
        code, moved, fixups = relocate(code, [n for n, _ in big if '.' not in n])
        for n, size in big:
            if '.' in n:
                print(f'  ! function-local static {n} ({size} bytes) stays in the slot')
        binder = ['', '/* B6: large zeroed arrays live in the app work memory (tools/port.py). */',
                  'unsigned b6_bind(unsigned char *memory)', '{', '  unsigned at = 0;']
        for n in moved:
            binder.append(f'  {n}__p = (void *)(memory + at); at += (sizeof *{n}__p + 15) & ~15u;')
        for struct, name in fixups:
            binder.append(f'  *(void **)&{struct} = (void *){name};')
        binder += ['  return at;', '}', '']
        code = code.rstrip('\n') + '\n' + '\n'.join(binder)
        target.write_text(code, encoding='utf-8', newline='\n')
        print(f'{folder.name}: moved ' + ', '.join(f'{n} ({s})' for n, s in big if n in moved))
    left = large_statics(target, prefix)
    for n, s in left:
        print(f'  still in slot: {n} {s}')
    main_c = folder/'main.c'
    if not main_c.exists():
        rect = re.search(r'typedef struct \{[^}]*\}\s*(\w+Rect)\s*;', (folder/(prefix + '.h')).read_text(encoding='utf-8'))
        main_c.write_text(f'''// {folder.name} for B6. The engine in {engine.name} is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define {prefix.upper()}_FREESTANDING
#include "../common/b6soft.h"
#endif
// The engines put several statements on one line on purpose and keep a few
// unused helpers and debug values. Those warnings are not errors here.
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-const-variable"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include "{engine.name}"
#define B6G(x) {prefix}_##x
#define G_RECT {rect.group(1)}
#include "../common/b6game.h"
''', encoding='utf-8', newline='\n')


if __name__ == '__main__':
    main()
