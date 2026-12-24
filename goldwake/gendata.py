"""Write goldwake/data.bin (strings, tables and art) and goldwake/gwdata.h (where they are).

python -I goldwake/gendata.py        run again after changing anything here

The app slot holds 32,512 bytes of code and state, so everything constant lives
in data.bin, which the kit adds with --data. gw.c reads it through D, which
points 2,048 bytes in: the first 4 KB are then one instruction away. The art is
drawn here once with the same shapes the engine used to draw every frame.
"""
import math
import struct
from pathlib import Path

HERE = Path(__file__).resolve().parent
(INK, NIGHT, SLATE, STEEL, GREYB, LGREY, WHITE, DBROWN, BROWN, TAN, SAND, DRED, RED, ORANGE, YELLOW, PYELLOW,
 DGREEN, GREEN, LGREEN, DBLUE, BLUE, SKY, PSKY, CYAN, DMAG, PURPLE, PINK, RGREY, RDARK, DESERT, DIRT, LILAC) = range(32)
CLEAR = 255
BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5]
W, H = 320, 240


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


# ---- strings ----
STRINGS = {
    'BOOM': 'Boom ',
    'FAST_CHAIN': 'Fast chain ',
    'TROMMEL': 'Trommel ',
    'NO_WINCH': 'No winch',
    'WINCH': 'Winch ',
    'FITTED': ' fitted!',
    'DIGS': ': digs ',
    'REACHES_FARTHER': ': reaches farther',
    'PLAY_HAULS_YOU_UP': ' Play hauls you up',
    'UPGRADES_FIT_THEMSELVES': 'Upgrades fit themselves. Watch the bar on top',
    'SUNKEN_CHEST': 'Sunken chest! +',
    'GARNETS': ' +garnets',
    'SP': '+',
    'TIMBER': ' TIMBER',
    'TOO_HARD_FOR': ': too hard for ',
    'BETTER_BUCKETS_COME_WITH': 'Better buckets come with upgrades',
    'BACK_AT_THE_FALLS_ANCHOR': 'Back at the falls. Anchor down',
    'REACH': 'Reach ',
    'SP_2': ': ',
    'CLEARED': ' cleared! +',
    'AHEAD': ' ahead: ',
    'YOUR_BUCKETS_CAN_CUT_IT': 'your buckets can cut it',
    'NEEDS': 'needs ',
    'STUCK_AT_THE': 'Stuck at the ',
    'DIG_THE_BANKS': '. Dig the banks',
    'DIG_A_WAY_THROUGH_TO_GO': 'Dig a way through to go on',
    'SALTMOUTH_BAY_YOU_MADE_I': 'Saltmouth Bay! You made it to the sea',
    'ANCHOR_UP_DRIFTING_DOWNR': 'Anchor up: drifting downriver',
    'ANCHOR_DOWN': 'Anchor down',
    'NO_WINCH_YET_IT_COMES_WI': 'No winch yet. It comes with upgrades',
    'WINCH_STOPPED_ANCHOR_DOW': 'Winch stopped, anchor down',
    'WINCHING_UPRIVER': 'Winching upriver',
    'CENTRE_DROPS_THE_ANCHOR': 'Centre drops the anchor so you stay put',
    'K': 'K',
    'M': 'M',
    'ANCHOR': 'ANCHOR',
    'WINCH_2': 'WINCH',
    'DRIFT': 'DRIFT',
    'SP_3': '  ',
    'TO_GO': ' to go',
    'SP_4': ' ',
    'READY': 'ready',
    'GOLDWAKE': 'GOLDWAKE',
    'A_RIVER_GOLD_DREDGE': 'A river gold dredge',
    'CONTINUE': 'Continue',
    'START': 'Start',
    'NEW_RIVER': 'New river',
    '3': ' / 3',
    'CENTRE_NEXT': 'Centre: next',
    'SPIN_THE_WHEEL_TO_AIM_TH': 'Spin the wheel to aim the buckets',
    'PAUSED': 'PAUSED',
    'RESUME': 'Resume',
    'RIVER_MAP': 'River map',
    'UPGRADES': 'Upgrades',
    'HOW_TO_PLAY': 'How to play',
    'STATS': 'Stats',
    'SOUND_OFF': 'Sound: off',
    'SOUND_ON': 'Sound: on',
    'FEWER_EFFECTS_ON': 'Fewer effects: on',
    'FEWER_EFFECTS_OFF': 'Fewer effects: off',
    'THE_AMBERLEE': 'THE AMBERLEE',
    'SEA': 'SEA',
    'OF_8': ' of 8: ',
    'NEXT': 'Next: ',
    'IN': ' in ',
    'M_2': ' m',
    'YOUR_BUCKETS_CAN_CUT_IT_2': 'Your buckets can cut it',
    'NEEDS_2': 'Needs ',
    'YOU_REACHED_SALTMOUTH_BA': 'You reached Saltmouth Bay',
    'SALTMOUTH_BAY_IN': 'Saltmouth Bay in ',
    'BUCKETS_DIG': 'Buckets dig: ',
    'AND_SOFTER': ' and softer',
    'BOOM_REACH': 'Boom reach: ',
    'ANY_BUTTON_BACK': 'Any button: back',
    'THE_PATIENCE': 'THE PATIENCE',
    'BUCKETS': 'Buckets',
    'DIGS_2': 'digs ',
    'SP_5': ', ',
    'BOOM_2': 'Boom',
    'CHAIN': 'Chain',
    'SP_6': ', +',
    'GOLD': '% gold',
    'TROMMEL_2': 'Trommel',
    'WINCH_3': 'Winch',
    'COMING_NEXT': 'Coming next:',
    'FE': ' FE',
    'WD': ' WD',
    'GM': ' GM',
    'HOW_TO_PLAY_2': 'HOW TO PLAY',
    'SPIN_THE_WHEEL_SWING_THE': 'Spin the wheel: swing the bucket line. It always digs the first ground it touches.',
    'CENTRE_ANCHOR_DOWN_OR_UP': 'Centre: anchor down or up. Up, the river carries you down slowly.',
    'PLAY_WINCH_BACK_UPRIVER': 'Play: winch back upriver, once the winch is built.',
    'UPGRADES_FIT_THEMSELVES_2': 'Upgrades fit themselves. The top bar shows what is next.',
    'SPARKLES_ARE_RICH_SPOTS': 'Sparkles are rich spots. Grab logs for timber. Trees give timber too.',
    'BACK_PAUSE_FORWARD_RIVER': 'Back: pause.  Forward: river map.',
    'H': 'h ',
    '0': '0',
    'M_3': 'm',
    'STATS_2': 'STATS',
    'TIME': 'Time',
    'GOLD_FOUND': 'Gold found',
    'GROUND_DUG': 'Ground dug',
    'CHESTS': 'Chests',
    'LOGS_CAUGHT': 'Logs caught',
    'SP_7': ' (+',
    'GOLD_2': '% gold)',
    'RIVER': 'River',
    'NOT_YET': 'not yet',
    'BEST_TO_BAY': 'Best to bay',
    'SALTMOUTH_BAY': 'SALTMOUTH BAY!',
    'MOSSY_BROUGHT_THE_PATIEN': 'Mossy brought the Patience all the way down the Amberlee to the sea.',
    'TIME_2': 'Time ',
    'GOLD_FOUND_2': 'Gold found ',
    'KEEP_DREDGING': 'Keep dredging',
    'NEW_RIVER_25_GOLD': 'New river: +25% gold',
    'THE_DELTA_IS_FULL_OF_SOF': 'The delta is full of soft islands',
    'START_A_NEW_RIVER': 'START A NEW RIVER?',
    'YOUR_DREDGE_AND_UPGRADES': 'Your dredge and upgrades start over. Each new river pays 25% more gold.',
    'A_FRESH_RIVER': 'A fresh river.',
    'PLAY_YES_BACK_NO': 'Play: yes    Back: no',
    'A_NEW_RIVER_GOLD_IS_WORT': 'A new river! Gold is worth more here',
}
# Lists are read with nth(list, i).
LISTS = {
    'REACHN': ['Pinecone Falls', 'Willow Bend', 'Clay Cliffs', 'Fox Hollow', 'Ghost Camp', 'Red Gorge', 'Long Meadows', 'Saltmouth Delta'],
    'GATEN': ['Rock bar', 'Log jam', 'Old weir', 'Granite narrows', 'Boulder bar', 'Ironstone ledge', 'Sunken bridge', ''],
    'MATN': ['Water', 'Silt', 'Sand', 'Gravel', 'Clay', 'Cobbles', 'Hardpan', 'Old terrace', 'Boulder', 'Bedrock', 'Tree', 'Gate', 'Sunken chest'],
    'BUCKETN': ['Tin scoops', 'Iron buckets', 'Steel buckets', 'Toothed buckets', 'Manganese buckets', 'Chrome buckets', 'Diamond-lip buckets', 'Titan buckets'],
    'ROMAN': ['I', 'II', 'III', 'IV', 'V', 'VI', 'VII', 'VIII', 'IX', 'X', 'XI', 'XII'],
    'RESN': ['iron', 'timber', 'garnets'],
    'STORY': [
        'Aunt Wren left Mossy the beaver her old bucket dredge, the Patience, and a note: the Amberlee runs gold all the way to the sea.',
        'The Patience digs on her own. Spin the wheel to swing the bucket line onto the banks. Soft mud by the water is all her tin scoops can take at first.',
        'Gold pays for better gear, and the upgrades fit themselves. Float down past the rock bars and log jams, and bring the Patience to Saltmouth Bay.'],
}

# ---- tables ----
CHAIN, BOOM, BUCKET, TROMMEL, WINCH = range(5)
PAL = [0x0b0d12, 0x1b2233, 0x2f3b55, 0x4a5a78, 0x7d8aa3, 0xb9c3cf, 0xf4f1e8, 0x3d2a1e,
       0x6b4a2b, 0xa8794a, 0xd9b27a, 0x8c1a14, 0xe23b30, 0xff7a1a, 0xffc83d, 0xfff2a8,
       0x1f5e2c, 0x3e9b4f, 0x86c766, 0x0e3a5a, 0x1d6fb8, 0x4fb0ea, 0xa9dcf3, 0x2ee6d6,
       0x5a1638, 0xb34dff, 0xff8fc8, 0x9aa0a8, 0x5d636c, 0xc98c55, 0x7a5f43, 0xe9a6ff]
PATH = [CHAIN, BOOM, BUCKET, CHAIN, TROMMEL, BOOM, WINCH, BUCKET, CHAIN, TROMMEL, BOOM, BUCKET,
        WINCH, CHAIN, TROMMEL, BOOM, BUCKET, CHAIN, TROMMEL, BOOM, BUCKET,
        WINCH, CHAIN, TROMMEL, BOOM, BUCKET, CHAIN, TROMMEL, BOOM, BUCKET, WINCH, CHAIN, TROMMEL]
NCOST = 256   # later steps cost the same as the last
PATH += [TROMMEL if s & 1 else CHAIN for s in range(NCOST - len(PATH))]


def pw(base, n):
    r = 1.
    for _ in range(n):
        r = f32(r * f32(base))
    return r


def reach_mult():
    return [pw(1.62, k) for k in range(8)]


def costs():
    """Money, iron, timber and garnets for each step (single precision, as the engine worked them out)."""
    rows = []
    for s in range(NCOST):
        t = PATH[s]
        money = min(f32(f32(40 * pw(1.42, s)) * f32((.8, 1, 1.3, 1, 1.2)[t])), 3.9e9) if s < 200 else 3.9e9
        gem = .05 * s ** 2.5 if s >= 7 else 0   # garnets only turn up once the buckets reach clay
        iron = {CHAIN: 15 + 10 * s, BUCKET: 25 + 22 * s, WINCH: 30 + 16 * s}.get(t, 0)
        wood = {BOOM: 10 + 10 * s, WINCH: 25 + 12 * s}.get(t, 0)
        gem = int(gem) if t == TROMMEL else int(gem * .6) if t == BUCKET and s >= 11 else 0
        rows += [int(f32(money)), iron, wood, gem]
    return rows


TABLES = {   # name: (C type, struct code, values)
    'PAL': ('u32', 'I', PAL),
    'PAL565': ('u16', 'H', [(c >> 8) & 0xF800 | (c >> 5) & 0x07E0 | (c >> 3) & 0x001F for c in PAL]),
    # river reaches: half width, hardness, drift speed
    'RE': ('Reach', 'f', [4.6, 0, 5, 5.3, .3, 5.2, 4.1, .8, 5.6, 4.5, 1.1, 5.8, 4.9, 1.5, 6, 3.6, 2, 6.6, 5.6, 2.2, 6, 5, 2.4, 6]),
    'OFS': ('float', 'f', [0, .011, -.011, .022, -.022, .033, -.033]),            # aim help
    'REACHM': ('float', 'f', reach_mult()),                                        # gold bonus of each reach
    'BANDS': ('float', 'f', [1.3, 2.4, 3.6, 4.8, 6, 7.3, 9]),                      # silt, sand ... old terrace by distance into the bank
    'BAYER': ('u8', 'B', BAYER),
    'MATH_': ('u8', 'B', [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 3, 3, 1]),                # hardness
    'MATG': ('u8', 'B', [0, 2, 3, 5, 8, 12, 18, 28, 40, 60, 1, 0, 0]),            # gold in a cell before bonuses
    'MATGEM': ('u8', 'B', [0, 0, 0, 4, 18, 26, 30, 38, 70, 60, 0, 0, 0]),         # % chance of a garnet
    'MATCOL': ('u8', 'B', [BLUE, DIRT, SAND, RGREY, DESERT, GREYB, BROWN, GREEN, STEEL, SLATE, DGREEN, LGREY, YELLOW]),
}

# ---- font: 3x5 glyphs for ' ' to '_' and '{', smoothed to 6x10 with Scale2x ----
GLY = """
000000000000000 010010010000010 101101000000000 101111101111101 011110010011110 101001010100101 010101010101011 010010000000000
001010010010001 100010010010100 000101010101000 000010111010000 000000000010100 000000111000000 000000000000010 001001010100100
111101101101111 010110010010111 111001111100111 111001011001111 101101111001001 111100111001111 111100111101111 111001010010010
111101111101111 111101111001111 000010000010000 000010000010100 001010100010001 000111000111000 100010001010100 111001011000010
010101111100011 010101111101101 110101110101110 011100100100011 110101101101110 111100110100111 111100110100100 011100101101011
101101111101101 111010010010111 001001001101010 101101110101101 100100100100111 101111111101101 110101101101101 010101101101010
110101110100100 010101101110011 110101110101101 011100010001110 111010010010010 101101101101111 101101101101010 101101111111101
101101010101101 101101010010010 111001010100111 110100100100110 100100010001001 011001001001011 010111101000000 000000000000111
000111111010000""".split()


def font():
    out = bytearray()
    for g in GLY:
        px = lambda r, c: int(0 <= r < 5 and 0 <= c < 3 and g[r * 3 + c] == '1')
        for r in range(5):
            top = low = 0
            for c in range(3):
                e, b, h, d, f = px(r, c), px(r - 1, c), px(r + 1, c), px(r, c - 1), px(r, c + 1)
                top |= (d if d == b and b != f and d != h else e) << c * 2 | (f if b == f and b != d and f != h else e) << c * 2 + 1
                low |= (d if d == h and d != b and h != f else e) << c * 2 | (f if h == f and d != h and b != f else e) << c * 2 + 1
            out += bytes((top, low))
    return bytes(out)


# ---- art ----
class Art:
    """A canvas with its origin at (ox, oy), and the engine's shapes."""
    def __init__(self, w=W, h=H, ox=0, oy=0):
        self.w, self.h, self.ox, self.oy, self.px = w, h, ox, oy, bytearray([CLEAR]) * (w * h)

    def pset(self, x, y, c):
        x, y = x + self.ox, y + self.oy
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y * self.w + x] = c

    def hline(self, x0, x1, y, c):
        for x in range(min(x0, x1), max(x0, x1) + 1):
            self.pset(x, y, c)

    def rectf(self, x, y, w, h, c):
        for j in range(h):
            self.hline(x, x + w - 1, y + j, c)

    def recto(self, x, y, w, h, c):
        self.hline(x, x + w - 1, y, c), self.hline(x, x + w - 1, y + h - 1, c)
        for j in range(h):
            self.pset(x, y + j, c), self.pset(x + w - 1, y + j, c)

    def ditherh(self, y, c1, c2, lvl):
        for x in range(self.w):
            self.pset(x, y, c2 if BAYER[(y & 3) * 4 + (x & 3)] < lvl else c1)

    def line(self, x0, y0, x1, y1, c):
        dx, sx, dy, sy = abs(x1 - x0), 1 if x0 < x1 else -1, -abs(y1 - y0), 1 if y0 < y1 else -1
        e = dx + dy
        while True:
            self.pset(x0, y0, c)
            if (x0, y0) == (x1, y1):
                return
            e2 = 2 * e
            if e2 >= dy:
                e += dy
                x0 += sx
            if e2 <= dx:
                e += dx
                y0 += sy

    def ellf(self, cx, cy, rx, ry, c):
        for y in range(-ry, ry + 1):
            w = int((rx + .5) * math.sqrt(1 - (y / (ry + .5)) ** 2))
            self.hline(cx - w, cx + w, cy + y, c)

    def circf(self, cx, cy, r, c):
        self.ellf(cx, cy, r, r, c)

    def trif(self, *p):
        c = p[6]
        (y0, x0), (y1, x1), (y2, x2) = sorted(((p[1], p[0]), (p[3], p[2]), (p[5], p[4])), key=lambda v: v[0])
        for y in range(y0, y2 + 1):
            a = x0 + (x2 - x0) * (y - y0) / (y2 - y0)
            b = x0 + (x1 - x0) * (y - y0) / max(1, y1 - y0) if y < y1 else x1 if y2 == y1 else x1 + (x2 - x1) * (y - y1) / (y2 - y1)
            self.hline(int(a + .5), int(b + .5), y, c)


def nz(u):
    return math.sin(u) * .5 + math.sin(u * 2.3 + 1.7) * .3 + math.sin(u * 5.1 + .3) * .2


def title():
    """The title picture without what moves: glints, tailings, smoke and buckets."""
    a, wy = Art(), 176
    for y in range(wy):
        a.ditherh(y, PSKY, SKY, y * 16 // wy)
    for x in range(W):
        top = wy - 30 - int(nz(x * .02 + 3) * 18) - 10
        for y in range(top, wy):
            a.pset(x, y, LGREEN if y < top + 2 else GREEN if x + y & 7 else DGREEN)
    for x in range(W):
        a.rectf(x, wy - 8 - int(nz(x * .05) * 5), 1, 8 + int(nz(x * .05) * 5), DESERT)
    for y in range(wy, H):
        a.ditherh(y, BLUE, DBLUE, (y - wy) // 4)
    # tailings stacker and pile
    a.ellf(34, wy + 2, 30, 16, RDARK), a.ellf(34, wy, 28, 14, RGREY), a.ellf(28, wy - 6, 12, 6, LGREY)
    a.line(100, wy - 18, 40, wy - 44, STEEL), a.line(100, wy - 16, 40, wy - 42, STEEL), a.line(100, wy - 17, 40, wy - 43, GREYB)
    # hull
    a.rectf(84, wy - 12, 160, 16, RDARK), a.rectf(84, wy - 12, 160, 3, BROWN)
    for x in range(90, 244, 12):
        a.rectf(x, wy - 7, 2, 2, INK)
    # house
    a.rectf(104, wy - 54, 76, 42, BROWN)
    for x in range(106, 180, 5):
        a.rectf(x, wy - 54, 1, 42, DBROWN)
    a.trif(98, wy - 54, 142, wy - 74, 186, wy - 54, GREYB), a.hline(98, 186, wy - 54, STEEL), a.line(142, wy - 74, 186, wy - 54, LGREY)
    for x in (116, 150):
        a.rectf(x, wy - 44, 10, 8, PYELLOW), a.recto(x, wy - 44, 10, 8, DBROWN)
    a.rectf(132, wy - 32, 10, 20, DBROWN), a.rectf(120, wy - 82, 5, 12, RDARK)
    # gantry
    for x0, x1 in ((186, 212), (187, 213), (236, 214), (237, 215)):
        a.line(x0, wy - 12, x1, wy - 96, TAN)
    a.line(196, wy - 50, 228, wy - 50, DBROWN), a.circf(213, wy - 96, 6, RDARK), a.circf(213, wy - 96, 4, GREYB), a.pset(213, wy - 96, LGREY)
    # bucket ladder into the river
    for k in (-1, 0, 1):
        a.line(213 + k, wy - 92, 278 + k, wy + 30, STEEL)
    a.ellf(276, wy + 2, 14, 3, PSKY)
    # Mossy the beaver at the rail
    a.rectf(196, wy - 20, 7, 8, DBROWN), a.rectf(197, wy - 25, 5, 5, BROWN), a.pset(198, wy - 24, INK), a.pset(200, wy - 24, INK)
    a.rectf(196, wy - 27, 7, 2, ORANGE), a.rectf(190, wy - 15, 6, 3, NIGHT)
    return bytes(a.px)


def sprites():
    """name: canvas. Its origin is the point the engine places."""
    s = {}
    a = s['TREE'] = Art(13, 14, 6, 6)
    a.circf(0, 1, 6, INK), a.circf(0, 0, 6, DGREEN), a.circf(-1, -1, 4, GREEN), a.circf(-2, -2, 2, LGREEN)
    a = s['BOULDER'] = Art(9, 9, 4, 4)
    a.circf(0, 0, 4, RDARK), a.circf(0, -1, 3, GREYB), a.pset(-1, -2, LGREY), a.pset(-2, -2, LGREY)
    a = s['LOG'] = Art(15, 6, 8, 2)
    a.rectf(-7, -2, 14, 5, BROWN), a.hline(-7, 6, -2, TAN), a.hline(-7, 6, 2, DBROWN), a.rectf(5, -2, 2, 5, TAN)
    a.pset(6, 0, DBROWN), a.pset(-3, -2, DBROWN), a.hline(-8, -6, 3, PSKY)
    # the dredge from above, origin at its middle: tailings, hull, roof with gantry, one spud, Mossy
    a, st = Art(31, 14, 55, 6), -26
    s['STACK'] = a
    a.ellf(st - 22, 1, 7, 6, RDARK), a.ellf(st - 22, 0, 6, 5, RGREY), a.ellf(st - 23, -1, 3, 2, LGREY)
    a.rectf(st - 20, -2, 21, 4, STEEL), a.hline(st - 20, st, -2, LGREY), a.hline(st - 20, st, 1, SLATE)
    a = s['HULL'] = Art(48, 34, 26, 17)
    a.rectf(-26, -17, 48, 34, RDARK), a.rectf(-25, -16, 46, 32, BROWN)
    for j in range(8):
        a.hline(-25, 20, -16 + j * 4, DBROWN)
    for x, y in ((-26, -17), (21, -17), (-26, 16), (21, 16)):
        a.pset(x, y, DBLUE)
    a.rectf(12, -4, 10, 8, DBLUE), a.hline(12, 21, -5, INK), a.hline(12, 21, 4, INK)
    a = s['ROOF'] = Art(36, 31, 21, 15)
    a.rectf(-21, -12, 24, 24, INK), a.rectf(-20, -11, 22, 11, GREYB), a.rectf(-20, 0, 22, 11, STEEL)
    for x in range(-18, 2, 3):
        a.pset(x, -6, STEEL), a.pset(x + 1, 5, SLATE)
    a.hline(-20, 1, -1, LGREY), a.hline(-20, 1, 0, LGREY), a.rectf(-14, -9, 3, 4, RDARK)
    a.line(6, -15, 12, -1, TAN), a.line(6, 15, 12, 1, TAN), a.line(7, -15, 13, -1, DBROWN), a.line(7, 15, 13, 1, DBROWN)
    a.circf(12, 0, 2, GREYB), a.pset(12, 0, LGREY)
    a = s['SPUD'] = Art(5, 5, 2, 2)
    a.circf(0, 0, 2, INK), a.pset(0, -1, LGREY)
    a = s['MOSSY'] = Art(8, 4, 3, 1)
    a.rectf(0, 0, 4, 3, DBROWN), a.pset(4, 1, DBROWN), a.pset(3, 0, TAN), a.rectf(-3, 1, 3, 2, NIGHT), a.pset(1, -1, YELLOW)
    # top bar icons
    a = s['IRON'] = Art(9, 11)
    a.rectf(0, 5, 9, 4, GREYB), a.rectf(2, 2, 5, 3, STEEL), a.hline(2, 6, 2, LGREY), a.pset(1, 5, LGREY), a.hline(0, 8, 9, INK)
    a = s['WOOD'] = Art(9, 11)
    a.rectf(0, 3, 9, 5, BROWN), a.hline(0, 8, 3, TAN), a.hline(0, 8, 7, DBROWN), a.rectf(7, 3, 2, 5, TAN), a.pset(8, 5, DBROWN)
    a = s['GEM'] = Art(9, 11)
    a.trif(4, 1, 0, 5, 8, 5, PINK), a.trif(0, 5, 8, 5, 4, 10, RED), a.pset(3, 3, WHITE)
    return s


# ---- ground textures, 8x8, four of each material, then the seven gates ----
class Rng:
    def __init__(self, seed):
        self.s = seed

    def __call__(self):
        s = self.s
        s ^= s << 13 & 0xFFFFFFFF
        s ^= s >> 17
        s ^= s << 5 & 0xFFFFFFFF
        self.s = s
        return (s >> 8) / 16777216


def textures():
    rnd = Rng(0x2468ACE)

    def speck(t, c, n):
        for _ in range(n):
            t[int(rnd() * 64) & 63] = c

    def blob(t, r, c, hi, at=None):
        if at:
            cx, cy = at
        else:
            cy = f32(1.5 + f32(rnd() * 5))
            cx = f32(1.5 + f32(rnd() * 5))
        for y in range(8):
            for x in range(8):
                dx, dy = x + .5 - cx, y + .5 - cy
                if dx * dx + dy * dy <= r * r:
                    t[y * 8 + x] = hi if dx < -r * .3 and dy < -r * .3 else c

    def crack(t, c, odds):
        y = int(rnd() * 8)
        for x in range(8):
            t[y * 8 + x] = c
            if rnd() < odds:
                y = y + (1 if rnd() < .5 else 7) & 7

    fill = lambda c: bytearray([c]) * 64
    tex = [[bytes(64)] * 4 for _ in range(13)]
    for v in range(4):
        t = fill(DIRT)
        speck(t, DBROWN, 12), speck(t, BROWN, 6)
        tex[1][v] = t
        t = fill(SAND)
        speck(t, TAN, 10), speck(t, PYELLOW, 4), speck(t, DESERT, 3)
        tex[2][v] = t
        t = fill(TAN)
        for i in range(9):
            p = int(rnd() * 63)
            t[p] = c = (LGREY, RGREY, GREYB)[i % 3]
            if p & 7 < 7:
                t[p + 1] = c
        speck(t, DBROWN, 4)
        tex[3][v] = t
        t, r0 = fill(DESERT), int(rnd() * 8)
        for x in range(8):
            t[(r0 + (x > 4) & 7) * 8 + x] = ORANGE
        speck(t, BROWN, 5), speck(t, TAN, 4)
        tex[4][v] = t
        t = fill(RDARK)
        for i in range(3):
            blob(t, 1.7, RGREY if i else GREYB, LGREY)
        tex[5][v] = t
        t = fill(BROWN)
        crack(t, DBROWN, .3), speck(t, TAN, 5), speck(t, DESERT, 3)
        tex[6][v] = t
        t = fill(DGREEN)
        speck(t, GREEN, 14), speck(t, DESERT, 4), speck(t, LGREEN, 2)
        tex[7][v] = tex[8][v] = tex[10][v] = t   # terrace, under boulders and trees
        t = fill(SLATE)
        crack(t, STEEL, .4), speck(t, NIGHT, 5), speck(t, GREYB, 3)
        tex[9][v] = t
        tex[11][v] = fill(GREYB)
    gates = []
    t = fill(STEEL)
    for i in range(3):
        blob(t, 2., GREYB, LGREY)
    gates.append(t)
    t = fill(DBROWN)
    for y in (1, 4, 7):
        for x in range(8):
            t[y * 8 + x] = BROWN
            t[(y + 1 & 7) * 8 + x] = TAN
    gates.append(t)
    t = fill(LGREY)
    for x, y in [(x, 7) for x in range(8)] + [(3, 0), (3, 1), (3, 2), (6, 4), (6, 5), (6, 6)] + [(x, 3) for x in (0, 1, 2, 4, 5, 7)]:
        t[y * 8 + x] = RGREY
    gates.append(t)
    t = fill(RGREY)
    speck(t, PINK, 8), speck(t, WHITE, 4), speck(t, RDARK, 6)
    gates.append(t)
    t = fill(SLATE)
    blob(t, 3.4, GREYB, LGREY, (3.5, 3.5))
    gates.append(t)
    t = fill(DRED)
    speck(t, ORANGE, 8), speck(t, BROWN, 8), speck(t, INK, 3)
    gates.append(t)
    t = fill(TAN)
    for x in range(8):
        t[3 * 8 + x] = t[7 * 8 + x] = DBROWN
    t[9] = t[45] = STEEL
    gates.append(t)
    return b''.join(bytes(t) for m in tex for t in m), b''.join(map(bytes, gates))


def main():
    out, lines = bytearray(), []

    def put(name, data, ctype='char', align=1):
        out.extend(b'\0' * (-len(out) % align))
        lines.append(f'#define {name} ((const {ctype} *)(D {len(out) - 2048:+d}))')
        out.extend(data)

    for name, (ctype, code, values) in TABLES.items():
        put(name, struct.pack(f'<{len(values)}{code}', *values), ctype, 4)
    for name, items in LISTS.items():
        if name != 'STORY':
            put(name, b''.join(i.encode() + b'\0' for i in items))
    for name, s in STRINGS.items():
        put('S_' + name, s.encode() + b'\0')
    put('STORY', b''.join(i.encode() + b'\0' for i in LISTS['STORY']))
    put('COST', struct.pack(f'<{4 * NCOST}I', *costs()), 'Cost', 4)
    put('PATH', bytes(PATH), 'u8')
    put('MED', font(), 'u8')
    for name, a in sprites().items():   # width, height, x and y of the origin, pixels (255 is clear)
        put('SPR_' + name, bytes((a.w, a.h, a.ox, a.oy)) + bytes(a.px), 'u8')
    tex, gates = textures()
    put('TEX', tex, 'u8', 4)
    put('GTEX', gates, 'u8', 4)
    put('TITLE', title(), 'u32', 64)
    (HERE/'data.bin').write_bytes(out)
    (HERE/'gwdata.h').write_text(
        '/* Written by gendata.py: where things are in data.bin. D points 2,048 bytes in. */\n'
        f'#define G_DATA_SIZE {len(out)}\n#define NCOST {NCOST}\n' + '\n'.join(lines) + '\n', encoding='utf-8', newline='\n')
    print(f'data.bin {len(out)} bytes')


if __name__ == '__main__':
    main()
