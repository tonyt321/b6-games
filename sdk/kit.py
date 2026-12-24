"""Build B6 apps and games, and make the files of an App Store source.

  python kit.py dev my-game/main.c --name "My Game" --id dev.yourname-my-game --game
  python kit.py source NEWDIR dist          App Store files from every .b6dev in dist
  python kit.py check DIR                   check such a folder

Needs only Python 3.8 or later and a RISC-V GCC. See README.md. No network access.
"""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

SDK = Path(__file__).resolve().parent
CODE = 32512                               # code, constants and static variables together
DATA, MEMORY, ASSETS = 4 << 20, 4 << 20, 32 << 20
BLOCK, SECTOR, LEAST = 4096, 512, 256 << 10
HEAD = struct.Struct('<6sBBI32s32sI')      # magic, game, version, code size, id, name, data size
ROW = struct.Struct('<32s32sBB2xI32s')     # id, name, game, version, file size, SHA-256
APPS = 256                                 # in one source
OLDEST = 9, 0, 0  # GCC
NAMES = 'riscv32-esp-elf-gcc', 'riscv64-unknown-elf-gcc', 'riscv-none-elf-gcc'


def version(folder):
    """(15, 2, 0) from a folder name such as esp-15.2.0_20251204"""
    found = re.search(r'(\d+)\.(\d+)\.(\d+)', folder)
    return tuple(map(int, found.groups())) if found else (0,)


def compiler():
    chosen = os.environ.get('B6_GCC')
    if chosen:
        return chosen
    for name in NAMES:
        if shutil.which(name):
            return shutil.which(name)
    # Where ESP-IDF keeps its tools when its environment is not active.
    for root in (os.environ.get('IDF_TOOLS_PATH'), Path.home()/'.espressif', 'C:/Espressif'):
        if root:
            found = [(version(p.parts[-4]), str(p)) for start in ('', '*/')
                     for p in Path(root).glob(start + 'tools/riscv32-esp-elf/*/riscv32-esp-elf/bin/riscv32-esp-elf-gcc*')
                     if p.name in ('riscv32-esp-elf-gcc', 'riscv32-esp-elf-gcc.exe')]
            found = [f for f in found if f[0] >= OLDEST]
            if found:
                return max(found)[1]
    raise ValueError('No RISC-V compiler found. Install one (see README.md) or set B6_GCC to its full path.')


def identity(ident, name, version):
    if len(ident) > 31 or not re.fullmatch(r'dev\.[a-z0-9][a-z0-9.-]*', ident) or ident.endswith('.'):
        raise ValueError(f'{ident}: use an ID such as dev.yourname-game: lowercase letters, digits, dots and hyphens, up to 31 characters.')
    if not re.fullmatch('[ -~]{1,31}', name) or name != name.strip():
        raise ValueError('Choose a name of 1 to 31 plain ASCII characters.')
    if not 1 <= version <= 255:
        raise ValueError('The version must be 1 through 255.')


def machine_code(source):
    gcc = Path(compiler())
    objcopy = gcc.with_name(gcc.name.replace('gcc', 'objcopy'))
    with tempfile.TemporaryDirectory() as tmp:
        elf, raw = Path(tmp)/'app.elf', Path(tmp)/'app.bin'
        subprocess.run([str(gcc), '-Os', '-Wall', '-Wextra', '-Werror', '-ffreestanding',
                        '-march=rv32imac', '-mabi=ilp32', '-msmall-data-limit=0', '-mno-relax',
                        '-fno-pic', '-fno-common', '-ffunction-sections', '-fdata-sections',
                        '-nostdlib', '-Wl,--gc-sections,--orphan-handling=error',
                        '-T', str(SDK/'app.ld'), '-I', str(SDK), str(source),
                        str(SDK/'runtime.c'), '-lgcc', '-o', str(elf)], check=True)
        subprocess.run([str(objcopy), '-O', 'binary', str(elf), str(raw)], check=True)
        return raw.read_bytes()


def extra(path, limit, option):
    data = path.read_bytes() if path else b''
    if path and not 0 < len(data) <= limit:
        raise ValueError(f'The {option} file can hold 1 byte to {limit >> 20} MiB.')
    return data


def build(source, name, ident, version=1, game=0, output=Path('dist'), data=None, assets=None, memory=None):
    identity(ident, name, version)
    near, far = extra(data, DATA, '--data'), extra(assets, ASSETS, '--assets')
    room = memory << 10 if memory else LEAST
    if not LEAST <= room <= MEMORY:
        raise ValueError('--memory can be 256 to 4096 KiB.')
    code = machine_code(source)
    if not 2 <= len(code) <= CODE:
        raise ValueError('Bad app size')
    # Players from before 2026-12-23 only know format 2, so use 3 only where it is needed.
    more = far or room > LEAST
    package = HEAD.pack(b'B6DEV' + (b'\3' if more else b'\2'), game, version, len(code), ident.encode(), name.encode(), len(near))
    package += (struct.pack('<II', len(far), room) if more else b'') + code + near
    package += b''.join(struct.pack('<I', zlib.crc32(far[i:i+BLOCK])) for i in range(0, len(far), BLOCK))
    package += struct.pack('<I', zlib.crc32(package))
    if far:  # on a new sector, for the card
        package += bytes(-len(package) % SECTOR) + far
    output.mkdir(parents=True, exist_ok=True)
    path = output/(ident + '.b6dev')
    part = path.with_suffix('.tmp')
    part.write_bytes(package)
    part.replace(path)
    print(f'{path}: {len(code):,} of {CODE:,} bytes of code' + (f', {len(near):,} of data' if near else '') +
          (f', {len(far):,} of assets' if far else '') + f', {room >> 10} KiB of memory')
    return path


def inspect(raw):
    """Check a package the way the player does. Returns its row in apps.bin."""
    if len(raw) < HEAD.size + 6 or raw[:6] not in (b'B6DEV\2', b'B6DEV\3'):
        raise ValueError('not a .b6dev package')
    magic, game, version, size, ident, name, near = HEAD.unpack_from(raw)
    far, room, more = 0, LEAST, 0
    if magic[5] == 3:
        (far, room), more = struct.unpack_from('<II', raw, HEAD.size), 8
    end = HEAD.size + more + size + near + (far + BLOCK - 1)//BLOCK*4
    start = -(-(end + 4)//SECTOR)*SECTOR
    if not (2 <= size <= CODE and near <= DATA and far <= ASSETS and LEAST <= room <= MEMORY and room % 64 == 0) or \
            len(raw) != (start + far if far else end + 4):
        raise ValueError('wrong size')
    table = raw[end - (far + BLOCK - 1)//BLOCK*4:end]
    if zlib.crc32(raw[:end]) != int.from_bytes(raw[end:end+4], 'little') or any(
            zlib.crc32(raw[start+i*BLOCK:start+(i+1)*BLOCK]) != crc for i, (crc,) in enumerate(struct.iter_unpack('<I', table))):
        raise ValueError('damaged')
    if game not in (0, 1, 3) or len(ident.rstrip(b'\0')) > 31 or len(name.rstrip(b'\0')) > 31:
        raise ValueError('bad header')
    identity(ident.rstrip(b'\0').decode('ascii'), name.rstrip(b'\0').decode('ascii'), version)
    return ROW.pack(ident, name, game, version, len(raw), hashlib.sha256(raw).digest())


def make_source(target, folder):
    paths = sorted(folder.glob('*.b6dev'))
    if not 1 <= len(paths) <= APPS:
        raise ValueError(f'A source has 1 to {APPS} apps. Found {len(paths)} .b6dev files in {folder}.')
    if target.exists():
        raise ValueError(f'{target} exists already. Choose a new folder.')
    rows, files = [], {}
    for path in paths:  # check everything first, so a bad package leaves no half folder
        raw = path.read_bytes()
        try:
            row = inspect(raw)
        except ValueError as e:
            raise ValueError(f'{path.name}: {e}') from None
        if any(row[:32] == other[:32] for other in rows):
            raise ValueError(f'{path.name}: another file has the same ID')
        rows.append(row)
        files[row[-32:].hex() + '.bin'] = raw
    target.mkdir(parents=True)
    for name, raw in files.items():
        (target/name).write_bytes(raw)
    (target/'apps.bin').write_bytes(b''.join(rows))
    return check_source(target)


def check_source(folder):
    table = (folder/'apps.bin').read_bytes()
    if len(table) % ROW.size or not 1 <= len(table)//ROW.size <= APPS:
        raise ValueError(f'apps.bin must list 1 to {APPS} apps')
    seen = set()
    for i in range(0, len(table), ROW.size):
        row = table[i:i+ROW.size]
        ident = row[:32].rstrip(b'\0').decode('ascii', 'replace')
        if ident in seen:
            raise ValueError(f'{ident} is listed twice')
        seen.add(ident)
        path = folder/(row[-32:].hex() + '.bin')
        if not path.is_file():
            raise ValueError(f'{ident}: missing file {path.name}')
        if inspect(path.read_bytes()) != row:
            raise ValueError(f'{ident}: the file does not match apps.bin')
    return len(seen)


def options(parser):
    """Shared with play.py, so one line works for both."""
    parser.add_argument('source', type=Path, help='the C file with b6_event()')
    parser.add_argument('--name', help='shown on the player, up to 31 characters')
    parser.add_argument('--id', help='dev.yourname-game. Keep it for updates, the saves belong to it')
    parser.add_argument('--version', type=int, default=1, help='1 to 255, raise it for every update')
    parser.add_argument('--game', action='store_true', help='list it under Games, allow full screen')
    parser.add_argument('--exclusive', action='store_true', help='a --game that always stops the music')
    parser.add_argument('--data', type=Path, help='file of up to 4 MiB, loaded before the start')
    parser.add_argument('--assets', type=Path, help='file of up to 32 MiB that stays on the card')
    parser.add_argument('--memory', type=int, metavar='KIB', help='work memory in KiB, 256 (default) to 4096')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest='action', required=True)
    dev = sub.add_parser('dev', help='build one app')
    options(dev)
    dev.add_argument('--output', type=Path, default=Path('dist'), help='folder for the .b6dev file (default dist)')
    source = sub.add_parser('source', help='make App Store files')
    source.add_argument('target', type=Path, help='a new folder')
    source.add_argument('packages', type=Path, help='folder with .b6dev files')
    sub.add_parser('check', help='check App Store files').add_argument('target', type=Path)
    args = parser.parse_args()
    try:
        if args.action == 'dev':
            title = args.source.stem if args.source.stem != 'main' else args.source.resolve().parent.name
            ident = args.id or 'dev.' + re.sub('[^a-z0-9.-]+', '-', title.lower()).strip('.-')
            if not args.id:
                print('ID', ident, '- choose your own with --id before you publish.')
            build(args.source, args.name or title.replace('-', ' ').title(), ident, args.version,
                  3 if args.exclusive else int(args.game), args.output, args.data, args.assets, args.memory)
        else:
            count = make_source(args.target, args.packages) if args.action == 'source' else check_source(args.target)
            print(f'{args.target}: {count} app{"s"*(count != 1)}, all files are good.')
            if args.action == 'source':
                print('Publish every file in this folder.')
    except subprocess.CalledProcessError:
        sys.exit('The app did not build. The messages above say why.')
    except (ValueError, OSError) as e:
        sys.exit(str(e))


if __name__ == '__main__':
    main()
