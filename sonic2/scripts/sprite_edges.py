#!/usr/bin/env python3
"""sprite_edges.py - edge states for Sonic 2's BuildSprites (one-player path) that real
games rarely reach: the 80-sprite limit (exactly 80 and past it), the X = 0 masking guard
in every flip path, and multi-sprite objects (a main sprite and 0-4 children, exact and
approximate Y checks, on and off screen).

Usage: sprite_edges.py BASE.nmds OUTDIR   (BASE: a level state with the player displayed)
"""
import os, random, struct, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'sonic1', 'scripts'))
from edge_states import bytearray, load, save, poke, RAM_OFF   # noqa: E402

LISTS, PLAYER = 0xAC00, 0xB000
CAM_X, CAM_Y = 0xEE00, 0xEE04

def rd(st, a, n): return int.from_bytes(st[RAM_OFF + a:RAM_OFF + a + n], 'big')
def wb(st, a, v): poke(st, a, bytes([v & 0xFF]))
def ww(st, a, v): poke(st, a, struct.pack('>H', v & 0xFFFF))

def only_player(st, layer=3, copies=1):
    """Empty display lists but one: the player, `copies` times."""
    for l in range(8):
        ww(st, LISTS + l * 0x80, 0)
    ww(st, LISTS + layer * 0x80, 2 * copies)
    for i in range(copies):
        ww(st, LISTS + layer * 0x80 + 2 + 2 * i, PLAYER)

def main(base, out):
    os.makedirs(out, exist_ok=True)
    rng = random.Random(0x5B5)
    st0 = load(base)
    n = 0
    def emit(st, tag):
        nonlocal n
        save('%s/BuildSprites-%s%04d.nmds' % (out, tag, n), st)
        n += 1
    cx, cy = rd(st0, CAM_X, 2), rd(st0, CAM_Y, 2)
    # The sprite limit: the player drawn 20-63 times (its frame's pieces each time).
    for copies in range(20, 64, 3):
        st = bytearray(st0)
        only_player(st, copies=copies)
        emit(st, 'limit')
    # X = 0 guard: a screen-space player (render bits 2, 3 clear) at every X, each flip.
    for flip in (1, 2, 3):
        for x in range(0x200):
            st = bytearray(st0)
            only_player(st)
            wb(st, PLAYER + 1, flip)
            ww(st, PLAYER + 8, x)
            ww(st, PLAYER + 0xA, 0x80 + rng.randrange(0xE0))
            emit(st, 'xzero')
    # Multi-sprite objects: the player turned into one (bit 6), main frame 0 or its own,
    # 0-4 children around the camera, explicit height or not, on or off screen.
    frame = rd(st0, PLAYER + 0x1A, 1)
    for k in range(400):
        st = bytearray(st0)
        only_player(st)
        render = 0x40 | 0x04 | rng.choice((0, 0x10)) | rng.randrange(4)
        wb(st, PLAYER + 1, render)
        wb(st, PLAYER + 0x0B, rng.choice((0, frame, rng.randrange(1, 0x20))))
        wb(st, PLAYER + 0x0E, rng.randrange(0x40))                   # mainspr_width
        wb(st, PLAYER + 0x14, rng.randrange(0x40))                   # mainspr_height
        ww(st, PLAYER + 8, cx + rng.randrange(-0x60, 0x1A0))
        ww(st, PLAYER + 0xC, cy + rng.randrange(-0x60, 0x140))
        kids = rng.randrange(5)
        wb(st, PLAYER + 0x0F, kids)
        for c in range(kids):
            a = PLAYER + 0x10 + 6 * c
            ww(st, a, cx + rng.randrange(-0x40, 0x180))
            ww(st, a + 2, cy + rng.randrange(-0x40, 0x120))
            wb(st, a + 5, rng.randrange(0x20))
        emit(st, 'multi')
    # Multi-sprite objects past the limit (ChkDrawSprite's early return).
    for copies in (40, 50, 63):
        st = bytearray(st0)
        only_player(st, copies=copies)
        wb(st, PLAYER + 1, 0x44)
        wb(st, PLAYER + 0x0B, frame or 1)
        wb(st, PLAYER + 0x0E, 0x20)
        ww(st, PLAYER + 8, cx + 0xA0)
        ww(st, PLAYER + 0xC, cy + 0x70)
        wb(st, PLAYER + 0x0F, 2)
        for c in range(2):
            ww(st, PLAYER + 0x10 + 6 * c, cx + 0x90 + 0x10 * c)
            ww(st, PLAYER + 0x12 + 6 * c, cy + 0x70)
            wb(st, PLAYER + 0x15 + 6 * c, frame or 1)
        emit(st, 'mlimit')
    print('BuildSprites: %d edge state(s)' % n)

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
