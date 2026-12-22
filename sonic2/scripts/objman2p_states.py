#!/usr/bin/env python3
"""States for ObjectsManager_2P_Main's suite: both players anywhere in a level.

Usage: objman2p_states.py ROM OUTDIR STATE.nmds COUNT [SEED]

From a two-player state, COUNT places in the levels of the two-player game (Emerald Hill,
Mystic Cave, Casino Night): the three blocks of each player from his last camera block, the
layout pointers and respawn numbers that go with them, the blocks' slots with some of their
objects (or full of them: no free slot), any respawn bits; then each camera one block to the
left, to the right (now and then two), or where it was.
"""
import os
import random
import sys

R = 76                                                  # RAM in a state file


def main():
    rom = open(sys.argv[1], 'rb').read()
    out, base, count = sys.argv[2], open(sys.argv[3], 'rb').read(), int(sys.argv[4])
    rnd = random.Random(int(sys.argv[5]) if len(sys.argv) > 5 else 1)

    def layout(zone, act):                              # [(address, block, remembered)]
        if zone == 0x0C:
            a = (0x01802A, 0x018492)[act]
        else:
            t = 0x0E6800 + 4 * zone + 2 * act
            a = 0x0E6800 + int.from_bytes(rom[t:t + 2], 'big')
        o = []
        while True:
            o.append((a, rom[a], rom[a + 2] >> 7))
            if rom[a:a + 2] == b'\xff\xff':
                return o
            a += 6

    for n in range(count):
        d = bytearray(base)

        def put(a, v, size):
            d[R + (a & 0xFFFF):R + (a & 0xFFFF) + size] = (v & ((1 << 8 * size) - 1)).to_bytes(size, 'big')
        zone, act = rnd.choice(((0, 0), (0, 1), (0x0B, 0), (0x0B, 1), (0x0C, 0), (0x0C, 1)))
        obj = layout(zone, act)
        end = obj[-2][1]
        put(0xFE10, zone, 1)
        put(0xFE11, act, 1)
        last = rnd.randrange(end)
        lasts = [last, max(0, last + rnd.randrange(-4, 5)) if rnd.randrange(3) else rnd.randrange(end)]
        loaded = set()
        for p, l in enumerate(lasts):
            blocks = [l, l + 1, l + 2]
            loaded.update(blocks)
            right = next(i for i, x in enumerate(obj) if x[1] > l + 2)
            left = next(i for i, x in enumerate(obj) if x[1] >= l)
            put((0xF770, 0xF778)[p], obj[right][0], 4)
            put((0xF774, 0xF77C)[p], obj[left][0], 4)
            for i, i_end in enumerate((right, left)):
                put((0xFC00, 0xF78E)[p] + i, 1 + sum(x[2] for x in obj[:i_end]), 1)
            for i in range(3):
                put((0xF786, 0xF789)[p] + i, blocks[i], 1)
            put((0xF76E, 0xF78C)[p], l, 2)
            to = max(0, l + rnd.choice((-1, -1, -1, 0, 1, 1, 1, 2, -2)))
            put((0xEE00, 0xEE20)[p], to << 8 | rnd.randrange(256), 2)
        slots = sorted(loaded) + [0xFF] * (6 - len(loaded))
        rnd.shuffle(slots)
        for a in range(0xFC02, 0xFD00):
            put(a, rnd.choice((0, 0x01, 0x80, 0x81)), 1)
        full = rnd.randrange(4) == 0
        for i, b in enumerate(slots):
            put(0xF780 + i, b, 1)
            here = [(k, x) for k, x in enumerate(obj) if x[1] == b]
            for s in range(12):
                a = 0xBE00 + 0x300 * i + 0x40 * s
                for w in range(0, 0x40, 2):
                    put(a + w, 0, 2)
                if s < len(here) and rnd.randrange(4):
                    k, x = here[s]
                    put(a, rom[x[0] + 4], 1)
                    put(a + 8, int.from_bytes(rom[x[0]:x[0] + 2], 'big'), 2)
                    if x[2]:
                        put(a + 0x23, 1 + sum(y[2] for y in obj[:k]), 1)
                elif full and rnd.randrange(8):         # (and every slot of the free ones)
                    put(a, 0x25, 1)
        if full:
            for a in range(0xB400, 0xBE00, 0x40):
                put(a, 0x25, 1)
        with open(os.path.join(out, 'ObjectsManager_2P_Main-any.%05d.nmds' % n), 'wb') as f:
            f.write(d)
    print('ObjectsManager_2P_Main: %d places' % count)


main()
