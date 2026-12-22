#!/usr/bin/env python3
"""edge_states.py - hand-picked edge states that field fuzzing cannot express
(e.g. "all 96 object slots occupied"). Patches copies of a base .nmds state file
(format: nativemd src/state.c; registers at offset 8, RAM at offset 76).

Usage: edge_states.py ROUTINE BASE.nmds OUTDIR
"""
import os, struct, sys

D_OFF, A_OFF, SR_OFF, RAM_OFF = 8, 40, 72, 76
LVLOBJ, LVLEND, SLOT = 0xD800, 0xF000, 0x40
QUEUE = 0xAC00

_bytearray = bytearray

class State(_bytearray):
    """A state file's bytes that remember the plain (NMDS) file they came from."""
    src = None

def bytearray(x=b'', *rest):                    # copies of a State stay States (delta writes)
    if isinstance(x, State):
        r = State(x)
        r.src = x.src
        return r
    return _bytearray(x, *rest)

_plain = {}                                     # NMDS path -> its bytes

def _resolve(path):
    """(bytes, the NMDS file they derive from) for an NMDS or NMDD file."""
    data = open(path, 'rb').read()
    if data[:4] != b'NMDD':
        src = os.path.realpath(path)
        _plain.setdefault(src, data)
        return data, src
    plen = struct.unpack('>H', data[6:8])[0]
    src = data[8:8 + plen].decode()
    base = _plain.get(src) or _plain.setdefault(src, open(src, 'rb').read())
    out = _bytearray(base)
    pos = 8 + plen
    count = struct.unpack('>I', data[pos:pos + 4])[0]
    pos += 4
    for _ in range(count):
        off, n = struct.unpack('>IH', data[pos:pos + 6])
        out[off:off + n] = data[pos + 6:pos + 6 + n]
        pos += 6 + n
    return bytes(out), src

def load(path):
    data, src = _resolve(path)
    st = State(data)
    st.src = src
    return st

def save(path, st):
    """Writes st as a delta (NMDD) against the file it derives from, else in full."""
    base = _plain.get(st.src) if isinstance(st, State) else None
    if base is None or len(base) != len(st) or os.environ.get('NMD_FULL_STATES'):
        open(path, 'wb').write(st)
        return
    patches, n, k = [], len(st), 0
    mv, bv = memoryview(st), memoryview(base)
    while k < n:                                # 256-byte blocks first, bytes inside the differing ones
        if mv[k:k + 256] == bv[k:k + 256]:
            k += 256
            continue
        end = min(k + 256, n)
        i = k
        while i < end:
            if st[i] == base[i]:
                i += 1
                continue
            j = last = i                        # a run, through gaps of under 8 equal bytes
            while j < n and j - i < 0xFFFF and j - last <= 8:
                if st[j] != base[j]:
                    last = j
                j += 1
            patches.append((i, bytes(st[i:last + 1])))
            i = last + 1
        k = max(end, i)
    enc = st.src.encode()
    out = [b'NMDD', struct.pack('>HH', 1, len(enc)), enc, struct.pack('>I', len(patches))]
    for off, data in patches:
        out.append(struct.pack('>IH', off, len(data)))
        out.append(data)
    open(path, 'wb').write(b''.join(out))

def set_reg(st, name, value):
    off = (D_OFF if name[0] == 'd' else A_OFF) + 4 * int(name[1])
    st[off:off + 4] = struct.pack('>I', value & 0xFFFFFFFF)

def poke(st, addr, data):
    a = RAM_OFF + (addr & 0xFFFF)
    st[a:a + len(data)] = data

def slots(st, occupied):
    """occupied(i) -> bool for each of the 96 level-object slots."""
    for i in range((LVLEND - LVLOBJ) // SLOT):
        poke(st, LVLOBJ + i * SLOT, bytes([0x23 if occupied(i) else 0]))

def free_obj(base, out, routine):
    cases = {
        'all-free': lambda i: False,
        'none-free': lambda i: True,
        'first-free': lambda i: i != 0,
        'second-free': lambda i: i != 1,
        'last-free': lambda i: i != 95,
        'middle-free': lambda i: i != 47,
    }
    n = 0
    for name, occ in cases.items():
        starts = [None] if routine == 'FindFreeObj' else \
                 [0xFFFFD000, 0xFFFFD7C0, 0xFFFFD800, 0xFFFFD840, 0xFFFFE400, 0xFFFFEF80, 0xFFFFEFC0, 0xFFFFF000]
        for a0 in starts:
            st = load(base)
            slots(st, occ)
            if a0 is not None:
                set_reg(st, 'a0', a0)
            save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
            n += 1
    return n

def free_obj_s2(base, out, routine):
    """Sonic 2's AllocateObject / AllocateObjectAfterCurrent: Dynamic_Object_RAM ($B400-$D000,
    $70 slots; AllocateObject scans $28 in two-player mode), one player and two."""
    lo, end = 0xB400, 0xD000
    count = (end - lo) // SLOT
    cases = {
        'all-free': lambda i: False, 'none-free': lambda i: True,
        'first-free': lambda i: i != 0, 'second-free': lambda i: i != 1,
        'last-free': lambda i: i != count - 1, 'middle-free': lambda i: i != count // 2,
        'last-2p-free': lambda i: i != 0x27, 'past-2p-free': lambda i: i != 0x28,
    }
    n = 0
    for name, occ in cases.items():
        starts = [None] if routine == 'AllocateObject' else \
                 [0xFFFFB000, 0xFFFFB3C0, 0xFFFFB400, 0xFFFFB440, 0xFFFFC000, 0xFFFFCF80, 0xFFFFCFC0, 0xFFFFD000]
        for two_p in (0, 1):
            for a0 in starts:
                st = load(base)
                for i in range(count):
                    poke(st, lo + i * SLOT, bytes([0x23 if occ(i) else 0]))
                poke(st, 0xFFD8, struct.pack('>H', two_p))
                if a0 is not None:
                    set_reg(st, 'a0', a0)
                save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
                n += 1
    return n

def display(base, out, routine):
    """DisplaySprite (a0), DisplaySprite2 (a1); Sonic 2's DisplaySprite3: d0 = the layer's
    offset, no priority read."""
    obj = 'a0' if routine in ('DisplaySprite', 'DisplaySprite3') else 'a1'
    n = 0
    for layer in range(8):
        for count in (0x0000, 0x0002, 0x007A, 0x007C, 0x007E, 0x0080, 0x00FE, 0xFFFE):
            st = load(base)
            a = 0xFFFFD000 + 0x40 * (layer + 1)
            set_reg(st, obj, a)
            poke(st, a + 0x18, struct.pack('>H', layer << 8))   # obPriority selects the layer
            if routine == 'DisplaySprite3':
                set_reg(st, 'd0', 0xFFFF0000 | (layer * 0x80))
            poke(st, QUEUE + layer * 0x80, struct.pack('>H', count))
            save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
            n += 1
    return n

SCRIPT_RAM = 0x0000          # synthetic animation scripts go at $FF0000 (level layout RAM)

def poke_b(st, addr, v):
    poke(st, addr, bytes([v & 0xFF]))

def animate(base, out, routine):
    """AnimateSprite on synthetic scripts: every command, flip bits, reset and wait paths."""
    frames = [0x01, 0x22, 0x43, 0x7F]            # frame numbers with no/x/y/xy flip bits
    scripts = {
        'FF': frames + [0xFF],
        'FE': frames + [0xFE, 2],
        'FD': frames + [0xFD, 5],
        'FC': frames + [0xFC],
        'FB': frames + [0xFB],
        'FA': frames + [0xFA],
        'F9': frames + [0xF9],                   # Sonic 2: the routine at $2A; Sonic 1: none
        'F8': frames + [0xF8],                   # no command
    }
    n = 0
    for name, body in scripts.items():
        for aniframe in range(len(frames) + 1):          # each frame, then the command
            for timeframe in (0, 3):                     # load the next frame / still waiting
                for prev_differs in (False, True):       # animation change resets the script
                    for status in (0, 1, 2, 3, 0xFC):
                        st = load(base)
                        a0 = 0xFFFFD000 + 0x40 * (1 + n % 8)
                        set_reg(st, 'a0', a0)
                        set_reg(st, 'a1', 0xFFFF0000 | SCRIPT_RAM)
                        poke(st, SCRIPT_RAM, struct.pack('>H', 2))       # anim 0 -> script at +2
                        poke(st, SCRIPT_RAM + 2, bytes([4] + body))      # duration, frames, command
                        o = a0 & 0xFFFF
                        poke_b(st, o + 0x1C, 0)                          # obAnim
                        poke_b(st, o + 0x1D, 7 if prev_differs else 0)   # obPrevAni
                        poke_b(st, o + 0x1B, aniframe)                   # obAniFrame
                        poke_b(st, o + 0x1E, timeframe)                  # obTimeFrame
                        poke_b(st, o + 0x22, status)                     # obStatus
                        poke_b(st, o + 0x01, 0xA7)                       # obRender: other bits kept
                        poke_b(st, o + 0x24, 0x7E)                       # obRoutine (FC adds 2)
                        poke_b(st, o + 0x25, 0xFE)                       # ob2ndRout (FA wraps)
                        poke_b(st, o + 0x2A, 0xFE)                       # Sonic 2's $2A (F9 wraps)
                        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
                        n += 1
    return n

def visible(base, out, routine):
    """Screen-edge cases: object minus screen position around 0 and 320 / 224."""
    xs = [-0x8000, -1, 0, 1, 319, 320, 0x7FFF]
    ys = [-1, 0, 223, 224]
    widths = [0] if routine == 'ChkObjectVisible' else [0, 1, 0x10, 0x80, 0xFF]
    n = 0
    for w in widths:
        extra = [] if w == 0 else [-w - 1, -w, 320 + w - 1, 320 + w]
        for dx in xs + extra:
            for dy in ys:
                st = load(base)
                a0 = 0xFFFFD040
                set_reg(st, 'a0', a0)
                poke(st, 0xF700, struct.pack('>H', 0x1234))
                poke(st, 0xF704, struct.pack('>H', 0x0567))
                poke(st, 0xD048, struct.pack('>H', (0x1234 + dx) & 0xFFFF))
                poke(st, 0xD04C, struct.pack('>H', (0x0567 + dy) & 0xFFFF))
                poke_b(st, 0xD059, w)
                save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
                n += 1
    return n

LAYOUT, LAYOUT_ROW = 0xA400, 0x80   # v_lvllayout_fg: one byte per 256x256 chunk, FG/BG rows interlaced
CHUNKS = 0x0000                     # 256x256 chunk mappings at $FF0000, $200 bytes each

def block_word(rng):
    """A 16x16 block entry: id ($7FF), x-flip ($800), y-flip ($1000), top / side solid ($2000/$4000)."""
    r = rng.random()
    bid = 0 if r < 0.1 else rng.randrange(1, 0x100) if r < 0.8 else rng.randrange(1, 0x800)
    return bid | rng.choice((0, 0x800, 0x1000, 0x1800)) | rng.choice((0, 0x2000, 0x4000, 0x6000, 0x6000)) \
           | rng.choice((0, 0, 0, 0x8000))

def chunk_base(chunk, looping):
    """RAM offset FindNearestTile computes for a layout byte (0 = blank: no chunk data)."""
    c = chunk & 0x7F
    if chunk & 0x80 and looping and c + 1 == 0x29:
        c = 0x51
    elif chunk & 0x80 and looping:
        c += 1
    if chunk == 0:
        return None
    return ((c - 1) & 0xFF) * 0x200 & 0xFFFF

def collision(base, out, routine, count, seed):
    """Random level geometry around the probed point: the layout bytes of the 3x3 chunks
    around it (blank, normal, special >$7F, $A8 = the loop chunk that becomes $51), the
    contents of those chunks (special chunks $81-$CF only: $80 without the looping bit gives
    an odd address, and high ones put the chunk table in the stack RAM, which the oracle
    filters; the game uses neither), flip / solidity / height-map ids of every block; plus the
    probe's own inputs (position, d5 solid bit, d6 flip mask, a3 = +/-$10, looping bit)."""
    import random
    rng = random.Random(seed)
    st0 = load(base)
    n = 0
    for _ in range(count):
        st = bytearray(st0)
        a0 = 0xFFFFD000
        set_reg(st, 'a0', a0)
        x, y = rng.randrange(0x100, 0x7F00), rng.randrange(0x100, 0x700)
        looping = rng.random() < 0.5
        render = rng.randrange(0, 0x100) & ~0x40 | (0x40 if looping else 0)
        poke_b(st, 0xD001, render)
        if routine.startswith('Sonic_') or routine.startswith('ObjHit'):
            # Sonic's probes: position, size (standing / rolling), speed, angle in d0;
            # quick probes and the object wall probes take d2 / d3 as inputs too
            poke(st, 0xD008, struct.pack('>H', x))
            poke(st, 0xD00C, struct.pack('>H', y))
            poke_b(st, 0xD016, rng.choice((0x13, 0x0E, 0x08)))
            poke_b(st, 0xD017, rng.choice((0x09, 0x07, 0x08)))
            v = lambda: rng.choice((0, 0x100, 0xFF00, 0x0800, 0xF800, rng.getrandbits(16)))
            poke(st, 0xD010, struct.pack('>H', v()))
            poke(st, 0xD012, struct.pack('>H', v()))
            poke_b(st, 0xD022, rng.getrandbits(8))
            poke_b(st, 0xD026, rng.choice((0, 0x1F, 0x20, 0x21, 0x40, 0x5F, 0x60, 0x80, 0xA0, 0xC0, 0xDF,
                                           0xE0, 0xE1, rng.getrandbits(8))))       # obAngle
            poke_b(st, 0xD038, rng.choice((0, 0, 1)))                              # sticktoconvex
            if routine in ('Sonic_Move', 'Sonic_WallSpeedAdjust', 'Sonic_MoveLeft', 'Sonic_MoveRight'):
                # ground movement: pad, ground speed around the caps and the skid speed,
                # camera shift, locks, floor edges, an object under Sonic to balance on
                poke_b(st, 0xF602, rng.choice((0, 0, 1, 2, 4, 8, 4, 8, 0x0C, 5, 9, rng.getrandbits(8))))
                poke(st, 0xD014, struct.pack('>H', rng.choice((0, 0, 1, 0x7F, 0x80, 0x3FF, 0x400, 0x5F4,
                     0x600, 0x700, 0xFFFF, 0xFF81, 0xFF80, 0xFC01, 0xFC00, 0xFA0C, 0xFA00, 0xF900,
                     rng.getrandbits(16)))))
                poke(st, 0xF73E, struct.pack('>H', rng.choice((0x08, 0x0A, 0x5E, 0x60, 0x62, 0xC6, 0xC8,
                                                                rng.randrange(0, 0x100)))))
                poke(st, 0xD03E, struct.pack('>H', rng.choice((0, 0, 0, 1))))           # locktime
                poke_b(st, 0xF7CA, rng.choice((0, 0, 0, 0, 1)))                         # f_slidemode
                poke_b(st, 0xD036, rng.choice((3, 0, 3, rng.getrandbits(8))))           # angleright
                poke_b(st, 0xD037, rng.choice((3, 0, 3, rng.getrandbits(8))))           # angleleft
                poke_b(st, 0xD026, rng.choice((0, 0, 0, 0x08, 0xF8, 0x20, 0x40, 0xC0, 0x80, rng.getrandbits(8))))
                sp = rng.choice(((0x600, 0xC, 0x80), (0xC00, 0x18, 0x80), (0x300, 6, 0x40)))
                poke(st, 0xF760, struct.pack('>HHH', *sp))
                slot = 0xD800 + 0x40 * rng.randrange(0, 0x60)
                poke_b(st, 0xD03D, ((slot - 0xD000) >> 6) & 0x7F)
                w = rng.choice((0x10, 0x20, 0x08, rng.randrange(0, 0x40)))
                poke_b(st, slot + 0x19, w)
                poke_b(st, slot + 0x22, rng.choice((0, 0, 0x80)))
                poke(st, slot + 0x08, struct.pack('>H', (x + rng.randrange(-w - 6, w + 7)) & 0xFFFF))
            poke_b(st, 0xF768, rng.getrandbits(8))                                 # angle buffers
            poke_b(st, 0xF76A, rng.getrandbits(8))
            if routine.startswith('Sonic_Md') or routine == 'Sonic_Control':
                # jump pressed: Sonic_Jump's headroom check against the random ceilings
                poke_b(st, 0xF603, rng.choice((0x70, 0x40, 0x10, 0)))
                poke_b(st, 0xF605, st[RAM_OFF + 0xF603])
                poke_b(st, 0xF7C8, 0)
            set_reg(st, 'd0', rng.getrandbits(24) << 8 | rng.choice((0, 0x20, 0x40, 0x80, 0xC0, 0xE0, 0x1F, 0x21,
                                                                     rng.getrandbits(8))))
            set_reg(st, 'd2', rng.getrandbits(16) << 16 | (y + rng.randrange(-24, 25)) & 0xFFFF)
            dx = rng.choice((0x10, 0x0A, 0x08)) if 'Right' in routine else -rng.choice((0x10, 0x0A, 0x08))
            set_reg(st, 'd3', rng.getrandbits(16) << 16 | ((x + rng.randrange(-24, 25)) if 'Quick' in routine
                                                           else dx) & 0xFFFF)
            set_reg(st, 'd1', rng.getrandbits(32))
            set_reg(st, 'd4', rng.getrandbits(32))
            set_reg(st, 'a3', rng.getrandbits(32))
            set_reg(st, 'a4', rng.getrandbits(32))
            set_reg(st, 'd5', rng.getrandbits(32))
            set_reg(st, 'd6', rng.getrandbits(32))
        elif routine in ('ObjFloorDist', 'ObjFloorDist2'):
            h = rng.choice((0x13, 0x0E, 0x08, 0x10, 0x80, 0xF0, rng.randrange(0, 0x100)))
            poke(st, 0xD008, struct.pack('>H', x))
            poke(st, 0xD00C, struct.pack('>H', y - (h if h < 0x80 else h - 0x100)))
            poke_b(st, 0xD016, h)
            set_reg(st, 'd3', rng.getrandbits(16) << 16 | x)
        else:
            set_reg(st, 'd2', rng.getrandbits(16) << 16 | y)
            set_reg(st, 'd3', rng.getrandbits(16) << 16 | x)
            set_reg(st, 'd5', rng.choice((0xD, 0xE, 0xD, 0xE, rng.getrandbits(32))))
            set_reg(st, 'd6', rng.getrandbits(16) << 16 | rng.choice((0, 0x800, 0x1000, 0x1800, rng.getrandbits(16))))
            set_reg(st, 'a3', rng.choice((0x10, 0xFFFFFFF0)))
            set_reg(st, 'a4', 0xFFFFF768)
        set_reg(st, 'd4', rng.getrandbits(32))
        set_reg(st, 'd0', rng.getrandbits(32))
        set_reg(st, 'd1', rng.getrandbits(32))
        cx, cy = x >> 8, y >> 8
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                r = rng.random()
                chunk = 0 if r < 0.15 else 0xA8 if r < 0.3 else rng.randrange(0x81, 0xD0) if r < 0.45 \
                        else rng.randrange(1, 0x30)
                lay = LAYOUT + (((cy + dy) & 7) * LAYOUT_ROW) + ((cx + dx) & 0x7F)
                poke_b(st, lay, chunk)
                cb = chunk_base(chunk, looping)
                if cb is not None and not (0xA400 <= cb < 0xA800) and cb < 0xF000:
                    poke(st, CHUNKS + cb, b''.join(struct.pack('>H', block_word(rng)) for _ in range(0x100)))
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def motobug(base, out, routine):
    """Moto Bug driving. The floor distance falls by one per pixel of obY, so a sweep of
    obY over +/-40 reaches every distance around the -8 and $C turn limits. Then the smoke
    timer expiring with object RAM full / one slot free / all free."""
    n = 0
    st0 = load(base)
    a0 = struct.unpack('>I', st0[A_OFF:A_OFF + 4])[0] & 0xFFFF
    y0 = struct.unpack('>H', st0[RAM_OFF + a0 + 0x0C:RAM_OFF + a0 + 0x0E])[0]
    def drive(st, status, dy, smoke):
        poke_b(st, a0, 0x40)                 # its own obID (slots() may overwrite it)
        poke_b(st, a0 + 0x24, 2)             # Moto_Action
        poke_b(st, a0 + 0x25, 2)             # Moto_Action_Drive
        poke_b(st, a0 + 0x33, smoke)         # smoke timer
        poke_b(st, a0 + 0x22, status)
        poke(st, a0 + 0x0C, struct.pack('>H', (y0 + dy) & 0xFFFF))
    for status in (0, 1):
        for dy in range(-40, 41):
            st = bytearray(st0)
            drive(st, status, dy, 5)
            save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
            n += 1
    for occ in (lambda i: True, lambda i: i != 95, lambda i: False):
        for status in (0, 1):
            for dy in range(-12, 13, 4):         # some of these are on the floor
                st = bytearray(st0)
                slots(st, occ)
                drive(st, status, dy, 0)
                save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
                n += 1
    return n

def patched(base, out, routine, cases):
    """One state per case: a list of (address or a0-relative 'aN+off', size, value) patches;
    a0-relative fields are given as ('+', off). Slots occupancy as ('slots', predicate)."""
    st0 = load(base)
    a0 = struct.unpack('>I', st0[A_OFF:A_OFF + 4])[0] & 0xFFFF
    n = 0
    for case in cases:
        st = bytearray(st0)
        for where, size, value in case:
            if where == 'slots':
                slots(st, value)
                continue
            addr = a0 + where[1] if isinstance(where, tuple) else where
            poke(st, addr, value.to_bytes(size, 'big') if isinstance(value, int) else value)
        poke_b(st, a0, st0[RAM_OFF + a0])        # its own obID, if slots() changed it
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def crabmeat(base, out, routine):
    """Firing with object RAM full / one / two slots free; the slope-animation angle limits
    with both facings; a scuttle sweep of obY (floor distance ahead around -8 and $C); balls
    just above / at / below the bottom limit."""
    st0 = load(base)
    a0 = struct.unpack('>I', st0[A_OFF:A_OFF + 4])[0] & 0xFFFF
    y0 = struct.unpack('>H', st0[RAM_OFF + a0 + 0x0C:RAM_OFF + a0 + 0x0E])[0]
    A = lambda off: ('+', off)
    cases = []
    fire = [(A(0x24), 1, 2), (A(0x25), 1, 0), (A(0x30), 2, 0), (A(0x32), 1, 2), (A(0x01), 1, 0x84)]
    for occ in (lambda i: True, lambda i: i != 95, lambda i: i not in (40, 95), lambda i: False):
        cases.append(fire + [('slots', 1, occ)])
    for angle in (0x00, 0x05, 0x06, 0x07, 0x7F, 0x80, 0xF9, 0xFA, 0xFB, 0xFF):
        for status in (0, 1):
            for second in (0, 2):         # start moving (via WaitFire) / stop (via Scuttle)
                cases.append([(A(0x24), 1, 2), (A(0x25), 1, second), (A(0x30), 2, 0), (A(0x32), 1, 0),
                              (A(0x01), 1, 0x04), (A(0x26), 1, angle), (A(0x22), 1, status)])
    for status in (0, 1):
        for dy in range(-40, 41):
            cases.append([(A(0x24), 1, 2), (A(0x25), 1, 2), (A(0x30), 2, 0x40), (A(0x32), 1, 0),
                          (A(0x22), 1, status), (A(0x0C), 2, (y0 + dy) & 0xFFFF)])
    for limit in (0x0000, 0x0300, 0xFF20):
        for dy in (-1, 0, 1, 2):
            y = (limit + 224 + dy) & 0xFFFF
            cases.append([(A(0x24), 1, 8), (A(0x1C), 1, 7), (A(0x12), 2, 0), (A(0x0C), 4, y << 16),
                          (0xF72E, 2, limit)])
    cases = [[(w, s, v) if w != 'slots' else ('slots', 0, v) for w, s, v in c] for c in cases]
    return patched(base, out, routine, cases)

def buzzbomber(base, out, routine):
    """Distance to Sonic around the 96 px firing limit (both sides, on / off screen); firing
    with object RAM full / one slot free, facing either way."""
    st0 = load(base)
    a0 = struct.unpack('>I', st0[A_OFF:A_OFF + 4])[0] & 0xFFFF
    x0 = struct.unpack('>H', st0[RAM_OFF + a0 + 8:RAM_OFF + a0 + 10])[0]
    A = lambda off: ('+', off)
    cases = []
    move = [(A(0x24), 1, 2), (A(0x25), 1, 2), (A(0x32), 2, 0x20), (A(0x34), 1, 0), (A(0x10), 2, 0)]
    for dx in (-0x8000, -97, -96, -95, -1, 0, 1, 95, 96, 97, 0x7FFF):
        for render in (0x04, 0x84):
            cases.append(move + [(A(0x01), 1, render), (0xD008, 2, (x0 + dx) & 0xFFFF)])
    for occ in (lambda i: True, lambda i: i != 95, lambda i: False):
        for status in (0, 1):
            cases.append([(A(0x24), 1, 2), (A(0x25), 1, 0), (A(0x32), 2, 0), (A(0x34), 1, 2),
                          (A(0x22), 1, status), ('slots', 0, occ)])
    return patched(base, out, routine, cases)

def missile(base, out, routine):
    """Parent exploded or not (for the waiting and animating missile); the bottom limit;
    the never-set status bit 7 (unused explosion)."""
    A = lambda off: ('+', off)
    cases = []
    a0 = struct.unpack('>I', load(base)[A_OFF:A_OFF + 4])[0] & 0xFFFF
    parent = a0 + 0x40 if a0 < 0xEF00 else a0 - 0x40
    for rout in (0, 2):
        for pid in (0x22, 0x27, 0x26, 0x28):
            for delay in (0, 5):
                cases.append([(A(0x24), 1, rout), (A(0x32), 2, delay), (A(0x3C), 4, 0xFFFF0000 | parent),
                              (parent, 1, pid), (A(0x28), 1, 0)])
    for limit in (0x0000, 0x0300, 0xFF20):
        for dy in (-1, 0, 1, 2):
            y = (limit + 224 + dy) & 0xFFFF
            cases.append([(A(0x24), 1, 4), (A(0x12), 2, 0), (A(0x22), 1, 0), (A(0x0C), 4, y << 16),
                          (0xF72E, 2, limit)])
    for status in (0x80, 0x81):
        cases.append([(A(0x24), 1, 4), (A(0x22), 1, status)])
    for sub in (0, 1, 0x80):
        cases.append([(A(0x24), 1, 0), (A(0x32), 2, 0), (A(0x28), 1, sub), (A(0x22), 1, 0xFF)])
    return patched(base, out, routine, cases)

def with_field(paths, off, value):
    """The first state whose a0 object has byte `value` at `off` (else the first state)."""
    for p in paths:
        st = load(p)
        a0 = struct.unpack('>I', st[A_OFF:A_OFF + 4])[0] & 0xFFFF
        if st[RAM_OFF + a0 + off] == value:
            return p
    return paths[0]

def newtron(base, out, routine):
    """Sonic's distance around the 128 px limit (both sides, blue / green); the frame tests of
    the green Newtron (fire once, object RAM full / free); a floor sweep while moving on it;
    the drop at frame 4 with and without the green palette bit."""
    st0 = load(base)
    a0 = struct.unpack('>I', st0[A_OFF:A_OFF + 4])[0] & 0xFFFF
    x0 = struct.unpack('>H', st0[RAM_OFF + a0 + 8:RAM_OFF + a0 + 10])[0]
    y0 = struct.unpack('>H', st0[RAM_OFF + a0 + 0x0C:RAM_OFF + a0 + 0x0E])[0]
    A = lambda off: ('+', off)
    cases = []
    for dx in (-0x8000, -129, -128, -127, -1, 0, 1, 127, 128, 129, 0x7FFF):
        for sub in (0, 1):
            for second in (0, 2):
                cases.append([(A(0x24), 1, 2), (A(0x25), 1, second), (A(0x1A), 1, 0), (A(0x28), 1, sub),
                              (0xD008, 2, (x0 + dx) & 0xFFFF)])
    for frame in (0, 1, 2, 3):
        for fired in (0, 1):
            for occ in (lambda i: True, lambda i: False):
                for status in (0, 1):
                    cases.append([(A(0x24), 1, 2), (A(0x25), 1, 8), (A(0x1A), 1, frame), (A(0x32), 1, fired),
                                  (A(0x22), 1, status), ('slots', 0, occ)])
    for dy in range(-40, 41):
        cases.append([(A(0x24), 1, 2), (A(0x25), 1, 4), (A(0x0C), 2, (y0 + dy) & 0xFFFF)])
    for gfx in (0x049B, 0x249B):
        for dy in (-20, 0, 20):
            for status in (0, 1):
                cases.append([(A(0x24), 1, 2), (A(0x25), 1, 2), (A(0x1A), 1, 4), (A(0x02), 2, gfx),
                              (A(0x22), 1, status), (A(0x12), 2, 0x100), (A(0x0C), 2, (y0 + dy) & 0xFFFF)])
    n = patched(base, out, routine, cases)
    # floor sweep on a Newtron that is moving on the floor (any base state passed after it)
    floor = with_field(sys.argv[3:4] and sys.argv[4:] or [base], 0x25, 4)
    st0 = load(floor)
    a0 = struct.unpack('>I', st0[A_OFF:A_OFF + 4])[0] & 0xFFFF
    y0 = struct.unpack('>H', st0[RAM_OFF + a0 + 0x0C:RAM_OFF + a0 + 0x0E])[0]
    for dy in range(-40, 41):
        st = bytearray(st0)
        poke(st, a0 + 0x0C, struct.pack('>H', (y0 + dy) & 0xFFFF))
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    # the drop near that floor, so it lands (blue / green palette, facing either way);
    # a first version dropped from the air base and never landed (coverage report)
    for gfx in (0x049B, 0x249B):
        for status in (0, 1):
            for dy in range(-24, 4, 3):
                st = bytearray(st0)
                poke_b(st, a0 + 0x25, 2)
                poke_b(st, a0 + 0x1A, 4)
                poke(st, a0 + 0x02, struct.pack('>H', gfx))
                poke_b(st, a0 + 0x22, status)
                poke(st, a0 + 0x12, struct.pack('>H', 0x100))
                poke(st, a0 + 0x0C, struct.pack('>H', (y0 + dy) & 0xFFFF))
                save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
                n += 1
    return n

def collectring(base, out, routine):
    """Ring counts around 100 and 200 with every combination of the two extra-life flags."""
    cases = []
    for rings in (0, 98, 99, 100, 101, 198, 199, 200, 201, 998, 999, 0x7FFF, 0xFFFE, 0xFFFF):
        for flags in (0, 2, 4, 6, 0xF9, 0xFF):
            cases.append([(0xFE20, 2, rings), (0xFE1B, 1, flags), (0xFE12, 1, 0xFF if rings == 99 else 3)])
    return patched(base, out, routine, cases)

def rings(base, out, routine):
    """Ring groups: every subtype (count, spacing), collected bits, object RAM full / nearly
    full; spilled rings: ring counts around the 32 cap, object RAM full / nearly full."""
    A = lambda off: ('+', off)
    cases = []
    if routine == 'Rings':
        for sub in range(0x100):
            cases.append([(A(0x24), 1, 0), (A(0x28), 1, sub), (A(0x23), 1, 5), (0xFC07, 1, (sub * 37) & 0x7F)])
        for collected in (0x00, 0x01, 0x7E, 0x7F, 0x80, 0xFF):
            for occ in (lambda i: True, lambda i: i not in (10, 50), lambda i: False):
                cases.append([(A(0x24), 1, 0), (A(0x28), 1, 0x07), (A(0x23), 1, 9), (0xFC0B, 1, collected),
                              ('slots', 0, occ)])
    else:
        for n in (0, 1, 2, 31, 32, 33, 0xFFFF):
            for occ in (lambda i: True, lambda i: i not in range(0, 96, 7), lambda i: False):
                cases.append([(A(0x24), 1, 0), (0xFE20, 2, n), ('slots', 0, occ)])
        for t in (0, 1):
            for frame in range(4):
                cases.append([(A(0x24), 1, 2), (0xFEC6, 1, t), (0xFE0F, 1, frame), (A(0x12), 2, 0x100)])
    return patched(base, out, routine, cases)

HEIGHTMAP = 0x0100                  # synthetic heightmap for SolidObject_Heightmap ($FF0100)

def solid(base, out, routine, count, seed):
    """Sonic around a solid object / platform: positions on a grid that covers the box
    edges (from the d1 / d2 / d3 inputs), speeds of both signs and zero, his status bits
    (in air, on object, pushing), the object's standing / pushing / on-screen state, the
    lock / dying / debug flags, the object he was standing on before. For the heightmap
    entry, a random heightmap at $FF0100 in a2."""
    import random
    rng = random.Random(seed)
    st0 = load(base)
    reg = lambda st, r: struct.unpack('>I', st[(D_OFF if r[0] == 'd' else A_OFF) + 4 * int(r[1]):][:4])[0]
    a0 = reg(st0, 'a0') & 0xFFFF
    if a0 == 0xD000:
        a0 = 0xD800
    n = 0
    rng_rom = random.Random(seed + 1)
    extra = 0 if routine in ('Solid_ResetFloor', 'Plat_NoCheck') else count // 4
    for _ in range(count + extra):
        st = bytearray(st0)
        set_reg(st, 'a0', 0xFFFF0000 | a0)
        hw = rng.choice((0x1B, 0x13, 0x10, 0x0B, rng.randrange(1, 0x40)))
        hh = rng.choice((0x08, 0x10, 0x0E, rng.randrange(1, 0x30)))
        set_reg(st, 'd1', rng.getrandbits(16) << 16 | hw)
        set_reg(st, 'd2', rng.getrandbits(16) << 16 | hh)
        set_reg(st, 'd3', rng.getrandbits(16) << 16 | rng.choice((hh, hh + 1, rng.randrange(0, 0x30))))
        ox, oy = 0x1000 + rng.randrange(0, 0x100), 0x0300 + rng.randrange(0, 0x80)
        set_reg(st, 'd4', rng.getrandbits(16) << 16 | (ox + rng.randrange(-4, 5)) & 0xFFFF)
        set_reg(st, 'd0', rng.getrandbits(32))
        set_reg(st, 'd5', rng.getrandbits(32))
        # a1 on entry: Sonic for Solid_ResetFloor; otherwise any object slot (callers leave
        # whatever they used last), or in the extra states below an object's code address
        set_reg(st, 'a1', 0xFFFFD000 if routine in ('Solid_ResetFloor', 'Plat_NoCheck') else 0xFFFFD000 + 0x40 * rng.randrange(0, 0x80))
        if n >= count:
            # As ExecuteObjects leaves it: a1 = the object's code address in ROM. The off-screen
            # pushing path then writes obAnim(a1) into ROM, ignored and traced by the engine
            # (contract section 3). Own generator, so the first `count` states stay as they were.
            set_reg(st, 'a1', rng_rom.randrange(0x200, 0x70000) & ~1)
        sh = rng.choice((0x13, 0x0E))
        span_x, span_y = hw + 3, hh + sh + 8
        dx = rng.randrange(-span_x, span_x + 1)
        dy = rng.randrange(-span_y, span_y + 1)
        poke(st, a0 + 0x08, struct.pack('>H', ox))
        poke(st, a0 + 0x0C, struct.pack('>H', oy))
        poke_b(st, a0 + 0x01, rng.choice((0x84, 0x85, 0x04, 0x80, rng.getrandbits(8))))
        poke_b(st, a0 + 0x19, rng.choice((hw - 0x0B if hw > 0x0B else hw, hw, rng.randrange(0, 0x40))))
        poke_b(st, a0 + 0x22, rng.getrandbits(8) & 0x29)          # on object / pushing / flip
        poke_b(st, a0 + 0x25, rng.choice((0, 0, 2)))              # obSolid
        poke_b(st, a0 + 0x24, rng.choice((2, 4, 8)))
        poke(st, 0xD008, struct.pack('>H', (ox + dx) & 0xFFFF))
        poke(st, 0xD00C, struct.pack('>H', (oy + dy) & 0xFFFF))
        v = lambda: rng.choice((0, 0, 0x100, 0xFF00, 0x0800, 0xF800, rng.getrandbits(16)))
        poke(st, 0xD010, struct.pack('>H', v()))
        poke(st, 0xD012, struct.pack('>H', v()))
        poke(st, 0xD014, struct.pack('>H', v()))
        poke_b(st, 0xD016, sh)
        poke_b(st, 0xD022, rng.getrandbits(8) & 0x2F)             # in air, rolling, on object, pushing
        poke_b(st, 0xD024, rng.choice((2, 2, 2, 4, 6, 8)))
        poke_b(st, 0xD03D, rng.choice((0x20, 0x21, 0x40, rng.randrange(0, 0x80))))
        poke_b(st, 0xF7C8, rng.choice((0, 0, 0, 0x80, 0x01)))     # f_playerctrl
        poke(st, 0xFE08, struct.pack('>H', rng.choice((0, 0, 0, 0, 1))))
        if routine == 'SolidObject_Heightmap':
            set_reg(st, 'a2', 0xFFFF0000 | HEIGHTMAP)
            poke(st, HEIGHTMAP, bytes(rng.randrange(0, 0x20) for _ in range(0x40)))
        if routine in ('MvSonicOnPtfm', 'MvSonicOnPtfm2', 'ExitPlatform', 'ExitPlatform2'):
            set_reg(st, 'd2', rng.getrandbits(16) << 16 | (ox + rng.randrange(-8, 9)) & 0xFFFF)
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def springs(base, out, routine, count, seed):
    """Every subtype through Spring_Main; then each kind of spring (up / sideways / down,
    red / yellow, facing either way) in each of its routines with Sonic on a grid around it
    (on top, against a side, below), speeds of both signs, his status bits."""
    import random
    rng = random.Random(seed)
    st0 = load(base)
    a0 = struct.unpack('>I', st0[A_OFF:A_OFF + 4])[0] & 0xFFFF
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    for sub in range(0, 0x40, 2):            # odd subtypes index Spring_Powers at an odd address
        st = bytearray(st0)
        poke_b(st, a0 + 0x24, 0)
        poke_b(st, a0 + 0x28, sub)
        poke_b(st, a0 + 0x22, sub & 1)
        emit(st)
    kinds = [(0x00, 2), (0x02, 2), (0x10, 8), (0x12, 8), (0x20, 0x0E), (0x22, 0x0E)]
    for _ in range(count):
        sub, rout = rng.choice(kinds)
        rout = rng.choice((rout, rout, rout, rout + 2, rout + 4))
        st = bytearray(st0)
        ox, oy = 0x1000 + rng.randrange(0, 0x100), 0x0300 + rng.randrange(0, 0x80)
        poke_b(st, a0 + 0x24, rout)
        poke_b(st, a0 + 0x28, sub)
        poke(st, a0 + 0x30, struct.pack('>H', 0xF000 if not sub & 2 else 0xF600))
        poke(st, a0 + 0x08, struct.pack('>H', ox))
        poke(st, a0 + 0x0C, struct.pack('>H', oy))
        render = rng.choice((0x84, 0x85, 0x04))
        poke_b(st, a0 + 0x01, render)
        poke_b(st, a0 + 0x19, 8 if sub & 0x10 else 0x10)
        # Off screen with the pushing bit set, SolidObject's walk-jump write goes to obAnim(a1)
        # with a1 = the object's code address (left by ExecuteObjects): a ROM write, ignored
        # and traced by the engine (contract section 3), so both sides must make it.
        poke_b(st, a0 + 0x22, rng.getrandbits(8) & 0x2B)
        poke_b(st, a0 + 0x25, rng.choice((0, 0, 2)))
        poke(st, 0xF700, struct.pack('>H', (ox - 0xA0) & 0xFFFF))
        dx = rng.randrange(-0x24, 0x25)
        dy = rng.randrange(-0x30, 0x31)
        poke(st, 0xD008, struct.pack('>H', (ox + dx) & 0xFFFF))
        poke(st, 0xD00C, struct.pack('>H', (oy + dy) & 0xFFFF))
        v = lambda: rng.choice((0, 0x100, 0xFF00, 0x0400, 0xFC00, rng.getrandbits(16)))
        poke(st, 0xD010, struct.pack('>H', v()))
        poke(st, 0xD012, struct.pack('>H', v()))
        poke_b(st, 0xD016, rng.choice((0x13, 0x0E)))
        poke_b(st, 0xD022, rng.getrandbits(8) & 0x2F)
        poke_b(st, 0xD024, 2)
        poke_b(st, 0xF7C8, 0)
        poke(st, 0xFE08, b'\0\0')
        emit(st)
    return n

def spikes(base, out, routine, count, seed):
    """Every kind (upright / sideways, 1 / 3 / 6 spikes) and movement type through
    Spikes_Main; then each kind with Sonic on a grid around it, the movement timers,
    invincibility, Sonic already hurt or not."""
    import random
    rng = random.Random(seed)
    st0 = load(base)
    a0 = struct.unpack('>I', st0[A_OFF:A_OFF + 4])[0] & 0xFFFF
    config = [(0, 20), (1, 16), (2, 4), (3, 28), (4, 64), (5, 16)]
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    for hi in range(6):
        for lo in range(3):
            st = bytearray(st0)
            poke_b(st, a0 + 0x24, 0)
            poke_b(st, a0 + 0x28, hi << 4 | lo)
            emit(st)
    for _ in range(count):
        st = bytearray(st0)
        kind = rng.randrange(6)
        frame, width = config[kind]
        ox, oy = 0x1000 + rng.randrange(0, 0x100), 0x0300 + rng.randrange(0, 0x80)
        poke_b(st, a0 + 0x24, 2)
        poke_b(st, a0 + 0x28, rng.choice((0, 0, 1, 2)))
        poke_b(st, a0 + 0x1A, frame)
        poke_b(st, a0 + 0x19, width)
        poke(st, a0 + 0x08, struct.pack('>H', ox))
        poke(st, a0 + 0x0C, struct.pack('>H', oy))
        poke(st, a0 + 0x30, struct.pack('>H', ox))
        poke(st, a0 + 0x32, struct.pack('>H', oy))
        poke(st, a0 + 0x34, struct.pack('>H', rng.choice((0, 0x800, 0x1800, 0x2000, 0x1F00, 0x0700))))
        poke(st, a0 + 0x36, struct.pack('>H', rng.choice((0, 1))))
        poke(st, a0 + 0x38, struct.pack('>H', rng.choice((0, 0, 1, 2, 60))))
        render = rng.choice((0x84, 0x04, 0x86))
        poke_b(st, a0 + 0x01, render)
        poke_b(st, a0 + 0x22, rng.getrandbits(8) & (0x2B if render & 0x80 else 0x0B))
        poke_b(st, a0 + 0x25, rng.choice((0, 0, 2)))
        poke(st, 0xF700, struct.pack('>H', (ox - 0xA0) & 0xFFFF))
        dx = rng.randrange(-(width + 0x14), width + 0x15)
        dy = rng.randrange(-0x30, 0x31)
        poke(st, 0xD008, struct.pack('>H', (ox + dx) & 0xFFFF))
        poke(st, 0xD00C, struct.pack('>H', (oy + dy) & 0xFFFF))
        v = lambda: rng.choice((0, 0x100, 0xFF00, 0x0400, 0xFC00, rng.getrandbits(16)))
        poke(st, 0xD010, struct.pack('>H', v()))
        poke(st, 0xD012, struct.pack('>H', v()))
        poke_b(st, 0xD016, rng.choice((0x13, 0x0E)))
        poke_b(st, 0xD022, rng.getrandbits(8) & 0x2F)
        poke_b(st, 0xD024, rng.choice((2, 2, 2, 4, 6)))
        poke_b(st, 0xFE2D, rng.choice((0, 0, 0, 1)))       # v_invinc
        poke_b(st, 0xF7C8, 0)
        poke(st, 0xFE08, b'\0\0')
        emit(st)
    return n

def monitors(base, out, routine, count, seed):
    """Monitor: every routine and standing / falling state with Sonic on a grid around it
    (rolling or not, moving up or down), broken / unbroken respawn bits, object RAM full when
    it breaks. PowerUp: every type through Pow_Main and Pow_Checks, ring counts around 100 /
    200 with the extra-life flags, boss lock and air for the invincibility music, the delete
    timer."""
    import random
    rng = random.Random(seed)
    st0 = load(base)
    a0 = struct.unpack('>I', st0[A_OFF:A_OFF + 4])[0] & 0xFFFF
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    if routine == 'PowerUp':
        for t in range(10):
            for rout in (0, 2):
                for rings, flags in ((5, 0), (90, 0), (95, 2), (190, 2), (195, 6), (0xFFF8, 0)):
                    for lock, air in ((0, 30), (1, 30), (0, 12), (0, 13)):
                        if t != 5 and (lock, air) != (0, 30): continue
                        if t != 6 and (rings, flags) != (5, 0): continue
                        st = bytearray(st0)
                        poke_b(st, a0 + 0x24, rout)
                        poke_b(st, a0 + 0x1C, t)
                        poke(st, a0 + 0x12, struct.pack('>H', 0x0010 if rout == 2 else 0))
                        poke(st, 0xFE20, struct.pack('>H', rings))
                        poke_b(st, 0xFE1B, flags)
                        poke_b(st, 0xF7AA, lock)
                        poke(st, 0xFE14, struct.pack('>H', air))
                        emit(st)
        for tf in (0, 1, 2, 0x8000):
            st = bytearray(st0)
            poke_b(st, a0 + 0x24, 4)
            poke(st, a0 + 0x1E, struct.pack('>H', tf))
            emit(st)
        return n
    for bits in (0x00, 0x01, 0x80, 0x81):
        st = bytearray(st0)
        poke_b(st, a0 + 0x24, 0)
        poke_b(st, a0 + 0x23, 3)
        poke_b(st, 0xFC05, bits)
        emit(st)
    for occ in (lambda i: True, lambda i: i != 95, lambda i: i not in (10, 95), lambda i: False):
        st = bytearray(st0)
        poke_b(st, a0 + 0x24, 4)
        slots(st, occ)
        poke_b(st, a0, 0x26)
        emit(st)
    for _ in range(count):
        st = bytearray(st0)
        ox, oy = 0x1000 + rng.randrange(0, 0x100), 0x0300 + rng.randrange(0, 0x80)
        poke_b(st, a0 + 0x24, rng.choice((2, 2, 2, 6, 8)))
        poke_b(st, a0 + 0x25, rng.choice((0, 0, 0, 2, 4)))
        poke_b(st, a0 + 0x19, 0x0F)
        poke_b(st, a0 + 0x1C, rng.randrange(0, 10))
        poke(st, a0 + 0x08, struct.pack('>H', ox))
        poke(st, a0 + 0x0C, struct.pack('>H', oy))
        poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0, 0x100, 0x400))))
        poke_b(st, a0 + 0x22, rng.getrandbits(8) & 0x29)
        poke(st, 0xF700, struct.pack('>H', (ox - 0xA0) & 0xFFFF))
        poke(st, 0xD008, struct.pack('>H', (ox + rng.randrange(-0x24, 0x25)) & 0xFFFF))
        poke(st, 0xD00C, struct.pack('>H', (oy + rng.randrange(-0x30, 0x31)) & 0xFFFF))
        v = lambda: rng.choice((0, 0x100, 0xFF00, 0x0400, 0xFC00, rng.getrandbits(16)))
        poke(st, 0xD010, struct.pack('>H', v()))
        poke(st, 0xD012, struct.pack('>H', v()))
        poke_b(st, 0xD016, rng.choice((0x13, 0x0E)))
        poke_b(st, 0xD01C, rng.choice((0, 1, 2, 2)))          # Sonic's animation: rolling = 2
        poke_b(st, 0xD022, rng.getrandbits(8) & 0x2F)
        poke_b(st, 0xD024, rng.choice((2, 2, 2, 6)))
        poke_b(st, 0xD03D, rng.choice((0x20, 0x21, rng.randrange(0, 0x60))))
        poke_b(st, 0xF7C8, rng.choice((0, 0, 0, 0x80)))
        poke(st, 0xFE08, struct.pack('>H', rng.choice((0, 0, 0, 0, 1))))
        emit(st)
    return n

def objposload(base, out, routine, count, seed):
    """OPL_Main with the camera at several places (near the left boundary, far into the
    level); OPL_Next with the camera one or more windows left / right of the last position,
    object RAM full / nearly full / free, random respawn flags (already-loaded objects)."""
    import random
    rng = random.Random(seed)
    st0 = load(base)
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    for x in (0, 0x7F, 0x80, 0xFF, 0x100, 0x17F, 0x180, 0x200, 0x800, 0x1000, 0x1800, 0x2000):
        st = bytearray(st0)
        poke_b(st, 0xF76C, 0)
        poke(st, 0xF700, struct.pack('>H', x))
        emit(st)
    occs = (lambda i: True, lambda i: i not in (3, 60), lambda i: False, None)
    for _ in range(count):
        st = bytearray(st0)
        poke_b(st, 0xF76C, 2)
        prev = struct.unpack('>H', st[RAM_OFF + 0xF76E:RAM_OFF + 0xF770])[0]
        cam = (prev + rng.choice((-0x100, -0x80, 0x80, 0x100, 0, -0x80, 0x80))) & 0xFFFF
        poke(st, 0xF700, struct.pack('>H', (cam + rng.randrange(0, 0x80)) & 0xFFFF))
        occ = rng.choice(occs)
        if occ is not None:
            slots(st, occ)
        for k in range(rng.randrange(0, 6)):
            poke_b(st, 0xFC02 + rng.randrange(0, 0x60), rng.choice((0x80, 0x81, 0x01)))
        emit(st)
    return n

def react(base, out, routine, count, seed):
    """ReactToItem: one object of each collision kind (ring, monitor, badnik, boss, hurting,
    Caterkiller / Yadrin / bumper / pole) on a grid around Sonic, the other level objects
    off screen; Sonic rolling or not, ducking frame, speeds, flashing time around 90,
    invincibility, shield, rings, combo counter, debug flags, underwater. HurtSonic /
    KillSonic: the same Sonic states with a2 = an object of each kind (spikes, harpoon...)."""
    import random
    rng = random.Random(seed)
    st0 = load(base)
    n = 0
    kinds = (0x47, 0x46, 0x06, 0x08, 0x09, 0x0C, 0x0F, 0x87, 0x8B, 0xCB, 0xCC, 0xD7, 0xE1, 0xC1,
             0x86, 0x48, 0x01, 0x24)
    for _ in range(count):
        st = bytearray(st0)
        sx, sy = 0x1000 + rng.randrange(0, 0x100), 0x0300 + rng.randrange(0, 0x80)
        poke(st, 0xD008, struct.pack('>H', sx))
        poke(st, 0xD00C, struct.pack('>H', sy))
        poke_b(st, 0xD016, rng.choice((0x13, 0x0E)))
        poke_b(st, 0xD01A, rng.choice((0x39, 0x39, 0x01, rng.getrandbits(8))))   # fr_Duck
        poke_b(st, 0xD01C, rng.choice((2, 2, 0, 1, 0x1A)))                       # id_Roll
        v = lambda: rng.choice((0, 0x100, 0xFF00, 0x0400, 0xFC00, rng.getrandbits(16)))
        poke(st, 0xD010, struct.pack('>H', v()))
        poke(st, 0xD012, struct.pack('>H', v()))
        poke_b(st, 0xD022, rng.getrandbits(8) & 0x4F)
        poke_b(st, 0xD024, 2)
        poke(st, 0xD030, struct.pack('>H', rng.choice((0, 0, 0, 1, 89, 90, 91, 120))))
        poke_b(st, 0xFE2D, rng.choice((0, 0, 0, 1)))                              # v_invinc
        poke_b(st, 0xFE2C, rng.choice((0, 0, 1)))                                 # v_shield
        poke(st, 0xFE20, struct.pack('>H', rng.choice((0, 0, 5, 100))))
        poke(st, 0xF7D0, struct.pack('>H', rng.choice((0, 2, 4, 6, 8, 30, 32, 34))))  # v_itembonus
        poke(st, 0xFFFA, struct.pack('>H', rng.choice((0, 0, 0, 1))))           # f_debugmode
        poke(st, 0xFE08, struct.pack('>H', rng.choice((0, 0, 0, 0, 1))))       # v_debuguse
        for i in range(0x60):
            poke_b(st, 0xD801 + 0x40 * i, 0)                                    # all off screen
        slot = 0xD800 + 0x40 * rng.randrange(0, 0x60)
        kind = rng.choice(kinds)
        poke_b(st, slot, rng.choice((0x25, 0x26, 0x40, 0x36, 0x16, 0x3D)))
        poke_b(st, slot + 0x01, 0x84 | rng.choice((0, 1)))
        poke_b(st, slot + 0x20, kind)
        poke_b(st, slot + 0x21, rng.choice((0, 0, 1, 2)))                       # boss hits
        poke_b(st, slot + 0x22, rng.getrandbits(1))
        poke_b(st, slot + 0x25, rng.choice((0, 0, 2)))
        poke(st, slot + 0x08, struct.pack('>H', (sx + rng.randrange(-0x30, 0x31)) & 0xFFFF))
        poke(st, slot + 0x0C, struct.pack('>H', (sy + rng.randrange(-0x30, 0x31)) & 0xFFFF))
        set_reg(st, 'a0', 0xFFFFD000)
        set_reg(st, 'a2', 0xFFFF0000 | slot)
        set_reg(st, 'a1', 0xFFFFD000 + 0x40 * rng.randrange(0, 0x80))
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    if routine == 'ReactToItem':
        # Yadrin ($CC): Sonic's depth into its top around the 8 px limit of the spiked part,
        # and across the 24 px spiked section, facing either way
        for dy in range(-0x24, -0x0C):
            for dx in (-0x18, -0x10, -8, -4, 0, 4, 8, 0x10):
                for flip in (0, 1):
                    st = bytearray(st0)
                    for i in range(0x60):
                        poke_b(st, 0xD801 + 0x40 * i, 0)
                    poke(st, 0xD008, struct.pack('>H', 0x1000))
                    poke(st, 0xD00C, struct.pack('>H', 0x0300))
                    poke_b(st, 0xD016, 0x13)
                    poke_b(st, 0xD01A, 1)
                    poke_b(st, 0xD01C, rng.choice((0, 2)))
                    poke(st, 0xD030, b'\0\0')
                    poke_b(st, 0xFE2D, 0)
                    poke(st, 0xFE08, b'\0\0')
                    poke_b(st, slot, 0x50)
                    poke_b(st, slot + 0x01, 0x84)
                    poke_b(st, slot + 0x20, 0xCC)
                    poke_b(st, slot + 0x21, 0)
                    poke_b(st, slot + 0x22, flip)
                    poke(st, slot + 0x08, struct.pack('>H', 0x1000 + dx))
                    poke(st, slot + 0x0C, struct.pack('>H', 0x0300 - dy))
                    set_reg(st, 'a0', 0xFFFFD000)
                    save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
                    n += 1
    return n

def sonic_roll(base, out, routine):
    """Boundary sweeps for Sonic rolling on the ground, from a captured state of Sonic on the
    floor: ground speeds around 0 with no pad (friction across the sign change, standing up
    when the speed reaches 0), with left / right held (deceleration across the sign change to
    -$80 / $80), around both $1000 caps of the X speed at several angles, with the D-pad lock
    and the water slide flag, and odd speed constants (rounding of the halving shifts).
    Written as -edgeb files."""
    st0 = load(base)
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edgeb%04d.nmds' % (out, routine, n), st)
        n += 1
    def roll(st, pad, inertia, angle=0, lock=0, slide=0, consts=(0x600, 0xC, 0x80)):
        poke_b(st, 0xF602, pad)
        poke(st, 0xD014, struct.pack('>H', inertia & 0xFFFF))
        poke_b(st, 0xD026, angle)
        poke(st, 0xD03E, struct.pack('>H', lock))
        poke_b(st, 0xF7CA, slide)
        poke(st, 0xF760, struct.pack('>HHH', *consts))
        poke_b(st, 0xD022, 0x04)                         # rolling, on the ground
        poke_b(st, 0xD016, 28 // 2)
        poke_b(st, 0xD017, 14 // 2)
    for v in range(-16, 17):                             # friction (acc / 2 = 6)
        for consts in ((0x600, 0xC, 0x80), (0x601, 0xD, 0x83), (0xC00, 0x18, 0x80)):
            st = bytearray(st0)
            roll(st, 0, v, consts=consts)
            emit(st)
    for v in range(0, 0x48, 2):                          # deceleration (dec / 4 = $20)
        for pad, sign in ((4, 1), (8, -1), (0xC, 1), (0xC, -1)):
            st = bytearray(st0)
            roll(st, pad, sign * v)
            emit(st)
    for v in list(range(0xFF0, 0x1012, 2)) + [0x7FFF, 0x8000, 0xC00]:   # X speed caps
        for angle in (0, 0x80, 0x10, 0xF0, 0x40):
            for sign in (1, -1):
                st = bytearray(st0)
                roll(st, 0, sign * v, angle=angle)
                emit(st)
    for lock in (0, 1, 30):
        for slide in (0, 1):
            for pad in (0, 4, 8, 0xC):
                for v in (0, 1, -1, 0x400, -0x400):
                    st = bytearray(st0)
                    roll(st, pad, v, lock=lock, slide=slide)
                    emit(st)
    return n

def sonic_air(base, out, routine):
    """Boundary sweeps from a captured state of Sonic (in a0): Sonic_Roll (ground speeds
    around $80 both ways, pad combinations, already rolling, water slide), Sonic_JumpHeight
    (Y speeds around the -$400 / -$200 jump caps with the buttons held or not, around -$FC0
    when not jumping), Sonic_JumpDirection (X speeds around the top speed both ways, the
    air drag threshold at Y = -$400 and its zero result, the camera shift around $60, the
    roll-jump lock), Sonic_LevelBound (X across both side limits with and without the boss
    lock, Y across the bottom limit, SBZ2 around X = $2000). Written as -edgeb files."""
    st0 = load(base)
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edgeb%04d.nmds' % (out, routine, n), st)
        n += 1
    w = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    def sonic(st, status):
        set_reg(st, 'a0', 0xFFFFD000)
        poke_b(st, 0xD022, status)
        poke_b(st, 0xF7CA, 0)
        poke(st, 0xF760, struct.pack('>HHH', 0x600, 0xC, 0x80))
    if routine == 'Sonic_Roll':
        for v in range(0x7C, 0x85):
            for sign in (1, -1):
                for pad in (2, 0, 6, 0xA, 0xE, 0x42):
                    for status in (0, 4):
                        st = bytearray(st0)
                        sonic(st, status)
                        w(st, 0xD014, sign * v)
                        poke_b(st, 0xF602, pad)
                        emit(st)
        for slide in (0, 1):
            for v in (0, 0x80, 0x200, -0x200, 0x8000):
                st = bytearray(st0)
                sonic(st, 0)
                poke_b(st, 0xF7CA, slide)
                w(st, 0xD014, v)
                poke_b(st, 0xF602, 2)
                emit(st)
    elif routine == 'Sonic_JumpHeight':
        for cap in (-0x400, -0x200):
            for d in range(-3, 4):
                for pad in (0, 0x10, 0x20, 0x40, 0x0F):
                    st = bytearray(st0)
                    sonic(st, 0x03 | (0x40 if cap == -0x200 else 0))
                    poke_b(st, 0xD03C, 1)
                    w(st, 0xD012, cap + d)
                    poke_b(st, 0xF602, pad)
                    emit(st)
        for v in (-0xFC2, -0xFC1, -0xFC0, -0xFBF, -0x8000, 0x7FFF, 0, 0xFC0, 0x1000):
            for j in (0, 1):
                st = bytearray(st0)
                sonic(st, 0x01)
                poke_b(st, 0xD03C, j)
                w(st, 0xD012, v)
                poke_b(st, 0xF602, 0)
                emit(st)
    elif routine == 'Sonic_JumpDirection':
        for v in list(range(0x5E8, 0x618, 4)) + [0x7FF0, 0x8000]:
            for sign in (1, -1):
                for pad in (4, 8, 0xC, 0):
                    st = bytearray(st0)
                    sonic(st, 0x03)
                    w(st, 0xD010, sign * v)
                    w(st, 0xD012, 0x100)
                    poke_b(st, 0xF602, pad)
                    emit(st)
        for vy in (-0x401, -0x400, -0x3FF, -1, 0, 0x100):
            for vx in (0, 0x1F, 0x20, 0x21, -1, -2, -0x1F, -0x20, -0x21, 0x3F, 0x40, -0x40, 0x7FFF, -0x8000):
                st = bytearray(st0)
                sonic(st, 0x03)
                w(st, 0xD010, vx)
                w(st, 0xD012, vy)
                poke_b(st, 0xF602, 0)
                emit(st)
        for ls in (0x5C, 0x5E, 0x60, 0x62, 0x64, 0, 0xC8):
            for status in (0x03, 0x13):
                st = bytearray(st0)
                sonic(st, status)
                w(st, 0xF73E, ls)
                poke_b(st, 0xF602, 0xC)
                emit(st)
    elif routine == 'Sonic_LevelBound':
        left, right = 0x100, 0x1000
        for lock in (0, 1):
            for x, vx in [(left + 16 + d, 0) for d in range(-2, 3)] + \
                         [(left + 17, -0x100), (left + 17, -0x101), (left + 16, 0x100)] + \
                         [(right + 296 + (0 if lock else 64) + d, 0) for d in range(-2, 3)] + \
                         [(right + 359, 0x100), (right + 359, 0xFF), (0xFFFF, 0x100), (0, -0x100)]:
                st = bytearray(st0)
                sonic(st, 0x03)
                w(st, 0xF728, left)
                w(st, 0xF72A, right)
                poke_b(st, 0xF7AA, lock)
                w(st, 0xD008, x)
                w(st, 0xD00A, 0x8000)
                w(st, 0xD010, vx)
                w(st, 0xF72E, 0x300)
                w(st, 0xD00C, 0x300)
                emit(st)
        for zone in (0x0000, 0x0501, 0x0500, 0x0502):
            for x in (0x1FFF, 0x2000, 0x2001):
                for y in (0x300 + 224 - 1, 0x300 + 224, 0x300 + 224 + 1, 0x7FFF, 0x8000):
                    st = bytearray(st0)
                    sonic(st, 0x03)
                    w(st, 0xF728, 0)
                    w(st, 0xF72A, 0x3000)
                    w(st, 0xD008, x)
                    w(st, 0xD010, 0)
                    w(st, 0xF72E, 0x300)
                    w(st, 0xD00C, y)
                    w(st, 0xFE10, zone)
                    emit(st)
    return n

def sonic_floor(out, routine, bases):
    """Boundary sweeps for Sonic_Floor from captured landings (one flat floor, two steep
    slopes): Sonic's Y around the floor he landed on, pixel by pixel (across the
    floor, the ceiling and the landing depth limit -(fall speed + 8)) at several fall speeds,
    including $FBF-$FC1 around the steep-slope cap; the
    direction of motion around the four 45-degree boundaries of CalcAngle's quadrants; X
    around the captured position (side walls). Written as -edgeb files."""
    import math
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edgeb%04d.nmds' % (out, routine, n), st)
        n += 1
    w = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    # The bases are states captured at Sonic_ResetOnFloor, i.e. just after a landing: Sonic
    # sits on the floor, whose angle is in obAngle. Keep one flat and two steep landings.
    flat = [b for b in bases if (load(b)[RAM_OFF + 0xD026] + 0x20) & 0x40 == 0][:1]
    steep = [b for b in bases if (load(b)[RAM_OFF + 0xD026] + 0x20) & 0x40][:2]
    for base in flat + steep:
        st0 = load(base)
        sx = struct.unpack('>H', st0[RAM_OFF + 0xD008:RAM_OFF + 0xD00A])[0]
        sy = struct.unpack('>H', st0[RAM_OFF + 0xD00C:RAM_OFF + 0xD00E])[0]
        for dy in range(-24, 25):
            for vx, vy in ((0, 0x100), (0, 0x400), (0, 0x800), (0x200, 0xF00), (0, -0x400), (0x600, 0x80),
                           (-0x600, 0x80), (0, 0xFBF), (0, 0xFC0), (0, 0xFC1)):
                st = bytearray(st0)
                set_reg(st, 'a0', 0xFFFFD000)
                w(st, 0xD00C, sy + dy)
                w(st, 0xD010, vx)
                w(st, 0xD012, vy)
                emit(st)
        for k in range(32):
            a = (k + 0.5 if k % 2 else k) * math.pi / 16
            for speed in (0x100, 0x700):
                for dy in (-8, 0, 8):
                    st = bytearray(st0)
                    set_reg(st, 'a0', 0xFFFFD000)
                    w(st, 0xD00C, sy + dy)
                    w(st, 0xD010, int(speed * math.cos(a)))
                    w(st, 0xD012, int(speed * math.sin(a)))
                    emit(st)
        for dx in range(-16, 17, 4):
            for vx in (0x400, -0x400):
                st = bytearray(st0)
                set_reg(st, 'a0', 0xFFFFD000)
                w(st, 0xD008, sx + dx)
                w(st, 0xD010, vx)
                w(st, 0xD012, 0x100)
                emit(st)
    return n

def sonic_hurt(out, routine, bases):
    """Boundary sweeps for Sonic hurt / dying / waiting to restart. The first base is a state
    of Sonic's object; the others are captured landings (Sonic_ResetOnFloor), used to land a
    hurt Sonic. Sweeps: Y across the hurt kill line limitbtm2 + 224 (unsigned: also near 0,
    FixBugs = 0) and the death line limitbtm2 + $100; lives 0 / 1 / 2 x time over; restart
    time 0 / 1 / 2; underwater gravity; a hurt Sonic just above each captured floor."""
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edgeb%04d.nmds' % (out, routine, n), st)
        n += 1
    w = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    st0 = load(bases[0])
    def sonic(st, rout, status=0x02):
        set_reg(st, 'a0', 0xFFFFD000)
        poke_b(st, 0xD024, rout)
        poke_b(st, 0xD022, status)
        w(st, 0xF72E, 0x300)
    hurt = routine in ('Sonic_Hurt', 'Sonic_HurtStop')
    rout = {'Sonic_Hurt': 4, 'Sonic_HurtStop': 4, 'Sonic_Death': 6, 'Sonic_HandleDeath': 6}.get(routine, 8)
    if routine == 'Sonic_ResetLevel':
        for t in (0, 1, 2, 60, 0xFFFF):
            for restart in (0, 1):
                st = bytearray(st0)
                sonic(st, 8)
                w(st, 0xD03A, t)
                w(st, 0xFE02, restart)
                emit(st)
        return n
    line = 0x300 + (224 if hurt else 0x100)
    for y in [line + d for d in range(-3, 4)] + [0, 1, 0x7FFF, 0x8000, 0xFFFF]:
        for vy in (0, 0x100, -0x400):
            for status in (0x02, 0x42):
                st = bytearray(st0)
                sonic(st, rout, status)
                w(st, 0xD00C, y)
                w(st, 0xD012, vy)
                emit(st)
    if not hurt:
        for lives in (0, 1, 2, 0xFF):
            for timeover in (0, 1):
                for lifecount in (0, 0xFF):
                    st = bytearray(st0)
                    sonic(st, 6)
                    w(st, 0xD00C, line + 1)
                    poke_b(st, 0xFE12, lives)
                    poke_b(st, 0xFE1A, timeover)
                    poke_b(st, 0xFE1C, lifecount)
                    emit(st)
        return n
    for base in bases[1:]:                   # land a hurt Sonic on captured floors
        lst = load(base)
        sy = struct.unpack('>H', lst[RAM_OFF + 0xD00C:RAM_OFF + 0xD00E])[0]
        for dy in range(-12, 13):
            for vy in (0x100, 0x400, -0x100):
                st = bytearray(lst)
                sonic(st, 4)
                w(st, 0xF72E, 0x700)                 # keep the kill lines below Sonic
                w(st, 0xD00C, sy + dy)
                w(st, 0xD012, vy)
                w(st, 0xD010, 0x80)
                emit(st)
    return n

def sonic_gfx(base, out, routine):
    """Boundary sweeps for Sonic's animation and graphics: Sonic_Animate with every
    animation (0-30) at every script position up to 16 with the timer at 0 and 1, the walk /
    run angles every 8 with both flips and speeds around $600, the roll speeds around $600,
    pushing; Sonic_LoadGfx with every frame (0-87), changed and unchanged;
    Sonic_RecordPosition at every tracking index. Written as -edgeb files."""
    st0 = load(base)
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edgeb%04d.nmds' % (out, routine, n), st)
        n += 1
    w = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    def sonic(st):
        set_reg(st, 'a0', 0xFFFFD000)
    if routine == 'Sonic_Animate':
        for anim in range(31):
            for frame in range(16):
                for timer in (0, 1):
                    st = bytearray(st0)
                    sonic(st)
                    poke_b(st, 0xD01C, anim)
                    poke_b(st, 0xD01D, anim)
                    poke_b(st, 0xD01B, frame)
                    poke_b(st, 0xD01E, timer)
                    emit(st)
        for angle in range(0, 0x100, 8):
            for status in (0, 1, 0x20, 0x21):
                for v in (0x5FF, 0x600, -0x600, -0x601, 0x100, 0x7FF, 0x800, 0x900):
                    st = bytearray(st0)
                    sonic(st)
                    poke_b(st, 0xD01C, 0)
                    poke_b(st, 0xD01D, 0)
                    poke_b(st, 0xD01E, 0)
                    poke_b(st, 0xD026, angle)
                    poke_b(st, 0xD022, status)
                    w(st, 0xD014, v)
                    emit(st)
        for anim in (2, 3):                  # roll, roll2
            for v in (0x5FF, 0x600, -0x600, -0x601, 0, 0x3FF, 0x400, 0x401, 0x7FFF, -0x8000):
                for status in (0, 1):
                    st = bytearray(st0)
                    sonic(st)
                    poke_b(st, 0xD01C, anim)
                    poke_b(st, 0xD01D, anim)
                    poke_b(st, 0xD01E, 0)
                    poke_b(st, 0xD022, status)
                    w(st, 0xD014, v)
                    emit(st)
    elif routine == 'Sonic_LoadGfx':
        for frame in range(88):
            for same in (0, 1):
                st = bytearray(st0)
                sonic(st)
                poke_b(st, 0xD01A, frame)
                poke_b(st, 0xF766, frame if same else (frame + 1) % 88)
                emit(st)
    else:
        for pos in range(0, 0x100, 4):
            st = bytearray(st0)
            sonic(st)
            w(st, 0xF7A8, pos)
            emit(st)
    return n

def sonic_loops(base, out, routine):
    """Boundary sweeps: Sonic_Loops with the chunk under Sonic set to each loop / roll tunnel
    id (and another), X's low byte around 44 and 224, angles 0 / 1 / $80 / $81 / $FF, the
    looping bit, in the air, zones GHZ / SLZ / other; Sonic_Water across the water line in
    LZ (and outside LZ), in and out of the water, Y speeds that shift to 0, around -$1000.
    Written as -edgeb files."""
    st0 = load(base)
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edgeb%04d.nmds' % (out, routine, n), st)
        n += 1
    w = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    if routine == 'Sonic_Loops':
        ids = (0x10, 0x11, 0x12, 0x13, 0x20)
        for zone in (0, 3, 1):
            for k, chunk in enumerate(ids):
                for xl in (0, 43, 44, 45, 0x80, 223, 224, 225, 0xFF):
                    for angle, looping, air in ((0, 0, 0), (1, 0, 0), (0x80, 0, 0), (0x81, 0, 0), (0xFF, 0, 0),
                                                (0x80, 0x40, 0), (0x81, 0x40, 0), (0, 0x40, 2), (1, 0, 2)):
                        st = bytearray(st0)
                        set_reg(st, 'a0', 0xFFFFD000)
                        poke_b(st, 0xFE10, zone)
                        x, y = 0x0300 | xl, 0x0280
                        w(st, 0xD008, x)
                        w(st, 0xD00C, y)
                        poke(st, 0xF7AC, bytes(ids[:4]))
                        poke_b(st, 0xA400 + ((y >> 1) & 0x380) + ((x >> 8) & 0x7F), chunk)
                        poke_b(st, 0xD026, angle)
                        poke_b(st, 0xD001, (st0[RAM_OFF + 0xD001] & ~0x40) | looping)
                        poke_b(st, 0xD022, air)
                        emit(st)
    else:
        for zone in (1, 0):
            for dy in (-1, 0, 1):
                for under in (0, 0x40):
                    for vx, vy in ((0x100, 0x100), (0, 3), (0, 1), (0, -0x900), (0, -0x7FF), (0, -0x800), (0, -0x801), (0x80, 0)):
                        st = bytearray(st0)
                        set_reg(st, 'a0', 0xFFFFD000)
                        poke_b(st, 0xFE10, zone)
                        w(st, 0xF646, 0x400)
                        w(st, 0xD00C, 0x400 + dy)
                        poke_b(st, 0xD022, under)
                        w(st, 0xD010, vx)
                        w(st, 0xD012, vy)
                        emit(st)
    return n

def sonic_modes(base, out, routine):
    """Boundary sweeps for Sonic's object entry, control and display: every routine (0-8) and
    debug mode for SonicPlayer; debug cheat x B, control lock, player control bits 0 / 7,
    wind tunnel x animation, each of the four modes, jump buttons x underwater / rolling for
    Sonic_Control and the modes; flash time 0-16, invincibility time 0-2 x boss lock x air
    11 / 12 x zone (SBZ3 too), speed shoe time 0-2 for Sonic_Display. Written as -edgeb."""
    st0 = load(base)
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edgeb%04d.nmds' % (out, routine, n), st)
        n += 1
    w = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    def sonic(st, rout=2):
        set_reg(st, 'a0', 0xFFFFD000)
        poke_b(st, 0xD024, rout)
        w(st, 0xFE08, 0)                     # v_debuguse
        w(st, 0xFFFA, 0)                     # f_debugmode
    if routine == 'SonicPlayer':
        for rout in (0, 2, 4, 6, 8):
            for dbg in (0, 1):
                st = bytearray(st0)
                sonic(st, rout)
                w(st, 0xFE08, dbg)
                emit(st)
    elif routine == 'Sonic_Display':
        for flash in range(17):
            st = bytearray(st0)
            sonic(st)
            w(st, 0xD030, flash)
            emit(st)
        for t in (0, 1, 2):
            for lock in (0, 1):
                for air in (11, 12, 30):
                    for za in (0x000, 0x100, 0x103, 0x500, 0x200):
                        for inv in (0, 1):
                            st = bytearray(st0)
                            sonic(st)
                            poke_b(st, 0xFE2D, inv)
                            w(st, 0xD032, t)
                            poke_b(st, 0xF7AA, lock)
                            w(st, 0xFE14, air)
                            w(st, 0xFE10, za)
                            emit(st)
        for t in (0, 1, 2):
            for shoes in (0, 1):
                st = bytearray(st0)
                sonic(st)
                poke_b(st, 0xFE2E, shoes)
                w(st, 0xD034, t)
                emit(st)
    else:
        for status in (0, 2, 4, 6, 0x40, 0x44, 0x04):
            for press in (0, 0x10, 0x20, 0x40, 0x70, 0x0F):
                for extra in range(4 if routine == 'Sonic_Control' else 1):
                    st = bytearray(st0)
                    sonic(st)
                    poke_b(st, 0xD022, status)
                    poke_b(st, 0xF603, press)
                    poke_b(st, 0xF605, press)
                    if extra == 1:
                        w(st, 0xFFFA, 1)     # debug cheat on
                    elif extra == 2:
                        poke_b(st, 0xF7CC, 1)    # controls locked
                        poke_b(st, 0xF7C8, 0x81)
                    elif extra == 3:
                        poke_b(st, 0xF7C7, 1)    # wind tunnel
                        poke_b(st, 0xD01C, status & 1)
                        poke_b(st, 0xF7C8, 0x01)
                    emit(st)
    return n

def sonic_move(base, out, routine):
    """Boundary sweeps for Sonic's ground movement, from a captured state of Sonic on the
    floor: ground speeds across the skid limit ($400 after deceleration, both directions);
    Sonic's offset across both balance edges of an object he stands on; Sonic's height
    across the 12 px floor distance of the balance check. Written as -edgeb files (the
    random geometry states are -edge)."""
    st0 = load(base)
    sy = struct.unpack('>H', st0[RAM_OFF + 0xD00C:RAM_OFF + 0xD00E])[0]
    sx = struct.unpack('>H', st0[RAM_OFF + 0xD008:RAM_OFF + 0xD00A])[0]
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edgeb%04d.nmds' % (out, routine, n), st)
        n += 1
    def ground(st, pad, inertia):
        poke_b(st, 0xF602, pad)
        poke(st, 0xD014, struct.pack('>H', inertia & 0xFFFF))
        poke_b(st, 0xD026, 0)
        poke(st, 0xD03E, b'\0\0')
        poke_b(st, 0xF7CA, 0)
        poke(st, 0xF760, struct.pack('>HHH', 0x600, 0xC, 0x80))
    for v in range(0x440, 0x5C0, 0x10):                 # skid: (v - $80) & $FF00 around $400
        for d in (1, -1):
            st = bytearray(st0)
            ground(st, 4 if d > 0 else 8, d * v)
            emit(st)
    for w in (0x10, 0x20):                               # balance on an object
        for dx in range(-w - 4, w + 5):
            for flip in (0, 0x80):
                st = bytearray(st0)
                ground(st, 0, 0)
                poke_b(st, 0xD022, 0x08)                 # on an object
                poke_b(st, 0xD03D, 1 + 0x20)
                poke_b(st, 0xD800 + 0x40 + 0x19, w)
                poke_b(st, 0xD800 + 0x40 + 0x22, flip)
                poke(st, 0xD800 + 0x40 + 0x08, struct.pack('>H', (sx - dx) & 0xFFFF))
                emit(st)
    for dy in range(-20, 21):                            # balance at a floor edge
        for r, l in ((3, 0), (0, 3), (0, 0)):
            st = bytearray(st0)
            ground(st, 0, 0)
            poke_b(st, 0xD022, 0)
            poke(st, 0xD00C, struct.pack('>H', (sy + dy) & 0xFFFF))
            poke_b(st, 0xD036, r)
            poke_b(st, 0xD037, l)
            emit(st)
    return n

def build_sprites(base, out, routine):
    """BuildSprites: synthetic queues of objects with synthetic mappings (in RAM, in level
    object slots $FFE800-$FFEFFF, which no queued object uses): every screen edge for both
    height modes, screen coordinates, raw mappings, blank frames, every piece size and the
    flips, X wrapping to 0, the sprite limit (mid-object and exactly at the end), deleted
    objects in the queue, queue lengths up to the layer's capacity."""
    import random
    rng = random.Random(1700)
    st0 = load(base)
    MAP, RAW = 0xE800, 0xEC00
    # mappings: frame 0 blank, 1: one piece, 2: 16 pieces (every size), 3: 81 pieces,
    # 4: X offset that wraps to 0 for X = $80 (offset $80 - $80... see below)
    frames = [[], [(0xF0, 0x05, 0x0012, 0xF8)],
              [(rng.randrange(256), sz, rng.randrange(0x10000), rng.randrange(256)) for sz in range(16)],
              [(rng.randrange(256), rng.randrange(16), rng.randrange(0x10000), rng.randrange(256)) for _ in range(81)],
              [(0x00, 0x00, 0x0000, 0x00), (0x80, 0x0F, 0xFFFF, 0x7F), (0x7F, 0x0A, 0x8000, 0x80)]]
    table, body = b'', b''
    off = 2 * len(frames)
    for f in frames:
        table += struct.pack('>H', off + len(body))
        body += bytes([len(f)]) + b''.join(struct.pack('>BBHB', y, sz, t, x) for y, sz, t, x in f)
    st0[RAM_OFF + MAP:RAM_OFF + MAP + len(table + body)] = table + body
    st0[RAM_OFF + RAW:RAM_OFF + RAW + 5] = struct.pack('>BBHB', 0xF8, 0x0F, 0x07FF, 0xF0)
    for l in range(8):                                   # empty queues
        poke(st0, QUEUE + 0x80 * l, b'\0\0')
    n = 0
    def emit(objs, cam=(0x1000, 0x0400), layer=0, ids=None):
        """objs: list of dicts (render, x, y, sy, wid, hgt, frame, gfx, map)."""
        nonlocal n
        st = bytearray(st0)
        poke(st, 0xF700, struct.pack('>H', cam[0]))
        poke(st, 0xF704, struct.pack('>H', cam[1]))
        q = b''
        for i, o in enumerate(objs):
            a = 0xD040 + SLOT * i
            poke(st, a, bytes([o.get('id', 0x25), o['render']]))
            poke(st, a + 2, struct.pack('>HI', o.get('gfx', 0x26BC), 0xFF0000 | o.get('map', MAP)))
            poke(st, a + 8, struct.pack('>HHH', o.get('x', cam[0] + 0xA0), o.get('sy', 0x100), o.get('y', cam[1] + 0x70)))
            poke(st, a + 0x16, bytes([o.get('hgt', 0x10)]))
            poke(st, a + 0x19, bytes([o.get('wid', 0x10), o.get('frame', 1)]))
            q += struct.pack('>H', a)
        poke(st, QUEUE + 0x80 * layer, struct.pack('>H', 2 * len(objs)) + q)
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    cx, cy = 0x1000, 0x0400
    for wid in (0, 8, 0x20, 0xFF):                      # X edges: obX - camX + wid = -1 / 0,
        for dx in (-wid - 1, -wid, -wid + 1, 320 + wid - 1, 320 + wid, 320 + wid + 1):
            for render in (0x04, 0x14, 0x05, 0x07):      # obX - camX - wid = 319 / 320
                emit([{'render': render, 'wid': wid, 'x': (cx + dx) & 0xFFFF}])
    for hgt in (0, 8, 0x20, 0xFF):                      # custom height: the Y edges
        for dy in (-hgt - 1, -hgt, -hgt + 1, 224 + hgt - 1, 224 + hgt, 224 + hgt + 1):
            emit([{'render': 0x14, 'hgt': hgt, 'y': (cy + dy) & 0xFFFF}])
    for dy in (-0x21, -0x20, -0x1F, 0xFF, 0x100, 0x101, -0x8000, 0x7FFF):   # assumed height (32)
        emit([{'render': 0x04, 'y': (cy + dy) & 0xFFFF}])
    for cam in ((0, 0), (0xFFFF, 0xFFFF), (0x8000, 0x7FFF)):               # signed wrap
        for x in (0, 0x7FFF, 0x8000, 0xFFFF):
            emit([{'render': 0x14, 'x': x, 'y': x, 'wid': 0x20, 'hgt': 0x20}], cam=cam)
    for render in range(0, 0x80, 1):                    # every render flag (bit 7 set or not below)
        for frame in (0, 1, 2, 4):
            emit([{'render': render | (0x80 if frame & 1 else 0), 'frame': frame,
                   'map': RAW if render & 0x20 else MAP, 'gfx': rng.randrange(0x10000)}])
    for render in range(4):                             # screen coordinates: X wrapping to 0,
        for x in range(0, 0x200, 1 if render & 1 else 8):   # every X for the X flips
            emit([{'render': render, 'x': x, 'sy': rng.randrange(0x10000), 'frame': 4}])
    big = lambda k: {'render': 0x04 | k, 'frame': 3, 'gfx': rng.randrange(0x10000)}
    one = {'render': 0x04, 'frame': 1}
    emit([big(0)])                                       # 81 pieces: the limit mid-object
    emit([big(1), big(2)])
    emit([{'render': 0x04, 'frame': 2}] * 5)             # exactly 80: the limit at the end
    emit([{'render': 0x04, 'frame': 2}] * 4 + [one] * 15)
    emit([{'render': 0x04, 'frame': 2}] * 4 + [one] * 16)
    emit([{'render': 0x04, 'frame': 2}] * 4 + [one] * 17)
    emit([one, dict(one, id=0), one])                    # a deleted object in the queue
    emit([dict(one, id=0)])
    for count in (1, 2, 62, 63):                         # queue lengths (63 = $7E bytes)
        for layer in (0, 7):
            emit([dict(one, frame=rng.choice((0, 1, 2)), render=0x04 | rng.randrange(4))] * count, layer=layer)
    return n

def _ram(st, addr, size):
    a = RAM_OFF + (addr & 0xFFFF)
    return int.from_bytes(st[a:a + size], 'big')

def _a0(st):
    return struct.unpack('>I', st[A_OFF:A_OFF + 4])[0] & 0xFFFF

def bridge(out, routine, bases):
    """Bridge: Sonic around both edges of a 12-log bridge and across the landing window
    (1 px above to 1 px past 16 px into it), moving up, object control off, dying, landing
    from the air, on another object; every log stood on with the nudge at 0 / $3C / $40;
    the nudge relaxing; the unused delete routines; out of range; building bridges of 0-16 logs with object RAM free,
    nearly full and full."""
    states = [load(b) for b in bases]
    def pick(rout):
        for st in states:
            a0 = _a0(st)
            if st[RAM_OFF + a0 + 0x24] == rout and st[RAM_OFF + a0 + 0x28] == 12:
                return st
        for st in states:
            if st[RAM_OFF + _a0(st) + 0x24] == rout:
                return st
        return None
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    act = pick(2)
    if act is not None:
        a0 = _a0(act)
        bx, by, logs = _ram(act, a0 + 8, 2), _ram(act, a0 + 0xC, 2), act[RAM_OFF + a0 + 0x28]
        h = struct.unpack('b', bytes([act[RAM_OFF + 0xD016]]))[0]
        left, right = -(logs * 8 + 8), logs * 8 - 8
        for dx in (left - 1, left, left + 1, 0, right - 1, right, right + 1):
            for into in (1, 0, -1, -15, -16, -17):
                for variant in range(6):
                    st = bytearray(act)
                    poke(st, 0xD008, struct.pack('>H', (bx + dx) & 0xFFFF))
                    poke(st, 0xD00C, struct.pack('>H', (by - 8 - h - 4 - into) & 0xFFFF))
                    poke(st, 0xD012, struct.pack('>H', 0xFFFF if variant == 1 else 0x0100))
                    poke_b(st, 0xF7C8, 0x80 if variant == 2 else 0)
                    poke_b(st, 0xD024, 6 if variant == 3 else 2)
                    status = st[RAM_OFF + 0xD022] & ~0x0A
                    if variant == 4: status |= 0x02                    # in the air: lands
                    if variant == 5:                                   # on another object
                        status |= 0x08
                        poke_b(st, 0xD03D, 0x25)
                        poke_b(st, 0xD000 + 0x25 * 0x40 + 0x24, 4)
                    poke_b(st, 0xD022, status)
                    emit(st)
        for nudge in (4, 0x3C, 0x40):
            st = bytearray(act)
            poke_b(st, a0 + 0x3E, nudge)
            poke_b(st, a0 + 0x3F, logs // 2)
            emit(st)
        for rout in (6, 8):                                    # Bri_Delete (unused routines)
            st = bytearray(act)
            poke_b(st, a0 + 0x24, rout)
            emit(st)
        for camx in (0, bx & 0xFF80, (bx + 0x300) & 0xFFFF, (bx - 0x200) & 0xFFFF, 0xFFFF):
            st = bytearray(act)
            poke(st, 0xF700, struct.pack('>H', camx))
            emit(st)
    on = pick(4)
    if on is not None:
        a0 = _a0(on)
        bx, logs = _ram(on, a0 + 8, 2), on[RAM_OFF + a0 + 0x28]
        for nudge in (0, 0x3C, 0x40):
            for dx in range(-(logs * 8 + 8) - 2, logs * 8 + 2):
                st = bytearray(on)
                poke(st, 0xD008, struct.pack('>H', (bx + dx) & 0xFFFF))
                poke_b(st, a0 + 0x3E, nudge)
                emit(st)
        for air in (0, 1):
            st = bytearray(on)
            poke_b(st, 0xD022, (st[RAM_OFF + 0xD022] & ~0x02) | (air << 1))
            emit(st)
    main = pick(0)
    if main is not None:
        a0 = _a0(main)
        for logs in (0, 1, 2, 3, 4, 8, 12, 13, 16):
            for free in ('all', 'three', 'none'):
                st = bytearray(main)
                poke_b(st, a0 + 0x28, logs)
                if free == 'all':
                    slots(st, lambda i: LVLOBJ + i * SLOT == a0)
                elif free == 'three':
                    slots(st, lambda i: LVLOBJ + i * SLOT == a0 or i < 92)
                else:
                    slots(st, lambda i: True)
                poke_b(st, a0, main[RAM_OFF + a0])
                emit(st)
    return n

def platform(out, routine, bases):
    """PlatformObject / SlopeObject / PlatformObject_CustomHeight: Sonic at both X limits
    (d1 = half width) and every Y pixel through the landing window; moving up, object
    control off, dying, landing from the air, on another object; x-flipped slopes; custom
    heights."""
    st0 = load(bases[0])
    a0 = _a0(st0)
    px, py = _ram(st0, a0 + 8, 2), _ram(st0, a0 + 0xC, 2)
    d1 = struct.unpack('>I', st0[D_OFF + 4:D_OFF + 8])[0] & 0xFFFF
    if routine == 'PlatformObject_CustomHeight' or d1 == 0 or d1 > 0x80:
        d1 = 0x20
    n = 0
    def emit(st):
        nonlocal n
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    heights = (0, 8, 0x10, 0x30) if routine == 'PlatformObject_CustomHeight' else (None,)
    for d3 in heights:
        for flip in ((0, 1) if routine == 'SlopeObject' else (None,)):
            for dx in (-d1 - 1, -d1, -d1 + 1, 0, d1 - 1, d1, d1 + 1):
                for dy in range(-0x50, 0x10, 1 if dx == 0 else 4):
                    st = bytearray(st0)
                    set_reg(st, 'd1', d1)
                    if d3 is not None: set_reg(st, 'd3', d3)
                    if flip is not None:
                        poke_b(st, a0 + 1, (st[RAM_OFF + a0 + 1] & ~1) | flip)
                    poke(st, 0xD008, struct.pack('>H', (px + dx) & 0xFFFF))
                    poke(st, 0xD00C, struct.pack('>H', (py + dy) & 0xFFFF))
                    poke(st, 0xD012, struct.pack('>H', 0x0100))
                    poke_b(st, 0xF7C8, 0)
                    poke_b(st, 0xD024, 2)
                    poke_b(st, 0xD022, st[RAM_OFF + 0xD022] & ~0x0A)
                    emit(st)
    for variant in range(6):
        for dy in range(-0x30, 0x08):
            st = bytearray(st0)
            set_reg(st, 'd1', d1)
            if routine == 'PlatformObject_CustomHeight': set_reg(st, 'd3', 8)
            poke(st, 0xD008, struct.pack('>H', px))
            poke(st, 0xD00C, struct.pack('>H', (py + dy) & 0xFFFF))
            poke(st, 0xD012, struct.pack('>H', 0x8000 if variant == 1 else 0))
            poke_b(st, 0xF7C8, 0x81 if variant == 2 else 0x01)
            poke_b(st, 0xD024, 8 if variant == 3 else 4)
            status = st[RAM_OFF + 0xD022] & ~0x0A
            if variant == 4: status |= 0x02
            if variant == 5:
                status |= 0x08
                poke_b(st, 0xD03D, 0x30)
                poke_b(st, 0xD000 + 0x30 * 0x40 + 0x24, 4)
            poke_b(st, 0xD022, status)
            emit(st)
    return n

# ---- Decompressors and pattern load cues ---------------------------------------------------
def _data_labels(sym, prefixes):
    """Addresses of the compressed files: labels with these prefixes past the code."""
    seen = []
    for line in open(sym):
        addr, name = line.split()
        a = int(addr, 16)
        if a >= 0x10000 and a < 0x80000 and name.startswith(prefixes) and a not in seen:
            seen.append(a)
    return sorted(seen)

def decomp(base, out, routine, sym, listing=None):
    """Every compressed file of its format in the ROM, from a captured state (its VDP
    address); Kosinski and Enigma decompress to $FF0000 (Enigma with several art tiles).
    listing: the game's file list instead of Sonic 1's label prefixes (Sonic 2)."""
    import random
    rng = random.Random(0xDEC)
    n = 0
    if listing:     # a game's own list: "ADDRESS FORMAT SIZE" (hex address, nem/kos/eni, bytes)
        fmt = {'NemDec': 'nem', 'NemDecToRAM': 'nem', 'KosDec': 'kos', 'EniDec': 'eni'}[routine]
        rows = [l.split() for l in open(listing) if l.strip()]
        # NemDecToRAM writes to $FF0000: the files that fit below the object RAM ($A000 bytes)
        limit = 0xA000 if routine == 'NemDecToRAM' else 1 << 32
        labels = sorted({int(a, 16) for a, f, size in rows if f == fmt and int(size) <= limit})
    if routine in ('NemDec', 'NemDecToRAM'):
        files = labels if listing else _data_labels(sym, ('Nem_',))
        a1, tiles = None, [None]
    elif routine == 'KosDec':
        files = labels if listing else _data_labels(sym, ('Kos_', 'Blk256_'))
        a1, tiles = 0xFFFF0000, [None]
    else:
        files = labels if listing else _data_labels(sym, ('Eni_', 'Blk16_'))
        a1, tiles = 0xFFFF0000, [0, 0x4000, None]
    st0 = load(base)
    for a in files:
        for t in tiles:
            st = bytearray(st0)
            set_reg(st, 'a0', a)
            if a1 is not None:
                set_reg(st, 'a1', a1)
            if routine == 'NemDecToRAM':
                set_reg(st, 'a4', 0xFFFF0000)
            if routine == 'EniDec':
                set_reg(st, 'd0', rng.randrange(1 << 32) if t is None else t)
            save('%s/%s-file%03d.nmds' % (out, routine, n), st)
            n += 1
    if routine == 'EniDec' and listing:     # flags no file of the game sets (Sonic 2: priority)
        for k in range(8):
            st = bytearray(st0)
            data = _eni_stream(rng, 0x1F if k < 4 else rng.randrange(32))
            poke(st, 0x8000, data)          # the stream in RAM ($FF8000), decoded to $FF0000
            set_reg(st, 'a0', 0xFFFF8000)
            set_reg(st, 'a1', 0xFFFF0000)
            set_reg(st, 'd0', rng.randrange(1 << 32))
            save('%s/%s-flags%03d.nmds' % (out, routine, n), st)
            n += 1
    return n

def _eni_stream(rng, mask):
    """A small Enigma stream: header (11 inline bits, the flag mask, incrementing and common
    values), every command (00/01 copies, 100-110 inline runs, 111 an inline list) with random
    counts and values, then the terminator (111 1111)."""
    bits = []
    def put(v, n): bits.extend((v >> (n - 1 - i)) & 1 for i in range(n))
    def inline():
        for b in range(5):
            if mask & (0x10 >> b): put(rng.randrange(2), 1)
        put(rng.randrange(1 << 11), 11)
    for _ in range(12):
        c = rng.randrange(6)
        if c < 2:
            put(c, 2); put(rng.randrange(16), 4)
        elif c < 5:
            put(4 + c - 2, 3); put(rng.randrange(16), 4); inline()
        else:
            cnt = rng.randrange(15); put(7, 3); put(cnt, 4)
            for _ in range(cnt + 1): inline()
    put(7, 3); put(15, 4)
    bits.extend([0] * (-len(bits) % 8 + 16))      # padding: the decoder reads ahead
    body = bytes(int(''.join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8))
    return bytes([11, mask]) + struct.pack('>HH', rng.randrange(0x800), rng.randrange(0x10000)) + body

PLC_BUF, PLC_LEFT, PLC_NEMCODE = 0xF680, 0xF6F8, 0xF6E0   # the same in Sonic 2

def _nem_writers(sym):
    """The Nemesis row writers to the VDP (straight and XOR) a running PLC keeps in RAM."""
    names = {'NemPCD_WriteRowToVDP', 'NemPCD_WriteRowToVDP_XOR',        # Sonic 1
             'NemDec_WriteAndStay', 'NemDec_WriteAndStay_XOR'}           # Sonic 2
    return {int(a, 16) for a, name in (l.split() for l in open(sym)) if name in names}

def _nem_files(sym, listing):
    if listing:
        return sorted({int(a, 16) for a, f, size in (l.split() for l in open(listing) if l.strip()) if f == 'nem'})
    return _data_labels(sym, ('Nem_',))

# Sonic 2's names for the shared PLC routines (common/plc.c).
PLC_NAMES = {'LoadPLC': 'AddPLC', 'LoadPLC2': 'NewPLC', 'RunPLC_RAM': 'RunPLC',
             'ProcessDPLC': 'ProcessPLC_Frame', 'ProcessDPLC2': 'ProcessPLC_3Tiles'}

def plc(out, routine, sym, bases, listing=None):
    """ProcessPLC_*: states in the middle of a decompression with 1-12 tiles left (the
    queue shifts on the first, last, or a later tile of the frame). RunPLC: a queued entry
    for every Nemesis file (the code table of each, XOR mode or not), and one with a
    decompression already running. AddPLC: 0-16 slots taken."""
    n = 0
    def write(st, tag):
        nonlocal n
        save('%s/%s-%s%03d.nmds' % (out, routine, tag, n), st)
        n += 1
    kind = PLC_NAMES.get(routine, routine)
    writers = _nem_writers(sym)
    if kind.startswith('ProcessPLC'):
        for b in bases:
            st0 = load(b)
            left = _ram(st0, PLC_LEFT, 2)
            code = _ram(st0, PLC_NEMCODE, 4)
            if left == 0 or code not in writers:
                continue
            for k in range(1, 13):
                if k < left:
                    st = bytearray(st0)
                    poke(st, PLC_LEFT, struct.pack('>H', k))
                    write(st, 'left')
            if n >= 400:
                break
    elif kind == 'RunPLC':
        st0 = load(bases[0])
        for a in _nem_files(sym, listing):
            for running in (0, 5):
                st = bytearray(st0)
                poke(st, PLC_BUF, struct.pack('>IH', a, 0x1000))
                poke(st, PLC_LEFT, struct.pack('>H', running))
                write(st, 'file')
    elif kind in ('AddPLC', 'NewPLC'):
        st0 = load(bases[0])
        for taken in range(17):
            for plcid in (0, 1, 2, 4, 0x13):
                st = bytearray(st0)
                for i in range(16):
                    v = 0x3D000 + 6 * i if i < taken else 0
                    poke(st, PLC_BUF + 6 * i, struct.pack('>IH', v, 0x2000 + 0x40 * i))
                set_reg(st, 'd0', plcid)
                write(st, 'slots')
    return n


# ---- Palette fading ---------------------------------------------------------------------
def fade(base, out, routine, count, seed):
    """Random active and target palettes (normal and water), valid BGR colours or any
    word, every start position and size, in and out of LZ; colours one step from their
    target and already at it."""
    import random
    rng = random.Random(seed)
    st0 = load(base)
    n = 0
    for k in range(count):
        st = bytearray(st0)
        anyword = k % 4 == 3
        for buf in (0xFB00, 0xFB80, 0xFA80, 0xFA00):    # active, target, water, water target
            for i in range(64):
                c = rng.randrange(0x10000) if anyword else rng.randrange(0x1000) & 0xEEE
                poke(st, buf + 2 * i, struct.pack('>H', c))
        if k % 3 == 0:                                  # targets one step away or equal
            for i in range(64):
                for act, tgt in ((0xFB00, 0xFB80), (0xFA80, 0xFA00)):
                    t = _ram(st, tgt + 2 * i, 2) & 0xEEE
                    step = rng.choice((0, 2, 0x20, 0x200, 0x222))
                    v = (t + step) & 0xEEE if routine.startswith('White') else max(t - step, 0) & 0xEEE
                    poke(st, act + 2 * i, struct.pack('>H', v))
        start = rng.randrange(0x40) * 2
        size = rng.randrange(0x40 - start // 2)
        poke(st, 0xF626, bytes([start, size]))
        poke(st, 0xFE10, bytes([rng.choice((0, 1, 1, 2, 5))]))
        save('%s/%s-pal%04d.nmds' % (out, routine, n), st)
        n += 1
    return n


def destroy_free(base, out, routine):
    """ExplosionItem / Animals at routine 0 with the level object slots all taken, all free,
    or one free (first, last): the animal / points object is or is not created."""
    cases = {'all-free': lambda i: False, 'none-free': lambda i: True,
             'first-free': lambda i: i != 0, 'last-free': lambda i: i != 95}
    n = 0
    for name, occ in cases.items():
        st = load(base)
        slots(st, occ)
        a0 = _a0(st)
        poke(st, a0 + 0x24, bytes([0]))                 # routine 0
        if routine == 'Animals':
            poke(st, a0 + 0x28, bytes([0]))             # from an enemy
            poke(st, 0xF7A7, bytes([0]))                # not from the prison
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def around(base, out, routine, count, seed):
    """Sonic at random offsets around the object at a0 (within 64 px), random speeds,
    in the air or not, pushing or not; for solid objects (PurpleRock, EdgeWalls). Edge
    walls also get a random cosmetic / solid subtype and routine; locked controls, a dying
    Sonic and debug mode now and then."""
    import random
    rng = random.Random(seed)
    st0 = load(base)
    a0 = _a0(st0)
    ox, oy = _ram(st0, a0 + 8, 2), _ram(st0, a0 + 0xC, 2)
    n = 0
    for k in range(count):
        st = bytearray(st0)
        poke(st, 0xD008, struct.pack('>H', (ox + rng.randint(-64, 64)) & 0xFFFF))
        poke(st, 0xD00C, struct.pack('>H', (oy + rng.randint(-64, 64)) & 0xFFFF))
        for off in (0x10, 0x12, 0x14):
            poke(st, 0xD000 + off, struct.pack('>H', rng.randint(-0x800, 0x800) & 0xFFFF))
        poke(st, 0xD022, bytes([rng.randrange(256) & 0x27]))     # in the air, pushing...
        poke(st, a0 + 0x22, bytes([rng.choice((0, 0x20))]))
        poke(st, 0xD016, bytes([rng.choice((0x13, 0x0E))]))       # standing / rolling height
        if routine == 'EdgeWalls':
            poke(st, a0 + 0x24, bytes([rng.choice((0, 2, 2, 4))]))
            poke(st, a0 + 0x28, bytes([rng.choice((0, 1, 2, 0x10, 0x11))]))
            poke(st, 0xF7C8, bytes([rng.choice((0, 0, 0, 0x81))]))
            poke(st, 0xD024, bytes([rng.choice((2, 2, 2, 6))]))
            poke(st, 0xFE08, struct.pack('>H', rng.choice((0, 0, 0, 1))))
        elif routine == 'Lamppost':                     # Sonic near the post; old / new lamp numbers
            poke(st, a0 + 0x24, bytes([rng.choice((0, 2, 2, 2, 4, 6))]))
            poke(st, a0 + 0x28, bytes([rng.randrange(1, 4) | rng.choice((0, 0x80))]))
            poke(st, 0xFE30, bytes([rng.randrange(0, 4) | rng.choice((0, 0, 0x80))]))
            poke(st, 0xD008, struct.pack('>H', (ox + rng.randint(-12, 12)) & 0xFFFF))
            poke(st, 0xD00C, struct.pack('>H', (oy + rng.randint(-72, 48)) & 0xFFFF))
            resp = 0xFC00 + st[RAM_OFF + ((a0 + 0x23) & 0xFFFF)] + 2
            poke(st, resp, bytes([rng.choice((0, 1, 0x80, 0x81))]))
            poke(st, a0 + 0x36, struct.pack('>H', rng.choice((0, 1, 2, 32))))
            poke(st, 0xFE08, struct.pack('>H', rng.choice((0, 0, 0, 0, 1))))
            poke(st, 0xF7C8, bytes([rng.choice((0, 0, 0, 0, 0x81))]))
        elif routine == 'SmashWall':                    # rolling into it fast enough or not
            poke(st, a0 + 0x24, bytes([rng.choice((0, 2, 2, 2, 4))]))
            poke(st, a0 + 0x28, bytes([rng.randrange(3)]))
            poke(st, 0xD01C, bytes([rng.choice((2, 2, 0))]))
            side = rng.choice((-1, 1))                  # Sonic against one side, moving into it
            v = rng.choice((0x47F, 0x480, 0x600, 0xC00)) * -side * rng.choice((1, 1, 1, -1))
            poke(st, 0xD010, struct.pack('>H', v & 0xFFFF))
            poke(st, 0xD014, struct.pack('>H', v & 0xFFFF))
            poke(st, 0xD008, struct.pack('>H', (ox + side * rng.randint(16, 30)) & 0xFFFF))
            poke(st, 0xD00C, struct.pack('>H', (oy + rng.randint(-20, 20)) & 0xFFFF))
            poke(st, 0xD022, bytes([rng.choice((0, 0x20, 0x24, 0x04, 0x02))]))
            poke(st, a0 + 0x22, bytes([rng.choice((0, 0x20))]))
            poke(st, a0 + 0x01, bytes([rng.choice((0x84, 0x84, 0x04))]))   # on screen: solid
        elif routine == 'HiddenBonus':                  # within 16 px or not; debug, big ring
            poke(st, a0 + 0x24, bytes([rng.choice((0, 0, 2))]))
            poke(st, a0 + 0x28, bytes([rng.randrange(4)]))
            poke(st, a0 + 0x30, struct.pack('>H', rng.choice((0, 1, 0x77))))
            poke(st, 0xD008, struct.pack('>H', (ox + rng.randint(-18, 18)) & 0xFFFF))
            poke(st, 0xD00C, struct.pack('>H', (oy + rng.randint(-18, 18)) & 0xFFFF))
            poke(st, 0xFE08, struct.pack('>H', rng.choice((0, 0, 0, 1))))
            poke(st, 0xF7CD, bytes([rng.choice((0, 0, 0, 1))]))
            if rng.randrange(8) == 0:                   # the camera far away: deleted
                poke(st, 0xF700, struct.pack('>H', (ox + rng.choice((-0x400, 0x400))) & 0xFFFF))
        elif routine == 'SwingingPlatform':             # on it or landing; flipped swings
            poke(st, a0 + 0x24, bytes([rng.choice((2, 2, 4, 4, 0xC))]))
            poke(st, a0 + 0x22, bytes([rng.choice((0, 1, 8, 9))]))
            poke(st, 0xFE78, bytes([rng.randrange(256)]))
            if rng.randrange(2):
                poke(st, 0xD022, bytes([0x08]))
        elif routine == 'CollapseLedge':
            poke(st, a0 + 0x24, bytes([rng.choice((0, 2, 2, 4, 4, 6, 0xA))]))
            poke(st, a0 + 0x38, bytes([rng.choice((0, 0, 1, 2, 7, rng.randrange(256)))]))
            poke(st, a0 + 0x3A, bytes([rng.choice((0, 1))]))
            poke(st, a0 + 0x01, bytes([(st[RAM_OFF + ((a0 + 1) & 0xFFFF)] & 0x7E) | rng.randrange(2) | rng.choice((0x80, 0x80, 0))]))
            if rng.randrange(2):                        # standing on it (the slope's X range)
                poke(st, 0xD022, bytes([0x08]))
                poke(st, 0xD008, struct.pack('>H', (ox + rng.randint(-0x30, 0x2F)) & 0xFFFF))
        else:
            poke(st, a0 + 0x24, bytes([2]))
        save('%s/%s-around%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

# The LZ objects (and the water objects): per object, fields to vary and their values.
# Each entry: (offset from a0, size in bytes, values); a value None keeps the captured one.
_W, _B = 2, 1
LZ_FIELDS = {
    'Jaws':           [(0x24, _B, (0, 2, 2)), (0x30, _W, (0, 1, 2, None)), (0x22, _B, (0, 1, None))],
    'Harpoon':        [(0x24, _B, (0, 2, 4, None)), (0x30, _W, (0, 1, 60, None)), (0x1C, _B, (0, 1, 2, 3, None))],
    'FlapDoor':       [(0x24, _B, (0, 2, 2)), (0x30, _W, (0, 1, 2, None)), (0x32, _W, (0, 1, 2, None))],
    'Invisibarrier':  [(0x24, _B, (0, 2, 2))],
    'Pole':           [(0x24, _B, (0, 2, 2, 4)), (0x30, _W, (0, 1, 2, 120, None)), (0x32, _B, (0, 1)),
                       (0x21, _B, (0, 1))],
    'Burrobot':       [(0x24, _B, (0, 2, 2, 2)), (0x25, _B, (0, 2, 4, 6, None)), (0x30, _W, (0, 1, 2, None)),
                       (0x32, _B, (0, 1, None)), (0x22, _B, (0, 1, None))],
    'Gargoyle':       [(0x1E, _B, (0, 1, 2, None)), (0x24, _B, (2, 4, 6, None, None))],   # 4: a fireball's setup
    'Button':         [(0x24, _B, (0, 2, 2, 2)), (0x1E, _B, (0, 1, None)), (0x25, _B, (0, 1, 1))],
    'Orbinaut':       [(0x26, _B, (0x3F, 0x40, 0x40, None, None)), (0x37, _B, (1, 2, None))],
    'LabyrinthBlock': [(0x24, _B, (0, 2, 2, 2)), (0x36, _W, (0, 0, 1, 30, None)), (0x38, _B, (0, 1, None)),
                       (0x22, _B, (0, 8, 8, None)),                    # stood on
                       (0x3E, _B, (0, 4, 0x3C, 0x40, None)), (0x3F, _B, (0, 1, 2, None))],
    'SpikeBall':      [(0x26, _B, tuple(range(0, 256, 17)) + (None,))],
    'MovingBlock':    [(0x34, _W, (0, 1, None)), (0x36, _W, (0, 1, None)), (0x24, _B, (2, 4, 4, None)),
                       (0x22, _B, (0, 8, None))],
    'LabyrinthConvey': [(0x3B, _B, (0, 1, None))],
    'FloatingBlock':  [(0x38, _B, (0, 1, None)), (0x3A, _W, (0, 1, 0x20, 0x40, 0x80, None)),
                       (0x24, _B, (0, 2, 2, None)), (0x22, _B, (0, 1, 2, 3, None, None))],   # the setup; flips
    'DrownCount':     [(0x38, _W, (0, 0, 1, None)), (0x2C, _W, (0, 0, 0, 1, 2, None)), (0x32, _B, (0, 1, None)),
                       (0x36, _W, (0, 1, 0x80, 0x40, None)), (0x34, _B, (0, 1, 10, None)), (0x3A, _W, (0, 1, None)),
                       (0x1C, _B, tuple(range(8)) + (None, None)),     # the countdown's timers, a number's frame
                       (0x24, _B, (0, 2, 4, 6, 8, 0xC, 0xE, 0x10, None, None, None)),
                       (0x28, _B, (0x81, 0x81, 0, 1, 2, 3, 4, 5, 6, None, None, None))],   # the master, numbers, bubbles
    'Bubble':         [(0x32, _B, (0, 1, None)), (0x36, _B, (0, 1, None)), (0x2E, _B, (0, 1, 1, None))],
    'WaterSurface':   [(0x32, _B, (0, 1, None))],
    'Splash':         [],
    'Waterfall':      [],
    # Marble Zone (the same generator)
    'LavaTag':        [(0x24, _B, (0, 2, 2)), (0x28, _B, (0, 1, 2, None))],
    'MarbleBrick':    [(0x24, _B, (0, 2, 2, 2)), (0x12, _W, (0, 0x100, 0x400, None)),
                       (0x28, _B, (0, 1, 2, 3, 4, 9, 0xA, None, None)),      # types 0-4, bit 3: the wobble flipped
                       (0xFE74, _B, None), (0xFE70, _B, None)],   # oscillators $16 and $12: absolute, random
    'SmashBlock':     [(0x24, _B, (0, 2, 2, 2, 4)), (0x22, _B, (0, 8, 8, None)), (0x28, _B, (0, 1, None))],
    'GlassBlock':     [(0x34, _B, (0, 1, 0x81, None, None)), (0x35, _B, (0, 1, None)), (0x36, _W, (0, 1, 16, 64, None)),
                       (0x38, _B, (0, 1, 10, None)), (0x32, _W, (0, 1, 2, 64, 144, None, None)),
                       (0x22, _B, (0, 8, None))],
    'GeyserMaker':    [(0x24, _B, (0, 2, 2, 4, 6, 8, 0xA, None)), (0x32, _W, (0, 0, 1, None)), (0x28, _B, (0, 1, None))],
    'LavaGeyser':     [(0x28, _B, (0, 1, None)), (0x1E, _B, (0, 1, None)), (0x1B, _B, (0, 1, None))],
    'ChainStomp':     [(0x32, _W, (0, 0, 0x80, 0x0F00, 0x1000, 0x3800, 0x7000, None, None)), (0x36, _W, (0, 1, None)),
                       (0x38, _W, (0, 1, 60, None)), (0x12, _W, (0, 0x70, 0x400, None)), (0x3A, _B, (0, 1, None)),
                       (0x22, _B, (0, 8, None)), (0xF7A5, _B, None)],   # v_obj31ypos's low byte
    'CollapseFloor':  [(0x38, _B, (0, 0, 1, 2, 7, None)), (0x3A, _B, (0, 1, None)), (0x28, _B, (0, 1, 0x80, 0x81, None)),
                       (0x22, _B, (0, 8, None))],
    'LargeGrass':     [(0x34, _B, (0, 0x1C, 0x1E, 0x20, 0x3E, 0x40, None)), (0x35, _B, (0, 1, None)),
                       (0x28, _B, (0, 1, 2, 3, 4, 5, 8, 0xC, None, None, None)),
                       (0xFE60, _B, None), (0xFE64, _B, None), (0xFE68, _B, None), (0xFE6C, _B, None)],
    'GrassFire':      [(0x3C, _W, (0, 1, 4, None))],
    'PushBlock':      [(0x25, _B, (0, 0, 2, 4, 6, None)), (0x32, _B, (0, 0, 1, None)), (0x30, _W, (0, 0x400, 0xFC00, None)),
                       (0x10, _W, (0, 0, 0x400, 0xFC00, 0x80, 0xFF80, None)), (0x22, _B, (0, 0, 2, 8, None)),
                       (0x0F, _B, (0, 0x9F, 0xA0, None)), (0x28, _B, (0, 0, 1, 0x80, None))],
    'Caterkiller':    [(0x2A, _B, (0, 1, 7, 16, None)), (0x2B, _B, (0, 0x10, 0x80, 0x90, None)),
                       (0x25, _B, (0, 2, None)), (0x26, _B, (0, 0x38, 0x3C, 0x78, 0x7C, None)),
                       (0x0A, _W, (0, 0x40, 0xC000, None)), (0x22, _B, (0, 1, 0x80, None, None))],
    'LavaWall':       [(0x36, _B, (0, 1, None)), (0x24, _B, (None, None, None, 8)), (0x08, _W, (0x6A0, 0x69F, None, None, None)),
                       (0x10, _W, (0, 0x180, None))],
    'Basaran':        [(0x24, _B, (0, 2, 2, 2)), (0x25, _B, (0, 2, 4, 6, None)), (0x36, _W, (None, None, 0, 0x7FFF)),
                       (0x10, _W, (0, 0x100, 0xFF00, None)), (0x12, _W, (0, 0x18, 0x200, None))],
    'LavaMaker':      [(0x24, _B, (0, 2, 2, 2)), (0x1E, _B, (1, 1, 2, None)),
                       (0x28, _B, (0x00, 0x15, 0x26, 0x38, 0x47, 0x51, 0x08, None, None))],
    'LavaBall':       [(0x24, _B, (0, 2, 2, 2, 4)), (0x28, _B, tuple(range(9)) + (None, None)), (0x29, _B, (0, 1, None)),
                       (0x12, _W, (0, 0x100, 0xFC00, None))],
    # Spring Yard (the same generator)
    'SpinningLight':  [(0x24, _B, (0, 2, 2, 2)), (0x1E, _B, (0, 0, 1, None)), (0x1A, _B, (0, 4, 5, 5, None))],
    'Bumper':         [(0x24, _B, (0, 2, 2, 2)), (0x21, _B, (0, 1, 1, None)), (0x1C, _B, (0, 1, None))],
    'BigSpikeBall':   [(0x24, _B, (0, 2, 2, 2)), (0x28, _B, (0x01, 0x02, 0x03, 0xF3, 0xC3, 0xE3, 0x00, None)),
                       (0x22, _B, (0, 1, 2, 3, None)), (0x3E, _W, (0, 8, 0xFFF8, 0xFF00, None)),
                       (0xFE6C, _B, None)],                    # v_oscillate+$E: absolute, random
    'Roller':         [(0x24, _B, (0, 2, 2, 2)), (0x25, _B, (0, 0, 2, 4, 4, 6, None)), (0x30, _W, (0, 1, 120, None)),
                       (0x32, _B, (0, 1, 0x80, 0x81, None)), (0x1C, _B, (0, 1, 2, None)),
                       (0x12, _W, (0, 0x100, 0x400, 0xFA00, None))],
    'Yadrin':         [(0x24, _B, (0, 2, 2, 2)), (0x25, _B, (0, 2, None)), (0x30, _W, (0, 1, 60, None)),
                       (0x22, _B, (0, 1, None))],
    'ChkHitLeftRightWall': [(0x10, _W, (0x100, 0xFF00, None)), (0xFE05, _B, None)],   # v_framecount's low byte
    # Star Light (the same generator; Elevator, Seesaw: more below)
    'Elevator':       [(0x24, _B, (0, 2, 2, 4, 4, 6)), (0x38, _W, (0, 0x10, 0x7F0, 0x800, None)),
                       (0x3A, _B, (0, 1, None)), (0x22, _B, (0, 8, None))],
    'CirclingPlatform': [(0x24, _B, (0, 2, 2, 4, 4)), (0x28, _B, (0, 1, 2, 3, 4, 5, 6, 7, None)),
                         (0xFE80, _B, None), (0xFE84, _B, None)],   # oscillators $22 / $26
    'Staircase':      [(0x28, _B, (0, 1, 2, 3, None)), (0x34, _W, (0, 0, 1, 2, 30, 60, None)),
                       (0x36, _B, (0, 1, 0x80, 0xFF, None)), (0x38, _B, (0, 1, 0x7F, 0x80, None))],
    'Pylon':          [(0x24, _B, (0, 2, 2))],
    'Fan':            [(0x24, _B, (0, 2, 2, 2)), (0x28, _B, (0, 1, 2, 3)), (0x30, _W, (0, 0, 1, None)),
                       (0x32, _B, (0, 0, 1, None)), (0x22, _B, (0, 1, None)), (0x1E, _B, (0, 1, None)),
                       (0x1B, _B, (0, 1, 2, None))],
    'Seesaw':         [(0x1A, _B, (0, 1, 2, None)), (0x3A, _B, (0, 1, 2, None)), (0x38, _W, (0, 0x9FF, 0xA00, None)),
                       (0x22, _B, (0, 1, None))],
    # Scrap Brain (the same generator; several have cases below)
    'AutoDoor':       [(0x24, _B, (0, 2, 2)), (0x22, _B, (0, 1, None)), (0x1A, _B, (0, 1, None))],
    'Conveyor':       [(0x24, _B, (0, 2, 2)), (0x28, _B, (0x20, 0x21, 0xE0, 0xE1, None))],
    'Flamethrower':   [(0x24, _B, (0, 2, 2, 2)), (0x30, _W, (0, 1, None)), (0x1C, _B, (0, 1, 2, 3, None)),
                       (0x22, _B, (0, 2, None)), (0x28, _B, (0x43, 0x10, 0x01, None))],
    'Electro':        [(0x24, _B, (0, 2, 2)), (0x34, _W, (0, 0x7F, 0x3F, None)), (0xFE05, _B, None)],
    'Girder':         [(0x24, _B, (0, 2, 2, 2)), (0x3A, _W, (0, 0, 1, 2, 7, None)), (0x34, _W, (0, 1, 2, None)),
                       (0x38, _B, (0, 8, 0x10, 0x18, None))],
    'VanishPlatform': [(0x24, _B, (0, 2, 4, 6, 6, None)), (0x30, _W, (0, 1, None)), (0x1A, _B, (0, 1, 2, 3, None)),
                       (0x22, _B, (0, 8, None)), (0x1C, _B, (0, 1, None)), (0xFE05, _B, None)],
    'SpinPlatform':   [(0x24, _B, (0, 2, 2, 4, 4)), (0x30, _W, (0, 1, None)), (0x34, _B, (0, 1, None)),
                       (0x1A, _B, (0, 1, 2, None)), (0x22, _B, (0, 8, None)), (0x1C, _B, (0, 1, None)),
                       (0x28, _B, (0x00, 0x03, 0x80, 0x83, 0x92, None)), (0xFE05, _B, None)],
    'BallHog':        [(0x24, _B, (0, 2, 2)), (0x22, _B, (0, 1, None)), (0x1A, _B, (0, 1, None)), (0x32, _B, (0, 1, None))],
    'Cannonball':     [(0x24, _B, (0, 2, 2, 2)), (0x30, _W, (0, 1, None)), (0x10, _W, (0x100, 0xFF00, None)),
                       (0x12, _W, (0, 0x100, 0x400, None)), (0x1E, _B, (0, 1, None))],
    'Junction':       [(0x24, _B, (0, 2, 2, 6, 6)), (0x1A, _B, (0, 4, 7, 0xE, None)), (0x32, _B, (0, 4, 7, 0xE)),
                       (0x34, _B, (1, 0xFF)), (0x36, _B, (0, 1)), (0x1E, _B, (0, 1, None)), (0x22, _B, (0, 0x20, None))],
    'RunningDisc':    [(0x24, _B, (0, 2, 2, 2)), (0x28, _B, (0x40, 0x41, 0xC0, 0xC1, None)), (0x3A, _B, (0, 1, None)),
                       (0x36, _W, (0x200, 0xFE00, None))],
    'Saws':           [(0x24, _B, (0, 2, 2, 2)), (0x28, _B, (0, 1, 2, 3, 4, None)), (0x3D, _B, (0, 0, 1)),
                       (0x22, _B, (0, 1, None)), (0x1E, _B, (0, 1, None)),
                       (0xFE6C, _B, None), (0xFE64, _B, None), (0xFE05, _B, None)],   # oscillators $E / 6, frame
    'SpinConvey':     [(0x24, _B, (0, 2, 2, 2)), (0x1A, _B, (0, 1, None)), (0x22, _B, (0, 8, None))],
    'Teleport':       [(0x24, _B, (0, 2, 2, 4, 6, 6)), (0x2E, _B, (0, 1, None)), (0x32, _B, (0, 0x7E, 0x80, None)),
                       (0x22, _B, (0, 1, None))],          # tele_current: set below, within its table
    'ScrapEggman':    [],
    'FalseFloor':     [],
    'Bomb':           [(0x24, _B, (0, 2, 2, 2, 4, 6, None)), (0x25, _B, (0, 2, 4, None)), (0x30, _W, (0, 0, 1, None)),
                       (0x22, _B, (0, 1, 2, 3, None)), (0x28, _B, (0, 0, 4, 6))],
}
# Subtypes: the low nibble picks the behaviour where the object reads it every frame.
# (mask, highest value): the types each table has.
LZ_SUBTYPE = {'LabyrinthBlock': (0x07, 7), 'MovingBlock': (0x0F, 0xA), 'FloatingBlock': (0x0F, 0xD),
              'Button': (0xEF, 0xEF)}

def lz_extra(st, a0, routine, rng):
    """lz_object's targeted cases, per object: what random fields rarely line up for (each
    reaches code no captured or field-fuzzed state did)."""
    w16 = lambda a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    b = lambda a: st[RAM_OFF + (a & 0xFFFF)]
    rt = b(a0 + 0x24)
    if rng.randrange(3) == 0:                                      # the pad as v_jpadhold1 / press1
        poke(st, 0xF604, bytes([rng.choice((0, 1, 2, 3, rng.randrange(256)))]))
        poke(st, 0xF605, bytes([rng.choice((0, 0x80, 0x80, rng.randrange(256)))]))
    if rng.randrange(8) == 0:                                      # debug mode on
        w16(0xFE08, rng.choice((1, 2)))
    if routine == 'FloatingBlock' and rt and rng.randrange(4) == 0:  # SLZ's stairs: oscillators at 0
        poke(st, a0 + 0x28, bytes([(b(a0 + 0x28) & 0xF0) | rng.choice((8, 9, 0xA, 0xB, 0xB))]))
        w16(0xFE94, rng.choice((0, 0x40, 0x80)))
        w16(0xFE96, rng.choice((0, 0, 1, 0xFFFF)))
        poke(st, a0 + 0x22, bytes([rng.choice((0, 1, 2, 3))]))
        return
    if routine == 'FloatingBlock' and rng.randrange(2):             # the LZ doors and SYZ 3's block
        kind = rng.choice((5, 5, 6, 0xC, 0xD, 7))
        poke(st, a0 + 0x28, bytes([(b(a0 + 0x28) & 0xF0) | kind] if rt else [0x80 | rng.randrange(16)]))
        sw = rng.randrange(16)
        poke(st, a0 + 0x3C, bytes([sw]))
        poke(st, 0xF7E0 + sw, bytes([rng.choice((0, 1, 0x80, 0x81))]))
        poke(st, 0xF7EF, bytes([rng.choice((0, 1))]))               # f_switch+$F (SYZ 3's block)
        poke(st, a0 + 0x38, bytes([rng.choice((0, 1))]))            # fb_moving
        h2 = 2 * b(a0 + 0x16)
        w16(a0 + 0x3A, rng.choice((0, 2, h2, h2 - 2, h2 + 2, 0x80, 0x37F, 0x380)))
        if rng.randrange(3) == 0:                                  # LZ 1's door before the tunnel
            w16(0xFE10, 0x0100)
            poke(st, a0 + 0x3C, bytes([3]))
            poke(st, 0xF7E3, bytes([rng.choice((0, 1, 1))]))         # switch 3
            w16(0xD008, _ram(st, a0 + 8, 2) + rng.randint(-0x40, 0x40))
        if rng.randrange(2):                                        # a respawn entry, opened or not
            r = rng.randrange(1, 0x60)
            poke(st, a0 + 0x23, bytes([r]))
            poke(st, 0xFC00 + 2 + r, bytes([rng.choice((0, 1, 0x80, 0x81))]))
        if not rt and rng.randrange(3) == 0:
            w16(0xFE10, rng.choice((0x0100, 0x0101, 0x0102)))       # LZ: the doors' setup
        if kind in (6, 0xD) and rng.randrange(3) == 0:              # closing, at its end
            poke(st, a0 + 0x38, bytes([1]))
            w16(a0 + 0x3A, h2 if kind == 6 else 0x80)
            poke(st, a0 + 0x23, bytes([rng.randrange(1, 0x60)]))
    elif routine == 'LabyrinthConvey':
        if rt == 0 and b(a0 + 0x28) < 0x80:                         # a platform's setup
            poke(st, 0xF7C0, bytes([rng.choice((0, 1, 1))]))         # f_conveyrev
            poke(st, a0 + 0x28, bytes([(b(a0 + 0x28) & 0xF0) | rng.choice((0, 0, 1, 2))]))
            w16(a0 + 8, _ram(st, a0 + 8, 2) + rng.randint(-0x40, 0x40))   # off the corners' lines
            w16(a0 + 0xC, _ram(st, a0 + 0xC, 2) + rng.randint(-0x40, 0x40))
        elif rt in (2, 4):                                          # at a corner, maybe reversed at 0
            if rng.randrange(2):
                w16(a0 + 8, _ram(st, a0 + 0x34, 2))
                w16(a0 + 0xC, _ram(st, a0 + 0x36, 2))
            if rng.randrange(2):
                poke(st, a0 + 0x38, bytes([0]))                     # lcon_posindex
                poke(st, a0 + 0x3A, bytes([rng.choice((4, 0xFC))]))
            poke(st, 0xF7EE, bytes([rng.choice((0, 0, 1))]))         # f_switch+$E
            if rng.randrange(2):                                    # a target off the lines
                w16(a0 + 0x34, _ram(st, a0 + 8, 2) + rng.randint(-0x40, 0x40))
                w16(a0 + 0x36, _ram(st, a0 + 0xC, 2) + rng.randint(-0x40, 0x40))
    elif routine == 'Orbinaut' and rt == 6:                         # a ball: the parent angry
        parent = _ram(st, a0 + 0x3C, 4) & 0xFFFF
        if parent >= 0xD000 and rng.randrange(2):
            poke(st, parent + 0x1A, bytes([rng.choice((2, 2, 1))]))
            poke(st, parent + 0x37, bytes([rng.choice((1, 1, 2, 4))]))
            poke(st, parent + 0x22, bytes([rng.choice((0, 1))]))
            poke(st, a0 + 0x26, bytes([rng.choice((0x40, 0x40, 0x3F))]))
    elif routine == 'Orbinaut' and rt in (2, 4) and rng.randrange(3) == 0:   # a fired ball
        poke(st, a0 + 0x24, bytes([8]))
        w16(a0 + 0x10, rng.choice((0x200, 0xFE00)))
    elif routine == 'MovingBlock':
        if rt and rng.randrange(4) == 0:                            # a setup
            poke(st, a0 + 0x24, bytes([0]))
            rt = 0
        if rt == 0:
            poke(st, 0xFE10, bytes([rng.choice((1, 2, 5, 5))]))      # SBZ: its two block sizes
            if b(0xFE10) == 5:
                poke(st, a0 + 0x28, bytes([rng.choice((0x28, 0x39, 0x28))]))
        if rng.randrange(2):
            poke(st, a0 + 0x22, bytes([b(a0 + 0x22) ^ 1]))          # x-flipped
        k = b(a0 + 0x28) & 0x0F
        if rt and rng.randrange(4) == 0:                            # moving right, a wall ahead
            poke(st, a0 + 0x28, bytes([rng.choice((3, 5))]))
            k = 3
        if rt and k in (3, 5) and rng.randrange(2):                  # moving right: near a wall
            w16(a0 + 8, _ram(st, a0 + 8, 2) + rng.randint(0, 0x400))
            w16(a0 + 0xC, _ram(st, a0 + 0xC, 2) + rng.randint(-0x80, 0x80))
        if rt and rng.randrange(6) == 0:                            # LZ 1's secret raft, switch 2
            poke(st, a0 + 0x28, bytes([7]))
            poke(st, 0xF7E2, bytes([rng.choice((0, 1))]))
        elif rt and rng.randrange(3) == 0:                          # the fast slide, both ways
            poke(st, a0 + 0x28, bytes([0x0A]))
            d3 = 2 * b(a0 + 0x19)
            if b(a0 + 0x22) & 1:
                d3 = -d3
            w16(a0 + 8, _ram(st, a0 + 0x30, 2) + rng.choice((d3, d3, 0, 8)))
            w16(a0 + 0x34, rng.choice((1, 1, 2, 300)))
            w16(a0 + 0x36, rng.choice((0, 0, 1)))
    elif routine == 'Waterfall' and rng.randrange(2):             # a setup, every kind
        poke(st, a0 + 0x24, bytes([0]))
        poke(st, a0 + 0x28, bytes([rng.choice((0x89, 0xC9, 0xA9, 0x49, 0x29, 0x09, 0x82))]))
    elif routine == 'Waterfall' and rng.randrange(3) == 0:          # the hidden one, the layout byte
        poke(st, a0 + 0x24, bytes([8]))
        poke(st, 0xA506, bytes([rng.choice((7, 7, 0, 3))]))
    elif routine == 'Bubble' and rng.randrange(4) == 0:
        poke(st, a0 + 0x24, bytes([8]))                             # Bub_BurstDelete
    elif routine == 'SpikeBall' and rng.randrange(2):              # a setup, every subtype
        poke(st, a0 + 0x24, bytes([0]))
        poke(st, a0 + 0x28, bytes([(b(a0 + 0x28) & 0xF0) | rng.randrange(16)]))   # bit 3, lengths
    elif routine == 'LabyrinthBlock' and rng.randrange(2):           # rising under a ceiling, sinking onto a floor
        w16(a0 + 0xC, _ram(st, a0 + 0xC, 2) + rng.randint(-0x60, 0x60))
        w16(a0 + 0x12, rng.choice((0xFF00, 0xFE00, 0xFFF8, 0x100, 0x200)))
    elif routine == 'DrownCount':
        poke(st, 0xF7C7, bytes([rng.choice((0, 0, 1))]))             # f_wtunnelmode
        w16(0xFE04, rng.randrange(0x10000))                          # v_framecount
        poke(st, 0xF636, struct.pack('>I', rng.randrange(1 << 32)))  # v_random
        if rng.randrange(2):
            poke(st, a0 + 0x36, bytes([rng.choice((0x80, 0x80, 0x81, b(a0 + 0x36) & 0xBF))]))   # extra bubbles due
        if rng.randrange(2):                                        # restarting: bubbles now
            w16(a0 + 0x2C, rng.choice((1, 2)))
            w16(a0 + 0x3A, rng.choice((0, 1)))
        else:                                                       # counting down, extra bubbles due
            w16(a0 + 0x2C, 0)
            w16(a0 + 0x3A, rng.choice((0, 1)))
            poke(st, a0 + 0x36, bytes([rng.choice((0x80, 0x80, 0x81))]))
            poke(st, a0 + 0x34, bytes([rng.choice((1, 2, 10))]))
    elif routine == 'Button' and rng.randrange(2):                   # MZ 1's button, a push block around it
        bx = _ram(st, a0 + 8, 2)
        poke(st, 0xFE10, bytes([2]))
        poke(st, a0 + 0x28, bytes([b(a0 + 0x28) | 0x80]))
        if not any(b(0xD800 + i * 0x40) == 0x33 for i in range(96)):
            free = [i for i in range(96) if b(0xD800 + i * 0x40) == 0]
            if free:
                o = 0xD800 + rng.choice(free) * 0x40
                poke(st, o, bytes([0x33]))
                poke(st, o + 0x24, bytes([2]))
                poke(st, o + 0x28, bytes([rng.choice((0, 1))]))
        for i in range(96):
            o = 0xD800 + i * 0x40
            if b(o) == 0x33:
                w16(o + 8, bx + rng.randint(-0x100, 0x100))
                w16(o + 0xC, _ram(st, a0 + 0xC, 2) + rng.randint(-0x80, 0x80))
                poke(st, o + 1, bytes([b(o + 1) | 0x80]))
    elif routine == 'LavaGeyser' and rng.randrange(2):               # below its origin, falling
        w16(a0 + 0xC, _ram(st, a0 + 0x30, 2) + rng.choice((1, 2, 0, 0xFFFF)))
        w16(a0 + 0x12, rng.choice((0, 0x18, 0x400)))
    elif routine == 'WaterSurface' and rng.randrange(2):
        poke(st, a0 + 0x32, bytes([0]))
        poke(st, 0xF605, bytes([rng.choice((0x80, 0x80, 0))]))

def lz_object(out, routine, bases, count, seed):
    """Captured states of an LZ / water object, with Sonic at random offsets around it
    (close for the solid ones, wide for the badniks' detection ranges), random speeds,
    status, routine and pad; the object's timers and flags (LZ_FIELDS); f_switch, the
    water line, the air counter, locked controls; the camera far away now and then
    (deleted, or a spawner off screen)."""
    import random
    rng = random.Random(seed)
    sts = [load(b) for b in bases]
    rng2 = random.Random(seed * 7919 + 1)                      # lz_extra's own stream
    wide = routine in ('Jaws', 'Burrobot', 'Orbinaut', 'Gargoyle', 'Harpoon', 'DrownCount', 'Fan', 'Bomb')
    n = 0
    for k in range(count):
        st = bytearray(rng.choice(sts))
        a0 = _a0(st)
        ox, oy = _ram(st, a0 + 8, 2), _ram(st, a0 + 0xC, 2)
        r = rng.choice((160, 96)) if wide else rng.choice((24, 48, 64))
        if rng.randrange(4):
            poke(st, 0xD008, struct.pack('>H', (ox + rng.randint(-r, r)) & 0xFFFF))
            poke(st, 0xD00C, struct.pack('>H', (oy + rng.randint(-r, r)) & 0xFFFF))
        for off in (0x10, 0x12, 0x14):
            if rng.randrange(2):
                poke(st, 0xD000 + off, struct.pack('>H', rng.randint(-0x800, 0x800) & 0xFFFF))
        if rng.randrange(2):
            poke(st, 0xD022, bytes([rng.randrange(256) & 0x2F]))   # air, roll, standing, pushing
        poke(st, 0xD024, bytes([rng.choice((2, 2, 2, 2, 4, 6))]))
        poke(st, 0xF602, bytes([rng.choice((0, 0, 1, 2, 4, 8, rng.randrange(256)))]))   # held
        poke(st, 0xF603, bytes([rng.choice((0, 0, 0, 0x10, 0x40, rng.randrange(256)))]))  # pressed
        if rng.randrange(6) == 0:
            poke(st, 0xF7C8, bytes([rng.choice((1, 0x81))]))       # f_playerctrl
        for off, size, values in LZ_FIELDS.get(routine, ()):
            if values is None:                                     # absolute RAM, any byte
                poke(st, off, bytes([rng.randrange(256)]))
                continue
            v = rng.choice(values)
            if v is not None:
                poke(st, a0 + off, v.to_bytes(size, 'big'))
        if routine in ('MovingBlock', 'CirclingPlatform', 'Elevator', 'VanishPlatform') and st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 4:   # stood on:
            poke(st, 0xD03D, bytes([((a0 & 0xFFFF) - 0xD000) >> 6]))   # Sonic's side too
            poke(st, 0xD022, bytes([(st[RAM_OFF + 0xD022] | 0x08) & 0xFD]))
            poke(st, a0 + 0x22, bytes([st[RAM_OFF + ((a0 + 0x22) & 0xFFFF)] | 0x08]))
        if st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 0:            # a new object, as ObjPosLoad
            keep = {0x00, 0x01, 0x08, 0x09, 0x0C, 0x0D, 0x22, 0x23, 0x28}   # leaves it
            if routine == 'LavaBall':
                keep.add(0x29)                                     # set by the MZ boss before
                poke(st, 0xFE10, bytes([rng.choice((2, 2, 3))]))   # MZ, or SLZ's art
            for off in range(0x40):
                if off not in keep:
                    poke(st, a0 + off, bytes(1))
        if routine in LZ_SUBTYPE and rng.randrange(2):
            sub = st[RAM_OFF + ((a0 + 0x28) & 0xFFFF)]
            mask, top = LZ_SUBTYPE[routine]
            v = rng.randrange(256) & mask
            while v > top:
                v = rng.randrange(256) & mask
            poke(st, a0 + 0x28, bytes([(sub & ~mask & 0xFF) | v]))
        if rng.randrange(3) == 0:                                  # the object on / off screen
            rb = st[RAM_OFF + ((a0 + 1) & 0xFFFF)]
            poke(st, a0 + 1, bytes([rb ^ 0x80]))
        if rng.randrange(2):
            poke(st, 0xF7E0 + rng.randrange(16), bytes([rng.choice((0, 1, 0x80, 0x81))]))   # f_switch
        if rng.randrange(3) == 0:                                  # the water line near the object
            poke(st, 0xF646, struct.pack('>H', (oy + rng.randint(-48, 48)) & 0xFFFF))
        if routine == 'DrownCount':                                # underwater, air about to run out
            if rng.randrange(4):
                poke(st, 0xD022, bytes([st[RAM_OFF + 0xD022] | 0x40]))
            poke(st, 0xFE14, struct.pack('>H', rng.choice((0, 1, 2, 6, 11, 12, 13, 15, 20, 25, 30))))
            poke(st, 0xD024, bytes([rng.choice((2, 2, 2, 4, 6))]))
        elif rng.randrange(4) == 0:
            poke(st, 0xFE14, struct.pack('>H', rng.choice((0, 1, 5, 12, 25, 30))))   # v_air
        if rng.randrange(3) == 0:
            poke(st, 0xF7C0, bytes([rng.choice((0, 1))]))          # f_conveyrev
        if routine == 'FloatingBlock' and rng.randrange(4) == 0:    # SYZ 3's block $37: the real one
            for off in range(0x40):                                # at $1BB8, the fake ones elsewhere
                if off not in (0x00, 0x01, 0x08, 0x09, 0x0C, 0x0D, 0x22, 0x23):
                    poke(st, a0 + off, bytes(1))
            poke(st, a0 + 0x28, bytes([0x37]))
            poke(st, a0 + 8, struct.pack('>H', rng.choice((0x1BB8, 0x1BB8, 0x1BB7, 0x1BB9, 0x1F38))))
            poke(st, 0xF7CE, bytes([rng.choice((0, 1))]))          # f_obj56
        lz_extra(st, a0, routine, rng2)
        if routine == 'ChainStomp':                               # v_obj31ypos's sign; the block's length
            poke(st, 0xF7A4, bytes([rng.choice((0, 0, 0x80))]))
            if st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 2 and rng.randrange(2):   # the switch type
                poke(st, a0 + 0x28, bytes([st[RAM_OFF + ((a0 + 0x28) & 0xFFFF)] & 0xF0]))
                poke(st, 0xF7E0 + st[RAM_OFF + ((a0 + 0x3A) & 0xFFFF)] % 16, bytes([rng.choice((0, 1, 1))]))
            poke(st, 0xFE0F, bytes([rng.choice((0, 0x10, rng.randrange(256)))]))   # the rising sound's frames
            k = rng.randrange(4)
            if k == 0:                                             # current at its length (landed)
                poke(st, a0 + 0x32, struct.pack('>H', _ram(st, a0 + 0x34, 2)))
            elif k == 1:                                           # just above it, falling fast
                poke(st, a0 + 0x32, struct.pack('>H', (_ram(st, a0 + 0x34, 2) - rng.randint(1, 0x300)) & 0xFFFF))
                poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0x200, 0x400, 0x700))))
                poke(st, a0 + 0x36, struct.pack('>H', 0))
                poke(st, a0 + 1, bytes([st[RAM_OFF + ((a0 + 1) & 0xFFFF)] | rng.choice((0, 0x80, 0x80))]))
            elif k == 2:                                           # rising past the top
                poke(st, a0 + 0x32, struct.pack('>H', rng.randint(0, 0x7F)))
                poke(st, a0 + 0x36, struct.pack('>H', 1))
                poke(st, a0 + 0x38, struct.pack('>H', 0))
        if routine == 'CollapseFloor' and rng.randrange(3):
            rt = rng.choice((0, 2, 4, 4, 6, 6, 0xA))
            poke(st, a0 + 0x24, bytes([rt]))
            if rt in (4, 0xA) or (rt == 6 and rng.randrange(2)):  # Sonic on it
                poke(st, 0xD03D, bytes([((a0 & 0xFFFF) - 0xD000) >> 6]))
                poke(st, 0xD022, bytes([(st[RAM_OFF + 0xD022] | 0x08) & 0xFD]))
                poke(st, a0 + 0x22, bytes([st[RAM_OFF + ((a0 + 0x22) & 0xFFFF)] | 0x08]))
                poke(st, 0xD008, struct.pack('>H', (_ram(st, a0 + 8, 2) + rng.randint(-40, 40)) & 0xFFFF))
            if rt == 0:
                poke(st, 0xFE10, bytes([rng.choice((2, 3, 5))]))
        if routine == 'LargeGrass' and rng.randrange(2):           # stood on (obSolid) or not
            on = rng.randrange(2)
            poke(st, a0 + 0x25, bytes([on]))
            if on:
                poke(st, 0xD03D, bytes([((a0 & 0xFFFF) - 0xD000) >> 6]))
                poke(st, 0xD022, bytes([(st[RAM_OFF + 0xD022] | 0x08) & 0xFD]))
                poke(st, a0 + 0x22, bytes([st[RAM_OFF + ((a0 + 0x22) & 0xFFFF)] | 0x08]))
                poke(st, 0xD008, struct.pack('>H', (_ram(st, a0 + 8, 2) + rng.randint(-70, 70)) & 0xFFFF))
        if routine == 'PushBlock' and st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 0:
            poke(st, 0xFE10, bytes([rng.choice((1, 2, 2))]))       # LZ's art (unused) or MZ's
        if routine == 'PushBlock' and st[RAM_OFF + ((a0 + 0x32) & 0xFFFF)] == 1 and \
                st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 2 and rng.randrange(2):   # thrown up by a geyser:
            poke(st, a0 + 0x22, bytes([st[RAM_OFF + ((a0 + 0x22) & 0xFFFF)] | 2]))   # back down onto the lava
            poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0x80, 0x100, 0x300))))
            poke(st, a0 + 0xC, struct.pack('>H', (_ram(st, a0 + 0xC, 2) - rng.randint(0, 6)) & 0xFFFF))
            poke(st, a0 + 0x25, bytes([rng.choice((0, 4))]))
        if routine == 'PushBlock':                                 # Sonic pushing it; the special places
            if rng.randrange(2):
                side = rng.choice((-1, 1))
                poke(st, 0xD008, struct.pack('>H', (_ram(st, a0 + 8, 2) + side * rng.randint(20, 30)) & 0xFFFF))
                poke(st, 0xD00C, struct.pack('>H', (_ram(st, a0 + 0xC, 2) + rng.randint(-4, 4)) & 0xFFFF))
                poke(st, 0xD022, bytes([(0x20 | (1 if side > 0 else 0)) if rng.randrange(3) else rng.choice((0, 1))]))
                poke(st, 0xD010, struct.pack('>H', (-side * rng.choice((0, 0x100, 0x600))) & 0xFFFF))
            if rng.randrange(4) == 0:
                poke(st, 0xFE10, struct.pack('>H', rng.choice((0x200, 0x201, 0x202))))
                poke(st, a0 + 8, struct.pack('>H', rng.choice((0xA20, 0xA60, 0xAA0, 0xAA1, 0xDD0, 0xCC0, 0xBA0, 0x560, 0x5C0))))
        if routine == 'Caterkiller':
            rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
            k = rng.randrange(5)
            if rt == 2 and k == 0:                                 # a new one: cleared as ObjPosLoad leaves it
                for off in range(0x40):
                    if off not in (0x00, 0x01, 0x08, 0x09, 0x0C, 0x0D, 0x22, 0x23, 0x28):
                        poke(st, a0 + off, bytes(1))
                poke(st, a0 + 0xC, struct.pack('>H', (_ram(st, a0 + 0xC, 2) + rng.randint(0, 4)) & 0xFFFF))
                rt = 0
            elif k == 1:                                           # a fragment, falling or flipped
                poke(st, a0 + 0x24, bytes([0xC]))
                poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0, 0x100, 0x400, 0xFC00))))
                poke(st, a0 + 0x22, bytes([rng.choice((0, 1))]))
            elif k == 2 and rt in (2, 4, 6, 8):                    # hit: fragmentating, either way
                poke(st, a0 + 0x22, bytes([rng.choice((0x80, 0x81))]))
            if rt == 0:                                            # set up in any of its zones, either way
                poke(st, 0xFE10, bytes([rng.choice((2, 4, 5))]))
                poke(st, a0 + 1, bytes([rng.choice((0, 1))]))
                poke(st, a0 + 0x22, bytes([st[RAM_OFF + ((a0 + 1) & 0xFFFF)]]))
            elif rt == 2 and rng.randrange(2):                     # the head crawling off a ledge
                poke(st, a0 + 0x25, bytes([2]))
                poke(st, a0 + 0x2A, bytes([rng.randint(1, 16)]))
                poke(st, a0 + 0x10, struct.pack('>H', rng.choice((0xFF40, 0xFF00, 0xFE00))))
                poke(st, a0 + 0xC, struct.pack('>H', (_ram(st, a0 + 0xC, 2) + rng.choice((-12, -16, -20, 9, 12))) & 0xFFFF))
                poke(st, a0 + 0x0A, struct.pack('>H', rng.choice((0, 0x4000, 0xC000))))
            elif rt in (4, 6, 8) and rng.randrange(2):             # a segment where the head turned
                par = _ram(st, a0 + 0x3E, 2)
                if par >= 0xD000:
                    pos = st[RAM_OFF + ((a0 + 0x3C) & 0xFFFF)] & 0x0F
                    poke(st, par + 0x2C + pos, bytes([0x80]))
                    poke(st, par + 0x25, bytes([2]))
                    poke(st, par + 0x10, struct.pack('>H', rng.choice((0xFF40, 0xFF80))))
                    poke(st, a0 + 0x3E - 0x30 + 0x30, bytes(0))     # (no-op: keep the pointer)
                    poke(st, a0 + 0x0A, struct.pack('>H', rng.choice((0, 0x4000, 0xC000))))
                    poke(st, a0 + 0x22, bytes([rng.choice((0, 1))]))
        if routine == 'Bumper' and rng.randrange(2):              # hit 0-11 times (the respawn entry)
            rn = st[RAM_OFF + ((a0 + 0x23) & 0xFFFF)]
            if rn:
                poke(st, 0xFC02 + rn, bytes([rng.choice((0x80, 0x81, 0x88, 0x89, 0x8A, 0x8B))]))
            else:
                poke(st, a0 + 0x23, bytes([rng.choice((0, 2, 0x10))]))
        if routine == 'Roller':                                   # Sonic 256 px past it; 48 px left of him
            r2 = st[RAM_OFF + ((a0 + 0x25) & 0xFFFF)]
            if r2 == 0 and rng.randrange(2):
                d = rng.choice((0xFF, 0x100, 0x101, rng.randint(0, 0x300)))
                poke(st, 0xD008, struct.pack('>H', (ox + d) & 0xFFFF))
                if rng.randrange(6) == 0:                           # near the level's left edge
                    poke(st, 0xD008, struct.pack('>H', rng.randint(0, 0x110)))
            elif r2 == 4 and rng.randrange(2):
                poke(st, 0xD008, struct.pack('>H', (ox + rng.choice((47, 48, 49, rng.randint(0, 100)))) & 0xFFFF))
            elif r2 == 6 and rng.randrange(2):                    # falling back onto the floor
                poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0, 0x100, 0x400))))
                poke(st, a0 + 0xC, struct.pack('>H', (oy + rng.randint(-4, 12)) & 0xFFFF))
        if routine in ('Roller', 'Yadrin') and rng.randrange(3) == 0:   # rolling / walking: the floor
            moving = 4 if routine == 'Roller' else 2              # -9..$D px away (the -8 / $C limits)
            if st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 2 and st[RAM_OFF + ((a0 + 0x25) & 0xFFFF)] == moving:
                poke(st, a0 + 0x10, struct.pack('>H', 0))
                poke(st, a0 + 0xC, struct.pack('>H', (oy - rng.randint(-9, 0xD)) & 0xFFFF))
        if routine == 'Elevator':                                 # the type for the routine; at the end
            rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
            if rt == 0:
                poke(st, a0 + 0x28, bytes([rng.choice((0, 1, 3, 0xC, 0x8A, 0x83))]))
            elif rt == 6:
                poke(st, a0 + 0x3C, struct.pack('>H', rng.choice((1, 2, 0x30))))
            else:
                poke(st, a0 + 0x28, bytes([rng.randrange(10)]))
                h = rng.choice((0x40, 0x80, 0xD0))
                poke(st, a0 + 0x3C, struct.pack('>H', h))
                if rng.randrange(2):                             # at its target: no speed, slowing
                    poke(st, a0 + 0x38, struct.pack('>H', 0))
                    poke(st, a0 + 0x3A, bytes([1]))
                    poke(st, a0 + 0x34, struct.pack('>I', ((2 * h + rng.choice((0, 0, -1))) & 0xFFFF) << 16))
                else:
                    poke(st, a0 + 0x34, struct.pack('>I', rng.randrange(2 * h) << 16))
        if routine == 'Seesaw':                                   # the seesaw, or its ball in any phase
            rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
            if rt >= 6:
                poke(st, a0 + 0x24, bytes([rng.choice((6, 8, 8, 0xA, 0xA))]))
                poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0, 0x100, 0x400, 0xF800, 0xFC00))))
                poke(st, a0 + 0x10, struct.pack('>H', rng.choice((0, 0xA0, 0xFF60))))
                poke(st, a0 + 0xC, struct.pack('>H', (_ram(st, a0 + 0x34, 2) - rng.randint(0, 0x40)) & 0xFFFF))
                poke(st, a0 + 8, struct.pack('>H', (_ram(st, a0 + 0x30, 2) + rng.choice((-40, 40, -20, 20))) & 0xFFFF))
                par = _ram(st, a0 + 0x3E, 2)
                if par >= 0xD000:
                    poke(st, par + 0x3A, bytes([rng.choice((0, 1, 2))]))
                    poke(st, par + 0x1A, bytes([rng.choice((0, 1, 2))]))
                    poke(st, par + 0x38, struct.pack('>H', rng.choice((0, 0x9FF, 0xA00, 0xC00))))
                    if rng.randrange(2):                         # Sonic on the seesaw
                        poke(st, 0xD03D, bytes([((par & 0xFFFF) - 0xD000) >> 6]))
                        poke(st, 0xD022, bytes([(st[RAM_OFF + 0xD022] | 0x08) & 0xFD]))
                        poke(st, par + 0x22, bytes([st[RAM_OFF + par + 0x22] | 0x08]))
            else:
                poke(st, a0 + 0x24, bytes([rng.choice((0, 2, 2, 4, 4))]))
                if st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 0:      # as ObjPosLoad leaves it
                    poke(st, a0 + 0x28, bytes([rng.choice((0, 0xFF))]))
                    poke(st, a0 + 0x1A, bytes(1))
                    poke(st, a0 + 0x22, bytes([rng.choice((0, 1))]))
                if st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 4:
                    poke(st, 0xD03D, bytes([((a0 & 0xFFFF) - 0xD000) >> 6]))
                    poke(st, 0xD022, bytes([(st[RAM_OFF + 0xD022] | 0x08) & 0xFD]))
                    poke(st, a0 + 0x22, bytes([st[RAM_OFF + ((a0 + 0x22) & 0xFFFF)] | 0x08]))
                    poke(st, 0xD008, struct.pack('>H', (ox + rng.randint(-48, 48)) & 0xFFFF))
        if routine == 'Bomb':                                     # the fuse's parent, the waits' ends
            rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
            if rt in (4, 6):
                poke(st, a0 + 0x34, struct.pack('>H', oy))
                poke(st, a0 + 1, bytes([st[RAM_OFF + ((a0 + 1) & 0xFFFF)] | rng.choice((0, 0x80))]))
                poke(st, a0 + 0x30, struct.pack('>H', rng.choice((0, 1, 50))))
        if routine in ('VanishPlatform', 'SpinPlatform', 'SpinConvey') and rng.randrange(3) == 0:   # stood on
            poke(st, 0xD03D, bytes([((a0 & 0xFFFF) - 0xD000) >> 6]))                  # as it vanishes
            poke(st, 0xD022, bytes([(st[RAM_OFF + 0xD022] | 0x08) & 0xFD]))
            poke(st, a0 + 0x22, bytes([st[RAM_OFF + ((a0 + 0x22) & 0xFFFF)] | 0x08]))
            poke(st, a0 + 0x1A, bytes([rng.choice((1, 2, 3))]))
        if routine in ('SpinPlatform', 'Electro', 'Teleport', 'SpinConvey'):
            poke(st, a0 + 1, bytes([st[RAM_OFF + ((a0 + 1) & 0xFFFF)] & 0x7F | rng.choice((0, 0x80, 0x80))]))
        if routine == 'Conveyor':                                 # Sonic on the belt or not
            poke(st, 0xD008, struct.pack('>H', (ox + rng.randint(-0x90, 0x90)) & 0xFFFF))
            poke(st, 0xD00C, struct.pack('>H', (oy + rng.randint(-56, 8)) & 0xFFFF))
            poke(st, 0xD022, bytes([rng.choice((0, 0, 2))]))
        if routine == 'Cannonball' and rng.randrange(2):         # landing, anywhere on the level
            poke(st, a0 + 8, struct.pack('>H', (ox + rng.randint(-0x200, 0x200)) & 0xFFFF))
            poke(st, a0 + 0xC, struct.pack('>H', (oy + rng.randint(-8, 24)) & 0xFFFF))
            poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0x100, 0x400))))
        if routine == 'Junction':                                 # Sonic pushing it from either side
            side = rng.choice((-1, 1))
            poke(st, 0xD008, struct.pack('>H', (ox + side * rng.randint(0x28, 0x34)) & 0xFFFF))
            poke(st, 0xD00C, struct.pack('>H', (oy + rng.randint(-8, 8)) & 0xFFFF))
            poke(st, 0xF7E0 + st[RAM_OFF + ((a0 + 0x38) & 0xFFFF)] % 16, bytes([rng.choice((0, 1))]))
        if routine == 'RunningDisc':                              # on the disc at the speed limits
            poke(st, 0xD008, struct.pack('>H', (_ram(st, a0 + 0x32, 2) + rng.randint(-0x50, 0x50)) & 0xFFFF))
            poke(st, 0xD00C, struct.pack('>H', (_ram(st, a0 + 0x30, 2) + rng.randint(-0x50, 0x50)) & 0xFFFF))
            poke(st, 0xD014, struct.pack('>H', rng.choice((0x3FF, 0x400, 0xF00, 0xF01, 0xFC01, 0xFC00, 0xF100, 0xF0FF, 0)) ))
            poke(st, 0xD022, bytes([rng.choice((0, 0, 2, 4))]))
        if routine == 'Saws':                                     # Sonic where the ground saws start
            poke(st, 0xD008, struct.pack('>H', (ox + rng.randint(-0x140, 0x140)) & 0xFFFF))
            poke(st, 0xD00C, struct.pack('>H', (oy + rng.randint(-0x90, 0x90)) & 0xFFFF))
            if rng.randrange(6) == 0:
                poke(st, 0xD008, struct.pack('>H', rng.randint(0, 0xC0)))
            if rng.randrange(3) == 0:
                poke(st, 0xFE64, bytes([0x18]))                   # the up-down saw's buzz
            if rng.randrange(3) == 0:                             # Sonic exactly 128 px above / below
                poke(st, 0xD00C, struct.pack('>H', (oy + rng.choice((-129, -128, -127, 127, 128, 129))) & 0xFFFF))
                poke(st, 0xD008, struct.pack('>H', (ox + rng.choice((200, 300, -240, -300))) & 0xFFFF))
        if routine == 'SpinConvey':
            poke(st, 0xF7C0, bytes([rng.choice((0, 1))]))         # f_conveyrev
            poke(st, 0xFE11, bytes([rng.choice((0, 0, 2))]))      # SBZ 3's despawn rule
            if st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 0:
                sub = rng.choice((None, 0x80, 0x81, 0x83, 0x85))
                if sub is not None:
                    poke(st, a0 + 0x28, bytes([sub]))
                    poke(st, 0xF7C1 + (sub & 0x7F), bytes([rng.choice((0, 1))]))
            if st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 2 and rng.randrange(2):   # at a corner, either way
                poke(st, a0 + 0x3A, bytes([rng.choice((4, 0xFC))]))
                poke(st, a0 + 0x38, bytes([rng.choice((0, 4, 8, (st[RAM_OFF + ((a0 + 0x39) & 0xFFFF)] - 4) & 0xFF))]))
                poke(st, a0 + 8, struct.pack('>H', _ram(st, a0 + 0x34, 2)))
                poke(st, a0 + 0xC, struct.pack('>H', _ram(st, a0 + 0x36, 2)))
                poke(st, a0 + 0x1A, bytes([rng.choice((0, 0, 1))]))
            if rng.randrange(4) == 0:
                poke(st, a0 + 0x2F, bytes([rng.choice((0, 0x80, 0x83))]))
                bx = _ram(st, a0 + 0x30, 2) & 0xFF80                 # d0 around $FF00 / $FF80 (SBZ 3's rule)
                poke(st, 0xF700, struct.pack('>H', (bx + 0x80 + rng.choice((0x80, 0x100, 0x180, 0x200, 0x2C0, -0x400))) & 0xFFFF))
        if routine == 'Teleport':                                 # Sonic in it; the last tube's rings
            poke(st, 0xD008, struct.pack('>H', (ox + rng.randint(-20, 20)) & 0xFFFF))
            poke(st, 0xD00C, struct.pack('>H', (oy + rng.randint(-36, 36)) & 0xFFFF))
            poke(st, 0xFE20, struct.pack('>H', rng.choice((0, 49, 50, 80))))
            poke(st, 0xF7C8, bytes([rng.choice((0, 0, 1, 0x81))]))
            poke(st, a0 + 0x28, bytes([rng.randrange(8)]))
            ent = st[RAM_OFF + ((a0 + 0x3B) & 0xFFFF)]
            if ent == 0:                                          # not set up yet: only Tele_Main
                poke(st, a0 + 0x24, bytes([0]))
            elif rng.randrange(2):                                # a bend within the table only
                poke(st, a0 + 0x3A, bytes([rng.randrange(ent // 4) * 4]))
            if st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 6 and rng.randrange(2):   # at a bend
                poke(st, a0 + 0x2E, bytes([0]))
            if st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] in (4, 6) and rng.randrange(2):   # the next bend any way
                poke(st, a0 + 0x32, bytes([0x7E]))
                tx, ty = _ram(st, a0 + 0x36, 2), _ram(st, a0 + 0x38, 2)
                dx, dy = rng.randint(-0x100, 0x100), rng.randint(-0x100, 0x100)
                poke(st, 0xD008, struct.pack('>H', (tx + dx) & 0xFFFF))
                poke(st, 0xD00C, struct.pack('>H', (ty + dy) & 0xFFFF))
                poke(st, a0 + 0xC, struct.pack('>H', _ram(st, 0xD00C, 2)))
        if routine == 'ScrapEggman':                              # every step of the leap; the switch
            rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
            if rt == 2:
                poke(st, a0 + 0x25, bytes([rng.choice((0, 2, 4, 4, 6))]))
                poke(st, a0 + 0x3C, struct.pack('>H', rng.choice((0, 1, 2, 15, 180))))
                poke(st, a0 + 0x10, struct.pack('>H', rng.choice((0, 0, 0xFF04))))
                poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0, 0, 0xFC40, 0x100, 0xFFDC))))
                poke(st, a0 + 8, struct.pack('>H', rng.choice((0x2132, 0x2133, 0x2131, 0x2160))))
                poke(st, a0 + 0xC, struct.pack('>H', rng.choice((0x594, 0x595, 0x59A, 0x59B, 0x5A4))))
                poke(st, 0xD008, struct.pack('>H', 0x2160 - rng.choice((127, 128, 129, 0x200))))
            elif rt == 4:
                par = _ram(st, a0 + 0x36, 2)
                poke(st, a0 + 0x25, bytes([rng.choice((0, 0, 2))]))
                if par >= 0xD000:
                    poke(st, par + 0x28, struct.pack('>H', rng.choice((0, 0x5357))))
        if routine == 'FalseFloor':                               # the floor's break steps; a block told to go
            rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
            if rt in (2, 4):
                poke(st, a0 + 0x24, bytes([rng.choice((2, 4, 4))]))
                poke(st, a0 + 0x28, struct.pack('>H', rng.choice((0, 0x474F))))
                poke(st, a0 + 0x1A, bytes([rng.choice((0, 1, 6, 7))]))
                poke(st, a0 + 0x1E, bytes([rng.choice((0, 0xD, 0xE, 0xF, 0x80))]))
                if rng.randrange(2):
                    poke(st, a0 + 0x22, bytes([st[RAM_OFF + ((a0 + 0x22) & 0xFFFF)] | 8]))
            elif rt in (8, 0xA):
                poke(st, a0 + 0x24, bytes([rng.choice((8, 8, 0xA))]))
                poke(st, a0 + 0x28, struct.pack('>H', rng.choice((0, 0x474F))))
                poke(st, a0 + 1, bytes([rng.choice((0x04, 0x84))]))
        if routine == 'ChkHitLeftRightWall':                      # the object nearer a wall; d7 any slot
            set_reg(st, 'd7', rng.randrange(0x60))
            poke(st, a0 + 8, struct.pack('>H', (ox + rng.randint(-256, 256)) & 0xFFFF))
            poke(st, a0 + 0xC, struct.pack('>H', (oy + rng.randint(-32, 32)) & 0xFFFF))
        # Exact distance thresholds (one pixel either side), Sonic placed on them.
        thr = {'MarbleBrick': ('x', (0x8F, 0x90, 0x91)), 'LavaWall': ('y', (95, 96, 97)), 'Bomb': ('x', (95, 96, 97)),
               'ChainStomp': ('x', (143, 144, 145)), 'GeyserMaker': ('up', (0x16F, 0x170, 0x171))}
        if routine in thr and rng.randrange(3) == 0:
            axis, ds = thr[routine]
            d = rng.choice(ds) * rng.choice((-1, 1) if axis != 'up' else (-1,))
            if axis == 'x':
                poke(st, 0xD008, struct.pack('>H', (_ram(st, a0 + 8, 2) + d) & 0xFFFF))
            else:
                poke(st, 0xD00C, struct.pack('>H', (_ram(st, a0 + 0xC, 2) + d) & 0xFFFF))
                if routine == 'LavaWall':
                    poke(st, 0xD008, struct.pack('>H', (_ram(st, a0 + 8, 2) + rng.randint(-100, 100)) & 0xFFFF))
            if routine == 'MarbleBrick':
                poke(st, a0 + 0x28, bytes([2]))
                poke(st, a0 + 1, bytes([st[RAM_OFF + ((a0 + 1) & 0xFFFF)] | 0x80]))
            if routine == 'ChainStomp' and st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 2:
                poke(st, a0 + 0x28, bytes([(st[RAM_OFF + ((a0 + 0x28) & 0xFFFF)] & 0xF0) | rng.choice((3, 5))]))
            if routine == 'LavaWall':
                poke(st, a0 + 0x24, bytes([4]))
            if routine == 'GeyserMaker':
                poke(st, a0 + 0x24, bytes([2]))
                poke(st, a0 + 0x32, struct.pack('>H', 0))
        if routine == 'PushBlock' and rng.randrange(4) == 0:      # pushed with the floor 3-6 px below
            poke(st, a0 + 0x25, bytes([0]))
            poke(st, a0 + 0x32, bytes([0]))
            poke(st, a0 + 0xC, struct.pack('>H', (_ram(st, a0 + 0xC, 2) - rng.randint(0, 7)) & 0xFFFF))
            poke(st, a0 + 1, bytes([st[RAM_OFF + ((a0 + 1) & 0xFFFF)] | 0x80]))
            side = rng.choice((-1, 1))
            poke(st, 0xD008, struct.pack('>H', (_ram(st, a0 + 8, 2) + side * rng.randint(24, 27)) & 0xFFFF))
            poke(st, 0xD00C, struct.pack('>H', _ram(st, a0 + 0xC, 2)))
            poke(st, 0xD022, bytes([0x20 | (1 if side > 0 else 0)]))
            poke(st, a0 + 0x28, bytes([0]))
        if routine == 'GlassBlock' and rng.randrange(2):           # any type (3: the stomp, in no layout)
            rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
            sheen = 8 if rt in (4, 8) else 0
            poke(st, a0 + 0x28, bytes([rng.choice((0, 1, 2, 3, 3, 3, 4, 0x14)) | sheen]))
        if routine == 'LavaBall' and rng.randrange(4) == 0 and not st[RAM_OFF + 0xD022] & 2:
            poke(st, a0 + 0x24, bytes([2]))                        # falling (type 5) onto the floor
            poke(st, a0 + 0x28, bytes([5]))                        # Sonic stands on
            poke(st, a0 + 8, struct.pack('>H', _ram(st, 0xD008, 2)))
            poke(st, a0 + 0xC, struct.pack('>H', (_ram(st, 0xD00C, 2) + 0x13 - 8 + rng.randint(-6, 10)) & 0xFFFF))
            poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0x200, 0x400))))
        elif routine == 'LavaBall' and rng.randrange(4) == 0:    # rising (type 4) under a ceiling:
            for i in range(0x80):                                  # where a Basaran hangs
                slot = 0xD000 + i * 0x40
                if st[RAM_OFF + slot] == 0x55 and st[RAM_OFF + slot + 0x25] == 0:
                    poke(st, a0 + 0x24, bytes([2]))
                    poke(st, a0 + 0x28, bytes([4]))
                    poke(st, a0 + 8, struct.pack('>H', _ram(st, slot + 8, 2)))
                    poke(st, a0 + 0xC, struct.pack('>H', (_ram(st, slot + 0xC, 2) + rng.randint(-64, 0)) & 0xFFFF))
                    poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0xFC00, 0xFE00, 0xFF00))))
                    break
        if routine == 'Basaran' and rng.randrange(2):
            r2 = st[RAM_OFF + ((a0 + 0x25) & 0xFFFF)]
            if r2 == 2:                                            # dropping: at Sonic's height
                poke(st, a0 + 0x36, struct.pack('>H', (_ram(st, a0 + 0xC, 2) + rng.randint(-4, 20)) & 0xFFFF))
            elif r2 == 6 or (r2 == 0 and rng.randrange(2)):        # back up, at the ceiling
                poke(st, a0 + 0x25, bytes([6]))
                poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0, 0xFFE8, 0xFF00))))
                poke(st, a0 + 0xC, struct.pack('>H', (_ram(st, a0 + 0xC, 2) + rng.randint(-2, 6)) & 0xFFFF))
        if routine in ('Basaran', 'LavaWall'):                     # debug mode, Sonic hurt / dead
            poke(st, 0xFE08, struct.pack('>H', rng.choice((0, 0, 0, 0, 1))))
            set_reg(st, 'd7', rng.randrange(0x60))                 # ExecuteObjects' slot counter
        if routine == 'SmashBlock':                               # Sonic rolling onto it or not; the chain
            poke(st, 0xD01C, bytes([rng.choice((2, 2, 0, 1))]))
            poke(st, 0xF7D0, struct.pack('>H', rng.choice((0, 2, 4, 6, 0x1C, 0x1E, 0x20))))
        if routine == 'Button' and rng.randrange(3) == 0:           # an MZ push block on it
            slot = 0xD800 + 0x40 * rng.randrange(96)
            if slot != a0:
                poke(st, slot, bytes([0x33]))
                poke(st, slot + 1, bytes([0x84]))
                poke(st, slot + 0x28, bytes([rng.randrange(2)]))
                poke(st, slot + 8, struct.pack('>H', (ox + rng.randint(-40, 40)) & 0xFFFF))
                poke(st, slot + 0xC, struct.pack('>H', (oy + rng.randint(-30, 10)) & 0xFFFF))
        if rng.randrange(10) == 0:                                 # far away: out of range
            poke(st, 0xF700, struct.pack('>H', (ox + rng.choice((-0x400, 0x400))) & 0xFFFF))
        if routine == 'MovingBlock' and st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 4 and \
                st[RAM_OFF + ((a0 + 0x28) & 0xFFFF)] & 0x0F == 7:     # the LZ 1 raft: never stood on
            poke(st, a0 + 0x24, bytes([2]))                      # while hidden (addq.l #4,sp there)
        save('%s/%s-lz%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def prison(out, routine, bases, count, seed):
    """The prison capsule's captured states, varied: the setup with each subtype (2: the
    unused one with a boss hit count); the body with the capsule open (v_bossstatus 2) and
    Sonic on it or not; the end of the act with the animals gone from the slots it checks
    (FixBugs = 0: 63 slots from $D040), one left at the first or last of them, or one just
    past them; the camera far away (deleted)."""
    import random
    rng = random.Random(seed)
    sts = [load(b) for b in bases]
    n = 0
    for k in range(count):
        st = bytearray(rng.choice(sts))
        a0 = _a0(st)
        case = k % 6
        if case == 4:                                   # the explosions' or the animals' last frame
            poke(st, a0 + 0x24, bytes([rng.choice((0xA, 0xC))]))
            poke(st, a0 + 0x1E, struct.pack('>H', rng.choice((1, 1, 2))))
            poke(st, 0xFE0F, bytes([rng.randrange(256)]))
        elif case == 5:                                 # the switch pressed or not, Sonic on it
            poke(st, a0 + 0x24, bytes([4]))
            poke(st, a0 + 0x25, bytes([rng.choice((0, 1))]))
            poke(st, 0xD022, bytes([rng.choice((0, 0x08, 0x0A))]))
        elif case == 0:                                 # the setup
            poke(st, a0 + 0x24, bytes([0]))
            poke(st, a0 + 0x28, bytes([rng.randrange(4)]))
        elif case == 1:                                 # the body, open or not
            poke(st, a0 + 0x24, bytes([2]))
            poke(st, 0xF7A7, bytes([rng.choice((0, 1, 2, 2))]))
            poke(st, a0 + 0x25, bytes([rng.choice((0, 1))]))
            poke(st, 0xD022, bytes([rng.choice((0, 0x08, 0x0A))]))
        elif case == 2:                                 # the end of the act
            poke(st, a0 + 0x24, bytes([0xE]))
            for i in range(1, 0x80):
                if st[RAM_OFF + 0xD000 + i * 0x40] == 0x28:
                    poke(st, 0xD000 + i * 0x40, bytes([0]))
            where = rng.choice((None, None, 0xD040, 0xDFC0, 0xE000))
            if where is not None:
                poke(st, where, bytes([0x28]))
        else:                                           # far away
            ox = _ram(st, a0 + 8, 2)
            poke(st, 0xF700, struct.pack('>H', (ox + rng.choice((-0x400, 0x400, 0x300))) & 0xFFFF))
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def boss_lz(out, routine, bases, count, seed):
    """Labyrinth's boss (three objects of id $77) from captured states: the ship in every
    phase (ob2ndRout 0-$E) around its targets, defeated early or not, hit (no collision,
    flashing), with its escape timer, the screen limit around the end, on screen or not,
    Sonic around the arena's checks; the face and the flame with the ship in any phase,
    hit, gone (another id) or escaping."""
    import random
    rng = random.Random(seed)
    sts = [load(b) for b in bases]
    n = 0
    w16 = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    for k in range(count):
        st = bytearray(rng.choice(sts))
        a0 = _a0(st)
        rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
        ship = a0 if rt == 2 else _ram(st, a0 + 0x36, 2)      # BossLabyrinth_ParentObj (low word)
        if rt in (2, 4, 6) and ship >= 0xD000:
            poke(st, ship + 0x25, bytes([rng.randrange(8) * 2]))
            poke(st, ship + 0x20, bytes([rng.choice((0, 0x0F, 0x0F))]))
            poke(st, ship + 0x22, bytes([rng.choice((0, 1, 0x80, 0x81))]))
            poke(st, ship + 0x3D, bytes([rng.choice((0, 0, 0xFF))]))
            poke(st, ship + 0x3E, bytes([rng.choice((0, 1, 2, 0x20))]))
            poke(st, ship + 0x3C, bytes([rng.choice((0, 1, 2, 50))]))
            tx, ty = rng.choice(((0x1E48, 0x500), (0x1E70, 0x4C0), (0x1F4C, 0xC0), (0x1E10, 0x100), (0x1E10, 0x5C0)))
            w16(st, ship + 0x30, tx + rng.randint(-3, 3))
            w16(st, ship + 0x38, ty + rng.randint(-3, 3))
            w16(st, ship + 0x10, rng.choice((0, 0x60, 0x140, -0x180, 0x400)))
            w16(st, ship + 0x12, rng.choice((0, -0x80, -0x180, -0x200, 0x100)))
            poke(st, ship + 1, bytes([rng.choice((0x04, 0x84, 0x84))]))
            poke(st, a0 + 1, bytes([rng.choice((0x04, 0x84, 0x84))]))
            if rt != 2 and rng.randrange(8) == 0:
                poke(st, ship, bytes([rng.choice((0, 0x3F))]))      # the ship gone
            if rt != 2:
                poke(st, a0 + 0x3D, bytes([rng.choice((0, 0, 0xFF))]))
        w16(st, 0xF72A, rng.choice((0x2000, 0x202E, 0x2030, 0x2032)))
        w16(st, 0xFB22, rng.choice((0, 0x0EEE)))
        w16(st, 0xD008, rng.choice((0x1D80, 0x1D9F, 0x1DA0, 0x1EC7, 0x1EC8, 0x1F00)))
        w16(st, 0xD00C, rng.choice((0xC0, 0xF0, 0xF1, 0x200, 0x400, 0x5A0)))
        poke(st, 0xD024, bytes([rng.choice((2, 2, 4, 6))]))
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def boss_mz(out, routine, bases, count, seed):
    """Marble Zone's boss ($73: ship, face, flame, tube) and its fire ($74) from captured
    states: the ship in every phase and move step, at and around its turning points,
    hit / defeated / escaping, the lava and phase timers around their thresholds, the
    screen limit around the end; the parts with the ship in any phase; the fire dropping,
    spreading (around the arena's end), falling off the edge, burning out."""
    import random
    rng = random.Random(seed)
    sts = [load(b) for b in bases]
    w16 = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    rng2 = random.Random(seed * 7919 + 2)                      # the targeted case's own stream
    n = 0
    for k in range(count):
        st = bytearray(rng.choice(sts))
        a0 = _a0(st)
        rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
        if routine == 'BossMarble':
            ship = a0 if rt == 2 else _ram(st, a0 + 0x36, 2)
            if ship >= 0xD000:
                poke(st, ship + 0x25, bytes([rng.randrange(5) * 2]))
                poke(st, ship + 0x28, bytes([rng.choice((0, 2, 4, 6))]))
                poke(st, ship + 0x20, bytes([rng.choice((0, 0x0F, 0x0F))]))
                poke(st, ship + 0x22, bytes([rng.choice((0, 1, 0x80, 0x81))]))
                poke(st, ship + 0x3E, bytes([rng.choice((0, 1, 0x18, 0x17, 0x28))]))
                w16(st, ship + 0x3C, rng.choice((0, 1, 2, 47, 48, 49, 55, 56, 180, 0xFFDA, 0xFFFF)))
                if rt == 2:
                    poke(st, a0 + 0x34, bytes([rng.choice((0, 1, 0x40, 0xFF))]))
                w16(st, ship + 0x30, rng.choice((0x1830, 0x182F, 0x1831, 0x1910, 0x190F, 0x1911, 0x1880)) )
                w16(st, ship + 0x38, rng.choice((0x22C, 0x22B, 0x22D, 0x270, 0x26F, 0x200)))
                w16(st, ship + 0x10, rng.choice((0, 0, 0x200, 0xFE00, 0x500)))
                w16(st, ship + 0x12, rng.choice((0, 0x40, 0xFFC0, 0x100, 0xFE80, 0x180)))
                poke(st, ship + 1, bytes([rng.choice((0x04, 0x84, 0x84))]))
                if rng.randrange(5) == 0:                     # dropping fire, the timer running out
                    poke(st, ship + 0x25, bytes([2]))
                    poke(st, ship + 0x28, bytes([rng.choice((2, 6))]))
                    w16(st, ship + 0x38, 0x22C)
                    w16(st, ship + 0x12, 0)
                    w16(st, ship + 0x3C, rng.choice((1, 2)))
                if rt != 2:
                    poke(st, a0 + 1, bytes([rng.choice((0x04, 0x84, 0x84))]))
            w16(st, 0xF72A, rng.choice((0x1950, 0x195E, 0x1960, 0x1962)))
            poke(st, 0xF7A7, bytes([rng.choice((0, 0, 1))]))
            w16(st, 0xFB22, rng.choice((0, 0x0EEE)))
            poke(st, 0xD024, bytes([rng.choice((2, 2, 4, 6))]))
            if ship >= 0xD000 and rt == 2 and rng2.randrange(3) == 0:   # moving (ChgDir), left end, high
                poke(st, ship + 0x25, bytes([2]))
                poke(st, ship + 0x28, bytes([rng2.choice((0, 4))]))
                poke(st, ship + 0x22, bytes([0]))
                poke(st, ship + 0x3E, bytes([0]))
                w16(st, ship + 0x30, rng2.choice((0x1830, 0x182F, 0x1800)))
                w16(st, ship + 0x38, rng2.choice((0x22B, 0x200, 0x22C)))
                w16(st, ship + 0x10, rng2.choice((0xFF00, 0xFE00, 0x100)))
                w16(st, ship + 0x12, 0)
        else:                                           # BossFire
            poke(st, a0 + 0x24, bytes([rng.choice((0, 2, 2, 2, 4, 6))]))
            poke(st, a0 + 0x25, bytes([rng.choice((0, 2, 4, 6))]))
            poke(st, a0 + 0x28, bytes([rng.choice((0, 1))]))
            poke(st, a0 + 0x29, bytes([rng.choice((0, 1, 2, 3, 30))]))
            w16(st, a0 + 8, rng.choice((0x1938, 0x193F, 0x1940, 0x1941, 0x1948, None or _ram(st, a0 + 8, 2))))
            w16(st, a0 + 0x30, (_ram(st, a0 + 8, 2) + rng.choice((0, 1, 0x10, -0x10))) & 0xFFFF)
            w16(st, a0 + 0x32, (_ram(st, a0 + 8, 2) + rng.choice((0x12, -0x12, 0, 4))) & 0xFFFF)
            w16(st, a0 + 0x12, rng.choice((0, 0x100, 0x400)))
            w16(st, a0 + 0xC, (_ram(st, a0 + 0xC, 2) + rng.choice((0, 0, -4, 4, 0xD8))) & 0xFFFF)
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def boss_syz(out, routine, bases, count, seed):
    """Spring Yard's boss ($75: ship, face, flame, spike) and its blocks ($76) from captured
    states: the ship in every phase and attack step, at and around its turning points and
    the blocks' centres (Sonic under one), the attack's heights and timers around their
    thresholds, holding a block or not, hit / defeated / escaping, the screen limit around
    the end; the parts with the ship in any of these; the blocks stood on, grabbed (the ship
    before or after them in object RAM, hit points left or not), told to break, broken."""
    import random
    rng = random.Random(seed)
    sts = [load(b) for b in bases]
    w16 = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    def find(st, oid, rt=None):
        return [0xD000 + i * 0x40 for i in range(0x80) if st[RAM_OFF + 0xD000 + i * 0x40] == oid
                and (rt is None or st[RAM_OFF + 0xD024 + i * 0x40] == rt)]
    n = 0
    for k in range(count):
        st = bytearray(rng.choice(sts))
        a0 = _a0(st)
        rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
        ships = find(st, 0x75, 2)
        blocks = find(st, 0x76, 2)
        if routine == 'BossSpringYard':
            ship = a0 if rt == 2 else _ram(st, a0 + 0x36, 2)
            if ship >= 0xD000 and rng.randrange(6):
                bi = rng.randrange(10)
                poke(st, ship + 0x25, bytes([rng.choice((0, 2, 2, 4, 4, 4, 6, 8, 0xA))]))
                poke(st, ship + 0x28, bytes([rng.choice((0, 2, 4, 6))]))
                poke(st, ship + 0x29, bytes([rng.choice((0, 0, 0xFF))]))
                poke(st, ship + 0x20, bytes([rng.choice((0, 0x0F, 0x0F))]))
                poke(st, ship + 0x21, bytes([rng.choice((0, 1, 8))]))
                poke(st, ship + 0x22, bytes([rng.choice((0, 1, 0x80, 0x81))]))
                poke(st, ship + 0x3E, bytes([rng.choice((0, 1, 0x20, 0x1F))]))
                w16(st, ship + 0x3C, rng.choice((0, 1, 2, 29, 30, 31, 32, 33, 41, 42, 43, 45, 50, 180,
                                                 0xFFE1, 0xFFE2, 0xFFE3, 0xFFFF)))
                if rng.randrange(3) == 0:
                    poke(st, ship + 0x3D, bytes([rng.choice((0, 1, 2, 3, 0xFF))]))
                cx = 0x2C10 + 32 * bi
                w16(st, ship + 0x30, rng.choice((0x2C08, 0x2C07, 0x2C09, 0x2D38, 0x2D37, 0x2D39,
                                                 cx - 1, cx, cx + 1, cx + 0x1E, cx + 0x1F, rng.randint(0x2C00, 0x2DB0))))
                w16(st, ship + 0x38, rng.choice((0x556, 0x555, 0x557, 0x4DA, 0x4D9, 0x4DB, 0x4C2, 0x4C1, 0x4C3,
                                                 rng.randint(0x4B0, 0x560))))
                w16(st, ship + 0x10, rng.choice((0, 0, 0x140, 0xFEC0, 0x400)))
                w16(st, ship + 0x12, rng.choice((0, 0xFFC0, 0xFFBF, 0xFFC1, 0xFF00, 0x180, 0xF800, 0xFC00)))
                w16(st, ship + 0x36, rng.choice(blocks + [0, 0]) if blocks else 0)
                poke(st, ship + 0x34, bytes([bi]))
                poke(st, ship + 1, bytes([rng.choice((0x04, 0x84, 0x84))]))
                if rng.randrange(2):                          # Sonic under that block
                    w16(st, 0xD008, 0x2C00 + 32 * bi + rng.randint(0, 31))
                if rng.randrange(8) == 0:                     # the block broken: the attack's end
                    poke(st, ship + 0x25, bytes([4]))
                    poke(st, ship + 0x28, bytes([6]))
                    w16(st, ship + 0x3C, rng.choice((0xFFE3, 0xFFE2, 0xFFE4)))
                elif rng.randrange(6) == 0:                   # over a block's centre, Sonic under it:
                    poke(st, ship + 0x25, bytes([2]))         # the drop (the block searched for in
                    w16(st, ship + 0x30, 0x2C10 + 32 * bi + rng.choice((0x1D, 0x1E, 0x1F, 0x20)))   # the first
                    poke(st, ship + 0x3D, bytes([0]))         # half of object RAM, FixBugs = 0: the
                    w16(st, 0xD008, 0x2C00 + 32 * bi + rng.randint(0, 31))   # last slot, the one after)
                    mine = [b for b in blocks if st[RAM_OFF + b + 0x28] == bi]
                    if mine and rng.randrange(2):
                        slot = rng.choice((0xDFC0, 0xE000))
                        if slot != ship and slot != a0:
                            st[RAM_OFF + slot:RAM_OFF + slot + 0x40] = st[RAM_OFF + mine[0]:RAM_OFF + mine[0] + 0x40]
                            poke(st, mine[0], bytes(1))
                elif rng.randrange(8) == 0:                   # recovering: the fall's end, the rise
                    poke(st, ship + 0x25, bytes([8]))
                    w16(st, ship + 0x3C, rng.choice((0xFFFE, 0xFFFF, 0, 30, 31, 32, 40, 41, 42)))
            if rt != 2 and ship >= 0xD000 and rng.randrange(8) == 0:
                poke(st, ship, bytes([rng.choice((0, 0x3F))]))   # the ship deleted / replaced
            if rt != 2:
                poke(st, a0 + 1, bytes([rng.choice((0x04, 0x84, 0x84))]))
                w16(st, a0 + 0x3C, rng.choice((0, 1, 4, 5, 6, 0x90, 0x93, 0x94, 0x95, 0xFFFF, None or _ram(st, a0 + 0x3C, 2))))
            w16(st, 0xF72A, rng.choice((0x2D3E, 0x2D40, 0x2D42)))
            poke(st, 0xF7A7, bytes([rng.choice((0, 0, 1))]))
            w16(st, 0xFB22, rng.choice((0, 0x0EEE)))
            poke(st, 0xD024, bytes([rng.choice((2, 2, 4, 6))]))
        else:                                           # BossBlock
            sub = st[RAM_OFF + ((a0 + 0x28) & 0xFFFF)]
            k2 = rng.randrange(6)
            if k2 == 0 and rt == 2:                     # set up the row again (free slots)
                for off in range(0x40):
                    if off not in (0x00, 0x01, 0x08, 0x09, 0x0C, 0x0D):
                        poke(st, a0 + off, bytes(1))
            elif k2 == 1:                               # a fragment, on screen or not
                poke(st, a0 + 0x24, bytes([4]))
                poke(st, a0 + 1, bytes([rng.choice((0x04, 0x84))]))
                w16(st, a0 + 0x12, rng.choice((0, 0xFE00, 0x100)))
            elif rt == 2:
                poke(st, a0 + 0x29, bytes([rng.choice((sub, sub, 0xFF, 0xFF, 0x0A, rng.randrange(256)))]))
                if ships:
                    ship = rng.choice(ships)
                    poke(st, a0 + 0x34, struct.pack('>I', 0xFFFF0000 | ship))   # as the game: (a0).w sign-extended
                    poke(st, ship + 0x21, bytes([rng.choice((0, 8, 8))]))
                    w16(st, ship + 0x12, rng.choice((0, 0x100, 0xF800)))
                    if rng.randrange(3) == 0:           # the ship before / after the block in RAM
                        slot = (a0 - 0xD000) // 0x40                 # after it or before it
                        after = rng.randrange(2) and slot < 0x7F or slot <= 0x20
                        other = 0xD000 + 0x40 * (rng.randint(slot + 1, 0x7F) if after else rng.randint(0x20, slot - 1))
                        if other != a0:
                            for off in range(0, 0x40, 2):
                                w16(st, other + off, _ram(st, ship + off, 2))
                            poke(st, a0 + 0x34, struct.pack('>I', 0xFFFF0000 | other))
                if rng.randrange(3) == 0:               # Sonic on it
                    poke(st, 0xD03D, bytes([((a0 & 0xFFFF) - 0xD000) >> 6]))
                    poke(st, 0xD022, bytes([(st[RAM_OFF + 0xD022] | 0x08) & 0xFD]))
                    poke(st, a0 + 0x22, bytes([st[RAM_OFF + ((a0 + 0x22) & 0xFFFF)] | 0x08]))
                    w16(st, 0xD008, (_ram(st, a0 + 8, 2) + rng.randint(-20, 20)))
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def boss_slz(out, routine, bases, count, seed):
    """Star Light's boss ($7A: ship, face, flame, pipe) and its spikeballs ($7B) from captured
    states: the ship in every phase, at its turning points and exactly over a seesaw's
    raised end (the drop), the ball timer around its steps, a ball already on that seesaw,
    hit / defeated / escaping, the screen limit; the parts with the ship in any phase; the
    balls falling onto either end, waiting (the flicker steps, the time-out), thrown
    (either distance from the other end, the landing speed) into the boss or not, landing
    with Sonic on the seesaw, exploding, the fragments on / off screen."""
    import random
    rng = random.Random(seed)
    sts = [load(b) for b in bases]
    w16 = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    def find(st, oid, rt=None):
        return [0xD000 + i * 0x40 for i in range(0x80) if st[RAM_OFF + 0xD000 + i * 0x40] == oid
                and (rt is None or st[RAM_OFF + 0xD024 + i * 0x40] == rt)]
    n = 0
    for k in range(count):
        st = bytearray(rng.choice(sts))
        a0 = _a0(st)
        rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
        saws = [s_ for s_ in find(st, 0x5E) if st[RAM_OFF + s_ + 0x24] < 6]
        ships = find(st, 0x7A, 2)
        if routine == 'BossStarLight':
            ship = a0 if rt == 2 else _ram(st, a0 + 0x36, 2)
            if ship >= 0xD000 and rng.randrange(6):
                poke(st, ship + 0x25, bytes([rng.choice((0, 2, 2, 4, 4, 6, 8, 0xA))]))
                poke(st, ship + 0x28, bytes([rng.choice((0, 1, 2, 0xFF))]))
                poke(st, ship + 0x20, bytes([rng.choice((0, 0x0F, 0x0F))]))
                poke(st, ship + 0x21, bytes([rng.choice((0, 1, 8))]))
                poke(st, ship + 0x22, bytes([rng.choice((0, 1, 0x80, 0x81))]))
                poke(st, ship + 0x3E, bytes([rng.choice((0, 1, 0x20, 0x1F))]))
                poke(st, ship + 0x3C, bytes([rng.choice((0, 1, 2, 31, 32, 33, 39, 40, 41, 42, 43, 120, 0xE8, 0xFF))]))
                w16(st, ship + 0x30, rng.choice((0x2008, 0x2007, 0x2009, 0x2138, 0x2137, 0x2139, 0x2120, 0x211F,
                                                 rng.randint(0x2000, 0x2190))))
                w16(st, ship + 0x10, rng.choice((0, 0x200, 0xFE00, 0x400)))
                w16(st, ship + 0x12, rng.choice((0, 0xFFC0, 0x100, 0xFF00)))
                poke(st, ship + 1, bytes([rng.choice((0x04, 0x84, 0x84))]))
                if saws and rng.randrange(3) == 0:            # over a seesaw's end: the drop
                    s_ = rng.choice(saws)
                    d4 = rng.choice((0x28, -0x28))
                    poke(st, ship + 0x25, bytes([2]))
                    w16(st, ship + 0x10, 0x200 if d4 > 0 else 0xFE00)
                    poke(st, ship + 0x22, bytes([1 if d4 > 0 else 0]))
                    w16(st, ship + 8, _ram(st, s_ + 8, 2) + d4 + rng.choice((0, 0, 1, -1)))
                    w16(st, ship + 0x30, _ram(st, ship + 8, 2))
                    poke(st, s_ + 0x22, bytes([st[RAM_OFF + s_ + 0x22] & ~8 | rng.choice((0, 0, 8))]))
                if saws and rng.randrange(3) == 0:            # the list of seesaws (a missing one too)
                    for i in range(3):
                        w16(st, ship + 0x2A + 2 * i, rng.choice(saws + [rng.choice(saws)]))
                if rng.randrange(6) == 0:                     # making a ball: one already there or not
                    poke(st, ship + 0x25, bytes([4]))
                    poke(st, ship + 0x3C, bytes([rng.choice((40, 40, 1, 2))]))
                    poke(st, ship + 0x28, bytes([rng.choice((0, 1, 2, 0xFF))]))
            if rt != 2:
                poke(st, a0 + 1, bytes([rng.choice((0x04, 0x84, 0x84))]))
            w16(st, 0xF72A, rng.choice((0x215E, 0x2160, 0x2162)))
            poke(st, 0xF7A7, bytes([rng.choice((0, 0, 1))]))
            w16(st, 0xFB22, rng.choice((0, 0x0EEE)))
            poke(st, 0xD024, bytes([rng.choice((2, 2, 4, 6))]))
        else:                                           # BossSpikeball
            saw = _ram(st, a0 + 0x3E, 2)
            r2 = rng.choice((0, 2, 4, 4, 6, 6, 8, 0xA)) if rt != 0xA else 0xA
            poke(st, a0 + 0x24, bytes([r2]))
            poke(st, a0 + 0x3A, bytes([rng.choice((0, 2))]))
            w16(st, a0 + 0x28, rng.choice((0, 1, 2, 31, 32, 33, 59, 60, 61, 119, 120, 121, 240)))
            poke(st, a0 + 0x1E, bytes([rng.choice((0, 1, 2, 5))]))
            poke(st, a0 + 0x1F, bytes([rng.choice((2, 5, 10))]))
            w16(st, a0 + 0x12, rng.choice((0, 0x100, 0x400, 0xF800, 0xF600, 0xFF00)))
            w16(st, a0 + 0x10, rng.choice((0, 0x80, 0xFF80, 0x114)))
            if r2 == 0xA:
                poke(st, a0 + 1, bytes([rng.choice((0x84, 0x04))]))
            elif saw >= 0xD000:
                sy, sx = _ram(st, saw + 0xC, 2), _ram(st, saw + 8, 2)
                w16(st, a0 + 0x30, sx)
                w16(st, a0 + 0x34, sy)
                w16(st, a0 + 8, sx + rng.choice((-40, 40, -20, 20, 0)))
                w16(st, a0 + 0xC, sy - rng.randint(0, 0x60))
                poke(st, saw + 0x3A, bytes([rng.choice((0, 1, 2))]))
                poke(st, saw + 0x1A, bytes([rng.choice((0, 1, 2))]))
                w16(st, saw + 0x38, rng.choice((0, 0x9BF, 0x9C0, 0xC00)))
                if rng.randrange(2):                          # Sonic on the seesaw
                    poke(st, 0xD03D, bytes([((saw & 0xFFFF) - 0xD000) >> 6]))
                    poke(st, 0xD022, bytes([(st[RAM_OFF + 0xD022] | 0x08) & 0xFD]))
                    poke(st, saw + 0x22, bytes([st[RAM_OFF + saw + 0x22] | 0x08]))
                if r2 == 0:
                    for off in range(0x40):                   # as BSLZ_MakeBall leaves it
                        if off not in (0x00, 0x08, 0x09, 0x0C, 0x0D, 0x22, 0x3C, 0x3D, 0x3E, 0x3F):
                            poke(st, a0 + off, bytes(1))
            if ships and rng.randrange(3) == 0:               # thrown into the ship
                ship = rng.choice(ships)
                poke(st, a0 + 0x24, bytes([6]))
                w16(st, a0 + 8, _ram(st, ship + 8, 2) + rng.randint(-0x30, 0x30))
                w16(st, a0 + 0xC, _ram(st, ship + 0xC, 2) + rng.randint(-0x30, 0x30))
                w16(st, a0 + 0x12, rng.choice((0xF800, 0x100)))
                poke(st, ship + 0x21, bytes([rng.choice((1, 8))]))
            elif rng.randrange(10) == 0:                      # no boss in the half of RAM searched
                for b_ in find(st, 0x7A):
                    if b_ < 0xE000:
                        poke(st, b_, bytes(1))
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def boss_fz(out, routine, bases, count, seed):
    """The Final Zone: Eggman ($85) in every step (waiting, the crush with either pair, the
    plasma, his fall, run, jump, the ship, the escape) at each step's thresholds; his parts
    with him in any step and either mapping; the cylinders ($84) at every displacement limit,
    extending or retracting, with or without him, after his defeat; the launcher and its
    balls ($86) in every stage."""
    import random
    rng = random.Random(seed)
    sts = [load(b) for b in bases]
    w16 = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    def find(st, oid, rt=None):
        return [0xD000 + i * 0x40 for i in range(0x80) if st[RAM_OFF + 0xD000 + i * 0x40] == oid
                and (rt is None or st[RAM_OFF + 0xD024 + i * 0x40] == rt)]
    MAP_SEGG, MAP_EGGMAN = 106980, 99512
    n = 0
    for k in range(count):
        st = bytearray(rng.choice(sts))
        a0 = _a0(st)
        rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
        eggs = find(st, 0x85, 2)
        if routine == 'BossFinal':
            egg = a0 if rt == 2 else _ram(st, a0 + 0x36, 2)
            if egg >= 0xD000 and egg in eggs and rng.randrange(6):
                step = rng.choice((0, 2, 2, 4, 6, 8, 8, 0xA, 0xC, 0xE, 0xE))
                poke(st, egg + 0x34, bytes([step]))
                w16(st, egg + 0x30, rng.choice((0xFFFF, 0, 0, 30, 1, 2)))
                w16(st, egg + 0x32, rng.choice((0, 0, 1, 0xFFFF)))
                poke(st, egg + 0x35, bytes([rng.choice((0, 0, 1, 2, 100))]))
                poke(st, egg + 0x21, bytes([rng.choice((0, 1, 8, 0xFF))]))
                poke(st, egg + 0x20, bytes([rng.choice((0, 0x0F))]))
                poke(st, egg + 0x22, bytes([rng.choice((0, 1, 0x80, 0x81))]))
                w16(st, egg + 0x10, rng.choice((0, 0, 0x100, 0x400, 0x240)))
                w16(st, egg + 0x12, rng.choice((0, 0, 0x100, 0xFF00, 0xFFC0, 0x60)))
                poke(st, egg + 1, bytes([rng.choice((0x04, 0x84, 0x84))]))
                poke(st, egg + 4, struct.pack('>I', rng.choice((MAP_SEGG, MAP_EGGMAN))))
                x = {6: (0x25C0,), 8: (0x269F, 0x26A0, 0x26A1, 0x2600), 0xA: (0x26DF, 0x26E0, 0x26E1),
                     0xC: (0x26E0,), 0xE: (0x28FF, 0x2900, 0x2901, 0x2800)}.get(step)
                if x: w16(st, egg + 8, rng.choice(x))
                y = {6: (0x59B, 0x59C, 0x59D, 0x580), 8: (0x5A2, 0x5A3, 0x5A4), 0xA: (0x591, 0x592, 0x593),
                     0xC: (0x543, 0x544, 0x545, 0x560)}.get(step)
                if y: w16(st, egg + 0xC, rng.choice(y))
                if step == 8:                                 # Sonic behind him by each step's distance
                    w16(st, 0xD008, _ram(st, egg + 8, 2) - rng.choice((-8, 0x6F, 0x70, 0x78, 0x80, 0x88, 0x90, 0xC7, 0xC8, 0x100)))
                if step == 0xE:
                    w16(st, 0xD008, rng.choice((0x278F, 0x2790, 0x2791, 0x27DF, 0x27E0, 0x27E1, 0x2700)))
                if step == 2 and rng.randrange(2):            # a crush under way: the pair, Sonic at him
                    w16(st, egg + 0x30, rng.choice((0, 2, 4, 6)))
                    w16(st, 0xD008, _ram(st, egg + 8, 2) + rng.choice((-0x2C, -0x20, 0x20, 0x2C)))
                    w16(st, 0xD00C, _ram(st, egg + 0xC, 2) + rng.randint(-10, 10))
                    poke(st, 0xD01C, bytes([rng.choice((2, 2, 0))]))
                poke(st, 0xF636, struct.pack('>I', rng.randrange(1 << 32)))   # v_random: either pair
                if step == 0:
                    poke(st, 0xF680, struct.pack('>I', rng.choice((0, 0, 1))))
                    w16(st, 0xF700, rng.choice((0x244F, 0x2450, 0x2451)))
                w16(st, 0xF72A, rng.choice((0x26FE, 0x2700, 0x2702)))
            if rt != 2:                                       # a part: him in any step / mapping
                par = _ram(st, a0 + 0x36, 2)
                if par >= 0xD000:
                    poke(st, par + 0x34, bytes([rng.choice((2, 4, 6, 8, 0xA, 0xC, 0xC, 0xE))]))
                    poke(st, par + 4, struct.pack('>I', rng.choice((MAP_SEGG, MAP_EGGMAN, MAP_EGGMAN))))
                    poke(st, par + 0x21, bytes([rng.choice((0, 1, 0xFF))]))
                    w16(st, par + 0x10, rng.choice((0, 0x100)))
                    if rng.randrange(8) == 0:
                        poke(st, par, bytes([rng.choice((0, 0x3F))]))
                poke(st, a0 + 1, bytes([rng.choice((0x04, 0x84, 0x84))]))
                poke(st, a0 + 0x1E, bytes([rng.choice((0, 1, 2, 0x14))]))
                poke(st, a0 + 0x1A, bytes([rng.choice((0, 1, 2, 3))]))
                w16(st, 0xD008, _ram(st, a0 + 8, 2) + rng.choice((-0x10, 0x10, 0x200)))
        elif routine == 'EggmanCylinder':
            poke(st, a0 + 0x24, bytes([rng.choice((0, 2, 4, 4, 4))]))
            if st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)] == 0:
                poke(st, a0 + 0x28, bytes([rng.choice((0, 2, 4, 6))]))
            poke(st, a0 + 0x29, bytes([rng.choice((0, 0, 1, 0xFF))]))
            sub = st[RAM_OFF + ((a0 + 0x28) & 0xFFFF)]
            top = sub > 2
            d = rng.choice((0, 8, 9, 0x27, 0x28, 0x10, 0x11, 0xF, 0xA0, 0x9F, 0x40, 0x9C, 0x9D, 0x9E))   # $9C + $2.8 + $0.8: the limit
            disp = (d if top else -d) & 0xFFFF
            poke(st, a0 + 0x3C, struct.pack('>HH', disp, rng.choice((0, 0x8000))))
            w16(st, a0 + 0x30, rng.choice((0, 0xFFFF)))
            par = _ram(st, a0 + 0x36, 2)
            if par >= 0xD000:
                poke(st, par + 0x21, bytes([rng.choice((0, 8, 8))]))
            w16(st, 0xD008, _ram(st, a0 + 8, 2) + rng.choice((-0x40, 0, 0x13F, 0x140, 0x141)))
            poke(st, a0 + 1, bytes([st[RAM_OFF + ((a0 + 1) & 0xFFFF)] & 0x7F | rng.choice((0, 0x80))]))
        else:                                           # BossPlasma
            if rt == 8 or (rt in (2, 4, 6) and rng.randrange(4) == 0):
                poke(st, a0 + 0x24, bytes([8]))
                poke(st, a0 + 0x25, bytes([rng.choice((0, 2, 2, 4, 4))]))
                tx = _ram(st, a0 + 8, 2) + rng.choice((-1, 0, 1, 0x40, -0x40))
                w16(st, a0 + 0x30, tx)
                w16(st, a0 + 0x10, rng.choice((0, 0x100, 0xFF00)))
                w16(st, a0 + 0x28, rng.choice((1, 2, 180)))
                w16(st, a0 + 0xC, rng.choice((0x5DF, 0x5E0, 0x5E1, 0x53C)))
                poke(st, a0 + 1, bytes([rng.choice((0x04, 0x84))]))
            else:
                poke(st, a0 + 0x24, bytes([rng.choice((0, 2, 4, 6))]))
                poke(st, a0 + 0x29, bytes([rng.choice((0, 0, 0xFF))]))
                w16(st, a0 + 0x38, rng.choice((0, 0, 1, 4)))
                w16(st, a0 + 0x32, rng.choice((0, 1, 4)))
                w16(st, 0xD008, _ram(st, a0 + 8, 2) + rng.choice((-0x40, 0, 0x13F, 0x140, 0x141)))
                poke(st, a0 + 1, bytes([rng.choice((0x04, 0x84))]))
            par = _ram(st, a0 + 0x36, 2)
            if par >= 0xD000 and par in eggs:
                poke(st, par + 0x34, bytes([rng.choice((4, 4, 6, 2))]))
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def special_stage(out, routine, bases, count, seed):
    """Sonic in the special stage (object $09): the pad (left / right / both / none, jumps) at
    every speed threshold; each item under his centre (ring with 49 / 50 rings and the
    continue bit, 1-up, each emerald with 0-6 collected, the ghost block and its trigger in
    each ghost state, nothing with a pending ghost state); each solid block in the cells the
    wall check reads (walls, bumper, GOAL, UP / DOWN with either rotation speed bit and
    timeout, R, each glass); the animation queue full; the exit routines at their
    thresholds; debug mode (f_debugmode with B, and v_debuguse)."""
    import random
    rng = random.Random(seed)
    sts = [load(b) for b in bases]
    w16 = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    LAYOUT = 0x0000                                     # v_sslayout_base ($FF0000)
    def cell(x, y):
        return LAYOUT + ((y & 0xFFFF) // 0x18) * 0x80 + (x & 0xFFFF) // 0x18
    n = 0
    for k in range(count):
        st = bytearray(rng.choice(sts))
        a0 = 0xD000
        if st[RAM_OFF + a0] != 0x09:
            continue
        x, y = _ram(st, a0 + 8, 2), _ram(st, a0 + 0xC, 2)
        kind = rng.choice(('pad', 'pad', 'item', 'item', 'solid', 'solid', 'solid', 'exit', 'debug'))
        if kind != 'exit':
            poke_b(st, a0 + 0x24, 2)
        poke_b(st, a0 + 0x22, (st[RAM_OFF + a0 + 0x22] & ~2) | rng.choice((0, 2)))
        if kind == 'pad':
            poke_b(st, 0xF602, rng.choice((0, 4, 8, 0xC, 0x40, 0x44, 0x48)))
            poke_b(st, 0xF603, rng.choice((0, 0, 0x10, 0x20, 0x40, 0x70)))
            w16(st, a0 + 0x14, rng.choice((0, 1, 0xB, 0xC, 0xD, 0x40, 0x7F3, 0x7F4, 0x7F5, 0x800, 0x3F,
                                           -1, -0xB, -0xC, -0xD, -0x40, -0x7F3, -0x7F4, -0x7F5, -0x800, -0x3F)))
        elif kind == 'item':
            c = cell(x + 32, y + 80)
            blk = rng.choice((0x3A, 0x3A, 0x28, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x4A, 0, 0x26))
            poke_b(st, 0xFF0000 + c, blk)
            poke_b(st, a0 + 0x3A, rng.choice((0, 0, 1, 2)))
            w16(st, 0xFE20, rng.choice((0, 48, 49, 50, 51, 99)))
            poke_b(st, 0xFE1B, rng.choice((0, 1, 2)))
            poke_b(st, 0xFE57, rng.choice((0, 1, 3, 5, 6)))
            if blk == 0 and rng.randrange(2):           # a ghost block somewhere: made solid
                poke_b(st, 0xFF1020 + rng.randrange(0x40) * 0x80 + rng.randrange(0x40), 0x41)
        elif kind == 'solid':
            blk = rng.choice((0x01, 0x12, 0x24, 0x25, 0x25, 0x27, 0x29, 0x29, 0x2A, 0x2A, 0x2B, 0x2B,
                              0x2D, 0x2E, 0x2F, 0x30, 0x4B, 0x4E))
            c = cell(x + 20, y + 20 + 0x30)
            for d in (0, 1, 0x80, 0x81):
                if rng.randrange(3):
                    poke_b(st, 0xFF0000 + c + d, blk)
            poke_b(st, a0 + 0x36, rng.choice((0, 0, 1, 0x1E)))
            poke_b(st, a0 + 0x37, rng.choice((0, 0, 1, 0x1E)))
            w16(st, 0xF782, rng.choice((0x40, 0x80, -0x40, -0x80, 0x20, 0x100)))
        elif kind == 'exit':
            rt = rng.choice((4, 4, 6))
            poke_b(st, a0 + 0x24, rt)
            if rt == 4:
                w16(st, 0xF782, rng.choice((0x1780, 0x17C0, 0x1800, 0x2F80, 0x2FC0, 0x3000, 0x40)))
            else:
                w16(st, a0 + 0x38, rng.choice((1, 2, 60, 0)))
        else:
            w16(st, 0xFFFA, rng.choice((0, 1)))
            poke_b(st, 0xF605, rng.choice((0, 0x10, 0x70)))
            w16(st, 0xFE08, rng.choice((0, 0, 0, 1)))
        if rng.randrange(6) == 0:                       # the animation queue full
            for i in range(0x20):
                poke_b(st, 0xFF4400 + i * 8, rng.choice((1, 2, 3, 4, 5, 6)))
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def boss_ghz(out, routine, bases, count, seed):
    """Green Hill's boss ($3D) in every step of the ship (start, the ball, moving, turning,
    exploding, recovering, escaping) about each step's timer and target, hit (no collision,
    flash 0 / 1 / running, palette colour black or not) or beaten; the face and flame with
    the ship in any step, on or off screen; the ball ($48) lowering its links (anchor about
    32, link distances about their targets), swinging, beaten (the explosion timer)."""
    import random
    rng = random.Random(seed)
    sts = [load(b) for b in bases]
    w16 = lambda st, a, v: poke(st, a, struct.pack('>H', v & 0xFFFF))
    def find(st, oid):
        return [0xD000 + i * 0x40 for i in range(0x80) if st[RAM_OFF + 0xD000 + i * 0x40] == oid]
    n = 0
    for k in range(count):
        st = bytearray(rng.choice(sts))
        a0 = _a0(st)
        ships = [a for a in find(st, 0x3D) if st[RAM_OFF + ((a + 0x24) & 0xFFFF)] == 2]
        if not ships:
            continue
        ship = ships[0]
        step = rng.choice((0, 2, 4, 4, 6, 6, 8, 8, 0xA, 0xA, 0xC, 0xC))
        poke_b(st, ship + 0x25, step)
        w16(st, ship + 0x3C, rng.choice((0, 1, 0xFFFF, 0x2F, 0x30, 0x31, 0x37, 0x38, 0xFFDA, 0x77)))
        w16(st, ship + 0x30, rng.choice((0x2A00, 0x2A00, 0x2A01, 0x2960)))
        w16(st, ship + 0x38, rng.choice((0x338, 0x337, 0x300)))
        poke_b(st, ship + 0x22, rng.choice((0, 1, 0x80, 0x81)))
        poke_b(st, ship + 0x20, rng.choice((0x0F, 0x0F, 0)))
        poke_b(st, ship + 0x3E, rng.choice((0, 1, 2, 0x20)))
        w16(st, 0xFB22, rng.choice((0, 0x0EEE)))
        w16(st, 0xF72A, rng.choice((0x2AC0, 0x2ABE, 0x2A00)))
        poke_b(st, ship + 1, rng.choice((0x04, 0x84)))
        poke_b(st, 0xF7A7, rng.choice((0, 1)))
        poke_b(st, 0xD024, rng.choice((2, 4, 6)))
        if routine == 'BossGreenHill' and a0 != ship:   # a face or flame
            poke_b(st, a0 + 1, rng.choice((0x04, 0x84)))
        if routine == 'BossBall':
            rt = st[RAM_OFF + ((a0 + 0x24) & 0xFFFF)]
            if rt == 2:
                w16(st, a0 + 0x32, rng.choice((0x1F, 0x20, 0x10)))
                links = st[RAM_OFF + ((a0 + 0x28) & 0xFFFF)]
                for i in range(links + 1):
                    slot = 0xD000 + st[RAM_OFF + ((a0 + 0x29 + i) & 0xFFFF)] * 0x40
                    poke_b(st, slot + 0x3C, rng.choice((0, 0x10, 0x20, 0x30, 0x40, 0x60, 0x5F)))
            poke_b(st, a0 + 0x3C, rng.choice((0, 1, 0x80)))
            poke_b(st, a0 + 0x1A, rng.choice((0, 1)))
            poke_b(st, a0 + 0x1B, rng.choice((0, 0xE0, 0xDF)))
        save('%s/%s-edge%04d.nmds' % (out, routine, n), st)
        n += 1
    return n

def animals_floor(base, out, count=600, seed=2047):
    """The ending's animals (routines $14-$28) and the normal ones with a subtype, at Sonic's
    feet (a floor below them) and close to him: the bounces, turns and double hops."""
    import random
    rng = random.Random(seed)
    st0 = load(base)
    sx = struct.unpack('>H', st0[RAM_OFF + 0xD008:RAM_OFF + 0xD00A])[0]
    sy = struct.unpack('>H', st0[RAM_OFF + 0xD00C:RAM_OFF + 0xD00E])[0]
    for n in range(count):
        st = load(base)
        a0 = _a0(st)
        poke(st, a0 + 0x24, bytes([rng.choice((4, 6, 0x10)) if rng.randrange(4) == 0
                                   else rng.randrange(0x14, 0x2A, 2)]))
        poke(st, a0 + 0x28, bytes([rng.choice((0, 1, 0xA, rng.randrange(0xA, 0x15)))]))
        poke(st, a0 + 0x29, bytes([rng.choice((0, 0xFF))]))          # animal_doublehop (not.b)
        poke(st, a0 + 0x08, struct.pack('>H', (sx + rng.randint(-0xC0, 0xC0)) & 0xFFFF))
        poke(st, a0 + 0x0C, struct.pack('>H', (sy + rng.randint(-8, 24)) & 0xFFFF))
        poke(st, a0 + 0x12, struct.pack('>H', rng.choice((0, 0x100, 0x400, 0xFF00)) & 0xFFFF))
        poke(st, a0 + 0x10, struct.pack('>H', rng.choice((0, 0x200, 0xFE00))))
        poke(st, a0 + 0x01, bytes([rng.choice((0x84, 0x85, 0x04))]))
        poke(st, a0 + 0x1E, bytes([rng.randrange(3)]))
        save('%s/Animals-ground%04d.nmds' % (out, n), st)
    return count

def sound_tracks(base, out, routine, count=400, seed=2140):
    """Sound driver commands with tracks playing: a6 = the driver's RAM, every track's
    PlaybackControl random (bit 7: playing; bit 2: overridden), voice controls of the
    channel each track can have (SFX on FM 3-5 / PSG 1-3 or noise), small voice and
    volume values; the pause flag and N (PauseMusic is entered with tst.b's flags)."""
    import random
    rng = random.Random(seed)
    music_vc = [6, 0, 1, 2, 4, 5, 6, 0x80, 0xA0, 0xC0]
    for n in range(count):
        st = load(base)
        set_reg(st, 'a6', 0xFFFFF000)
        set_reg(st, 'a3', 0xFFFFF220 + rng.randrange(6) * 0x30)   # a driver track (StopSFX's stale a3)
        set_reg(st, 'd0', rng.randrange(0x100))         # SetVoice keeps d0's upper bits (FixBugs = 0)
        poke(st, 0xF020, st[RAM_OFF + 0xF018:RAM_OFF + 0xF01C])     # special voices: the music's
        for i in range(10):                             # music: DAC, FM 1-6, PSG 1-3
            t = 0xF040 + i * 0x30
            vc = music_vc[i] if i < 9 or rng.randrange(2) else 0xE0
            poke(st, t, bytes([rng.choice((0, 0x80, 0x84, 0x82, 0x86))]))
            poke(st, t + 1, bytes([vc]))
            poke(st, t + 9, bytes([rng.choice((0, 1, 8, 0x0E, 0x0F, 0x7F))]))
            poke(st, t + 0x0B, bytes([rng.randrange(4)]))
        sfx_vc = [2, 4, 5, 0x80, 0xA0, 0xC0]
        for i in range(6):                              # SFX: FM 3-5, PSG 1-3
            t = 0xF220 + i * 0x30
            vc = sfx_vc[i] if i < 5 else rng.choice((0xC0, 0xE0))
            poke(st, t, bytes([rng.choice((0, 0x80, 0x80, 0x84))]))
            poke(st, t + 1, bytes([vc]))
            poke(st, t + 0x0B, bytes([rng.randrange(4)]))
        for i, vc in enumerate((4, rng.choice((0xC0, 0xE0)))):   # special SFX: FM 4, PSG 3
            t = 0xF340 + i * 0x30
            poke(st, t, bytes([rng.choice((0, 0x80, 0x84))]))
            poke(st, t + 1, bytes([vc]))
        poke(st, 0xF003, bytes([rng.choice((0, 1, 2, 0x80))]))
        poke(st, 0xF027, bytes([rng.choice((0, 0, 0x80))]))
        poke(st, 0xF025, bytes([rng.choice((0, 0, 1))]))
        poke(st, 0xF026, bytes([rng.choice((0, 1, 2, 0x28))]))
        poke(st, 0xF004, bytes([rng.choice((1, 2, 0x28))]))
        poke(st, 0xF006, bytes([rng.choice((0, 0, 1))]))
        sr = struct.unpack('>H', st[SR_OFF:SR_OFF + 2])[0] & ~0x0008
        if st[RAM_OFF + 0xF003] & 0x80: sr |= 0x0008     # N as tst.b leaves it
        st[SR_OFF:SR_OFF + 2] = struct.pack('>H', sr)
        save('%s/%s-tracks%04d.nmds' % (out, routine, n), st)
    return count

def lz_water(base, out, count=1500, seed=2150):
    """LZWaterFeatures in Labyrinth's four acts (SBZ 3 is act 4): Sonic inside and around the
    wind tunnels (LZWind_Data), on a water slide chunk (the layout byte under him set to one
    of Slide_Chunks) or not, in the air or not, alive or dying; the camera across each act's
    water thresholds, every dynamic water routine, the water above / below the screen."""
    import random
    rng = random.Random(seed)
    wind = [(0xA80, 0x300, 0xC10, 0x380), (0xF80, 0x100, 0x1410, 0x180), (0x460, 0x400, 0x710, 0x480),
            (0xA20, 0x600, 0x1610, 0x6E0), (0xC80, 0x600, 0x13D0, 0x680)]
    slide_chunks = [2, 7, 3, 0x4C, 0x4B, 8, 4]
    for n in range(count):
        st = load(base)
        act = rng.randrange(4)
        poke(st, 0xFE10, bytes([1, act]))
        kind = rng.randrange(3)
        if kind == 0:                                   # a wind tunnel
            x0, y0, x1, y1 = rng.choice(wind)
            x = rng.randint(x0 - 8, x1 + 8); y = rng.randint(y0 - 8, y1 + 8)
        else:
            x = rng.randrange(0x2000); y = rng.randrange(0x800)
        poke(st, 0xD008, struct.pack('>H', x)); poke(st, 0xD00C, struct.pack('>H', y))
        if kind == 1:                                   # a slide chunk under Sonic
            idx = ((y >> 1) & 0x380) + ((x >> 8) & 0x7F)
            poke(st, 0xA400 + idx, bytes([rng.choice(slide_chunks + [0, 0x4D])]))
        poke(st, 0xD022, bytes([rng.choice((0, 0, 2, 1, 3))]))
        poke(st, 0xD024, bytes([rng.choice((2, 2, 2, 4, 6))]))
        poke(st, 0xF700, struct.pack('>H', rng.randrange(0x2000)))
        poke(st, 0xF704, struct.pack('>H', rng.randrange(0x800)))
        poke(st, 0xF64D, bytes([rng.randrange(5)]))     # v_wtr_routine
        w2 = rng.randrange(0x900)
        poke(st, 0xF648, struct.pack('>H', w2))
        poke(st, 0xF64A, struct.pack('>H', rng.choice((w2, w2 + 1, w2 - 1, 0x3A8, 0x508, rng.randrange(0x900))) & 0xFFFF))
        poke(st, 0xF64C, bytes([rng.choice((0, 1, 2))]))   # f_water: speed
        poke(st, 0xF744, bytes([rng.choice((0, 0, 0, 1))]))
        poke(st, 0xFE08, struct.pack('>H', rng.choice((0, 0, 0, 1))))
        poke(st, 0xF7C7, bytes([rng.choice((0, 1))]))   # wind tunnel mode
        poke(st, 0xF7C9, bytes([rng.choice((0, 0, 0, 1))]))
        poke(st, 0xF7CA, bytes([rng.choice((0, 1))]))   # slide mode
        poke(st, 0xF602, bytes([rng.randrange(4)]))     # up / down held
        poke(st, 0xFE0F, bytes([rng.choice((0, 0x40, 0x20, rng.randrange(256)))]))
        save('%s/LZWaterFeatures-edge%04d.nmds' % (out, n), st)
    return count

def _main():
    # --files=LIST: a game's compressed files ("ADDRESS FORMAT SIZE") instead of Sonic 1's label
    # prefixes (Sonic 2's decompressor and PLC states).
    FILES = next((a[8:] for a in sys.argv if a.startswith('--files=')), None)
    sys.argv = [a for a in sys.argv if not a.startswith('--files=')]
    routine, base, out = sys.argv[1:4]
    if routine.endswith('-move'):
        n = sonic_move(base, out, routine[:-5])
    elif routine.endswith('-air'):
        n = sonic_air(base, out, routine[:-4])
    elif routine in ('StopSFX', 'StopSpecialSFX', 'PauseMusic', 'DoFadeOut', 'DoFadeIn', 'SpeedUpMusic',
                     'SlowDownMusic', 'FadeOutMusic', 'TempoWait', 'StopAllSound', 'InitMusicPlayback'):
        n = sound_tracks(base, out, routine)
    elif routine == 'LZWaterFeatures':
        n = lz_water(base, out)
    elif routine == 'Animals-ground':
        n = animals_floor(base, out)
    elif routine.endswith('-floor'):
        n = sonic_floor(out, routine[:-6], [base] + sys.argv[4:])
    elif routine.endswith('-hurt'):
        n = sonic_hurt(out, routine[:-5], [base] + sys.argv[4:])
    elif routine.endswith('-gfx'):
        n = sonic_gfx(base, out, routine[:-4])
    elif routine.endswith('-loops'):
        n = sonic_loops(base, out, routine[:-6])
    elif routine.endswith('-modes'):
        n = sonic_modes(base, out, routine[:-6])
    elif routine.endswith('-roll'):
        n = sonic_roll(base, out, routine[:-5])
    elif routine in ('FindFreeObj', 'FindNextFreeObj'):
        n = free_obj(base, out, routine)
    elif routine in ('AllocateObject', 'AllocateObjectAfterCurrent'):
        n = free_obj_s2(base, out, routine)
    elif routine in ('DisplaySprite', 'DisplaySprite2', 'DisplaySprite3'):
        n = display(base, out, routine)
    elif routine == 'AnimateSprite':
        n = animate(base, out, routine)
    elif routine in ('ChkObjectVisible', 'ChkPartiallyVisible'):
        n = visible(base, out, routine)
    elif routine in ('FindNearestTile', 'FindFloor', 'FindFloor2', 'FindWall', 'FindWall2',
                     'ObjFloorDist', 'ObjFloorDist2') or routine.startswith('Sonic_') or routine.startswith('ObjHit'):
        n = collision(base, out, routine, int(sys.argv[4]), int(sys.argv[5]))
    elif routine in ('SolidObject', 'SolidObject_NoRenderChk', 'SolidObject_Heightmap', 'Solid_ResetFloor',
                     'MvSonicOnPtfm', 'MvSonicOnPtfm2', 'ExitPlatform', 'ExitPlatform2', 'Plat_NoCheck'):
        n = solid(base, out, routine, int(sys.argv[4]), int(sys.argv[5]))
    elif routine in ('ReactToItem', 'HurtSonic', 'KillSonic'):
        n = react(base, out, routine, int(sys.argv[4]), int(sys.argv[5]))
    elif routine == 'ObjPosLoad':
        n = objposload(base, out, routine, int(sys.argv[4]), int(sys.argv[5]))
    elif routine in ('Monitor', 'PowerUp'):
        n = monitors(base, out, routine, int(sys.argv[4]), int(sys.argv[5]))
    elif routine == 'Spikes':
        n = spikes(base, out, routine, int(sys.argv[4]), int(sys.argv[5]))
    elif routine == 'Springs':
        n = springs(base, out, routine, int(sys.argv[4]), int(sys.argv[5]))
    elif routine == 'CollectRing':
        n = collectring(base, out, routine)
    elif routine in ('Rings', 'RingLoss'):
        n = rings(base, out, routine)
    elif routine == 'Newtron':
        n = newtron(base, out, routine)
    elif routine == 'BuzzBomber':
        n = buzzbomber(base, out, routine)
    elif routine == 'Missile':
        n = missile(base, out, routine)
    elif routine == 'Crabmeat':
        n = crabmeat(base, out, routine)
    elif routine == 'Bridge':
        n = bridge(out, routine, [base] + sys.argv[4:])
    elif routine in ('PlatformObject', 'SlopeObject', 'PlatformObject_CustomHeight'):
        n = platform(out, routine, [base] + sys.argv[4:])
    elif routine == 'BuildSprites':
        n = build_sprites(base, out, routine)
    elif routine in ('FadeIn_FromBlack', 'FadeOut_ToBlack', 'WhiteIn_FromWhite', 'WhiteOut_ToWhite'):
        n = fade(base, out, routine, int(sys.argv[4]), int(sys.argv[5]))
    elif routine in ('PurpleRock', 'EdgeWalls', 'CollapseLedge', 'Lamppost', 'SwingingPlatform', 'SmashWall', 'HiddenBonus'):
        n = around(base, out, routine, int(sys.argv[4]), int(sys.argv[5]))
    elif routine in ('ExplosionItem', 'Animals'):
        n = destroy_free(base, out, routine)
    elif routine in ('NemDec', 'NemDecToRAM', 'KosDec', 'EniDec'):
        n = decomp(base, out, routine, sys.argv[4], FILES)
    elif routine in ('ProcessPLC_9Tiles', 'ProcessPLC_3Tiles', 'RunPLC', 'AddPLC', 'NewPLC') or routine in PLC_NAMES:
        n = plc(out, routine, sys.argv[4], [base] + sys.argv[5:], FILES)
    elif routine in ('BossMarble', 'BossFire'):
        n = boss_mz(out, routine, [base] + sys.argv[6:], int(sys.argv[4]), int(sys.argv[5]))
    elif routine in ('BossGreenHill', 'BossBall'):
        n = boss_ghz(out, routine, [base] + sys.argv[6:], int(sys.argv[4]), int(sys.argv[5]))
    elif routine == 'SonicSpecial':
        n = special_stage(out, routine, [base] + sys.argv[6:], int(sys.argv[4]), int(sys.argv[5]))
    elif routine in ('BossFinal', 'EggmanCylinder', 'BossPlasma'):
        n = boss_fz(out, routine, [base] + sys.argv[6:], int(sys.argv[4]), int(sys.argv[5]))
    elif routine in ('BossStarLight', 'BossSpikeball'):
        n = boss_slz(out, routine, [base] + sys.argv[6:], int(sys.argv[4]), int(sys.argv[5]))
    elif routine in ('BossSpringYard', 'BossBlock'):
        n = boss_syz(out, routine, [base] + sys.argv[6:], int(sys.argv[4]), int(sys.argv[5]))
    elif routine == 'BossLabyrinth':
        n = boss_lz(out, routine, [base] + sys.argv[6:], int(sys.argv[4]), int(sys.argv[5]))
    elif routine == 'Prison':
        n = prison(out, routine, [base] + sys.argv[6:], int(sys.argv[4]), int(sys.argv[5]))
    elif routine in LZ_FIELDS:
        n = lz_object(out, routine, [base] + sys.argv[6:], int(sys.argv[4]), int(sys.argv[5]))
    elif routine == 'MotoBug':
        n = motobug(base, out, routine)
    else:
        sys.exit('no edge cases defined for ' + routine)
    print('%s: %d edge state(s)' % (routine, n))


if __name__ == '__main__':
    _main()
