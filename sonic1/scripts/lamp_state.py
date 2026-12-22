#!/usr/bin/env python3
"""lamp_state.py - a level-start state that starts at X, Y: the last-lamppost variables
(v_lastlamp, v_lamp_*) set as a lamppost would leave them, so a run entering the state at
MainGameLoop loads the level there (Lamp_LoadInfo: Sonic, the camera, the planes drawn
around it, the objects of that part). For looking at a place (screenshots of mods), not
for verification. BASE must be a state entered at MainGameLoop at a level's start (e.g.
check.sh's ghz3-start.nmds; its zone and act are kept).

Usage: lamp_state.py BASE.nmds OUT.nmds X Y [LIMITBTM]
  X, Y: hex level coordinates of Sonic; LIMITBTM: hex bottom limit (default 720).
"""
import struct, sys

RAM_OFF = 76

st = bytearray(open(sys.argv[1], 'rb').read())


def w(addr, v):
    a = RAM_OFF + (addr & 0xFFFF)
    st[a:a + 2] = struct.pack('>H', v & 0xFFFF)


def b(addr, v):
    st[RAM_OFF + (addr & 0xFFFF)] = v & 0xFF


x, y = int(sys.argv[3], 16), int(sys.argv[4], 16)
limit = int(sys.argv[5], 16) if len(sys.argv) > 5 else 0x720
scrx, scry = max(x - 160, 0), max(y - 96, 0)
st[8 + 15 * 4:8 + 16 * 4] = struct.pack('>I', 0xFFFE00)   # a7: the initial SSP
b(0xF600, 0x0C)                                 # v_gamemode: the level
b(0xFE30, 1)                                    # v_lastlamp
w(0xFE32, x); w(0xFE34, y)                      # v_lamp_xpos, v_lamp_ypos
w(0xFE36, 0); st[RAM_OFF + 0xFE38:RAM_OFF + 0xFE3C] = bytes(4)   # rings, time
b(0xFE3C, 0)                                    # v_lamp_dle
w(0xFE3E, limit)                                # v_lamp_limitbtm
w(0xFE40, scrx); w(0xFE42, scry)                # v_lamp_scrx / scry
for a in (0xFE44, 0xFE48, 0xFE4C):              # the backgrounds: half the camera's X
    w(a, scrx // 2)
for a in (0xFE46, 0xFE4A, 0xFE4E):
    w(a, scry // 4)
w(0xFE50, 0x0B00); b(0xFE52, 0); b(0xFE53, 0)   # water (LZ): its usual default height
b(0xFE54, 3)                                    # v_lamp_lives
open(sys.argv[2], 'wb').write(st)
