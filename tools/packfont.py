"""Pack an engine's 3x5 font from strings of '0'/'1' into 15-bit masks.

python -I tools/packfont.py ENGINE.c

Saves about 1.1 KB of code-slot space. The glyph shapes do not change:
bit 14 is the top-left pixel, row by row.
"""
import re
import sys
from pathlib import Path

path = Path(sys.argv[1])
code = path.read_text(encoding='utf-8')
table = re.search(r'static const char \*GLY\[\] = \{(.*?)\};', code, re.S)
glyphs = re.findall(r'"([01]{15})"', table.group(1))
masks = ', '.join(f'0x{int(g, 2):04X}' for g in glyphs)
code = code.replace(table.group(0), f'static const uint16_t GLY[{len(glyphs)}] = {{ {masks} }};  /* packed by tools/packfont.py */')
# const char *g = GLY[gi];   or   const char *g = gi < 64 ? GLY[gi] : "000111111010000";
def fallback(m):
    return f'unsigned g = gi < 64 ? GLY[gi] : 0x{int(m.group(1), 2):04X}u;'
code, n1 = re.subn(r'const char \*g = gi < 64 \? GLY\[gi\] : "([01]{15})";', fallback, code)
code, n2 = re.subn(r'const char \*g = GLY\[gi\];', 'unsigned g = GLY[gi];', code)
code, n3 = re.subn(r"g\[\(rr\) \* 3 \+ \(cc\)\] == '1'", '(g >> (14 - ((rr) * 3 + (cc))) & 1)', code)
assert n1 + n2 == 1 and n3 == 1, (n1, n2, n3)
path.write_text(code, encoding='utf-8', newline='\n')
print(f'{path}: {len(glyphs)} glyphs packed')
