#!/usr/bin/env python3
"""make_input.py - pad scripts for nativemd runs (one line per frame, port 1 in hex).

Usage: make_input.py SCRIPT FRAMES > input.txt
  ghz-run   press START in pulses until the title takes it, then hold RIGHT and
            jump (C) every second, with a short LEFT burst now and then.
  ghz-end   the same start, then hold RIGHT, jump every two seconds and step back now and
            then: through Green Hill 1 to the signpost, the results and act 2 (~8500 frames).
            ghz-end:engine for the engine and the hybrid tools (~10500 frames): their own
            moves (a jump every 110 frames, a step back every 600, from frame 1340), as the
            game's course differs with the timing.
  ghz-mix   the same start, then a cycle of mixed moves (rolls, ducks, stops, left).
  ghz-pause ghz-run, pausing with START every 700 frames from frame 1500 and resuming
            90 frames later (with A, B, C pressed while paused: no effect without the
            slow-motion cheat).
  title-tour  (title-tour:us: the overseas cheat code) the level select with the sound test, repeat delay, wrap-arounds; the
            special stage line (engine timing)
  title-late  START during the half-second before the demo (engine timing)
  levsel:N  the level select cheat on the title (REV01, Japanese console: up, down, down,
            down, left, right), A + START, N times down in the menu (0 GHZ1 .. 9 LZ1,
            12 SLZ1, 15 SBZ1, 16 SBZ2, 17 SBZ3), START; then the ghz-run moves. Timed for
            nmd-oracle (pad lines are video frames); levsel:N:engine for the engine and
            the hybrid tools (one line per completed frame).
  explore   no title: for a run started from a level state (teleport.py). A cycle of
            moves: right, a jump, up / down held (poles), left, still, a spin dash-less
            roll, with A pressed now and then (letting go of a pole).
"""
import sys

UP, DOWN, LEFT, RIGHT, B, C, A, START = 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80
# START pulses on the title end here: the engine reaches the level near frame 600, the oracle
# later; a pulse in the level pauses it (and the next one resumes it).
PULSES_END = 560

def ghz_run(frames):
    out = []
    for f in range(frames):
        v = 0
        if 250 <= f < PULSES_END:
            v = START if f % 20 < 4 else 0  # pulses: the title reacts to the press edge
        elif f >= 1000:
            t = f - 1000
            v = RIGHT
            if t % 60 < 8:
                v |= C                      # jump
            if t % 600 >= 560:
                v = LEFT                    # turn around briefly
        out.append('%X' % v)
    return out

def ghz_end(frames, engine=False):
    period, jump, back, first = (110, 12, 600, 1340) if engine else (120, 10, 700, 1000)
    out = []
    for f in range(frames):
        v = 0
        if 250 <= f < PULSES_END:
            v = START if f % 20 < 4 else 0
        elif f >= first:
            t = f - first
            v = RIGHT
            if t % period < jump:
                v |= C                      # jump
            if t % back >= back - 40:
                v = LEFT                    # step back
        out.append('%X' % v)
    return out

def ghz_pause(frames):
    out = ghz_run(frames)
    for f in range(1500, frames, 700):
        for g, v in ((f, START), (f + 1, START), (f + 30, A | B | C), (f + 90, START), (f + 91, START)):
            if g < frames:
                out[g] = '%X' % v
        for g in range(f + 2, min(f + 90, frames)):
            if g not in (f + 30,):
                out[g] = '0'
    return out

def ghz_mix(frames):
    out = []
    # (frames, buttons) moves, repeated after the title
    cycle = [(90, RIGHT), (30, RIGHT | DOWN), (40, 0), (25, DOWN), (25, UP), (20, 0),
             (60, RIGHT), (6, RIGHT | C), (50, RIGHT), (20, RIGHT | C), (40, RIGHT),
             (45, LEFT), (8, LEFT | C), (30, 0), (70, RIGHT), (20, RIGHT | DOWN),
             (4, DOWN | C), (60, RIGHT), (120, RIGHT), (10, 0), (8, B), (60, RIGHT | A)]
    total = sum(n for n, _ in cycle)
    for f in range(frames):
        v = 0
        if 250 <= f < PULSES_END:
            v = START if f % 20 < 4 else 0
        elif f >= 1000:
            t = (f - 1000) % total
            for n, b in cycle:
                if t < n:
                    v = b
                    break
                t -= n
        out.append('%X' % v)
    return out

def levsel(frames, item, engine=False):
    # Pad lines are video frames; the title's frames start at an offset that depends on the
    # boot (frames without VINT), so the cheat is entered again and again over a wide window
    # (a wrong entry only resets its counter), then START is pressed once with A held (more presses would pick the menu's first line).
    # oracle (video frames): the title loop starts near frame 500; engine (one line per
    # completed frame, no frames without VINT): near frame 96
    first, last, start = (100, 400, 450) if engine else (450, 850, 900)
    seq = [(0, first)]
    while sum(n for _, n in seq) < last:
        for b in (UP, DOWN, DOWN, DOWN, LEFT, RIGHT):
            seq += [(b, 3), (0, 3)]          # each entry is a new press
        seq.append((0, 6))
    seq += [(0, start - sum(n for _, n in seq)), (A, 8), (A | START, 4), (A, 4)]   # once: A held
    seq.append((0, 200))                     # the level select menu loads
    for _ in range(item):
        seq += [(DOWN, 3), (0, 5)]
    seq += [(0, 10), (START, 4), (0, 200)]   # the level loads, its title card runs
    out = []
    for b, n in seq:
        out += ['%X' % b] * n
    for t in range(max(0, frames - len(out))):
        v = RIGHT
        if t % 60 < 8:
            v |= C
        if t % 600 >= 560:
            v = LEFT
        out.append('%X' % v)
    return out[:frames]

def title_tour(frames, us=False):
    # Engine timing (as levsel:N:engine). The cheat with C pressed twice while entering it
    # (the C counter picks the second cheat too), A + START into the level select, then:
    # up from line 0 (wraps to the sound test), right x3, left x5 (wraps below 0), A plays
    # the sound, A again on the next ones (some in the ignored $94-$9F range), DOWN held
    # (the repeat delay), up to the special stage line, START.
    seq = [(0, 100)]
    code = (UP, DOWN, LEFT, RIGHT) if us else (UP, DOWN, DOWN, DOWN, LEFT, RIGHT)
    while sum(n for _, n in seq) < 400:
        for b in code:
            seq += [(b, 3), (0, 3)]
        seq += [(C, 3), (0, 3)]
    seq += [(0, 450 - sum(n for _, n in seq)), (A, 8), (A | START, 4), (A, 4), (0, 200)]
    seq += [(UP, 3), (0, 5)]
    for _ in range(3):
        seq += [(RIGHT, 3), (0, 5)]
    for _ in range(5):
        seq += [(LEFT, 3), (0, 5)]
    for k in range(6):
        seq += [(A, 3), (0, 20), (RIGHT if k % 2 else LEFT, 3), (0, 5)]
    for _ in range(0x1A):                    # from $4E/$4F (wrapping) to ~$18: sounds $94-$9F are
        seq += [(RIGHT, 3), (0, 5)]          # ignored (FixBugs = 0); A on a few of them
    for _ in range(3):
        seq += [(A, 3), (0, 10), (LEFT, 3), (0, 5)]
    seq += [(DOWN, 70), (0, 5)]
    for _ in range(7):
        seq += [(UP, 3), (0, 5)]
    seq += [(0, 10), (START, 4), (0, 200)]
    out = []
    for b, n in seq:
        out += ['%X' % b] * n
    out += ['0'] * max(0, frames - len(out))
    return out[:frames]

def title_late(frames):
    # Engine timing: no input until the title's timer runs out, then START pulses through
    # the half-second pre-demo delay (GotoDemo_ChkLoop: Start there plays instead).
    out = []
    for f in range(frames):
        out.append('%X' % (START if 598 <= f < 620 and f % 6 < 3 else 0))   # the delay: ~593-623
    return out

def explore(frames):
    cycle = [(RIGHT, 40), (RIGHT | C, 6), (RIGHT, 30), (UP, 40), (UP | A, 4), (0, 20), (DOWN, 40),
             (LEFT, 50), (LEFT | C, 6), (LEFT, 20), (0, 30), (RIGHT | DOWN, 20), (RIGHT, 60), (C, 6), (0, 40)]
    out = []
    while len(out) < frames:
        for b, n in cycle:
            out += ['%X' % b] * n
    return out[:frames]

def debug(frames):
    # Debug mode from a level start with the cheat flag set: A held while the level starts
    # (Level_ChkDebug), then B enters; each step is (buttons, frames), separated by a frame
    # with nothing pressed so presses register again.
    steps = [(A, 200), (0, 100), (B, 1),
             (RIGHT, 60), (DOWN, 30), (UP, 20), (LEFT, 40),        # speed building up
             (UP, 400), (DOWN, 600), (LEFT, 700),                  # the 0 / $7FF bounds
             (RIGHT, 120), (UP, 150)]
    steps += [(A, 1)] * 18                                         # every item, the wrap (GHZ: 16)
    steps += [(A, 1)] * 10 + [(C, 1), (RIGHT, 30), (C, 1)]         # item 12: the blank ball ($19)
    steps += [(A, 1)] + [(C, 1)] * 4 + [(RIGHT, 20), (C, 1)] * 3   # the lamppost, some more
    steps += [(A, 30), (A | C, 1)] * 3 + [(A, 30)]                 # A held + C: back, wrap at 0
    steps += [(A | C, 1)] * 20
    steps += [(C, 1)] * 110                                        # until no object slot is free
    steps += [(B, 1), (0, 120), (RIGHT, 60), (B, 1), (RIGHT | DOWN, 90), (A, 1), (B, 1),
              (0, 200), (B, 1), (UP, 100), (B, 1)]
    out = []
    for b, n in steps:
        out += ['%X' % b] * n + ['0']
    out += ['%X' % (RIGHT if (k // 60) % 2 else LEFT) for k in range(max(0, frames - len(out)))]
    return out[:frames]

script, frames = sys.argv[1], int(sys.argv[2])
if script == 'ghz-end:engine':
    print('\n'.join(ghz_end(frames, True)))
elif script == 'title-tour:us':                # the overseas cheat code (--region us / eu)
    print('\n'.join(title_tour(frames, True)))
elif script.startswith('levsel:'):
    f = script.split(':')
    print('\n'.join(levsel(frames, int(f[1]), len(f) > 2 and f[2] == 'engine')))
else:
    print('\n'.join({'ghz-run': ghz_run, 'ghz-end': ghz_end, 'ghz-mix': ghz_mix, 'ghz-pause': ghz_pause,
                     'title-tour': title_tour, 'title-late': title_late, 'explore': explore,
                     'debug': debug}[script](frames)))
