#!/usr/bin/env python3
"""teleport.py - move Sonic (and the camera) in a level state to X, Y and restart the
object loader there, so a run from that state (nmd-oracle --state) meets the objects of
that part of the level. The level object slots and v_objstate are cleared and
v_opl_routine set to 0: ObjPosLoad starts again from the camera, as at a level start.
Sonic's speeds are cleared; the level limits are opened (DynamicLevelEvents sets them
again).

Usage: teleport.py BASE.nmds OUT.nmds X Y [--lock] [ADDR.b=V | ADDR.w=V ...]
  X, Y: hex level coordinates of Sonic. --lock: the limits at the camera instead (a
  locked screen, as in a boss arena: Sonic stays on it). ADDR.b=V / ADDR.w=V: RAM to
  set afterwards (hex), e.g. FFF742.b=4 (v_dle_routine: past the boss spawn).
"""
import struct, sys

RAM_OFF = 76

def poke(st, addr, data):
    a = RAM_OFF + (addr & 0xFFFF)
    st[a:a + len(data)] = data

def w(st, addr, v):
    poke(st, addr, struct.pack('>H', v & 0xFFFF))

st = bytearray(open(sys.argv[1], 'rb').read())
x, y = int(sys.argv[3], 16), int(sys.argv[4], 16)
w(st, 0xD008, x); w(st, 0xD00C, y)
for off in (0x10, 0x12, 0x14):
    w(st, 0xD000 + off, 0)
poke(st, 0xD022, bytes([0x02]))                 # in the air: it lands
poke(st, 0xD024, bytes([0x02]))                 # Sonic_Control
cx, cy = max(0, x - 0xA0), max(0, y - 0x60)
for a in (0xF700, 0xFF10):                     # v_screenposx, its copy
    w(st, a, cx); w(st, a + 2, 0)
for a in (0xF704, 0xFF14):                     # v_screenposy, its copy
    w(st, a, cy); w(st, a + 2, 0)
lock = '--lock' in sys.argv[5:]
for a in (0xF720, 0xF728):                     # left, right, top, bottom (1 and 2)
    if lock:
        w(st, a, cx); w(st, a + 2, cx); w(st, a + 4, cy); w(st, a + 6, cy)
    else:
        w(st, a, 0); w(st, a + 2, 0x3FFF); w(st, a + 4, 0); w(st, a + 6, 0x7FF)
w(st, 0xF732, cx if lock else 0)
poke(st, 0xD800, bytes(0x1800))                # v_lvlobjspace .. the end of the slots
poke(st, 0xFC00, bytes(0x180))                 # v_objstate
poke(st, 0xF76C, bytes(2))                     # v_opl_routine
poke(st, 0xF7C8, bytes(1))                     # f_playerctrl
for arg in sys.argv[5:]:
    if arg == '--lock':
        continue
    addr, val = arg.split('=')
    addr, size = addr.split('.')
    v = int(val, 16)
    poke(st, int(addr, 16), v.to_bytes({'b': 1, 'w': 2}[size], 'big'))
open(sys.argv[2], 'wb').write(st)
