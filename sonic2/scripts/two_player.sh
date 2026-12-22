#!/usr/bin/env bash
# The two-player picture's mod (nativemd docs/mods.md; src/mods.c): only the picture changes. From
# power-on into a two-player level, with --mod two-player and two-player=sides against a run
# without it: the same machine at the end, the pictures' sizes (448 lines; 648 x 216 in the level),
# and the even lines of the 448 the pictures without the mod. In the one-player title and logo, the
# same pictures.
# Then in widescreen, in the three zones with both players moving: the middle 320 pixels are the
# picture at 320 (but 4 at each edge, and where the console drops sprites: see LIMIT), and a run at
# 320 saved and gone on in widescreen (the planes drawn again) gives the pictures of one all along.
#
# Usage: sonic2/scripts/two_player.sh   (needs work/s2's ROM: build_rom.sh)
# WORK, BUILD (a build of sonic2/) as in check.sh.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"; B="${BUILD:-$WORK/build-s2}"
O="$WORK/s2/two-player"; mkdir -p "$O"
[ -x "$B/s2-hybrid" ] || cmake -S "$ROOT/sonic2" -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    ${NATIVEMD_DIR:+-DNATIVEMD_DIR="$NATIVEMD_DIR"} > /dev/null
cmake --build "$B" --target s2-hybrid > /dev/null
rm -f "$O"/*.png "$O"/*.nmds
python3 -I - "$O/two.txt" <<'PY'
import sys
t = [0] * 1500
t[780] = t[781] = 0x02                                  # the title's menu: two players
for f in range(800, 1500, 45): t[f] = t[f + 1] = 0x80
open(sys.argv[1], 'w').write('\n'.join('%X' % v for v in t) + '\n')
import random
def moves(seed, n):                     # right most of the time, jumps, spin dashes
    r, o = random.Random(seed), []
    while len(o) < n:
        k = r.randrange(10)
        if k < 5: o += [8] * r.randrange(20, 90)
        elif k < 8: o += [0x28] * r.randrange(3, 25)
        elif k == 8: o += [4] * r.randrange(5, 40)
        else: o += [2] * 8 + [0x22, 0x22, 2, 2] * 3 + [0] * 3
    return o[:n]
for zone, key in ('ehz', 0), ('mcz', 8), ('cnz', 2):
    a = [0] * 1060
    a[780] = a[781] = 2
    a[800] = a[801] = a[904] = a[905] = 0x80
    a[882] = a[883] = key
    a, b = a + moves(5, 1040), [0] * 1060 + moves(9, 1040)
    for name, first in (f'{zone}', 0), (f'{zone}-later', 1399):
        open(f'{sys.argv[1][:-7]}{name}.txt', 'w').write('\n'.join('%X %X' % v for v in list(zip(a, b))[first:]) + '\n')
PY
run() {  # NAME [OPTIONS...]
    local n=$1; shift
    "$B/s2-hybrid" "$WORK/s2/s2built.bin" --sym "$WORK/s2/s2.sym" --idle 3388:338E --line-wait 16A7A:16A80 \
        --native --early-display --frames 1500 --input "$O/two.txt" --state-out "$O/$n.nmds" \
        --screenshot "100:$O/$n-logo.png" --screenshot "700:$O/$n-title.png" \
        --screenshot "1400:$O/$n-a.png" --screenshot "1490:$O/$n-b.png" "$@" > "$O/$n.log" 2>&1
}
wide() {  # NAME INPUT FRAMES SHIFT [OPTIONS...]: NAME-FRAME.png every 100 frames from 1000
    local n=$1 in=$2 frames=$3 shift=$4 f a=(); shift 4
    for ((f = 1000; f < 2100; f += 100)); do
        [ $((f - shift)) -gt 1 ] && a+=(--screenshot "$((f - shift)):$O/$n-$f.png"); done
    "$B/s2-hybrid" "$WORK/s2/s2built.bin" --sym "$WORK/s2/s2.sym" --idle 3388:338E --line-wait 16A7A:16A80 \
        --native --early-display --frames "$frames" --input "$O/$in.txt" --mod two-player --mod wide-hud=view \
        "${a[@]}" "$@" > "$O/$n.log" 2>&1
}
zone() {
    wide "$1.416" "$1" 2100 0 --width 416 &
    wide "$1.320" "$1" 2100 0 --savestate-out "1400:$O/$1.nmsv" & wait
    wide "$1.load" "$1-later" 701 1399 --savestate-in "1:$O/$1.nmsv" --width 416
}
zone ehz & zone mcz & zone cnz & wait
run off & run all --mod two-player & run sides --mod two-player=sides & wait
python3 -I - "$O" <<'PY'
import struct, sys, zlib
def png(p):
    b = open(p, 'rb').read(); w, h, bits, kind = struct.unpack('>IIBB', b[16:26]); at, z = 8, b''
    n = {2: 3, 6: 4}[kind]
    while at < len(b):
        size, tag = struct.unpack('>I4s', b[at:at + 8])
        if tag == b'IDAT': z += b[at + 8:at + 8 + size]
        at += size + 12
    d, rows = zlib.decompress(z), []
    for y in range(h):
        f, r = d[y * (w * n + 1)], bytearray(d[y * (w * n + 1) + 1:(y + 1) * (w * n + 1)])
        for i in range(len(r)):
            a, u = r[i - n] if i >= n else 0, rows[-1][i] if rows else 0
            if f == 1: r[i] = r[i] + a & 255
            elif f == 2: r[i] = r[i] + u & 255
            elif f: sys.exit(f'{p}: filter {f}')
        rows.append(bytes(r))
    return w, h, n, rows
o, bad = sys.argv[1], 0
def check(ok, what):
    global bad
    if not ok: print('FAILED:', what); bad = 1
state = [open(f'{o}/{n}.nmds', 'rb').read() for n in ('off', 'all', 'sides')]
check(state[0] == state[1] == state[2], 'the machine at the end')
for s in ('logo', 'title', 'a', 'b'):
    f, a, d = (png(f'{o}/{n}-{s}.png') for n in ('off', 'all', 'sides'))
    if s in ('logo', 'title'):
        check(f == a == d, f'{s}: the same picture')
        continue
    check(a[:2] == (320, 448) and d[:2] == (648, 216), f'{s}: sizes {a[:2]} {d[:2]}')
    check(a[3][::2] == f[3], f'{s}: the even lines are the picture without the mod')
    check(a[3][1::2] != f[3], f'{s}: the odd lines are others')
    n = a[2]
    check(all(d[3][y][:320 * n] == a[3][y] and d[3][y][328 * n:] == a[3][y + 224] for y in range(216)), f'{s}: the halves side by side')
LIMIT = 200                              # pixels a picture may differ in: sprites the console dropped
for z in 'ehz', 'mcz', 'cnz':
    for f in range(1000, 2100, 100):
        w, v = png(f'{o}/{z}.416-{f}.png'), png(f'{o}/{z}.320-{f}.png')
        n = w[2]
        check(w[:2] == (416, 448) and v[:2] == (320, 448), f'{z} {f}: sizes {w[:2]} {v[:2]}')
        d = 0
        for a, b in zip(w[3], v[3]):
            a, b = a[52 * n:364 * n], b[4 * n:316 * n]
            if a != b: d += sum(a[i:i + n] != b[i:i + n] for i in range(0, len(a), n))
        if d: print(f'{z} {f}: {d} pixels of the middle differ')
        check(d <= LIMIT, f'{z} {f}: the middle')
        if f > 1400:
            l = png(f'{o}/{z}.load-{f}.png')
            d = [y for y in range(448) if l[3][y] != w[3][y]]
            check(not d, f'{z} {f}: widescreen turned on in the level, lines {d[:3]}..{d[-1:]}')
sys.exit(bad)
PY
echo "two-player: all as expected"
