"""Write world.bin for scroll-world: 1024 columns of 16 x 128 RGB565 pixels, column after column."""
from array import array
from math import pi, sin
from pathlib import Path
import sys

COLUMNS, WIDE, HIGH = 1024, 16, 128
SPAN = COLUMNS*WIDE


def rgb(r, g, b):
    return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3


SKY = [rgb(120 + y//2, 190 + y//3, 235) for y in range(HIGH)]
FAR, NEAR, GRASS, SOIL, TRUNK, LEAF = rgb(120, 150, 175), rgb(80, 125, 120), rgb(95, 165, 70), rgb(110, 80, 55), rgb(90, 60, 40), rgb(45, 115, 60)


def line(x):
    """One pixel column. Whole waves over the span, so the end meets the start."""
    t = 2*pi*x/SPAN
    far = int(50 + 14*sin(23*t) + 7*sin(61*t))
    near = int(72 + 10*sin(47*t) + 5*sin(118*t))
    ground = int(98 + 5*sin(80*t))
    out = SKY[:]
    out[far:] = [FAR]*(HIGH - far)
    out[near:] = [NEAR]*(HIGH - near)
    out[ground:] = [GRASS]*(HIGH - ground)
    out[ground+6:] = [SOIL]*(HIGH - ground - 6)
    tree = x*7 // 512                     # a tree in most stretches of 73 pixels
    middle = x - (tree*512//7 + 20 + tree*37 % 30)
    if tree*tree % 5 and abs(middle) < 11:
        base = ground - 14 - tree*13 % 12
        if abs(middle) < 2:
            out[base:ground] = [TRUNK]*(ground - base)
        half = int((121 - middle*middle)**.5)
        out[base-half:base+half//2] = [LEAF]*(half + half//2)
    return out


if __name__ == '__main__':
    world = array('H')
    for column in range(COLUMNS):
        lines = [line(column*WIDE + x) for x in range(WIDE)]
        world.extend(value for row in zip(*lines) for value in row)
    if sys.byteorder == 'big':
        world.byteswap()
    path = Path(__file__).with_name('world.bin')
    path.write_bytes(world.tobytes())
    print(path, path.stat().st_size, 'bytes')
