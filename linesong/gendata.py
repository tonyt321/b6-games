"""Split ls.c for the B6 app slot and write data.bin.

    python -B linesong/gendata.py

Reads ls.c, ls_data.h and ls_tables.h (the whole game, also used as it is by the desktop test) and writes
  data.bin       the tables (the Data struct), the texts marked X("..."), and the functions in COLD compiled
                 as RV32IM for the small interpreter in vm.inc
  ls_native.inc  the functions that stay native, plus stubs and imports
The way of splitting is Rackwood's (rackwood/gendata.py). Run it again after changing the engine or the list below.
Needs a RISC-V compiler (the one sdk/kit.py uses) and a C compiler for the PC.
"""
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
WORK = Path(tempfile.gettempdir())/'linesong-work'
STACK = 4096
# Menus, bookkeeping and everything that runs a few times a second at most.
COLD = set("""row price inote owned iname clsname count style_cls stats worn seen_in item mlist foot likes
look mname pool draw_menu draw_school draw_card new_order clock_on go fresh buy menu_press menu_back ls_load build_font arrive set_palette noise
show_fish water_temp activity weight pick kinds has_rod locked set_on land clean medal fish_w ready footing come hour got_away txw ls_init""".split())
# Small pure helpers: each side gets its own copy.
BOTH = set('mini maxi clampi absi lerp'.split())
# State reached through macros on both sides.
SHARED = {'L0', 'F0', 'C0', 'SV', 'mp', 'gp'}
NAMES = 'riscv32-esp-elf-', 'riscv64-unknown-elf-', 'riscv-none-elf-'

TOKEN = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|//[^\n]*|[A-Za-z_]\w*|.', re.S)


def words(text):
    return {t for t in TOKEN.findall(text) if t[0].isalpha() or t[0] == '_'}


def drop_tests(text):
    out, skip = [], 0
    for line in text.split('\n'):
        if line.startswith('#ifdef LS_TEST'):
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
    chosen = os.environ.get('B6_GCC')
    if chosen:
        return str(Path(chosen).with_name(Path(chosen).name.replace('gcc', name)))
    for prefix in NAMES:
        if shutil.which(prefix+'gcc'):
            return shutil.which(prefix+name)
    sys.exit('No RISC-V compiler found, see sdk/README.md')


def run(*args):
    return subprocess.run([str(a) for a in args], check=True, capture_output=True, text=True).stdout


def tables():
    """The Data struct as bytes. It holds no pointers, so the PC's compiler lays it out like the player's."""
    cc = next(c for c in ('gcc', 'clang', 'cc') if shutil.which(c))
    (WORK/'dump.c').write_text('#include <stdio.h>\n#include "ls_data.h"\n#include "ls_tables.h"\n'
                               'int main(void) { return fwrite(&GD_, sizeof GD_, 1, stdout) != 1; }\n')
    run(cc, '-std=gnu99', '-w', '-I', HERE, WORK/'dump.c', '-o', WORK/'dump')
    return subprocess.run([str(WORK/'dump')], check=True, capture_output=True).stdout


def main():
    WORK.mkdir(parents=True, exist_ok=True)
    data_bin, at_text = bytearray(tables()), {}

    def text_out(match):
        s = match.group(1).encode('ascii').decode('unicode_escape').encode('latin-1')+b'\0'
        if s not in at_text:
            at_text[s] = len(data_bin)
            data_bin.extend(s)
        return f'T_({at_text[s]})'

    pieces = chunks(drop_tests((HERE/'ls.c').read_text(encoding='utf-8')))
    defined = {called(t) for k, t in pieces if k == 'func'}
    cold = COLD & defined
    if COLD-defined:
        print('not in ls.c:', ' '.join(sorted(COLD-defined)))

    hot = [t for k, t in pieces if k == 'func' and called(t) not in cold]
    seen = set().union(*(words(t) for t in hot)) | SHARED
    data = {}
    for k, t in pieces:
        if k == 'decl' and t.startswith('static') and not ('(' in t.split('=')[0] and '(*' not in t.split('=')[0]):
            constant = 'const' in t.split('=')[0] and '*gp' not in t and '*lt' not in t
            data[t] = (variables(t), constant)
    shared = {t for t, (names, constant) in data.items() if not constant and seen & set(names)}
    entries = sorted(n for n in cold if n in seen or n.startswith('ls_'))

    native, inner = [], []
    strip = lambda t: re.sub(r'^static (NI )?', '', t)
    for k, t in pieces:
        if k in ('pp', 'space'):
            native.append(t); inner.append(t)
        elif k == 'func':
            name = called(t)
            proto = strip(head(t))+';'
            if name in cold:
                native.append(proto if name in entries else '')
                inner.append(proto+' '+strip(t) if name in entries else t)
            else:
                native.append(re.sub(r'(?<![A-Za-z_])X\("((?:[^"\\]|\\.)*)"\)', text_out, t))
                inner.append(t if name in BOTH else proto)
        elif t in data:
            native.append(t if data[t][1] or t in shared else '')
            inner.append(strip(t) if t in shared else t)
        elif t.startswith('static') and called(t) in defined:
            name = called(t)
            plain = strip(t)
            native.append(('' if name not in entries else plain) if name in cold else t)
            inner.append(plain if name in entries or (name not in cold and name not in BOTH) else t)
        else:
            native.append(t); inner.append(t)

    cfile, obj, so, script = WORK/'cold.c', WORK/'cold.o', WORK/'cold.so', WORK/'cold.ld'
    soft = '#define LS_B6\n#define LS_COLD\n#include <stdint.h>\n'
    inner_text = ''.join(inner)
    cfile.write_text(soft+inner_text, encoding='utf-8', newline='\n')
    order = ''.join(f' LONG({n} - vm_start);' for n in entries)
    script.write_text('SECTIONS { . = 0; .vm : { vm_start = .;'+order+' *(.text .text.*) . = ALIGN(4);'
                      ' *(.rodata .rodata.* .srodata .srodata.*) . = ALIGN(4); *(.data .data.* .sdata .sdata.*) . = ALIGN(4);'
                      ' *(.plt) *(.got .got.plt) *(.bss .bss.* .sbss .sbss.* COMMON) . = ALIGN(4); BYTE(0) . = ALIGN(8); } }\n')
    run(tool('gcc'), '-Os', '-w', '-march=rv32im', '-mabi=ilp32', '-msmall-data-limit=0', '-mno-relax', '-fPIC', '-fno-plt',
        '-ffreestanding', '-fno-common', '-ffunction-sections', '-fdata-sections', '-fno-jump-tables', '-fno-tree-loop-distribute-patterns',
        '-I', HERE, '-c', cfile, '-o', obj)
    try:
        run(tool('gcc'), '-shared', '-nostdlib', '-march=rv32im', '-mabi=ilp32', '-Wl,--no-relax,-z,norelro,--gc-sections,-Bsymbolic-functions',
            '-T', script, obj, '-o', so)
    except subprocess.CalledProcessError:   # Ubuntu's bare-metal linker cannot make shared objects; LLVM's can
        if not shutil.which('ld.lld'):
            raise
        run('ld.lld', '-m', 'elf32lriscv', '-shared', '--no-relax', '-z', 'norelro', '--gc-sections', '-Bsymbolic-functions', '-T', script, obj, '-o', so)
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
    while len(data_bin) % 8:
        data_bin.append(0)
    vm_at = len(data_bin)
    data_bin += struct.pack('<II', len(image), len(rows))+bytes(image)
    for at, k, add in rows:
        assert at % 4 == 0 and 0 <= at < 1 << 18
        data_bin += struct.pack('<II', at >> 2 | k << 16, add & 0xffffffff)
    (HERE/'data.bin').write_bytes(data_bin)
    (HERE/'ls_native_size.h').write_text(f'#define G_DATA_SIZE {len(data_bin)}\n')

    refs = ',\n    '.join(('(const void *)&' if n in outside else '(const void *)')+n for n in imports)
    text = re.sub(r'\n{3,}', '\n\n', ''.join(native))
    stubs = '\n'.join(f'VM_STUB({n}, {i})' for i, n in enumerate(entries))
    (HERE/'ls_native.inc').write_text(
        '// Written by gendata.py from ls.c: do not edit.\n#define LS_B6\n'
        f'#define T_(n) ((const char *)gp + (n))\nenum {{ VM_IMAGE = {len(image)}, VM_STACK = {STACK}, VM_AT = {vm_at} }};\n#define G_DATA_SIZE {len(data_bin)}\n'
        'static unsigned char *vm_image;\n'
        + text + f'\nstatic const void *const vm_import[] = {{\n    {refs} }};\n#include "vm.inc"\n{stubs}\n',
        encoding='utf-8', newline='\n')
    print(f'tables and texts {vm_at:,}, image {len(image):,}, {len(rows)} relocations, {len(imports)} imports, {len(entries)} entries, data.bin {len(data_bin):,}')


if __name__ == '__main__':
    try:
        main()
    except subprocess.CalledProcessError as e:
        sys.exit(e.stderr[-6000:])
