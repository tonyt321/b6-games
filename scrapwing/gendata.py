"""Compile vm.c (the interpreted half of the game) into data.bin and data.h.

python -B scrapwing/gendata.py      (needs the kit's RISC-V compiler)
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
SCRIPT = '''ENTRY(vm_entries)
SECTIONS { . = 0; .image : { KEEP(*(.head)) *(.text .text.* .rodata .rodata.* .srodata .srodata.*) *(.data .data.* .sdata .sdata.*) . = ALIGN(16); }
  .bss : { *(.bss .bss.* .sbss .sbss.*) . = ALIGN(16); }
  /DISCARD/ : { *(.comment .riscv.attributes .note.* .eh_frame*) } }
'''


def main():
    gcc = shutil.which('riscv32-esp-elf-gcc') or json.loads(
        (HERE.parents[1]/'firmware/build/project_description.json').read_bytes())['c_compiler']
    tool = lambda n: str(Path(gcc).with_name(Path(gcc).name.replace('gcc', n)))
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp/'vm.ld').write_text(SCRIPT)
        subprocess.run([gcc, '-O2', '-w', '-ffreestanding', '-march=rv32im', '-mabi=ilp32', '-mcmodel=medany',
                        '-msmall-data-limit=0', '-mno-relax', '-fno-pic', '-fno-common', '-fno-toplevel-reorder',
                        '-ffunction-sections', '-fdata-sections', '-nostdlib', '-Wl,--gc-sections,--emit-relocs,--no-relax,--no-warn-rwx-segments',
                        '-T', tmp/'vm.ld', HERE/'vm.c', '-o', tmp/'vm.elf'], check=True)
        subprocess.run([tool('objcopy'), '-O', 'binary', '-j', '.image', tmp/'vm.elf', tmp/'vm.bin'], check=True)
        image = (tmp/'vm.bin').read_bytes()
        sizes = subprocess.run([tool('size'), '-A', tmp/'vm.elf'], capture_output=True, text=True, check=True).stdout
        relocs = subprocess.run([tool('readelf'), '-rW', tmp/'vm.elf'], capture_output=True, text=True, check=True).stdout
    kinds = set(re.findall(r'R_RISCV_\w+', relocs))
    ok = {'R_RISCV_32', 'R_RISCV_BRANCH', 'R_RISCV_ADD32', 'R_RISCV_SUB32', 'R_RISCV_JAL', 'R_RISCV_CALL', 'R_RISCV_CALL_PLT', 'R_RISCV_PCREL_HI20',
          'R_RISCV_PCREL_LO12_I', 'R_RISCV_PCREL_LO12_S'}
    if kinds - ok:
        raise SystemExit(f'Position-dependent code: {kinds - ok}')
    fix = sorted(int(m, 16) for m in re.findall(r'^([0-9a-f]+)\s+\S+\s+R_RISCV_32\s', relocs, re.M))
    if any(a % 4 or a // 4 > 65535 for a in fix) or len(image) % 4:
        raise SystemExit('Bad pointer placement')
    bss = int(re.search(r'^\.bss\s+(\d+)', sizes, re.M)[1])
    data = struct.pack('<II', len(image), len(fix)) + image + struct.pack(f'<{len(fix)}H', *(a // 4 for a in fix))
    (HERE/'data.bin').write_bytes(data)
    (HERE/'data.h').write_text(f'// Written by gendata.py with data.bin.\n#define G_DATA_SIZE {len(data)}\n'
                               f'#define VM_MEM {len(image) + bss + STACK}\n', newline='\n')
    print(f'data.bin {len(data)} bytes: code and constants {len(image)}, {len(fix)} pointers, state {bss}')


if __name__ == '__main__':
    main()
