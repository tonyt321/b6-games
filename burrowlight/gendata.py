"""Compile Burrowlight's cold half (rules, menus, shops, screens) into data.bin.

    python -I burrowlight/gendata.py        (from native-apps, after changing bl.c)

The result is RV32IM bytecode for the interpreter in vm.h, linked at address 0
with a list of the pointers to move. Also writes vm_gen.h: sizes and the
places of the functions that the app calls.
"""
import json
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
STACK = 8192
gcc = shutil.which('riscv32-esp-elf-gcc') or json.loads(
    (HERE.parent.parent/'firmware/build/project_description.json').read_bytes())['c_compiler']
tool = lambda name: str(Path(gcc).with_name(Path(gcc).name.replace('gcc', name)))

main = (HERE/'main.c').read_text(encoding='utf-8')
block = main[main.index('// imports begin'):main.index('// imports end')]
imports = re.findall(r'I\((\w+)\)', block)
api = 'vm_state init wheel tick next_sound palette565 save_data save_dirty load'.split()

with tempfile.TemporaryDirectory(dir=HERE.parent/'build') as tmp:
    tmp = Path(tmp)
    stubs = '\n'.join(f'.globl {n}\n{n}: .word {0x0b | k << 7:#x}' for k, n in enumerate(imports))
    (tmp/'stubs.S').write_text('.section .text.stubs,"ax"\n.align 2\n'+stubs+'\n')
    (tmp/'cold.c').write_text('#define BL_COLD 1\n#include "../../burrowlight/bl.c"\n')

    def link(base):
        (tmp/'cold.ld').write_text('SECTIONS { . = %d; .text : { *(.text .text.*) *(.rodata .rodata.* .srodata .srodata.*) '
                                   '. = ALIGN(4); *(.data .data.* .sdata .sdata.*) . = ALIGN(4); } '
                                   '.bss : { *(.bss .bss.* .sbss .sbss.* COMMON) . = ALIGN(4); image_end = .; } '
                                   '/DISCARD/ : { *(.comment .riscv.attributes .note.* .eh_frame*) } }' % base)
        elf, raw = tmp/'cold.elf', tmp/'cold.bin'
        subprocess.run([gcc, '-O2', '-w', '-ffreestanding', '-march=rv32im', '-mabi=ilp32', '-mcmodel=medany',
                        '-msmall-data-limit=0', '-mno-relax', '-fno-pic', '-fno-common', '-ffunction-sections', '-fdata-sections',
                        '-fno-jump-tables', '-nostdlib', '-Wl,--gc-sections,--no-warn-rwx-segments', *[f'-Wl,-u,bl_{n}' for n in api], '-Wl,-e,bl_tick',
                        '-T', tmp/'cold.ld', tmp/'cold.c', tmp/'stubs.S', '-o', elf], check=True)
        subprocess.run([tool('objcopy'), '-O', 'binary', '-j', '.text', elf, raw], check=True)
        symbols = {n: int(a, 16) - base for a, _, n in (l.split() for l in subprocess.run(
            [tool('nm'), elf], check=True, capture_output=True, text=True).stdout.splitlines() if len(l.split()) == 3)}
        data = raw.read_bytes()
        return data + bytes(-len(data) % 4), symbols

    (image, symbols), (moved, _) = link(0), link(0x100000)

places = []
for at in range(0, len(image), 4):
    a, b = (struct.unpack_from('<I', d, at)[0] for d in (image, moved))
    if a != b:
        assert b - a == 0x100000, (hex(at), hex(a), hex(b))
        places.append(at)
data = struct.pack('<4sIII', b'BLvm', len(image), len(places), 0) + image + struct.pack(f'<{len(places)}I', *places)
(HERE/'data.bin').write_bytes(data)
space = (symbols['image_end'] + STACK + 15) & ~15
lines = ['// Written by gendata.py.', f'#define G_DATA_SIZE {len(data)}', f'#define VM_SPACE {space}']
lines += [f'#define VM_{n} {symbols["bl_"+n]:#x}' for n in api]
(HERE/'vm_gen.h').write_text('\n'.join(lines)+'\n', newline='\n')
print(f'data.bin {len(data)} bytes, {len(places)} pointers, {space} bytes of work memory')
