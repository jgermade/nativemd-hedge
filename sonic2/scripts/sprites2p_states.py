#!/usr/bin/env python3
"""States for BuildSprites_2P's suite, from captured ones.

Usage: sprites2p_states.py OUTDIR STATE.nmds...

The routine waits in the middle for the H-INT (Hint_flag, F644), which a suite cannot give: every
state gets the flag clear. From each one:
  hint    as captured
  full    one display list of 63 copies of an object on both screens, and another of 30: both
          tables full
  multi   each multi-sprite object shown, and an ordinary one made so with three child sprites of
          its own frame, on either screen, at heights above, across and below, with its exact
          height (render_flags bit 4) or not, with a main sprite or not
  flip    every object shown, with each flip, by its height or not
"""
import os
import random
import sys

R = 76                                                  # RAM in a state file
P1, P2 = 0xFFEE00, 0xFFEE20


def ram(a): return R + (a & 0xFFFF)


def main():
    out = sys.argv[1]
    rnd = random.Random(2)
    count = {}

    def write(kind, d):
        n = count[kind] = count.get(kind, -1) + 1
        with open(os.path.join(out, 'BuildSprites_2P-%s.%05d.nmds' % (kind, n)), 'wb') as f:
            f.write(d)

    for path in sys.argv[2:]:
        d = bytearray(open(path, 'rb').read())
        if d[:4] != b'NMDS':
            continue

        def rd(a): return int.from_bytes(d[ram(a):ram(a) + 2], 'big')

        def wr(m, a, v): m[ram(a):ram(a) + 2] = (v & 0xFFFF).to_bytes(2, 'big')
        wr(d, 0xFFF644, 0)
        write('hint', d)
        shown = []
        for lst in range(8):
            base = 0xFFAC00 + 0x80 * lst
            for k in range(min(rd(base) // 2, 63)):
                o = 0xFF0000 | rd(base + 2 + 2 * k)
                if d[ram(o)] and o not in shown:
                    shown.append(o)
        plain = [o for o in shown if not d[ram(o) + 1] & 0x60 and d[ram(o) + 1] & 0x0C]
        if not plain:
            continue

        def place(m, o, dy):                            # on both players' screens, or one
            cam = rnd.choice((P1, P2))
            wr(m, o + 8, rd(cam) + rnd.randrange(-0x30, 0x170))
            wr(m, o + 0xC, rd(cam + 4) + dy)

        m = bytearray(d)                                # 93 sprites at least
        o = rnd.choice(plain)
        for cam in (P1, P2):
            wr(m, cam, 0x400)
            wr(m, cam + 4, 0x300)
        slot = 0xFFB400                                 # (dynamic objects, reserved or not)
        obj = bytes(d[ram(o):ram(o) + 0x40])
        for lst, n in ((3, 63), (4, 30)):
            wr(m, 0xFFAC00 + 0x80 * lst, 2 * n)
            for k in range(n):
                m[ram(slot):ram(slot) + 0x40] = obj
                wr(m, slot + 8, 0x410 + 4 * k)
                wr(m, slot + 0xC, 0x340 + k)
                wr(m, 0xFFAC02 + 0x80 * lst + 2 * k, slot)
                slot += 0x40
                if slot >= 0xFFD000:
                    slot = 0xFFB400
        write('full', m)

        multi = [o for o in shown if d[ram(o) + 1] & 0x40]
        for dy in (-300, -100, -60, -20, 0, 100, 215, 230, 260, 400):
            for o in multi[:1] + [rnd.choice(plain)]:
                m = bytearray(d)
                p = ram(o)
                if o not in multi:
                    frame = m[p + 0x1A]
                    m[p + 0x0F] = 3
                    for k in range(3):
                        cam = rnd.choice((P1, P2))
                        wr(m, o + 0x10 + 6 * k, rd(cam) + rnd.randrange(0x140))
                        wr(m, o + 0x12 + 6 * k, rd(cam + 4) + rnd.randrange(0xE0))
                        m[p + 0x15 + 6 * k] = frame
                    m[p + 0x0B] = frame * rnd.randrange(2)
                    m[p + 0x0E] = 0x20
                    m[p + 0x14] = 0x10                  # (also child 1's y: the original's layout)
                m[p + 1] = 0x44 | rnd.choice((0, 0x10)) | rnd.randrange(4)
                x = rd(rnd.choice((P1, P2))) + rnd.randrange(-0x30, 0x170)
                wr(m, o + 8, x)
                wr(m, o + 0xC, rd(rnd.choice((P1, P2)) + 4) + dy)
                write('multi', m)
        for _ in range(8):
            m = bytearray(d)
            for o in plain:
                m[ram(o) + 1] = (d[ram(o) + 1] & 0xFC) & ~0x10 | rnd.randrange(4) | rnd.choice((0, 0x10))
                place(m, o, rnd.choice((-300, -40, -10, 0, 60, 120, 215, 235, 300)))
            m[ram(0xFFF711)] = rnd.randrange(2)
            m[ram(0xFFF623)] = rnd.randrange(2)
            write('flip', m)
    print('BuildSprites_2P: ' + ', '.join('%s %d' % (k, v + 1) for k, v in sorted(count.items())))


main()
