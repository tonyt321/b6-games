"""Turn shelf_lab LCD captures (320x240 big-endian RGB565) into one PNG sheet.

python -I tools/frames.py RUN_FOLDER OUT.png
"""
import subprocess
import sys
import tempfile
from pathlib import Path

run, out = Path(sys.argv[1]), Path(sys.argv[2])
names = sorted(p for p in run.glob('*.rgb565be'))
with tempfile.TemporaryDirectory() as tmp:
    ppms = []
    for p in names:
        raw = p.read_bytes()
        rgb = bytearray()
        for i in range(0, len(raw), 2):
            v = raw[i] << 8 | raw[i + 1]
            rgb += bytes(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31))
        q = Path(tmp)/(p.stem + '.ppm')
        q.write_bytes(b'P6 320 %d 255\n' % (len(raw) // 640) + rgb)
        ppms.append(str(q))
    subprocess.run(['magick', 'montage', *ppms, '-tile', '5x', '-geometry', '+2+2', '-label', '%t', str(out)], check=True)
print(out)
