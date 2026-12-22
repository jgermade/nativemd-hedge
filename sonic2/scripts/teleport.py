#!/usr/bin/env python3
"""teleport.py - a Sonic 2 level start from any state: Game_Mode and Current_ZoneAndAct set,
A7 at the initial SSP and SR $2700, for a run entered at MainGameLoop (--state OUT
--pc MainGameLoop), which then loads that zone and act (or the special stage, mode 10).

Usage: teleport.py IN.nmds OUT.nmds MODE ZONE ACT   (MODE, ZONE in hex: 0C 0A 0 = OOZ 1)
"""
import sys

RAM = 76                    # NMDS: header 8, registers 68 (d0-d7, a0-a7, sr, pad)
A7, SR = 8 + 60, 8 + 64

src, dst, mode, zone, act = sys.argv[1], sys.argv[2], int(sys.argv[3], 16), int(sys.argv[4], 16), int(sys.argv[5])
d = bytearray(open(src, 'rb').read())
if d[:4] != b'NMDS':
    sys.exit(f'{src}: not a plain state file')
d[RAM + 0xF600] = mode      # Game_Mode
d[RAM + 0xFE10] = zone      # Current_Zone
d[RAM + 0xFE11] = act       # Current_Act
d[A7:A7 + 4] = (0xFFFFFE00).to_bytes(4, 'big')
d[SR:SR + 2] = (0x2700).to_bytes(2, 'big')
open(dst, 'wb').write(d)
