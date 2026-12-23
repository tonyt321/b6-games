"""Read the G_PERF overlay (ms per update) from each step capture of a shelf_lab run."""
import sys
from pathlib import Path

DIGITS = [0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF]
values = []
for p in sorted(Path(sys.argv[1]).glob('step-*.rgb565be')):
    raw = p.read_bytes()
    best = 0
    for top in (0, 20):   # full screen, or under the title bar
        lit = lambda x, y: (raw[((top + y) * 320 + x) * 2] << 8 | raw[((top + y) * 320 + x) * 2 + 1]) == 0xFFFF
        v = 0
        for d in range(4):
            bits = 0
            for r in range(5):
                for c in range(3):
                    bits = bits << 1 | lit(d * 4 + c, r + 1)
            v = v * 10 + (DIGITS.index(bits) if bits in DIGITS else 0)
        best = best or v
    values.append(best)
print(' '.join(map(str, values)))
