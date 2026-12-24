"""Write data.bin: Springstep's font, songs and help text, kept outside the
app's code slot. Run from anywhere: python -I springstep/gendata.py

Layout: 65 little-endian 16-bit glyphs (3 x 5 bits, top left is bit 14), six
song strings and 24 help lines, each ended by a zero byte. b6_data() and
G_DATA_SIZE at the end of sp.c must match the sizes printed here.
"""
import struct
from pathlib import Path

GLYPHS = """
000000000000000 010010010000010 101101000000000 101111101111101 011110010011110 101001010100101
010101010101011 010010000000000 001010010010001 100010010010100 000101010101000 000010111010000
000000000010100 000000111000000 000000000000010 001001010100100 111101101101111 010110010010111
111001111100111 111001011001111 101101111001001 111100111001111 111100111101111 111001010010010
111101111101111 111101111001111 000010000010000 000010000010100 001010100010001 000111000111000
100010001010100 111001011000010 010101111100011 010101111101101 110101110101110 011100100100011
110101101101110 111100110100111 111100110100100 011100101101011 101101111101101 111010010010111
001001001101010 101101110101101 100100100100111 101111111101101 110101101101101 010101101101010
110101110100100 010101101110011 110101110101101 011100010001110 111010010010010 101101101101111
101101101101010 101101111111101 101101010101101 101101010010010 111001010100111 110100100100110
100100010001001 011001001001011 010111101000000 000000000000111 000111111010000
""".split()

# Pattern letters are explained above SONGS in sp.c. Spaces are dropped.
SONGS = {
    'ATTIC LULLABY': '''
        . . . . s . . s . . s . s . . d . . s . s . . b . . b . s . . d . . u . s . . n . . g . . s . g
        . . o d . . s . . b . s . . u . . u . . n . n . . p . . s . . d . s . . g . . o p . . t . . s .
        s . . u . d . n . . g . s . . b . b . . O p . . s . s . d . . t . . . .
    ''',
    'CLOCKWORK TICK': '''
        . . . . s . d . . b . e . . u . s . n . . r . . s . s . . r . . d . . P . s . . n . n . n . . t
        . . o r . . v . . g . s . . p . . e . . r . s . . u . u . . d . . n . n . . t . s . . o P . . s
        . n . . g . r . . v . . d . s . . t . . O r . . s . . . .
    ''',
    'PAPER GARDEN': '''
        . . . . s . s . . d . . b . . k . . . h . . l . . h . . . l . . h . l . . o y . . . s . S . . h
        . K . . . s . d . . r . . g . . k . . h . l . h . l . . z . . y . y . . O H . . L . . K . . . t
        . . p . . s . d . . k . . h . L . H . l . . y . . s . S . . o h . . K . . . s . . . .
    ''',
    'GUTTER RAG': '''
        . . . . s . d . . f . . . s . . S . . s . . S . . . g . . G . . F . . s . r . . b . . f . . s .
        . S . . o s . . S . g . . S . s . . F . . d . . t . . k . . h . l . y . . K . . f . . s . S . s
        . S . . O g . . G . . F . . d . . r . . o t . . . .
    ''',
    'MOON WALTZ': '''
        . . . . d . s . e . . r . . v . . u . s . n . . k . . z . y . . h . L . . K . . f . . s . S . g
        . G . . F . . o r . . t . . P . e . . n . n . n . . k . . l . h . y . y . . O L . . H . . K . .
        t . . r . . v . . f . . s . . S . . s . S . . G . . o F . . d . . p . . t . . . .
    ''',
    'MIDNIGHT CHIME': '''
        . . . . t . e . . v . . r . . d . s . . P . t . . n . n . n . . k . . z . y . . H . L . z . . K
        . . f . . s . S . s . S . . o g . G . . F . . r . . v . . e . . t . . k . . y . y . . o L . H .
        . K . . u . t . . n . . r . . f . . S . s . . G . g . . O s . S . . F . . p . . t . . d . . . .
    ''',
}

# Three pages of eight lines.
HELP = [
    'TOCK IS A WIND-UP MOUSE WHO',
    'LIVES IN AN OLD MUSIC BOX.',
    'HE RUNS BY HIMSELF TO THE BEAT.',
    '',
    'YOU ONLY JUMP:',
    'CENTRE OR PLAY = JUMP',
    'HOLD IT TO KEEP JUMPING',
    '<< = PAUSE',
    'SPRING: RUN OVER IT, BIG JUMP',
    'RING: PRESS AGAIN IN THE AIR',
    'PINK GATE: KITE. HOLD TO RISE,',
    '  LET GO TO SINK',
    'BLUE GATE: FLIP. PRESS TO SWAP',
    '  FLOOR AND CEILING',
    'ORANGE GATE: BACK TO RUNNING',
    'SPIKES AND WALLS: TRY AGAIN',
    'EACH SONG HIDES 3 COGS.',
    'COGS AND CLEARED SONGS OPEN',
    'NEW LOOKS FOR TOCK.',
    '',
    'PRACTICE (>> ON A SONG) DROPS A',
    'FLAG EVERY 2 SECONDS AND STARTS',
    'YOU THERE AFTER A CRASH.',
    'CLEAR A SONG TO OPEN THE NEXT.',
]

font = b''.join(struct.pack('<H', int(g, 2)) for g in GLYPHS)
songs = b''.join(''.join(s.split()).encode() + b'\0' for s in SONGS.values())
text = b''.join(line.encode() + b'\0' for line in HELP)
assert len(GLYPHS) == 65 and len(SONGS) == 6 and len(HELP) == 24
data = font + songs + text
data += bytes(-len(data) % 64)  # the desktop test wants a multiple of 64
Path(__file__).with_name('data.bin').write_bytes(data)
print(f'font {len(font)}, songs {len(songs)}, help {len(text)}, G_DATA_SIZE {len(data)}')
