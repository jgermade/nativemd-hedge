#!/usr/bin/env python3
"""The DAC driver's C (z80prog.c) against the original Z80 program interpreted (s1-dac): the
drums, the timpani's pitches, the "SEGA" voice, samples cut by others, both consoles. The same
writes to the YM2612 at the same cycles. Arguments: common/z80bench.py."""
import os, random, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../common'))
import z80bench

SAMPLE, TIMPANI_PITCH = 0x1FFF, 0x00EA                  # zDAC_Sample, zTimpani_Pitch
KICK, SNARE, TIMPANI, SEGA = 0x81, 0x82, 0x83, 0x88


def runs():
    """name, frames, PAL, [(frame, address, value)]"""
    for pal in (False, True):
        n = '-pal' if pal else ''
        yield 'drums' + n, 400, pal, [(10 + 60 * i, SAMPLE, s) for i, s in enumerate((KICK, SNARE, TIMPANI, KICK, SNARE))]
        yield 'sega' + n, 300, pal, [(10, SAMPLE, SEGA), (60, SAMPLE, KICK), (200, SAMPLE, SNARE)]   # not cut
        pitches = [(10 + 40 * i + k, a, v) for i, p in enumerate((0x12, 0x15, 0x1C, 0x1D, 0xFF, 0x01, 0x00))
                   for k, a, v in ((0, TIMPANI_PITCH, p), (0, SAMPLE, TIMPANI))]
        yield 'timpani' + n, 400, pal, pitches
    for seed in range(8):
        r, s, f = random.Random(seed), [], 3
        while f < 1900:
            s.append((f, SAMPLE, r.choice((KICK, SNARE, TIMPANI, TIMPANI, KICK, SEGA if r.random() < .1 else SNARE))))
            f += r.choice((0, 1, 1, 2, 3, 5, 8, 20, 45))
        yield f'random-{seed}', 2000, seed % 2 == 1, s


if __name__ == '__main__':
    z80bench.main(runs, r'CPU Z80$', r'zPCM_Table:|zStartupCodeEndLoc:', 0x1FFC)
