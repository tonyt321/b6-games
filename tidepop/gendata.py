"""Write data.bin and tp_data.h: Tidepop's constants, kept outside the B6 code slot.

python -I gendata.py      (run in this folder, then rebuild)

Everything here used to be tables or setup code in tp.c: the smoothed font, the
pearl sprites, all text, a sine table, the drawing lists for Nib, the baby crab
and the pool backdrops, and the 60 starting reefs with their targets.
"""
import math
import struct
from pathlib import Path

HERE = Path(__file__).resolve().parent
(INK, NAVY, DEEP, SEA, SEAL, FOAM, WHITE, SAND, SANDD, BROWN, RED0, RED1, RED2, ORA0, ORA1, ORA2, YEL0, YEL1, YEL2,
 GRN0, GRN1, GRN2, BLU0, BLU1, BLU2, PUR0, PUR1, PUR2, GREY, LGREY, DGREY, DUSK) = range(32)
CLEAR = 255
PAL = [0x0a0c14, 0x0f1a36, 0x16305e, 0x1f568a, 0x3a8fbf, 0x9fe3f0, 0xf6f4ea, 0xe7cf95,
       0xb08a58, 0x5e3f28, 0x8e1b2a, 0xe0384a, 0xff9aa6, 0x96470f, 0xf08a24, 0xffcf8a,
       0x8a7410, 0xf2d33a, 0xfff4a8, 0x1d6a2f, 0x46c25a, 0xb6f0a2, 0x1c3aa0, 0x4f7cff,
       0xb8cbff, 0x561c80, 0xb055e6, 0xeab8ff, 0x7a8090, 0xc3c9d3, 0x3a3f4c, 0x2a1840]
RAMP = [(0, 0, 0), (RED0, RED1, RED2), (YEL0, YEL1, YEL2), (BLU0, BLU1, BLU2), (GRN0, GRN1, GRN2), (PUR0, PUR1, PUR2),
        (ORA0, ORA1, ORA2)]
BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5]
M32 = 0xffffffff

blob = bytearray()
defs = []


def put(name, data, align=4):
    while len(blob) % align:
        blob.append(0)
    defs.append((name, len(blob)))
    blob.extend(data)


# ---- text. \1 a number, \2 a number with commas, \3 a string, \4 a level as area-number ----
TEXT = {
    'AREA_NAME': ['Sunny Shallows', 'Kelp Forest', 'Coral Garden', 'Shipwreck Bay', 'Glow Grotto', 'Moon Trench'],
    'PERK_NAME': ['Long aim line', 'Quick tide', 'Spark pearls', 'Patient reef', 'Second sight', 'Lucky draw', 'Rescue bonus',
                  'Full tide start'],
    'PERK_DESC': ['The aim line shows its bounces and where your pearl will land.', 'The tide meter fills 25% faster.',
                  'A full tide meter can also give a Spark pearl that blasts everything near it.',
                  'The reef waits one more miss before it drops.', 'See two pearls ahead.',
                  'New pearls lean toward the colours with the most pearls on the reef.', 'Freed babies are worth double.',
                  'Every level starts with a full tide meter.'],
    'TIP': ['Spin the wheel to aim. Press play or the centre to shoot.', 'Match 3 or more pearls of one colour to pop them.',
            'Pearls left hanging fall off for big points.', '>> swaps your pearl with the next one.',
            'Miss too often and the reef drops a row. Keep it above the line!',
            'Pops fill the tide meter. When it is full you get a Prism pearl that pops any colour.',
            'Baby crabs are stuck in pods. Pop or drop every pod to win.',
            'Grey rocks never pop. Drop them by popping what holds them up.',
            'Frozen pearls crack open when a pearl next to them pops.', 'The last level of this area. Take your time.',
            'Bounce shots off the walls to reach hidden spots.'],
    'PAUSE': ['RESUME', 'RESTART', 'LEVEL MAP', 'SOUND', 'HOW TO PLAY', 'TITLE'],
    'TITLE': ['', 'LEVEL MAP', 'DEEP TIDE', 'HOW TO PLAY', 'SOUND'],
    'HELP_HEAD': ['CONTROLS', 'HOW IT WORKS', 'MORE TO KNOW'],
    'HELP0': ['SPIN THE WHEEL', 'aim your pearl', 'PLAY OR CENTRE', 'shoot', '>> (FORWARD)', 'swap with the next pearl', '<< (BACK)',
              'pause, or go back in menus'],
    'HELP1': ['Match 3 or more of a colour to pop them. Pearls that hang free fall off for bonus points.',
              'Each miss uses up one dot of the reef meter. When the dots run out, the reef drops a row. If it crosses the line, Nib is caught.',
              'Pops fill the tide meter. A full meter gives a Prism pearl that pops any colour, and later a Spark that blasts.',
              'Grey rocks never pop: drop them. Frozen pearls crack when a pearl beside them pops. Pods hold baby crabs: pop or drop them.',
              'Every level gives XP. Your Shell rank goes up by itself and unlocks rewards like a longer aim line.',
              'Your game saves by itself, even in the middle of a level.'],
    'GOAL_MAP': ['POP EVERY PEARL', 'FREE THE BABIES'],
    'GOAL_INTRO': ['POP EVERY PEARL', 'FREE EVERY BABY CRAB'],
    'ONOFF': ['ON', 'OFF'],
    'CONT': ['START', 'PLAY \4', 'CONTINUE \4', 'CONTINUE TIDE'],
    'GAINED': ['+\2'], 'STREAK': ['STREAK X\1\3'], 'HALF': ['.5'], 'EMPTY': [''],
    'SAVED': ['BABY SAVED!', 'BABIES SAVED!'], 'SWEEP': ['CLEAN SWEEP +1000'], 'SPECIAL': ['SPARK PEARL!', 'PRISM PEARL!'],
    'RANK': ['SHELL RANK \1'], 'DEEP_TIDE': ['DEEP TIDE'], 'ENDLESS': ['ENDLESS'], 'LEVEL': ['LEVEL \4'], 'NUM': ['\2'],
    'BEST': ['BEST \2'], 'BEST_ONLY': ['BEST'], 'FREE': ['FREE \1/\1'], 'PEARLS': ['PEARLS \1'], 'LEFT': ['\1 LEFT'], 'KEEP': ['KEEP GOING'],
    'SHOTS': ['SHOTS \1'], 'DROPS': ['REEF DROPS IN', 'NEW ROW IN'],
    'AIM': ['SPIN THE WHEEL TO AIM'], 'SHOOT': ['PRESS PLAY TO SHOOT'],
    'DEEP_INTRO': ['A new row pushes in every few shots. How long can you last?'], 'STARS3': ['\1 SHOTS FOR 3 STARS'],
    'PRESS_PLAY': ['PRESS PLAY'], 'PAUSED': ['PAUSED'],
    'WIN': ['REEF CLEARED!', 'BABIES SAFE!'], 'LOSE': ['THE REEF GOT NIB', 'THE TIDE IS IN'], 'SCORED': ['SCORE \2'],
    'BONUS': ['WITH BONUS +\2'], 'NEW_BEST': ['NEW BEST!'], 'XP': ['+\2 XP'], 'RANKUP': ['RANK UP! \1'], 'RANKAT': ['RANK \1: '],
    'END_KEYS': ['PLAY: TRY AGAIN  <<: MAP', 'PLAY: NEXT  >>: AGAIN', 'PLAY: MAP  >>: AGAIN'],
    'AREA': ['AREA \1: \3'], 'STARSUM': ['\1/180'], 'PLAIN': ['\1'], 'REWARD': ['NEXT REWARD'], 'ALL': ['ALL REWARDS!'],
    'NAREA': ['>> AREA'], 'TIDEPOP': ['TIDEPOP'], 'SUB': ["NIB'S POOL OF PEARLS"], 'STORY_HEAD': ["NIB'S TIDE POOL"],
    'STORY1': ['Nib the hermit crab lives in a sunny tide pool. A reef of sea glass pearls is growing down from the old raft above, '
               'and baby crabs are stuck inside it.'],
    'STORY2': ['Shoot pearls to match 3 of a colour and pop them. Free the babies and keep the reef above the line!'],
    'NOMENU': ['The MENU button is not used.'], 'PAGE': ['PAGE \1/3  PLAY: NEXT'],
}
HUD_TEXT = {'h_score': 'SCORE', 'h_next': 'NEXT', 'h_swap': '>> SWAPS', 'h_tide': 'TIDE METER', 'h_pause': '<< PAUSE'}
# Text comes first so that its offsets stay below 4096 and load in one instruction; 0 is not a valid text.
blob.append(0)
hud_at = {}
for key, rows in TEXT.items():
    put('S_' + key, b''.join(r.encode('ascii') + b'\0' for r in rows), 1)
for key, s in HUD_TEXT.items():
    hud_at[key] = len(blob)
    blob.extend(s.encode('ascii') + b'\0')
assert len(blob) < 4096

# ---- font: 3x5 glyphs for ASCII 32..95 and '{', smoothed to 6x10 with Scale2x ----
GLY = '''000000000000000 010010010000010 101101000000000 101111101111101 011110010011110 101001010100101 010101010101011 010010000000000
001010010010001 100010010010100 000101010101000 000010111010000 000000000010100 000000111000000 000000000000010 001001010100100
111101101101111 010110010010111 111001111100111 111001011001111 101101111001001 111100111001111 111100111101111 111001010010010
111101111101111 111101111001111 000010000010000 000010000010100 001010100010001 000111000111000 100010001010100 111001011000010
010101111100011 010101111101101 110101110101110 011100100100011 110101101101110 111100110100111 111100110100100 011100101101011
101101111101101 111010010010111 001001001101010 101101110101101 100100100100111 101111111101101 110101101101101 010101101101010
110101110100100 010101101110011 110101110101101 011100010001110 111010010010010 101101101101111 101101101101010 101101111111101
101101010101101 101101010010010 111001010100111 110100100100110 100100010001001 011001001001011 010111101000000 000000000000111
000111111010000'''.split()
font = bytearray()
for g in GLY:
    rows = [0] * 10
    gp = lambda r, c: int(0 <= r <= 4 and 0 <= c <= 2 and g[r * 3 + c] == '1')
    for r in range(5):
        for c in range(3):
            E, B, H, D, F = gp(r, c), gp(r - 1, c), gp(r + 1, c), gp(r, c - 1), gp(r, c + 1)
            e = (D if D == B and B != F and D != H else E, F if B == F and B != D and F != H else E,
                 D if D == H and D != B and H != F else E, F if H == F and D != H and B != F else E)
            for i in range(4):
                rows[r * 2 + i // 2] |= e[i] << (c * 2 + i % 2)
    font += bytes(rows)
put('O_FONT', font)

put('O_PAL', struct.pack('<32I', *PAL))
put('O_PAL565', struct.pack('<32H', *[(c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x1F) for c in PAL]))
put('O_RAMP', b''.join(bytes(r) for r in RAMP))
put('O_BAYER', bytes(BAYER))
put('O_STAR', bytes(int(r[::-1], 2) for r in '0001000 0011100 1111111 0111110 0011100 0110110 0100010'.split()))

# sine, 1/20 degree apart; five extra quarter turns so cosine needs no wrap
put('O_SIN', struct.pack('<9000f', *[math.sin(i * math.tau / 7200) for i in range(9000)]))

# ---- pearl sprites: 0..5 colours with a symbol, 6 rock, 7 spark, 8..13 plain colours (pods) ----
SYM = ['0110110 1111111 1111111 0111110 0011100 0001000 0000000', '0001000 0001000 1111111 0111110 0011100 0110110 0100010',
       '0001000 0011100 0011100 0111110 0111110 0111110 0011100', '0000111 0011111 0111111 0111110 1111100 1011000 1000000',
       '0011110 0111000 1110000 1110000 1110000 0111000 0011110', '0011100 0111110 1100011 1100011 1100011 0111110 0011100']
SYMSH = [0, 2, 0, 2, 0, 2, 0]
spr = []
for s in range(14):
    px = bytearray([CLEAR]) * 256
    k = s + 1 if s < 6 else s - 7 if s >= 8 else 0
    dk, md, lt = (DGREY, GREY, LGREY) if s == 6 else (INK, DGREY, GREY) if s == 7 else RAMP[k]
    for j in range(16):
        for i in range(16):
            dx, dy = i - 7.5, j - 7.5
            d = math.hypot(dx, dy)
            if d > 7.9:
                continue
            c = md
            if d > 6.9:
                c = INK if s == 7 else dk
            elif (dx + dy) * 0.7 > 3.3 and d > 4.2:
                c = dk
            elif (i - 5.0) ** 2 + (j - 4.6) ** 2 < 4.5:
                c = lt
            if (i, j) in ((4, 3), (5, 3), (4, 4)):
                c = WHITE
            px[j * 16 + i] = c
    if s < 6:
        for n, ch in enumerate(SYM[s].replace(' ', '')):
            if ch == '1':
                px[(n // 7 + 5) * 16 + n % 7 + 5] = RAMP[k][SYMSH[k]]
    spr.append(px)
for x, y in ((6, 5), (7, 6), (7, 7), (8, 8), (9, 8), (10, 9), (8, 9), (7, 10), (11, 5), (10, 6), (4, 9), (5, 10)):
    spr[6][y * 16 + x] = DGREY
spr[7][16 + 10] = spr[7][11] = SANDD
put('O_SPR', b''.join(spr))

# ---- drawing lists: x, y, two sizes, what, colour. The engine's shape() plays them ----
ELLF, ELLO, HLINE, LINE, RECT, TEXTAT = 1, 2, 3, 4, 5, 6


def rec(op, x, y, a, b, c):   # for text, the two sizes are one 16-bit offset
    return struct.pack('<hhhBB', x, y, a, op, c) if op == TEXTAT else struct.pack('<hhbbBB', x, y, a, b, op, c)


def shapes(name, ops):
    put(name, b''.join(rec(*o) for o in ops) + bytes(8), 4)


def dot(x, y, c):
    return (HLINE, x, y, 0, 0, c)


def hl(x0, x1, y, c):
    return (HLINE, x0, y, x1 - x0, 0, c)


def ln(x0, y0, x1, y1, c):
    return (LINE, x0, y0, x1 - x0, y1 - y0, c)


shapes('O_BABY', [(ELLF, 0, 1, 4, 2, ORA1), hl(-3, 3, 3, ORA0), dot(-5, 0, ORA1), dot(-6, -1, ORA1), dot(5, 0, ORA1), dot(6, -1, ORA1),
                  dot(-2, -1, INK), dot(2, -1, INK), dot(-2, -2, WHITE), dot(2, -2, WHITE)])
frost = [dot(i - 8, j - 8, FOAM) for j in range(2, 14) for i in range(2, 14)
         if (i - 7.5) ** 2 + (j - 7.5) ** 2 < 40 and not (i + j) & 1]
shapes('O_ICE', frost + [(ELLO, 0, 0, 7, 7, WHITE), dot(-3, -4, WHITE), dot(-2, -3, WHITE), dot(3, 2, WHITE), dot(4, 3, WHITE)])
crab = [(ELLF, 13, 2, 15, 10, RED2), (ELLO, 13, 2, 15, 10, RED0), (ELLO, 13, 2, 9, 6, RED1), (ELLO, 14, 2, 4, 3, RED1), dot(8, -4, WHITE), dot(9, -5, WHITE)]
for k in range(3):
    crab += [ln(-6 - k * 4, 3, -12 - k * 4, 6, ORA0), ln(2 + k * 3, 4, 4 + k * 4, 6, ORA0)]
crab += [(ELLF, -2, 1, 12, 6, ORA1), hl(-12, 8, 5, ORA0), hl(-9, 5, 6, ORA0),
         ln(-10, -1, -18, -9, ORA0), ln(-10, 0, -18, -8, ORA0), ln(6, -1, 16, -9, ORA0), ln(6, 0, 16, -8, ORA0),
         (ELLF, -20, -11, 5, 5, ORA1), (ELLF, 18, -11, 5, 5, ORA1), hl(-22, -16, -12, ORA0), hl(16, 22, -12, ORA0),
         dot(-22, -15, ORA2), dot(16, -15, ORA2)]
for s in (-1, 1):
    ex = -2 + s * 8
    crab += [ln(-2 + s * 3, -4, ex, -8, ORA0), (ELLF, ex, -10, 3, 3, WHITE), (ELLO, ex, -10, 3, 3, INK)]
crab += [hl(-5, 1, 1, ORA0), dot(-6, 0, ORA0), dot(2, 0, ORA0)]
shapes('O_CRAB', crab)
HUDX = 206
shapes('O_HUD', [(TEXTAT, HUDX, 34, hud_at['h_score'], 0, GREY), (TEXTAT, HUDX, 96, hud_at['h_next'], 0, GREY),
                 (TEXTAT, HUDX + 46, 96, hud_at['h_swap'], 0, GREY), (TEXTAT, HUDX, 166, hud_at['h_tide'], 0, GREY),
                 (TEXTAT, HUDX, 226, hud_at['h_pause'], 0, DGREY)])


# ---- backdrops: a dithered gradient (in code) and one drawing list per area and width ----
def hash2(i, j):
    h = (i * 374761393 + j * 668265263) & M32
    h = ((h ^ h >> 13) * 1274126177) & M32
    return ((h ^ h >> 16) >> 8) / 16777216


def nz(u):
    return math.sin(u) * 0.5 + math.sin(u * 2.3 + 1.7) * 0.3 + math.sin(u * 5.1 + 0.3) * 0.2


def spans(x0, x1, y, c):   # a long line as pieces that fit one byte
    out = []
    while x1 - x0 > 120:
        out.append(hl(x0, x0 + 120, y, c))
        x0 += 121
    return out + [hl(x0, x1, y, c)]


def backdrop(a, w):
    o = []
    if a == 0:
        for y in range(170):
            for k in range(4):
                x0 = 10 + k * 80 - y // 3
                o += [dot(x, y, FOAM) for x in range(x0, x0 + 10) if 0 <= x < w and BAYER[(y & 3) * 4 + (x & 3)] < 3 - y // 60]
    elif a == 1:
        for k in range(6):
            for y in range(239, 70 + k * 37 % 50, -1):
                xx = 18 + k * (w // 6) + int(math.sin(y * 0.05 + k) * 4)
                o.append(hl(xx - 1, xx + 1, y, GRN0))
                if y % 18 == k:
                    o.append((ELLF, xx + (4 if (y // 18) & 1 else -4), y, 3, 1, GRN0))
    elif a == 2:
        for k in range(2):
            for i in range(7):
                r = 6 - i // 2
                o.append((ELLF, (w - 26 if k else 24) + int(math.sin(i * 1.9) * 12), 238 - i * 9, r, r, PUR0 if i & 1 else RED0))
    elif a == 3:
        o += [ln(30, 239, 70, 120, BROWN), ln(31, 239, 71, 120, BROWN), hl(54, 84, 150, BROWN), (RECT, w - 70, 206, 60, 34, BROWN)]
        o += [hl(w - 70, w - 11, 210 + i * 6, SANDD) for i in range(5)]
        o += [(ELLF, w - 40, 220, 5, 5, NAVY), (ELLO, w - 40, 220, 5, 5, SANDD)]
    elif a == 4:
        o += [dot(int(hash2(i, 3) * w), int(hash2(i, 7) * 220), (GRN2, FOAM, PUR2)[i % 3]) for i in range(70)]
        for k in range(4):
            x = 20 + k * (w // 4)
            o += [(RECT, x - 1, 228, 3, 10, LGREY), (ELLF, x, 227, 5, 3, GRN1 if k & 1 else PUR1)]
    elif a == 5:
        o += [(ELLF, w // 2, -30, 70, 60, DEEP), (ELLF, w // 2, -40, 50, 45, SEA)]
        for y in range(240):
            jl, jr = 4 + int(nz(y * 0.07) * 6 + 6), 4 + int(nz(y * 0.06 + 9) * 6 + 6)
            o += [hl(0, jl, y, INK), hl(w - 1 - jr, w - 1, y, INK)]
        o += [dot(int(hash2(i, 11) * w), int(hash2(i, 12) * 230), FOAM) for i in range(40)]
    else:
        o += [dot(int(hash2(i, 21) * w), int(hash2(i, 22) * 230), PUR2 if i & 1 else SEAL) for i in range(50)]
    sand, sd = (SAND, SANDD) if a <= 2 else (SANDD, BROWN) if a == 3 else (BROWN, BROWN)
    for y in range(229, 240):
        o += spans(0, w - 1, y, sd if y == 229 else sand)
    o += [dot(int(hash2(i, 31) * w), 231 + int(hash2(i, 32) * 8), sd) for i in range(40)]
    if w == 204:   # the rock walls of the pool
        for y in range(240):
            lvl = int(hash2(y // 4, 1) * 6)
            o.append(hl(0, 7, y, DGREY))
            o += [dot(x, y, GREY) for x in range(8) if BAYER[(y & 3) * 4 + (x & 3)] < lvl]
            o.append(hl(200, 203, y, DGREY))
        o += [dot(7, y, INK) for y in range(0, 240, 3)]
    return o


where = []
for w in (204, 320):
    for a in range(7):
        if w == 320 and a == 6:   # only behind the pool
            where.append(0)
            continue
        while len(blob) % 4:
            blob.append(0)
        where.append(len(blob))
        blob.extend(b''.join(rec(*o) for o in backdrop(a, w)) + bytes(8))
put('O_BG', struct.pack('<14I', *where))
put('O_BGTOP', bytes((SEAL, SEA, SEA, DEEP, NAVY, NAVY, DUSK)))
put('O_BGBOT', bytes((SEA, DEEP, DEEP, NAVY, DUSK, INK, INK)))

# ---- the 60 levels, laid out ahead of time ----
COLS, ROWS = 12, 14
ICE, POD, STONE = 8, 16, 7
# 3-star shot targets: the average of a slightly sloppy autopilot (test/host.c, mode par)
PAR = [14, 8, 19, 12, 16, 20, 12, 24, 17, 40, 8, 8, 16, 18, 8, 17, 26, 9, 27, 29, 8, 8, 26, 21, 10, 32, 22, 8, 12, 37, 19, 9, 48, 37, 19, 39,
       48, 11, 38, 28, 44, 32, 36, 43, 34, 58, 60, 17, 30, 71, 38, 10, 16, 34, 10, 28, 54, 11, 15, 47]


def ncols(r):
    return COLS - (r & 1)


def nbrs(r, c):
    o = r & 1
    return [(a, b) for a, b in ((r, c - 1), (r, c + 1), (r - 1, c - 1 + o), (r - 1, c + o), (r + 1, c - 1 + o), (r + 1, c + o))
            if 0 <= a < ROWS and 0 <= b < ncols(a)]


def keep(shape, r, c, rows):
    x = abs(16 + c * 16 + (r & 1) * 8 - 104)
    if shape == 1:
        return x <= 96 - r * 9                                              # hanging pyramid
    if shape == 2:
        return r == 0 or x / 96 + abs(r - (rows - 1) * .5) / (rows * .5 + .5) <= 1.15   # diamond
    if shape == 3:
        return r < 2 or c // 2 % 2 == 0                                     # pillars
    if shape == 4:
        return r < 1 or x >= r * 8                                          # split
    if shape == 5:
        return not (r % 3 == 2 and c % 4 == 1)                              # holes
    if shape == 7:
        return r < 1 or (r + c // 3) % 4 != 3                               # zigzag
    return True                                                             # full, stripes


def level(L):
    a, k = divmod(L, 10)
    nc = (3 if k < 4 else 4) if a == 0 else (4 if k < 6 else 5) if a == 1 else 5 if a < 4 else 6
    rows = 4 if L == 0 else 4 + k // 2 + (a >= 2) + (a >= 4) + (k == 9)
    spd = min(8, max(4, 8 - a - k // 4))
    shape = 0 if L == 0 else (L * 5 + a) % 8
    stones = 2 + k // 2 + a - 2 if a >= 2 else 0
    ice = 10 + k * 2 + (a - 3) * 5 if a >= 3 else 0
    rescue = (a >= 1 and k % 3 == 1) or (a == 5 and k % 3 == 2)
    babies = 3 + a // 2 + k // 4 if rescue else 0
    rng = 0x9E3779B9 ^ (L * 2654435761 & M32)

    def grand(n):
        nonlocal rng
        x = rng or 1
        x ^= x << 13 & M32
        x ^= x >> 17
        x ^= x << 5 & M32
        rng = x
        return (x >> 8) % n if n > 0 else 0
    grand(1), grand(1)
    g = [[0] * COLS for _ in range(ROWS)]
    colour = lambda v: 1 <= v & 7 <= 6
    for r in range(rows):
        for c in range(ncols(r)):
            if not keep(shape, r, c, rows):
                continue
            if shape == 6:
                col = 1 + (c // 3 + r // 3) % nc
            else:
                col = 1 + grand(nc)
                if grand(100) < 55:   # clump with a neighbour above or to the left
                    near = [g[p][q] for p, q in nbrs(r, c) if (p < r or (p == r and q < c)) and g[p][q]]
                    if near:
                        col = near[grand(len(near))] & 7
            g[r][c] = col
    n = tries = 0
    while n < stones and tries < 400:
        tries += 1
        r = 1 + grand(rows - 1)
        c = grand(ncols(r))
        if colour(g[r][c]):
            g[r][c] = STONE
            n += 1
    if ice:
        for r in range(rows):
            for c in range(COLS):
                if colour(g[r][c]) and grand(100) < ice:
                    g[r][c] |= ICE
    n = tries = 0
    while n < babies and tries < 400:
        tries += 1
        r = rows // 2 + grand(rows - rows // 2)
        c = grand(ncols(r))
        if colour(g[r][c]) and not g[r][c] & POD:
            g[r][c] = g[r][c] & ~ICE | POD
            n += 1
    seen = {(0, c) for c in range(COLS) if g[0][c]}   # drop whatever hangs on nothing
    todo = list(seen)
    while todo:
        for p in nbrs(*todo.pop()):
            if g[p[0]][p[1]] and p not in seen:
                seen.add(p)
                todo.append(p)
    flat = [v if (r, c) in seen else 0 for r, row in enumerate(g) for c, v in enumerate(row)]
    pods = sum(1 for v in flat if v & POD)
    assert bool(pods) == bool(rescue)
    tip = L if L < 6 else {11: 6, 20: 7, 30: 8}.get(L, 9 if k == 9 else 10)
    return struct.pack('<I8B', rng, nc, spd, int(rescue), pods, PAR[L], tip, 0, 0) + bytes(flat)


put('O_LEVELS', b''.join(level(L) for L in range(60)))

assert len(blob) <= 256 << 10
(HERE / 'data.bin').write_bytes(blob)
lines = ['/* Written by gendata.py: where things are in data.bin. S_ entries are text. */', f'#define G_DATA_SIZE {len(blob)}']
lines += [f'#define {n} ' + (f'((const char *){v})' if n[:2] == 'S_' else str(v)) for n, v in defs]
(HERE / 'tp_data.h').write_text('\n'.join(lines) + '\n', newline='\n')
print(len(blob), 'bytes')
