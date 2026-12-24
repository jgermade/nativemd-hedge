#!/usr/bin/env bash
# The widescreen mod (nativemd docs/mods.md; src/mods.c), from the start of every zone, with
# recorded moves. Two equalities, on a picture every 50 frames:
#   centre   the wide picture's middle 320 pixels are the picture without the mod (HUD in its
#            original place), at 352 and 480 pixels (the widest). Without 4 at each edge: there some objects
#            drawn wider than the width they are culled by show sooner;
#   redraw   a savestate made without the mod and loaded in widescreen (the planes drawn again
#            whole) gives the pictures of a run in widescreen all along (the planes drawn strip
#            by strip), sides included.
# They hold while the game is the same with and without the mod. It is not once the player goes
# into a side with the camera held, or something waits until it is on screen: each zone's frames
# below stop before that (Sky Chase and Wing Fortress start that way: only run).
#
# Usage: sonic2/scripts/widescreen.sh   (needs work/s2's ROM: build_rom.sh)
# WORK, BUILD (a build of sonic2/), JOBS as in check.sh. The pictures stay in work/s2/widescreen.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"; B="${BUILD:-$WORK/build-s2}"
JOBS="${JOBS:-4}"
ROM="$WORK/s2/s2built.bin"
O="$WORK/s2/widescreen"; mkdir -p "$O"
[ -x "$B/s2-hybrid" ] || cmake -S "$ROOT/sonic2" -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    ${NATIVEMD_DIR:+-DNATIVEMD_DIR="$NATIVEMD_DIR"} > /dev/null
cmake --build "$B" --target s2-hybrid > /dev/null
rm -f "$O"/*.png "$O"/*.ok
run() {  # NAME FRAMES INPUT [OPTIONS...]: NAME-FRAME.png every 50 frames from SHOTS
    local out=$1 frames=$2 input=$3 f shots=(); shift 3
    for ((f = ${SHOTS:-150}; f < frames; f += 50)); do shots+=(--screenshot "$f:$O/$out-$((f + ${SHIFT:-0})).png"); done
    "$B/s2-hybrid" "$ROM" --sym "$WORK/s2/s2.sym" --idle 3388:338E --line-wait 16A7A:16A80 --native \
        --early-display --frames "$frames" --input "$input" "${shots[@]}" "$@" > "$O/$out.log" 2>&1 ||
        { echo "$out: FAILED"; tail -2 "$O/$out.log"; return 1; }
}
python3 -I - "$O" <<'PY'
import random, sys
r, o = random.Random(2), []
while len(o) < 1200:                    # right most of the time, jumps, ducks, spin dashes
    k = r.randrange(10)
    if k < 5: o += [0x08] * r.randrange(20, 90)
    elif k < 7: o += [0x28] * r.randrange(3, 25)
    elif k == 7: o += [0x04] * r.randrange(5, 40)
    elif k == 8: o += [0x02] * 8 + [0x22, 0x22, 0x02, 0x02] * 3 + [0] * 3
    else: o += [0] * r.randrange(1, 20)
def save(name, o): open(f'{sys.argv[1]}/{name}.txt', 'w').write('\n'.join('%X' % v for v in o) + '\n')
save('moves', o[:1200])
save('later', [0] + o[400:1200])
save('title', [0] * 800 + [0x80] * 4 + [0] * 700)
PY
SHOTS=9999 run base 1500 "$O/title.txt" --state-out "$O/base.nmds"
cat > "$O/same.py" <<'PY'
import struct, sys, zlib
def rows(path):                         # the PNG's rows of RGB (the engine's: filters 0 and 2)
    d, i, z = open(path, 'rb').read(), 8, b''
    while i < len(d):
        n, t = struct.unpack('>I4s', d[i:i + 8])
        if t == b'IHDR': w, h, _, kind = struct.unpack('>IIBB', d[i + 8:i + 18])
        if t == b'IDAT': z += d[i + 8:i + 8 + n]
        i += 12 + n
    c = {2: 3, 6: 4}[kind]
    z, out, last = zlib.decompress(z), [], bytes(w * c)
    for y in range(h):
        f, r = z[y * (1 + w * c)], z[y * (1 + w * c) + 1:(y + 1) * (1 + w * c)]
        if f == 2: r = bytes((a + b) & 255 for a, b in zip(r, last))
        elif f: sys.exit(f'{path}: PNG filter {f}')
        out.append(r); last = r
    return w, c, out
what, lines, pairs = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
for a, b in zip(pairs[::2], pairs[1::2]):
    (wa, c, ra), (wb, _, rb) = rows(a), rows(b)
    if what == 'centre' and wb <= wa: sys.exit(f'{b}: not wide')
    side = (wb - wa) // 2 * c
    for y in range(lines):
        m = 4 * c if what == 'centre' else 0
        if ra[y][m:wa * c - m] != rb[y][side + m:side + wa * c - m]:
            sys.exit(f'{what}: {b.split("/")[-1]} differs from {a.split("/")[-1]} at line {y}')
PY
one() {  # NAME ZONE ACT FRAMES LINES REDRAW_FROM CENTRE_FRAMES
    local n=$1 frames=$4 lines=$5 from=${6:-450} centre=${7:-$4} st="$O/$1.nmds" f w at p=()
    python3 -I "$ROOT/sonic2/scripts/teleport.py" "$O/base.nmds" "$st" 0C "$2" "$3"
    at=(--state "$st" --pc MainGameLoop)
    [ "$2" = 00 ] && at+=(--mod fixbugs)
    run "$n.480" 1000 "$O/moves.txt" "${at[@]}" --width 480 --mod wide-hud=view --frame-hashes "$O/$n.h1"
    run "$n.again" 1000 "$O/moves.txt" "${at[@]}" --width 480 --mod wide-hud=view --frame-hashes "$O/$n.h2"
    cmp "$O/$n.h1" "$O/$n.h2" || { echo "$n: FAILED: two runs differ"; return 1; }
    if [ "$frames" -gt 0 ]; then
        run "$n.320" "$frames" "$O/moves.txt" "${at[@]}" --savestate-out "400:$O/$n.nmsv"
        run "$n.352" "$frames" "$O/moves.txt" "${at[@]}" --width 352 --mod wide-hud=view
        SHOTS=51 SHIFT=399 run "$n.load" $((frames - 399)) "$O/later.txt" --savestate-in "1:$O/$n.nmsv" \
            --width 480 --mod wide-hud=view "${at[@]:4}"
        for w in 352 480; do
            p=(); for ((f = 150; f < centre; f += 50)); do p+=("$O/$n.320-$f.png" "$O/$n.$w-$f.png"); done
            python3 -I "$O/same.py" centre "$lines" "${p[@]}" || { echo "$n: FAILED"; return 1; }
        done
        p=(); for ((f = from; f < frames; f += 50)); do p+=("$O/$n.480-$f.png" "$O/$n.load-$f.png"); done
        python3 -I "$O/same.py" redraw "$lines" "${p[@]}" || { echo "$n: FAILED"; return 1; }
    fi
    echo "$n: ok ($frames frames)"; touch "$O/$n.ok"
}
# name:zone:act:frames compared:lines[:redraw's first frame[:centre's frames]]
#   ehz: with fixbugs: the last two lines have no scroll of their own in the original;
#   arz2: the original drops a pillar's top there, over the line's 320 dots; the wide one less;
#   mtz1: the player dies; until the restart only what was on screen is shown (the savestate has it);
#   ooz1: a lost ring bounces once more: it is on screen in the wide picture;
#   mtz3, ooz2: Tails and an Aquis (it shoots) do other things when they are on screen.
RUNS="ehz1:00:0:1000:224 ehz2:00:1:1000:224 cpz1:0D:0:1000:224 cpz2:0D:1:1000:224 arz1:0F:0:1000:224
      arz2:0F:1:1000:224:450:400 cnz1:0C:0:1000:224 cnz2:0C:1:1000:224 htz1:07:0:1000:224 htz2:07:1:1000:224
      mcz1:0B:0:1000:224 mcz2:0B:1:1000:224 ooz1:0A:0:1000:224:450:750 ooz2:0A:1:650:224 mtz1:04:0:1000:224:650
      mtz2:04:1:1000:224 mtz3:05:0:750:224 scz:10:0:0:224 wfz:06:0:0:224 dez:0E:0:0:224"
fail=0
for r in $RUNS; do
    while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n || true; done
    # shellcheck disable=SC2086
    one ${r//:/ } &
done
wait
for r in $RUNS; do [ -e "$O/${r%%:*}.ok" ] || fail=1; done
[ $fail = 0 ] && echo "widescreen: all runs match" || { echo "widescreen: DIFFERENCES" >&2; exit 1; }
