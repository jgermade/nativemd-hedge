#!/usr/bin/env python3
"""menu_states.py - starts and pad scripts for Sonic 2's menus, continue screen and two-player
results, from any state teleport.py made (A7 and SR for a run entered at MainGameLoop).

Usage: menu_states.py IN.nmds OUTDIR
Writes OUTDIR/NAME.nmds, OUTDIR/PAD.txt and OUTDIR/runs.txt: a line for each hybrid compare,
NAME FRAMES STATE PAD.
"""
import sys

RAM = 76                                                    # in an NMDS file
UP, DOWN, LEFT, RIGHT, B, C, A, START = 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80

src, out = sys.argv[1:]
base = open(src, 'rb').read()
if base[:4] != b'NMDS':
    sys.exit(f'{src}: not a plain state file')
runs = []


def words(*v):
    return b''.join(x.to_bytes(2, 'big') for x in v)


def state(name, mode, at={}):
    d = bytearray(base)
    d[RAM + 0xF600] = mode                                  # Game_Mode
    for a, v in at.items():
        d[RAM + a:RAM + a + len(v)] = v
    open(f'{out}/{name}.nmds', 'wb').write(d)


def pad(name, presses, frames):                             # {frame: buttons}, two frames each
    f = ['0'] * frames
    for at, v in presses.items():
        for i in range(at, at + (v >> 8 or 2)):             # or as many as the upper byte says
            f[i] = '%X' % (v & 0xFF)
    open(f'{out}/{name}.txt', 'w').write('\n'.join(f) + '\n')


def sounds(presses, at, seq):
    """The sound test from 0 to each of seq: A + $10, right + 1, left - 1; B plays it."""
    now = 0
    for s in seq:
        while now != s:
            button, step = (A, 16) if s >= now + 16 else (RIGHT, 1) if s > now else (LEFT, -1)
            presses[at] = button
            now += step
            at += 4
        presses[at] = B
        at += 6
    return at


def run(name, frames, start, script):
    runs.append(f'{name} {frames} {start} {script}')


NOT_PLAYED = 0xFFFF
new = words(*[NOT_PLAYED] * 12)                             # Results_Data_2P: three acts, four zones
pad('start', {300: START}, 600)
pad('none', {}, 900)

# The two players' level select: every zone, the special stages; one played already (an error)
pad('sel2p', {100: DOWN, 120: RIGHT, 140: UP, 160: LEFT, 180: DOWN, 200: RIGHT, 220: START}, 700)
pad('seldone', {100: START, 140: RIGHT, 160: LEFT, 180: START, 220: DOWN, 260: START}, 700)
state('sel2p', 0x1C, {0xFF20: new})
state('seldone', 0x1C, {0xFF20: words(0x0100, 0x0001, 0x0100) + new[6:]})
run('sel2p', 500, 'sel2p', 'sel2p')
run('seldone', 600, 'seldone', 'seldone')

# The options: both codes of its sound test (19 65 09 17; 01 01 02 04) and two players; the
# player's choices, one player, a console from overseas; the sound test's way out
p = {100: UP}
end = sounds(p, 110, [0x19, 0x65, 9, 0x17, 1, 1, 2, 4])
p.update({end + 10: DOWN, end + 20: DOWN, end + 30: RIGHT, end + 36: RIGHT, end + 42: LEFT, end + 60: START})
pad('options', p, end + 400)
pad('optmode', {100: DOWN, 120: RIGHT, 130: RIGHT, 140: RIGHT, 150: UP, 160: RIGHT, 164: RIGHT, 168: RIGHT,
                172: RIGHT, 176: LEFT, 180: LEFT, 184: LEFT, 200: START}, 700)
pad('opttest', {100: UP, 110: LEFT, 116: A, 122: RIGHT, 128: LEFT, 150: START}, 600)
state('options', 0x24)
state('optionsus', 0x24, {0xFFF8: b'\x80'})
run('options', end + 200, 'options', 'options')
run('optionsus', 500, 'optionsus', 'optmode')
run('opttest', 500, 'options', 'opttest')

# The level select: both codes of its sound test (01 09 09 02 01 01 02 04; 04 01 02 06: one 04
# is both's), both columns, up and down held, the special stage, its sound test's way out
p = {100: UP}
end = sounds(p, 110, [1, 9, 9, 2, 1, 1, 2, 4, 1, 2, 6])
p.update({end + 10: DOWN, end + 16: DOWN, end + 22: RIGHT, end + 28: LEFT, end + 34: RIGHT, end + 40: UP, end + 60: START})
pad('levsel', p, end + 400)
pad('levhold', {100: 160 << 8 | DOWN, 280: 20 << 8 | UP, 320: START}, 700)
pad('levss', {100: UP, 110: UP, 130: START}, 700)
pad('levtest', {100: UP, 110: LEFT, 116: A, 122: RIGHT, 150: START}, 700)
state('levsel', 0x28, {0xFF82: words(0)})
run('levsel', end + 200, 'levsel', 'levsel')
run('levhold', 600, 'levsel', 'levhold')
run('levss', 500, 'levsel', 'levss')
run('levtest', 500, 'levsel', 'levtest')

# The continue screen: chosen by both players, by each, with 1, 3 and 32 continues; not chosen
state('cont', 0x14, {0xFE18: b'\x03', 0xFF70: words(0)})
state('contsonic', 0x14, {0xFE18: b'\x20', 0xFF70: words(1)})
state('conttails', 0x14, {0xFE18: b'\x01', 0xFF70: words(2)})
for n in ('cont', 'contsonic', 'conttails'):
    run(n, 700, n, 'start')
run('contno', 900, 'cont', 'none')

# The two players' results: after an act (0), a zone (1), the game (2), a special stage (3),
# all of them (4)
play = {0xFE20: words(57), 0xFED0: words(123), 0xFE22: bytes([0, 1, 22, 33]), 0xFED2: bytes([0, 2, 5, 59]),
        0xFE26: (12340).to_bytes(4, 'big'), 0xFED6: (765430).to_bytes(4, 'big'), 0xFEF0: words(9, 200, 3, 3)}
ONE, TWO, TIED, OVER = 0x0301, 0x0103, 0x0202, 0xFFFE       # who won; over: a game over


def results(name, which, zone, act, data=new, rings=(10, 20, 30, 40, 50, 40), second=0, over=0, music=0):
    state(name, 0x18, {**play, 0xFF10: words(which), 0xFF88: bytes([zone, act]), 0xFF20: data, 0xFF38: words(0),
                       0xFE11: bytes([second]), 0xFF98: words(over), 0xFF90: words(music), 0xFFA0: words(*rings)})
    run(name, 600, name, 'start')


def zones(*w):
    return words(*w) + new[2 * len(w):]


results('ract1', 0, 0, 0)
results('racttie', 0, 1, 1, new[:6] + zones(ONE, NOT_PLAYED, NOT_PLAYED)[:18], second=1, music=0x81)
results('ractwon', 0, 0, 1, zones(TWO), second=1)
results('rzone', 1, 0, 2, zones(ONE, TWO, TIED))
results('rzonelast', 1, 2, 2, words(*[ONE, OVER, TWO] * 4))
results('rzoneover', 1, 2, 2, zones(ONE, ONE, OVER), over=1)
results('rgame', 2, 3, 2, words(*[ONE, TWO, OVER] * 4))
results('rss', 3, 0, 2, zones(ONE, TWO))
results('rss1', 3, 3, 0)
results('rss2tie', 3, 3, 1, new[:18] + words(ONE, NOT_PLAYED, NOT_PLAYED))
results('rss2won', 3, 3, 1, new[:18] + words(TWO, NOT_PLAYED, NOT_PLAYED))
results('rss3', 3, 3, 2, new[:18] + words(ONE, TWO, NOT_PLAYED), rings=(5, 5, 5, 5, 5, 5))
results('rssall', 4, 3, 2, new[:18] + words(ONE, TWO, TIED))
results('rssend', 4, 3, 2, words(*[ONE] * 12))
open(out + '/runs.txt', 'w').write('\n'.join(runs) + '\n')
