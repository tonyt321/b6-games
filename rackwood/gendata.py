"""Split rw.c into native code and interpreted code for the B6 app slot.

    python -B -S rackwood/gendata.py

Reads rw.c (the whole game, used as it is by the desktop test) and writes
  rw_native.inc  the functions that stay native, plus stubs and imports
  data.bin       the functions in COLD, compiled as RV32IM for vm.inc
Run it again after changing rw.c, vm.inc or the lists below. Needs the RISC-V
compiler that ../firmware/apps/kit.py uses.
"""
import json
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
WORK = ROOT/'build'/(HERE.name+'-work')
STACK = 6144
COLD = set('''face scene_title scene_ladder scene_shop scene_help scene_intro scene_pause scene_frame scene_match cast
build_art build_med end_shot end_frame ai_update ai_start fire_human begin_turn begin_frame begin_continue
start_match show_msg rw_init rw_load fresh_save place_ball menu_list stat_bar coins_text textw textwc wrapt
cstat okf smoney sdist sputu star14 aim_next aim_default restore_table sync_save rack gauss pface rw_music'''.split())
# Small pure helpers: each side gets its own copy.
BOTH = set('''fabs_ minf maxf clampf mini maxi signf prac cpu_turn cur_mode venue circf floor_ sqrt_ cos_ grp_of'''.split())

TOKEN = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|//[^\n]*|[A-Za-z_]\w*|.', re.S)


def words(text):
    return {t for t in TOKEN.findall(text) if t[0].isalpha() or t[0] == '_'}


def drop_tests(text):
    out, skip = [], 0
    for line in text.split('\n'):
        if line.startswith('#ifdef RW_TEST'):
            skip = 1
        elif skip:
            if line.startswith('#if'):
                skip += 1
            elif line.startswith('#endif'):
                skip -= 1
        else:
            out.append(line)
    return '\n'.join(out)


def chunks(text):
    """Top-level pieces: ('pp'|'space'|'func'|'decl', text)."""
    i, start, depth, body = 0, None, 0, False
    out = []
    while i < len(text):
        if start is None and text[i] == '#':
            end = i
            while True:
                end = text.index('\n', end)
                if text[end-1] != '\\':
                    break
                end += 1
            out.append(('pp', text[i:end+1])); i = end+1
            continue
        t = TOKEN.match(text, i).group()
        i += len(t)
        if start is None:
            if t.isspace() or t.startswith(('/*', '//')):
                out.append(('space', t))
                continue
            start, depth, body = i-len(t), 0, False
        if t in '([{' and len(t) == 1:
            if t == '{' and depth == 0 and text[start:i-1].rstrip().endswith(')'):
                body = True
            depth += 1
        elif t in ')]}' and len(t) == 1:
            depth -= 1
            if body and depth == 0 and t == '}':
                out.append(('func', text[start:i])); start = None
        elif t == ';' and depth == 0:
            out.append(('decl', text[start:i])); start = None
    return out


def head(func):
    return func[:func.index('{')].rstrip()


def called(text):
    m = re.search(r'([A-Za-z_]\w*)\s*\(', text)
    return m and m[1]


def variables(decl):
    """Names declared by a static data declaration."""
    flat, depth = '', 0
    for t in TOKEN.findall(decl):
        if t.startswith(('/*', '//')):
            continue
        if t in ('{', '[') or (t == '(' and '=' in flat.rsplit(',', 1)[-1]):
            depth += 1
        if not depth:
            flat += t
        if t in ('}', ']') or (t == ')' and depth):
            depth -= 1
    names = []
    for part in flat.rstrip(';').split(','):
        found = re.findall(r'[A-Za-z_]\w*', part.split('=')[0])
        if found:
            names.append(found[-1])
    return names


def tool(name):
    gcc = shutil.which('riscv32-esp-elf-gcc') or json.loads(
        (ROOT.parent/'firmware/build/project_description.json').read_bytes())['c_compiler']
    return str(Path(gcc).with_name(Path(gcc).name.replace('gcc', name)))


def run(*args):
    return subprocess.run([str(a) for a in args], check=True, capture_output=True, text=True).stdout


def main():
    WORK.mkdir(parents=True, exist_ok=True)
    pieces = chunks(drop_tests((HERE/'rw.c').read_text(encoding='utf-8')))
    defined = {called(t) for k, t in pieces if k == 'func'}
    cold = COLD & defined
    print('not in rw.c:', ' '.join(sorted(COLD-defined)))

    hot = [t for k, t in pieces if k == 'func' and called(t) not in cold]
    seen = set().union(*(words(t) for t in hot))
    data = {}
    for k, t in pieces:
        if k == 'decl' and t.startswith('static') and not ('(' in t.split('=')[0] and '(*' not in t.split('=')[0]):
            constant = 'const' in t.split('=')[0] and not re.search(r'const char \*\w+ *=', t)
            data[t] = (variables(t), constant)
    # Data named by another shared initialiser is shared too (S_ = &scr).
    shared = {t for t, (names, constant) in data.items() if not constant and seen & set(names)}
    entries = sorted(n for n in cold if n in seen or n.startswith('rw_'))

    native, inner = [], []
    for k, t in pieces:
        if k in ('pp', 'space'):
            native.append(t); inner.append(t)
        elif k == 'func':
            name = called(t)
            proto = re.sub(r'^static ', '', head(t))+';'
            if name in cold:
                native.append(proto if name in entries else '')
                inner.append(proto+' '+re.sub(r'^static ', '', t) if name in entries else t)
            else:
                native.append(t)
                inner.append(t if name in BOTH else proto)
        elif t in data:
            native.append(t if data[t][1] or t in shared else '')
            inner.append(re.sub(r'^static ', '', t) if t in shared else t)
        elif t.startswith('static') and called(t) in defined:
            name = called(t)
            plain = re.sub(r'^static ', '', t)
            native.append(('' if name not in entries else plain) if name in cold else t)
            inner.append(plain if name in entries or (name not in cold and name not in BOTH) else t)
        else:
            native.append(t); inner.append(t)

    cfile, obj, so, script = WORK/'cold.c', WORK/'cold.o', WORK/'cold.so', WORK/'cold.ld'
    soft = '#define RW_FREESTANDING\n#include <stdint.h>\n'
    inner_text = ''.join(inner)
    cfile.write_text(soft+inner_text, encoding='utf-8', newline='\n')
    order = ''.join(f' LONG({n} - vm_start);' for n in entries)
    script.write_text('SECTIONS { . = 0; .vm : { vm_start = .;'+order+' *(.text .text.*) . = ALIGN(4);'
                      ' *(.rodata .rodata.* .srodata .srodata.*) . = ALIGN(4); *(.data .data.* .sdata .sdata.*) . = ALIGN(4);'
                      ' *(.got .got.plt) *(.bss .bss.* .sbss .sbss.* COMMON) . = ALIGN(4); BYTE(0) . = ALIGN(8); } }\n')
    run(tool('gcc'), '-O2', '-w', '-march=rv32im', '-mabi=ilp32', '-msmall-data-limit=0', '-mno-relax', '-fPIC', '-fno-plt',
        '-ffreestanding', '-fno-common', '-ffunction-sections', '-fdata-sections', '-fno-jump-tables', '-fno-tree-loop-distribute-patterns',
        '-I', HERE, '-c', cfile, '-o', obj)
    run(tool('gcc'), '-shared', '-nostdlib', '-march=rv32im', '-mabi=ilp32', '-Wl,--no-relax,-z,norelro,--gc-sections',
        '-T', script, obj, '-o', so)
    raw = WORK/'cold.bin'
    run(tool('objcopy'), '-O', 'binary', '-j', '.vm', so, raw)
    image = bytearray(raw.read_bytes())
    here = {}
    for line in run(tool('nm'), so).splitlines():
        f = line.split()
        if len(f) == 3:
            here[f[2]] = int(f[0], 16)
    base = here['vm_start']
    outside = set().union(*(set(data[t][0]) for t in shared)) if shared else set()
    imports, rows = [], []
    for line in run(tool('readelf'), '-rW', so).splitlines():
        m = re.match(r'([0-9a-f]{8})\s+[0-9a-f]{8}\s+(R_RISCV_\w+)\s+(.*)', line)
        if not m:
            continue
        at, kind, rest = int(m[1], 16), m[2], m[3].split()
        if kind == 'R_RISCV_NONE':
            continue
        if kind == 'R_RISCV_RELATIVE':
            rows.append((at-base, 0xffff, int(rest[-1], 16)-base))
            continue
        if kind not in ('R_RISCV_32', 'R_RISCV_JUMP_SLOT', 'R_RISCV_GLOB_DAT'):
            raise ValueError(line)
        name, add = rest[1], int(rest[3], 16)
        if name in here and name not in outside:
            rows.append((at-base, 0xffff, here[name]-base+add))
        else:
            if name not in imports:
                imports.append(name)
            rows.append((at-base, imports.index(name), add))
    # Relocated words hold nothing useful before loading.
    out = struct.pack('<II', len(image), len(rows))+bytes(image)
    for at, k, add in rows:
        assert at % 4 == 0 and 0 <= at < 1 << 18
        out += struct.pack('<II', at >> 2 | k << 16, add & 0xffffffff)
    (HERE/'data.bin').write_bytes(out)

    refs = ',\n    '.join(('(const void *)&' if n in outside else '(const void *)')+n for n in imports)
    text = ''.join(native)
    text = re.sub(r'\n{3,}', '\n\n', text)
    text = text.replace('  return at;\n', '  vm_image = memory + at; at += VM_IMAGE + VM_STACK;\n  return at;\n')
    text = text.replace('unsigned b6_bind(', 'static unsigned char *vm_image;\nunsigned b6_bind(')
    stubs = '\n'.join(f'VM_STUB({n}, {i})' for i, n in enumerate(entries))
    (HERE/'rw_native.inc').write_text(
        '// Written by gendata.py from rw.c: do not edit.\n'
        f'enum {{ VM_IMAGE = {len(image)}, VM_STACK = {STACK} }};\n#define G_DATA_SIZE {len(out)}\n'
        + text + f'\nstatic const void *const vm_import[] = {{\n    {refs} }};\n#include "vm.inc"\n{stubs}\n',
        encoding='utf-8', newline='\n')
    print(f'image {len(image)}, {len(rows)} relocations, {len(imports)} imports, {len(entries)} entries, data.bin {len(out)}')


if __name__ == '__main__':
    try:
        main()
    except subprocess.CalledProcessError as e:
        sys.exit(e.stderr[-6000:])
