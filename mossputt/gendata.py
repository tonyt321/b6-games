"""Write data.bin: Mossputt's constant tables, kept outside the B6 code slot.

python -I mossputt/gendata.py     (after editing; the layout is `Data` in mp.c)
Hole map characters are explained at "the course" in mp.c.
"""
import struct
from pathlib import Path

PAL = [
    0x0b0e0c, 0x1d4424, 0x2b6332, 0x3f8040, 0x3f8a3e, 0x4fa64a, 0x8fd876, 0x2f7034,
    0xc9a865, 0xe8cf8a, 0x1f4f8f, 0x3f86c8, 0x9fd8f0, 0x9fc4d8, 0xdcf2fa, 0x6b4426,
    0xa8703c, 0xd9a465, 0x6a6e78, 0x9aa0aa, 0xf7f5ec, 0x9a2230, 0xe0444a, 0xf2d33a,
    0xfff1a0, 0xf59ac0, 0x8a5ad8, 0x4f7cff, 0xf08a24, 0x7a8090, 0xc3c9d3, 0x1a1f2a,
]

# name, par, 14 rows of 20 tiles
HOLES = [
    ('First Lawn', 2, [
        '                    ',
        '                    ',
        '                    ',
        '                    ',
        '   q............p   ',
        '   ..............   ',
        '   .T..........H.   ',
        '   ..............   ',
        '   b............d   ',
        '                    ',
        '                    ',
        '                    ',
        '                    ',
        '                    ',
    ]),
    ('Dogleg', 3, [
        '                    ',
        '                    ',
        '  q...p             ',
        '  .T...             ',
        '  .....             ',
        '  .....             ',
        '  .....             ',
        '  .....p            ',
        '  ...............p  ',
        '  .............H..  ',
        '  ................  ',
        '  b..............d  ',
        '                    ',
        '                    ',
    ]),
    ('Button Bumpers', 3, [
        '                    ',
        '                    ',
        '                    ',
        '   q............p   ',
        '   ..............   ',
        '   ........o.....   ',
        '   .T...o......H.   ',
        '   ........o.....   ',
        '   ..............   ',
        '   b............d   ',
        '                    ',
        '                    ',
        '                    ',
        '                    ',
    ]),
    ('Garden Wall', 3, [
        '                    ',
        '                    ',
        '  q..............p  ',
        '  ................  ',
        '  .T..............  ',
        '  ................  ',
        '  #############b..  ',
        '  #############q..  ',
        '  ................  ',
        '  ..H.............  ',
        '  ................  ',
        '  b..............d  ',
        '                    ',
        '                    ',
    ]),
    ('Horseshoe', 3, [
        '                    ',
        '                    ',
        '  q...p      q...p  ',
        '  .T...      .....  ',
        '  .....      ..H..  ',
        '  .....      .....  ',
        '  .....      .....  ',
        '  .....      .....  ',
        '  .....p    q.....  ',
        '  ................  ',
        '  .........o......  ',
        '  b..............d  ',
        '                    ',
        '                    ',
    ]),
    ('Clover Hill', 3, [
        '                    ',
        '      q......p      ',
        '      ...H....      ',
        '      ........      ',
        '      vvvvvvvv      ',
        '      vvvvvvvv      ',
        '      ........      ',
        '    q..........p    ',
        '    ............    ',
        '    ......o.....    ',
        '    ............    ',
        '    .....T......    ',
        '    b..........d    ',
        '                    ',
    ]),
    ('Lily Pad', 2, [
        '                    ',
        '                    ',
        '                    ',
        '  q..............p  ',
        '  ................  ',
        '  ......www.......  ',
        '  .T....www.....H.  ',
        '  ......www.......  ',
        '  ................  ',
        '  b..............d  ',
        '                    ',
        '                    ',
        '                    ',
        '                    ',
    ]),
    ('Sand Trap', 3, [
        '                    ',
        '                    ',
        '                    ',
        '   q............p   ',
        '   ..............   ',
        '   .T.......sss..   ',
        '   .........sHs..   ',
        '   .........sss..   ',
        '   ..............   ',
        '   b............d   ',
        '                    ',
        '                    ',
        '                    ',
        '                    ',
    ]),
    ('Brook Crossing', 3, [
        '                    ',
        '  q.....www......p  ',
        '  ......www.......  ',
        '  .T....www.......  ',
        '  ......www.......  ',
        '  ................  ',
        '  ................  ',
        '  ......www.......  ',
        '  ......www.......  ',
        '  ......www.......  ',
        '  ......www.....H.  ',
        '  b.....www......d  ',
        '                    ',
        '                    ',
    ]),
    ('Downhill Pond', 3, [
        '                    ',
        '                    ',
        '  q..............p  ',
        '  .T..vvvvvv....H.  ',
        '  ....vvvvvv......  ',
        '  ....vvvvvv......  ',
        '  ....vvvvvv......  ',
        '  ....wwwwww......  ',
        '  ....wwwwww......  ',
        '  b...wwwwww.....d  ',
        '                    ',
        '                    ',
        '                    ',
        '                    ',
    ]),
    ('Switchback', 4, [
        '                    ',
        '  q..............p  ',
        '  .T............ss  ',
        '  ..............ss  ',
        '  ############....  ',
        '  ############....  ',
        '  ss..............  ',
        '  ss..............  ',
        '  ....############  ',
        '  ....############  ',
        '  ..............H.  ',
        '  b..............d  ',
        '                    ',
        '                    ',
    ]),
    ('Lily Island', 4, [
        '                    ',
        '  q..............p  ',
        '  .T..............  ',
        '  ................  ',
        '  ...wwwssssswww..  ',
        '  ...www.....www..  ',
        '  ...www..H..www..  ',
        '  ...www.....www..  ',
        '  ...wwwwwwwwwww..  ',
        '  ................  ',
        '  b..............d  ',
        '                    ',
        '                    ',
        '                    ',
    ]),
    ('Frost Lane', 2, [
        '                    ',
        '                    ',
        '                    ',
        '                    ',
        '  q..............p  ',
        '  ..iiiiiiiiii...w  ',
        '  .Tiiiiiiiiii..H.  ',
        '  ..iiiiiiiiii...w  ',
        '  b..............d  ',
        '                    ',
        '                    ',
        '                    ',
        '                    ',
        '                    ',
    ]),
    ('Sliding Pot', 3, [
        '                    ',
        '                    ',
        '  q..............p  ',
        '  ................  ',
        '  .T..............  ',
        '  ................  ',
        '  ######.M..######  ',
        '  ................  ',
        '  ................  ',
        '  .............H..  ',
        '  b..............d  ',
        '                    ',
        '                    ',
        '                    ',
    ]),
    ('Burrow Run', 3, [
        '                    ',
        '                    ',
        '                    ',
        '  q.....p  q.....p  ',
        '  .......  .......  ',
        '  .T.....  .....H.  ',
        '  .......  .......  ',
        '  .......  .......  ',
        '  ....1..  ...2...  ',
        '  .......  .......  ',
        '  b.....d  b.....d  ',
        '                    ',
        '                    ',
        '                    ',
    ]),
    ('Ice Bumpers', 3, [
        '                    ',
        '                    ',
        '  q..............p  ',
        '  .T..............  ',
        '  ..iiiiiiiiiiii..  ',
        '  ..ii.o..o..oii..  ',
        '  ..iiiiiiiiiiii..  ',
        '  ..ii.o..o..oii..  ',
        '  ..iiiiiiiiiiii..  ',
        '  .............H..  ',
        '  b..............d  ',
        '                    ',
        '                    ',
        '                    ',
    ]),
    ('Pot Parade', 3, [
        '                    ',
        '                    ',
        '  q..............p  ',
        '  ......^^........  ',
        '  ......^^........  ',
        '  .T....^^N..N..H.  ',
        '  ......^^........  ',
        '  ......^^........  ',
        '  b..............d  ',
        '                    ',
        '                    ',
        '                    ',
        '                    ',
        '                    ',
    ]),
    ('Grand Glasshouse', 3, [
        '                    ',
        '  q..............p  ',
        '  ..2.............  ',
        '  ...........#....  ',
        '  ...........#....  ',
        '  iiiiiiiiiii#....  ',
        '  iiiiiiiiiii#..H.  ',
        '  ...........#....  ',
        '  ...........#....  ',
        '  .1.........##m.#  ',
        '  ................  ',
        '  ...T............  ',
        '  b..............d  ',
        '                    ',
    ]),
]

# 3x5 glyphs, ASCII 32..95 then the extra sign for {
GLYPHS = [
    '000000000000000',
    '010010010000010',
    '101101000000000',
    '101111101111101',
    '011110010011110',
    '101001010100101',
    '010101010101011',
    '010010000000000',
    '001010010010001',
    '100010010010100',
    '000101010101000',
    '000010111010000',
    '000000000010100',
    '000000111000000',
    '000000000000010',
    '001001010100100',
    '111101101101111',
    '010110010010111',
    '111001111100111',
    '111001011001111',
    '101101111001001',
    '111100111001111',
    '111100111101111',
    '111001010010010',
    '111101111101111',
    '111101111001111',
    '000010000010000',
    '000010000010100',
    '001010100010001',
    '000111000111000',
    '100010001010100',
    '111001011000010',
    '010101111100011',
    '010101111101101',
    '110101110101110',
    '011100100100011',
    '110101101101110',
    '111100110100111',
    '111100110100100',
    '011100101101011',
    '101101111101101',
    '111010010010111',
    '001001001101010',
    '101101110101101',
    '100100100100111',
    '101111111101101',
    '110101101101101',
    '010101101101010',
    '110101110100100',
    '010101101110011',
    '110101110101101',
    '011100010001110',
    '111010010010010',
    '101101101101111',
    '101101101101010',
    '101101111111101',
    '101101010101101',
    '101101010010010',
    '111001010100111',
    '110100100100110',
    '100100010001001',
    '011001001001011',
    '010111101000000',
    '000000000000111',
    '000111111010000',
]

# the tortoise
TUCK = [
    '...kkkkkk.......',
    '.kkGGgGGgkk.....',
    'kGGgGGgGGgGk.kk.',
    'kgGGgGGgGGgkkyyk',
    'kGGgGGgGGgGkyywk',
    'kkkkkkkkkkkkyyyk',
    '.kyykkyykkyykkk.',
    '.kyyk.kyyk.kyyk.',
    '..kk...kk...kk..',
]

# 7x7 star
STAR = [
    '0001000',
    '0011100',
    '1111111',
    '0111110',
    '0011100',
    '0110110',
    '0100010',
]

# three help pages of seven lines
HELP = [
    'HOW TO PLAY  1/3',
    'SPIN THE WHEEL TO AIM.',
    'PRESS PLAY OR CENTRE: THE',
    'POWER BAR STARTS MOVING.',
    'PRESS AGAIN TO PUTT.',
    '>> SWITCHES FINE AIM.',
    '<< CANCELS THE POWER BAR.',
    'THE GARDENS  2/3',
    'BUMPERS KICK THE BALL BACK.',
    'SAND SLOWS IT DOWN.',
    'THE POND COSTS A STROKE.',
    'ARROWS ARE SLOPES.',
    'ICE HARDLY SLOWS AT ALL.',
    'BURROWS POP OUT ELSEWHERE.',
    'STARS  3/3',
    'UNDER PAR: 3 STARS.',
    'PAR: 2 STARS.',
    'UP TO 2 OVER: 1 STAR.',
    'STARS UNLOCK BALLS, A',
    'LONGER AIM LINE AND A',
    'SLOWER POWER BAR.',
]

# ball names
BALLS = [
    'Daisy white',
    'Buttercup',
    'Rosehip',
    'Bluebell',
    'Plum',
    'Golden acorn',
]


def text(s, size, full=False):
    b = s.encode('ascii')
    assert len(b) == size if full else len(b) < size, s
    return b.ljust(size, b'\0')



# Palette indices, in the order of the enum in mp.c
(INK, NIGHT, HEDGE, HEDGEL, GRN0, GRN1, GRN2, SLD, SAND0, SAND1, WAT0, WAT1, WAT2, ICE0, ICE1,
 WOOD0, WOOD1, WOOD2, STONE0, STONE1, WHITE) = range(21)
LGREY = 30


def ihash(h):
    for _ in range(2):
        h = (h ^ h >> 16) * 0x45d9f3b & 0xffffffff
    return h ^ h >> 16


def tiles():
    """The twelve 16 x 16 ground tiles, in the order of the TL_ enum in mp.c."""
    t = [bytearray(256) for _ in range(12)]
    for y in range(16):
        for x in range(16):
            i = y * 16 + x
            h = ihash(x * 31 + y * 977 + 7)
            h2 = ihash(h)
            # hedge: overlapping leaf clumps with light tops and dark gaps
            best, top = 99, False
            for cx, cy in ((3, 4), (11, 3), (7, 11), (15, 12), (-1, 12)):
                dx, dy = x - cx, y - cy
                dx += -16 if dx > 8 else 16 if dx < -8 else 0
                if dx * dx + dy * dy < best:
                    best, top = dx * dx + dy * dy, dy < -1
            t[0][i] = NIGHT if best > 20 else HEDGEL if top and h & 3 else NIGHT if h & 7 == 0 else HEDGE
            # stone: blocks with mortar
            mortar = y % 8 == 7 or (x + (4 if y >= 8 else 0)) % 8 == 7
            t[1][i] = STONE0 if mortar or h & 7 == 0 else LGREY if y % 8 == 0 else STONE1
            # greens: two mowing shades with a few blades
            t[2][i], t[3][i] = (GRN0, GRN1) if h & 15 == 0 else (GRN1, GRN0)
            t[4][i] = SAND0 if h & 7 == 0 else WHITE if h2 & 15 == 0 else SAND1
            w = (x + y * 2 + (y // 4 & 1) * 5) % 9 if y & 3 == 1 else 9
            t[5][i] = WAT2 if w == 0 else WAT1 if w < 3 else WAT0
            t[6][i] = WHITE if ((x + y) % 11 == 0 and h & 1) or (x - y + 16) % 13 == 0 else ICE0 if h & 7 == 0 else ICE1
            t[11][i] = GRN2 if x == 0 or y == 0 else GRN0
            # slopes: green with chevrons pointing downhill; drawn for "up", then rotated
            ax = abs(x - 8)
            c = GRN2 if ax < 4 and y % 8 in (ax, ax + 1) else SLD
            for d, (sx, sy) in enumerate(((x, y), (15 - y, x), (x, 15 - y), (y, 15 - x))):
                t[7 + d][sy * 16 + sx] = c
    return b''.join(t)


blob = struct.pack('<32I', *PAL)
for name, par, rows in HOLES:
    assert len(rows) == 14
    blob += text(name, 20) + bytes([par]) + b''.join(text(r, 20, True) for r in rows)
blob += b''.join(text(g, 15, True) for g in GLYPHS)
blob += b''.join(text(t, 16, True) for t in TUCK)
blob += b''.join(text(r, 7, True) for r in STAR)
blob += b''.join(text(h, 28) for h in HELP)
blob += b''.join(text(b, 16) for b in BALLS)
blob += tiles()
blob += b'\0' * (-len(blob) % 64)
Path(__file__).with_name('data.bin').write_bytes(blob)
print(len(blob), 'bytes')
