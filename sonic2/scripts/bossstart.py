#!/usr/bin/env python3
"""bossstart.py - a start next to a Sonic 2 boss, and the tools for its fight.

bossstart.py start IN.nmds OUT.nmds ZONE    a level start as teleport.py's, from a star post
    just before the zone's boss (its place, the events' routine, the lowest camera)
bossstart.py arm FILE.nmds ZONE             99 lives, 50 rings, the leader invincible (and
    in Wing Fortress, past the rivet he would have to break)
bossstart.py ending IN.nmds OUT.nmds EMERALDS PLAYER_MODE   the game's ending: 0 emeralds, Sonic;
    7, Super Sonic; Player_mode 2, Tails
bossstart.py input OUT.txt FRAMES HALF [RUN]  RUN frames right, then HALF left, as many right, and so on,
                                            jumping
"""
import sys

RAM = 76                    # NMDS: header 8, registers 68 (d0-d7, a0-a7, sr, pad)
A7, SR = 8 + 60, 8 + 64
# zone: (Current_Zone, act, x, y, Dynamic_Resize_Routine, Camera_Max_Y_pos)
BOSS = {
    'ehz': (0x00, 1, 0x2998, 0x3F0, 2, 0x390),
    'cpz': (0x0D, 1, 0x2AC8, 0x4A0, 2, 0x450),
    'arz': (0x0F, 1, 0x2AE8, 0x460, 2, 0x400),
    'cnz': (0x0C, 1, 0x2938, 0x680, 2, 0x62E),
    'htz': (0x07, 1, 0x2FA0, 0x4A0, 12, 0x480),
    'mcz': (0x0B, 1, 0x2198, 0x620, 2, 0x5D0),
    'ooz': (0x0A, 1, 0x2990, 0x210, 2, 0x1E0),
    'mtz': (0x05, 0, 0x2B28, 0x460, 4, 0x400),
    'wfz': (0x06, 0, 0x282E, 0x428, 2, 0x720),
    'dez': (0x0E, 0, 0x03A0, 0x160, 4, 0x0C8),
}

ROOM = {'wfz': (0x2B00, 0x470)}


def put(d, addr, value, n):
    d[RAM + (addr & 0xFFFF):RAM + (addr & 0xFFFF) + n] = value.to_bytes(n, 'big')


def main():
    what = sys.argv[1]
    if what == 'input':
        out, frames, half = sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
        run = int(sys.argv[5]) if len(sys.argv) > 5 else 0
        o = []
        for f in range(frames):
            v = 8 if f < run or (f - run) // half % 2 else 4
            if f % 45 < 20:
                v |= 0x20
            o.append('%X' % v)
        open(out, 'w').write('\n'.join(o) + '\n')
        return
    src = sys.argv[2]
    d = bytearray(open(src, 'rb').read())
    if d[:4] != b'NMDS':
        sys.exit(f'{src}: not a plain state file')
    if what == 'arm':
        put(d, 0xFE12, 99, 1)               # Life_count
        put(d, 0xFE20, 50, 2)               # Ring_count
        d[RAM + 0xB02B] |= 2                # status_secondary: invincible
        put(d, 0xB032, 0xFFFF, 2)           # invincibility_time
        if sys.argv[3] in ROOM:
            put(d, 0xB008, ROOM[sys.argv[3]][0], 2)     # x_pos, y_pos
            put(d, 0xB00C, ROOM[sys.argv[3]][1], 2)
        open(src, 'wb').write(d)
        return
    d[A7:A7 + 4] = (0xFFFFFE00).to_bytes(4, 'big')
    d[SR:SR + 2] = (0x2700).to_bytes(2, 'big')
    if what == 'ending':
        put(d, 0xF600, 0x20, 1)             # Game_Mode: the ending
        put(d, 0xFFB1, int(sys.argv[4]), 1)     # Emerald_count
        put(d, 0xFF70, int(sys.argv[5]), 2)     # Player_mode
        open(sys.argv[3], 'wb').write(d)
        return
    zone, act, x, y, routine, bottom = BOSS[sys.argv[4]]
    put(d, 0xF600, 0x0C, 1)                 # Game_Mode: level
    put(d, 0xFE10, zone, 1)
    put(d, 0xFE11, act, 1)
    put(d, 0xFE30, 0x0101, 2)               # Last_star_pole_hit, Saved_Last_star_pole_hit
    put(d, 0xFE32, x, 2)
    put(d, 0xFE34, y, 2)
    put(d, 0xFE36, 0, 2)                    # Saved_Ring_count
    put(d, 0xFE38, 0, 4)                    # Saved_Timer
    put(d, 0xFE3C, 0x0780, 2)               # Saved_art_tile
    put(d, 0xFE3E, 0x0C0D, 2)               # Saved_Solid_bits
    put(d, 0xFE40, x - 0xA0, 2)             # Saved_Camera_X_pos ... _BG3_Y_pos
    put(d, 0xFE42, y - 0x60, 2)
    for a in range(0xFE44, 0xFE50, 2):
        put(d, a, 0, 2)
    put(d, 0xFE50, 0x700, 2)                # Saved_Water_Level: below everything
    put(d, 0xFE56, bottom, 2)
    put(d, 0xFE58, routine, 1)
    open(sys.argv[3], 'wb').write(d)


main()
