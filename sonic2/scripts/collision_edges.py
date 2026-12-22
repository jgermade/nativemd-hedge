#!/usr/bin/env python3
"""collision_edges.py - random level geometry around the probed point for Sonic 2's level
collision (Find_Tile, FindFloor, FindFloor2, Ring_FindFloor, FindWall, FindWall2).

Each state rewrites the layout bytes of the 3x3 128x128 chunks around the point (chunk 0 or
any other), those chunks' blocks (id $000-$3FF, X / Y flips $400 / $800, the four solidity
bits $1000-$8000), the collision index bytes of the blocks (primary or secondary index,
Collision_addr), and the probe's inputs: position, d5 = the solidity bit ($C-$F), d6 = the
flip mask, a3 = +/-$10, a4 = an angle buffer; every other register random. For the terrain
probes (probes.c) the object instead: a0 (and a1) at the point, radii, speeds, solidity
bits ($C / $E top, $D / $F sides: primary or secondary index), the angle in d0, d2 / d3
near the point for the probes that take them.

Usage: collision_edges.py ROUTINE BASE.nmds OUTDIR COUNT SEED
"""
import os, random, struct, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'sonic1', 'scripts'))
from edge_states import bytearray, load, save, poke, set_reg   # noqa: E402

CHUNKS, LAYOUT = 0x0000, 0x8000          # Chunk_Table (chunk * $80), Level_Layout ($100 a row)
PRIMARY, SECONDARY = 0xD600, 0xD900      # the collision indexes, $300 bytes each
COLL_ADDR = 0xF796
ANGLES = (0xFFFFF768, 0xFFFFF76A)        # Primary_Angle, Secondary_Angle
COLL = ('Find_Tile', 'FindFloor', 'FindFloor2', 'Ring_FindFloor', 'FindWall', 'FindWall2')
PLAYER, OTHER = 0xB000, 0xB040

def obj(st, rng, a, x, y):
    ww = lambda o, v: poke(st, a + o, struct.pack('>H', v & 0xFFFF))
    ww(0x08, x); ww(0x0A, rng.getrandbits(16))          # x_pos (and subpixel)
    ww(0x0C, y); ww(0x0E, rng.getrandbits(16))          # y_pos
    v = lambda: rng.choice((0, 0x100, 0xFF00, 0x800, 0xF800, 0x1000, 0xF000, rng.getrandbits(16)))
    ww(0x10, v()); ww(0x12, v())                        # x_vel, y_vel
    poke(st, a + 0x16, bytes([rng.choice((0x13, 0x0F, 0x0E, 0x08, 0x10, rng.getrandbits(8)))]))  # y_radius
    poke(st, a + 0x17, bytes([rng.choice((0x09, 0x07, 0x0A, 0x08, rng.getrandbits(8)))]))        # x_radius
    poke(st, a + 0x3E, bytes([rng.choice((0xC, 0xE, 0xC, 0xE, rng.getrandbits(8)))]))            # top_solid_bit
    poke(st, a + 0x3F, bytes([rng.choice((0xD, 0xF, 0xD, 0xF, rng.getrandbits(8)))]))            # lrb_solid_bit
    poke(st, a + 0x22, bytes([rng.getrandbits(8) & rng.choice((0xF7, 0xFF))]))                  # status (on object or not)
    poke(st, a + 0x26, bytes([rng.choice((0, 0x1F, 0x20, 0x21, 0x40, 0x5F, 0x60, 0x80, 0xA0, 0xC0, 0xDF,
                                          0xE0, 0xE1, rng.getrandbits(8)))]))                    # angle
    poke(st, a + 0x38, bytes([rng.choice((0, 0, 0, 1))]))                                       # stick_to_convex
    ww(0x14, rng.choice((0, 1, 4, 8, 0x10, 0xFFFF, 0xFFF8, 0xFFF0, 0x400, 0xFC00, 0x800, 0xF800,
                         rng.getrandbits(16))))                                                  # inertia
    poke(st, a + 0x2B, bytes([rng.choice((0, 0, 0x80, rng.getrandbits(8)))]))                    # status_secondary
    ww(0x2E, rng.choice((0, 0, 0, 1)))                                                          # move_lock
    poke(st, a + 0x39, bytes([rng.choice((0, 0, 1))]))                                          # pinball_mode

def stand(st, rng, x):
    """Sonic_Move: standing still (balancing on an object or an edge), looking up, ducking."""
    ww = lambda a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    pb = lambda a, v: poke(st, a, bytes([v & 0xFF]))
    if rng.random() < 0.7:
        ww(PLAYER + 0x14, 0)                                    # inertia
        pb(PLAYER + 0x26, rng.choice((0, 0, 0x1F, 0xE0, 0xE1, 0x20)))   # angle
        ww(PLAYER + 0x2E, rng.choice((0, 0, 0, 1)))             # move_lock
        pb(PLAYER + 0x2B, rng.choice((0, 0, 0, 0x80)))          # status_secondary
    st_ = rng.getrandbits(8) & 0xF7
    if rng.random() < 0.5:                                      # on the object at $B040
        st_ |= 8
        pb(PLAYER + 0x3D, 1)                                    # interact
        w = rng.choice((0x10, 0x20, 0x08, 0x40, rng.getrandbits(8)))
        pb(OTHER + 0x19, w)                                     # width_pixels
        pb(OTHER + 0x22, rng.getrandbits(8) & rng.choice((0x7F, 0x7F, 0xFF)))
        ww(OTHER + 0x08, x - w + rng.choice((rng.randrange(-8, 10), rng.randrange(2 * w - 10, 2 * w + 10))))
    pb(PLAYER + 0x22, st_)
    pb(PLAYER + 0x36, rng.choice((3, 3, 0, rng.getrandbits(8))))  # next_tilt
    pb(PLAYER + 0x37, rng.choice((3, 3, 0, rng.getrandbits(8))))  # tilt
    pb(0xF602, rng.choice((0, 0, 1, 2, 3, 4, 8, rng.getrandbits(8))))   # Ctrl_1_Held_Logical
    ww(0xF66C, rng.choice((0, 0x76, 0x77, 0x78, 0x79, rng.getrandbits(16))))   # Sonic_Look_delay_counter
    ww(0xEED8, rng.choice((8, 0xA, 0x5E, 0x60, 0x62, 0xC6, 0xC8, rng.getrandbits(16))))   # Camera_Y_pos_bias
    pb(0xFE19, rng.choice((0, 0, 1)))                           # Super_Sonic_flag

def block_word(rng):
    r = rng.random()
    bid = 0 if r < 0.1 else rng.randrange(1, 0x300) if r < 0.9 else rng.randrange(0x300, 0x400)
    return bid | rng.choice((0, 0x400, 0x800, 0xC00)) | rng.getrandbits(4) << 12

def main(routine, base, out, count, seed):
    rng = random.Random(seed)
    st0 = load(base)
    os.makedirs(out, exist_ok=True)
    for n in range(count):
        st = bytearray(st0)
        x, y = rng.randrange(0x80, 0x3F80), rng.randrange(0x80, 0x780)
        index = rng.choice((PRIMARY, SECONDARY))
        poke(st, COLL_ADDR, struct.pack('>I', 0xFFFF0000 | index))
        # Index bytes: real ones mostly, some rewritten (0 = no height map).
        for _ in range(rng.randrange(0, 64)):
            poke(st, index + rng.randrange(0x300), bytes([rng.choice((0, rng.getrandbits(8)))]))
        cx, cy = x >> 7, y >> 7
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                chunk = 0 if rng.random() < 0.1 else rng.randrange(1, 0x100)
                poke(st, LAYOUT + ((cy + dy) & 0xF) * 0x100 + ((cx + dx) & 0x7F), bytes([chunk]))
                if rng.random() < 0.8:
                    poke(st, CHUNKS + chunk * 0x80,
                         b''.join(struct.pack('>H', block_word(rng)) for _ in range(0x40)))
        for r in ('d0', 'd1', 'd4', 'a1', 'a2', 'd5', 'd6', 'a3', 'a4'):
            set_reg(st, r, rng.getrandbits(32))
        set_reg(st, 'd2', rng.getrandbits(16) << 16 | y)
        set_reg(st, 'd3', rng.getrandbits(16) << 16 | x)
        if routine in COLL:
            set_reg(st, 'd5', rng.choice((0xC, 0xD, 0xE, 0xF, rng.getrandbits(32))))
            set_reg(st, 'd6', rng.getrandbits(16) << 16 | rng.choice((0, 0x400, 0x800, 0xC00, rng.getrandbits(16))))
            set_reg(st, 'a3', rng.choice((0x10, 0xFFFFFFF0)))
            set_reg(st, 'a4', rng.choice(ANGLES))
        else:
            obj(st, rng, PLAYER, x, y)
            obj(st, rng, OTHER, x + rng.randrange(-0x20, 0x21), y + rng.randrange(-0x20, 0x21))
            set_reg(st, 'a0', 0xFFFF0000 | PLAYER)
            set_reg(st, 'a1', 0xFFFF0000 | OTHER)
            set_reg(st, 'd0', rng.getrandbits(24) << 8 | rng.choice((0, 0x20, 0x40, 0x80, 0xC0, 0xE0, 0x1F, 0x21,
                                                                     0x60, 0xA0, 0xDF, 0xE1, rng.getrandbits(8))))
            if routine.startswith('ObjCheck') and 'Wall' in routine:     # d3 = the x offset
                set_reg(st, 'd3', rng.getrandbits(16) << 16 | rng.randrange(-0x20, 0x21) & 0xFFFF)
            elif routine.endswith('_Part2') or routine in ('CheckRightWallDist', 'CheckLeftWallDist'):
                set_reg(st, 'd2', rng.getrandbits(16) << 16 | (y + rng.randrange(-0x18, 0x19)) & 0xFFFF)
                set_reg(st, 'd3', rng.getrandbits(16) << 16 | (x + rng.randrange(-0x18, 0x19)) & 0xFFFF)
        if routine in ('Sonic_Move', 'Tails_Move'):
            stand(st, rng, x)
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
    print('%s: %d edge state(s)' % (routine, count))

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5]))
