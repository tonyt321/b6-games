"""Make the B6 store files for a GitHub Release from .b6dev packages.

python -I tools/store.py OUTPUT PACKAGE.b6dev [...]
Writes <sha256>.bin for each package and apps.bin, the list the player reads.
Upload apps.bin last, and put all of them in the newest release.
"""
import hashlib
import re
import struct
import sys
from pathlib import Path

HEADER = struct.Struct('<6sBBI32s32sI')
ROW = struct.Struct('<32s32sBB2xI32s')


def main():
    out, files = Path(sys.argv[1]), [Path(p) for p in sys.argv[2:]]
    if out.exists() and any(out.iterdir()):
        sys.exit(f'{out} is not empty')
    if not 1 <= len(files) <= 256:
        sys.exit('A list holds 1 to 256 packages')
    out.mkdir(parents=True, exist_ok=True)
    rows, seen = [], set()
    for path in files:
        data = path.read_bytes()
        magic, game, version, _, ident, name, _ = HEADER.unpack_from(data)
        if magic not in (b'B6DEV\2', b'B6DEV\3') or not re.fullmatch(rb'dev\.[a-z0-9][a-z0-9.-]*\0+', ident) \
                or not re.fullmatch(rb'[ -~]+\0+', name) or not version or ident in seen:
            sys.exit(f'{path.name}: bad header or repeated ID')
        seen.add(ident)
        digest = hashlib.sha256(data)
        rows.append(ROW.pack(ident, name, game, version, len(data), digest.digest()))
        (out/f'{digest.hexdigest()}.bin').write_bytes(data)
    (out/'apps.bin').write_bytes(b''.join(rows))
    print(len(rows), 'packages')


if __name__ == '__main__':
    main()
