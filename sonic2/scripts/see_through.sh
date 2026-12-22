#!/usr/bin/env bash
# The see-through mods (nativemd docs/mods.md; src/seethrough.c): the shield, the waterfalls, the
# bushes, the shield behind walls and the smooth springs only change the picture. In Emerald Hill
# (also in a gap of a wall, and by a spring), Hill Top, Chemical Plant and Aquatic Ruin, with a
# shield and recorded moves, every value of each against a run without them, the shield's sprites
# aside (the sprite table in RAM and VRAM, and its count):
#   the same RAM, VRAM, palette and scroll at the end; other pictures; two runs the same.
# Also with two players (the title and its menu), where the shield's mod must do nothing.
#
# Usage: sonic2/scripts/see_through.sh   (needs work/s2's ROM: build_rom.sh)
# WORK, BUILD (a build of sonic2/), JOBS as in check.sh.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"; B="${BUILD:-$WORK/build-s2}"
JOBS="${JOBS:-4}"
ROM="$WORK/s2/s2built.bin"
O="$WORK/s2/see-through"; mkdir -p "$O"
[ -x "$B/s2-hybrid" ] || cmake -S "$ROOT/sonic2" -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    ${NATIVEMD_DIR:+-DNATIVEMD_DIR="$NATIVEMD_DIR"} > /dev/null
cmake --build "$B" --target s2-hybrid nmd-oracle > /dev/null
rm -f "$O"/*.ok
FRAMES=900
run() {  # NAME INPUT FRAMES [OPTIONS...]
    local out="$O/$1" input=$2 frames=$3; shift 3
    "$B/s2-hybrid" "$ROM" --sym "$WORK/s2/s2.sym" --idle 3388:338E --line-wait 16A7A:16A80 --native \
        --early-display --frames "$frames" --input "$input" --frame-hashes "$out.hashes" --state-out "$out.nmds" \
        "$@" > "$out.log" 2>&1 || { echo "$1: FAILED"; tail -2 "$out.log"; return 1; }
}
cat > "$O/tools.py" <<'PY'
import random, sys
R, V = 76, 76 + 65536                   # NMDS: the registers, then RAM and VRAM
what = sys.argv[1]
if what == 'input':
    r, o = random.Random(3), [0] * 200
    while len(o) < 900:
        k = r.randrange(8)
        o += [0x08] * r.randrange(20, 80) if k < 5 else [0x28] * r.randrange(3, 25) if k < 7 else [0x04] * r.randrange(5, 40)
    open(sys.argv[2] + '/moves.txt', 'w').write('\n'.join('%X' % v for v in o[:900]) + '\n')
    t = [0] * 1500
    for f in range(800, 804): t[f] = 0x80
    open(sys.argv[2] + '/title.txt', 'w').write('\n'.join('%X' % v for v in t) + '\n')
    t = [0] * 1500
    t[780] = t[781] = 0x02
    for f in range(800, 1500, 45): t[f] = t[f + 1] = 0x80
    open(sys.argv[2] + '/two.txt', 'w').write('\n'.join('%X' % v for v in t) + '\n')
elif what == 'same':                    # the states but for the sprite table and its count
    a, b = (bytearray(open(p, 'rb').read()) for p in sys.argv[2:4])
    for d in (a, b):
        d[:R] = bytes(R)
        for at, n in (R + 0xF800, 0x280), (R + 0xF62C, 1), (V + 0xF800, 0x280): d[at:at + n] = bytes(n)
    diff = [i for i in range(V + 65536 + 128 + 80) if a[i] != b[i]]
    if diff: sys.exit(f'{len(diff)} bytes differ, from {"RAM" if diff[0] < V else "VRAM"} {(diff[0] - R) & 0xFFFF:04X}')
PY
python3 -I "$O/tools.py" input "$O"
run base "$O/title.txt" 1500
one() {  # NAME ZONE X Y ACT (0, 1): from a star post there, a shield given by the monitor's own bits
    local n=$1 st="$O/$1-start.nmds" m k
    python3 -I - "$O/base.nmds" "$st" "$2" "$3" "$4" "$5" <<'PY'
import sys
d, (zone, x, y, act) = bytearray(open(sys.argv[1], 'rb').read()), (int(v, 16) for v in sys.argv[3:7])
def put(a, v, n): d[76 + a:76 + a + n] = v.to_bytes(n, 'big')
d[68:72] = (0xFFFFFE00).to_bytes(4, 'big'); d[72:74] = b'\x27\0'
for a, v, n in ((0xF600, 0x0C, 1), (0xFE10, zone, 1), (0xFE11, act, 1), (0xFE30, 0x0101, 2), (0xFE32, x, 2), (0xFE34, y, 2),
                (0xFE36, 0, 2), (0xFE38, 0, 4), (0xFE3C, 0x780, 2), (0xFE3E, 0x0C0D, 2), (0xFE40, max(x - 0xA0, 0), 2),
                (0xFE42, max(y - 0x60, 0), 2), (0xFE44, 0, 12), (0xFE50, 0x700, 2), (0xFE56, 0x720, 2), (0xFE58, 0, 1)): put(a, v, n)
open(sys.argv[2], 'wb').write(d)
PY
    # The game itself up to frame 320, then the shield's object and the player's bit.
    "$B/nativemd/nmd-oracle" "$ROM" --sym "$WORK/s2/s2.sym" --idle 3388:338E --state "$st" --pc MainGameLoop \
        --input "$O/two.txt" --frames 320 --state-out "$O/$n-320.nmds" > "$O/$n-320.log" 2>&1
    python3 -I - "$O/$n-320.nmds" <<'PY'
import sys
d = bytearray(open(sys.argv[1], 'rb').read()); o = 76 + 0xD180
d[76 + 0xB02B] |= 1; d[o:o + 64] = bytes(64); d[o] = 0x38; d[o + 0x3E:o + 0x40] = b'\xb0\0'
open(sys.argv[1], 'wb').write(d)
PY
    local at=(--state "$O/$n-320.nmds" --pc 3388)
    run "$n.off" "$O/moves.txt" $FRAMES "${at[@]}"
    for m in shield=1 shield=2 shield=3 shield=4 waterfalls waterfalls=filled bushes walls springs; do
        k="$n.$m"
        run "$k" "$O/moves.txt" $FRAMES "${at[@]}" --mod "$m"
        run "$k.again" "$O/moves.txt" $FRAMES "${at[@]}" --mod "$m"
        cmp -s "$O/$k.hashes" "$O/$k.again.hashes" || { echo "$k: FAILED: two runs differ"; return 1; }
        python3 -I "$O/tools.py" same "$O/$n.off.nmds" "$O/$k.nmds" || { echo "$k: FAILED"; return 1; }
        if cmp -s "$O/$n.off.hashes" "$O/$k.hashes"; then
            case $n.$m in cpz.[wb]*|htz.w*|arz.b*|gap.[wb]*|spring.[wb]*) ;; gap.walls|spring.springs) false;; *.walls|*.springs) ;; *) false;; esac || { echo "$k: FAILED: the same pictures"; return 1; }
        fi
    done
    echo "$n: ok"; touch "$O/$n.ok"
}
two() {
    run two.off "$O/two.txt" 1500
    run two.on "$O/two.txt" 1500 --mod shield=4
    cmp "$O/two.off.nmds" "$O/two.on.nmds" && cmp "$O/two.off.hashes" "$O/two.on.hashes" || { echo "two: FAILED"; return 1; }
    echo "two players: ok"; touch "$O/two.ok"
}
fail=0
for r in "one ehz 00 B60 340 0" "one htz 07 60 6C0 1" "one cpz 0D 600 200 0" "one arz 0F 1C40 200 0" "one gap 00 6E0 2C8 0" "one spring 00 B10 260 0" two; do
    while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n || true; done
    $r &
done
wait
for n in ehz htz cpz arz gap spring two; do [ -e "$O/$n.ok" ] || fail=1; done
[ $fail = 0 ] && echo "see-through: all runs match" || { echo "see-through: DIFFERENCES" >&2; exit 1; }
