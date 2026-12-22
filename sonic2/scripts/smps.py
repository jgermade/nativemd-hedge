#!/usr/bin/env python3
"""The sound driver's C (smps.c) against the original Z80 program interpreted (s2-smps): every
song, sound and command, pauses, fades, 1-ups, both consoles' speeds and random queues. The
same writes to the chips at the same cycles, and the same driver RAM as each frame starts.
Arguments: common/z80bench.py."""
import os, random, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../common'))
import z80bench

QUEUE, STOP_MUSIC, FIRST_SONG, LAST_SONG = 0x1B88, 0x1B83, 0x81, 0x9F
QUEUE_SLOTS = (0x1B89, 0x1B8A, 0x1B8B)                  # zVar.Queue0-2
FIRST_SFX, LAST_SFX = 0xA0, 0xF0
STOP_SFX, FADE_OUT, SEGA, SPEED_UP, SLOW_DOWN, STOP = range(0xF8, 0xFE)
EXTRA_LIFE = 0x98


# zBGMLoad gives a sound effect's channel back to a song, but zPlayMusic has just stopped them
# all: never executed.
UNREACHABLE = range(0x08DF, 0x08FB)


def runs():
    """name, frames, PAL, [(frame, address, value)]"""
    def music(f, i): return (f, QUEUE_SLOTS[0], i)
    def sound(f, i): return (f, QUEUE_SLOTS[1], i)
    def pause(f, n): return [(f, STOP_MUSIC, 0x7F), (f + n, STOP_MUSIC, 0x80)]
    for song in range(FIRST_SONG, LAST_SONG + 1):       # each long enough to loop, or most of it
        yield f'song-{song:02X}', 3000, False, [music(5, song)]
        yield f'song-pal-{song:02X}', 900, True, [music(5, song), sound(400, SPEED_UP), sound(650, SLOW_DOWN)]
    for part in range(6):                               # each sound alone, over a song
        ids = list(range(FIRST_SFX, LAST_SFX + 1))[part::6]
        for name, gap in (('', 100), ('-quick', 7)):
            s = [music(5, 0x82 + part)]
            for n, i in enumerate(ids): s.append(sound(60 + n * gap, i))
            yield f'sounds{name}-{part}', 60 + len(ids) * gap + 200, part % 2 == 1, s
    repeated = [music(5, 0x81)]                         # sounds that change with each use
    for n in range(20): repeated += [sound(60 + n * 9, 0xE0), sound(300 + n * 9, 0xB5), sound(520 + n * 9, 0xDA)]
    yield 'repeated', 900, False, repeated
    for n, song in enumerate((0x82, 0x86, 0x8B, 0x92, 0x97)):
        yield f'fade-{song:02X}', 700, n & 1 == 1, [music(5, song), sound(100, FADE_OUT), music(400, song)]
        yield f'fade-cut-{song:02X}', 500, False, [music(5, song), sound(100, FADE_OUT), sound(130, 0xA6), music(160, song + 1)]
        yield f'one-up-{song:02X}', 1500, n & 1 == 1, [music(5, song), sound(198, 0xB5), sound(200, EXTRA_LIFE), sound(240, 0xA0),
                                                       sound(300, SPEED_UP), sound(520, 0xA6), sound(800, SLOW_DOWN)]
        yield f'one-up-twice-{song:02X}', 1500, False, [music(5, song), sound(200, EXTRA_LIFE), sound(260, EXTRA_LIFE), sound(700, 0xC4)]
        yield f'one-up-replaced-{song:02X}', 900, False, [music(5, song), sound(200, EXTRA_LIFE), music(300, song + 1), sound(500, FADE_OUT)]
        yield f'one-up-in-fade-{song:02X}', 1500, False, [music(5, song), sound(200, EXTRA_LIFE), *pause(260, 90), sound(530, EXTRA_LIFE)]
        yield f'one-up-stop-{song:02X}', 700, False, [music(5, song), sound(200, EXTRA_LIFE), sound(300, STOP), music(400, song)]
        yield f'pause-{song:02X}', 900, n & 1 == 1, [music(5, song), sound(148, 0xE0), *pause(150, 70), sound(300, 0xC4), *pause(303, 5),
                                                     *pause(400, 1), (500, STOP_MUSIC, 0x80), *pause(600, 200), sound(700, 0xB5)]
        yield f'speed-{song:02X}', 900, n & 1 == 0, [music(5, song), sound(200, SPEED_UP), music(400, song + 2), sound(600, SLOW_DOWN)]
        yield f'stops-{song:02X}', 600, False, [music(5, song), sound(100, 0xA1), sound(110, STOP_SFX), sound(150, 0xCC),
                                                sound(160, 0xE1), sound(165, STOP_SFX), sound(300, STOP), sound(400, 0xA0)]
    yield 'sega', 500, False, [(5, QUEUE_SLOTS[0], SEGA), music(400, 0x99)]
    yield 'sega-cut', 500, False, [(5, QUEUE_SLOTS[0], SEGA), sound(100, 0x99)]
    yield 'sega-over-a-song', 600, True, [music(5, 0x85), sound(100, SEGA)]
    yield 'direct', 300, False, [(5, QUEUE, 0x82), (100, QUEUE, 0xA4), (150, QUEUE, 0xF4), (160, QUEUE, 0xFE),
                                 (170, QUEUE, 0xFF), (180, QUEUE, 0x01), (200, QUEUE, 0x00)]
    # Track data of its own, in the song's place in RAM: the flags no song or sound uses (E5 a
    # track's divider, EB every track's, ED, EE, F9), a volume that a fade takes past its end,
    # a note without attack on the PSG while its fill runs and after.
    FM1, PSG1, DATA = 0x1B98 + 0x2A, 0x1B98 + 7 * 0x2A, 0x1A00
    def track(f, at, where, data):
        loop = [0xF6, where & 0xFF, where >> 8]
        return [*((f, where + n, b) for n, b in enumerate(data + loop)),
                (f, at + 3, where & 0xFF), (f, at + 4, where >> 8), (f, at + 11, 1)]
    flags = [0xE5, 2, 0x90, 6, 0xEB, 1, 0x94, 0xED, 0x55, 0x92, 5, 0xEE, 0x97, 0xF9, 0x99, 9, 0xEB, 2, 0x9B, 3]
    fill = [0xE8, 3, 0xF5, 0, 0xB0, 8, 0xE7, 0xB2, 6, 0xE7, 0xB4, 2, 0xE8, 0, 0xE7, 0xB5, 5, 0xF5, 2, 0xE8, 2, 0xE7, 0xB7, 9]
    yield 'flags', 500, False, [music(5, 0x82), *track(60, FM1, DATA, flags), *track(60, PSG1, DATA + 0x40, fill)]
    yield 'fade-past-the-end', 400, False, [music(5, 0x82), *track(60, FM1, DATA, [0xE6, 0x60, 0x90, 0x7F, 0x90, 0x7F]), sound(70, FADE_OUT)]
    for seed in range(24):                              # anything at any time
        r, s, f = random.Random(seed), [], 5
        while f < 2700:
            kind = r.random()
            slot = r.choice(QUEUE_SLOTS)
            if kind < .12: s.append((f, slot, r.randint(FIRST_SONG, LAST_SONG)))
            elif kind < .82: s.append((f, slot, r.randint(FIRST_SFX, LAST_SFX)))
            elif kind < .94: s.append((f, slot, r.choice((STOP_SFX, FADE_OUT, SPEED_UP, SLOW_DOWN, STOP, EXTRA_LIFE, EXTRA_LIFE, EXTRA_LIFE))))
            elif kind < .97: s += pause(f, r.randint(1, 60))
            else: s.append((f, slot, r.randint(0, 0xFF) if seed % 4 == 3 else 0xB5))
            f += r.choice((0, 1, 2, 5, 10, 30, 60, 150)) if seed % 3 else r.choice((0, 1, 2, 3))
        yield f'random-{seed}', 3000, seed % 2 == 1, sorted(s, key=lambda e: e[0])


if __name__ == '__main__':
    z80bench.main(runs, r'zStartDAC:', r'(?<!jmp)\s+SoundDriverLoad:', 0x1300, UNREACHABLE)
