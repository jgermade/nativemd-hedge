#!/usr/bin/env bash
# The mod sonic-sprites (src/sonic_sprites.c) only changes the picture. In levels with recorded
# moves, with each of Sonic's animations held, with two players and from a savestate made with the
# mod: against a run without it, the same RAM, VRAM, palette and scroll at the end but for the
# sprite tables and Sonic's own tiles; other pictures; two runs the same. A screenshot of each
# animation goes to work/s2/sonic-sprites/ for a person to look at.
#
# Usage: sonic2/scripts/sonic_sprites.sh   (needs work/s2's ROM, build_rom.sh, and the player's own
# copy of the hack: work/s1/s1definitive.bin, or DEFINITIVE)
# WORK, BUILD (a build of sonic2/), JOBS as in check.sh.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"; B="${BUILD:-$WORK/build-s2}"
JOBS="${JOBS:-4}"
ROM="$WORK/s2/s2built.bin"
DEFINITIVE="${DEFINITIVE:-$WORK/s1/s1definitive.bin}"
[ -f "$DEFINITIVE" ] || { echo "no image of Sonic 1 Definitive: $DEFINITIVE" >&2; exit 2; }
O="$WORK/s2/sonic-sprites"; mkdir -p "$O"
[ -f "$B/build.ninja" ] || cmake -S "$ROOT/sonic2" -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    ${NATIVEMD_DIR:+-DNATIVEMD_DIR="$NATIVEMD_DIR"} > /dev/null
cmake --build "$B" --target s2-hybrid nmd-oracle > /dev/null
rm -f "$O"/*.ok "$O"/*.png
MOD=(--mod "sonic-sprites=$DEFINITIVE")
run() {  # NAME INPUT FRAMES [OPTIONS...]
    local out="$O/$1" input=$2 frames=$3; shift 3
    "$B/s2-hybrid" "$ROM" --sym "$WORK/s2/s2.sym" --idle 3388:338E --line-wait 16A7A:16A80 --native \
        --early-display --frames "$frames" --input "$input" --frame-hashes "$out.hashes" --state-out "$out.nmds" \
        "$@" > "$out.log" 2>&1 || { echo "$(basename "$out"): FAILED"; tail -2 "$out.log"; return 1; }
}
cat > "$O/tools.py" <<'PY'
import random, sys
R, V = 76, 76 + 65536                   # NMDS: the registers, then RAM and VRAM
what = sys.argv[1]
def write(name, o): open(f'{sys.argv[2]}/{name}.txt', 'w').write('\n'.join('%X' % v for v in o) + '\n')
if what == 'input':
    r, o = random.Random(7), [0] * 30
    while len(o) < 1500:
        k = r.randrange(10)
        o += ([8] * r.randrange(40, 140) if k < 4 else [0x28] * r.randrange(3, 25) if k < 6 else
              [2] * 12 + ([0x22] * 3 + [2] * 3) * 4 + [0] * 40 if k == 6 else      # a spin dash
              [8] * 60 + [4] * 40 if k == 7 else [1] * 50 if k == 8 else [0] * r.randrange(5, 40))
    write('moves', o[:1500])
    t = [0] * 1500
    for f in range(800, 804): t[f] = 0x80
    write('title', t)
    t = [0] * 1500
    t[780] = t[781] = 0x02
    for f in range(800, 1500, 45): t[f] = t[f + 1] = 0x80
    write('two', t)
elif what == 'start':                   # from a star post: zone, x, y, act
    d, (zone, x, y, act) = bytearray(open(sys.argv[2], 'rb').read()), (int(v, 16) for v in sys.argv[4:8])
    d[68:72] = (0xFFFFFE00).to_bytes(4, 'big'); d[72:74] = b'\x27\0'
    for a, v, n in ((0xF600, 0x0C, 1), (0xFE10, zone, 1), (0xFE11, act, 1), (0xFE30, 0x0101, 2), (0xFE32, x, 2), (0xFE34, y, 2),
                    (0xFE36, 0, 2), (0xFE38, 0, 4), (0xFE3C, 0x780, 2), (0xFE3E, 0x0C0D, 2), (0xFE40, max(x - 0xA0, 0), 2),
                    (0xFE42, max(y - 0x60, 0), 2), (0xFE44, 0, 12), (0xFE50, 0x700, 2), (0xFE56, 0x720, 2), (0xFE58, 0, 1)):
        d[R + a:R + a + n] = v.to_bytes(n, 'big')
    open(sys.argv[3], 'wb').write(d)
elif what == 'hold':                    # the player held by something, on an animation (and a speed, a flip)
    d = bytearray(open(sys.argv[2], 'rb').read()); o = R + 0xB000
    anim, speed, flip = (int(v, 16) for v in sys.argv[4:7])
    d[o + 0x2A] = 0x81; d[o + 0x1C] = anim; d[o + 0x1D] = 0xFF
    d[o + 0x14:o + 0x16] = speed.to_bytes(2, 'big'); d[o + 0x27] = flip
    open(sys.argv[3], 'wb').write(d)
elif what == 'same':                    # but for the sprite tables, their count and Sonic's tiles
    a, b = (bytearray(open(p, 'rb').read()) for p in sys.argv[2:4])
    for d in (a, b):
        d[:R] = bytes(R)
        for at, n in ((R + 0xF800, 0x280), (R + 0xDD00, 0x280), (R + 0xF62C, 1), (V + 0xF800, 0x280), (V + 0xF000, 0x400)):
            d[at:at + n] = bytes(n)
    diff = [i for i in range(V + 65536 + 128 + 80) if a[i] != b[i]]
    if diff: sys.exit(f'{len(diff)} bytes differ, from {"RAM" if diff[0] < V else "VRAM"} {(diff[0] - R) & 0xFFFF:04X}')
PY
python3 -I "$O/tools.py" input "$O"
pair() {  # NAME INPUT FRAMES same|other [OPTIONS...]: off, on twice. other: the pictures must differ
    local n=$1 input=$2 frames=$3 pictures=$4; shift 4
    run "$n.off" "$input" "$frames" "$@"
    run "$n.on" "$input" "$frames" "$@" "${MOD[@]}" --screenshot "$((frames - 3)):$O/$n.png"
    run "$n.again" "$input" "$frames" "$@" "${MOD[@]}"
    cmp -s "$O/$n.on.hashes" "$O/$n.again.hashes" || { echo "$n: FAILED: two runs differ"; return 1; }
    python3 -I "$O/tools.py" same "$O/$n.off.nmds" "$O/$n.on.nmds" || { echo "$n: FAILED"; return 1; }
    if cmp -s "$O/$n.off.hashes" "$O/$n.on.hashes"; then [ "$pictures" = same ]; else [ "$pictures" = other ]; fi ||
        { echo "$n: FAILED: the pictures should be ${pictures}"; return 1; }
}
level() {  # NAME ZONE X Y ACT [OPTIONS...]
    local n=$1; python3 -I "$O/tools.py" start "$O/base.nmds" "$O/$n-start.nmds" "$2" "$3" "$4" "$5"; shift 5
    "$B/nativemd/nmd-oracle" "$ROM" --sym "$WORK/s2/s2.sym" --idle 3388:338E --state "$O/$n-start.nmds" --pc MainGameLoop \
        --frames 320 --state-out "$O/$n-320.nmds" > "$O/$n-320.log" 2>&1
    pair "$n" "$O/moves.txt" 1500 other --state "$O/$n-320.nmds" --pc 3388 "$@"
    echo "$n: ok"; touch "$O/$n.ok"
}
resumed() {  # a savestate made with the mod or without it: the same from there on, with it and without
    local n=resumed made with
    for made in off on; do
        local m=(); [ $made = off ] || m=("${MOD[@]}")
        run "$n.$made" "$O/moves.txt" 251 --state "$O/ehz-320.nmds" --pc 3388 --savestate-out "250:$O/$made.nmsv" ${m[@]+"${m[@]}"}
        for with in off on; do
            m=(); [ $with = off ] || m=("${MOD[@]}")
            run "$n.$made-$with" "$O/moves.txt" 300 --savestate-in "0:$O/$made.nmsv" ${m[@]+"${m[@]}"}
        done
    done
    for with in off on; do
        python3 -I "$O/tools.py" same "$O/$n.off-$with.nmds" "$O/$n.on-$with.nmds" &&    # the first pictures: as saved
            cmp <(tail -n +4 "$O/$n.off-$with.hashes") <(tail -n +4 "$O/$n.on-$with.hashes") || { echo "$n: FAILED ($with)"; return 1; }
    done
    ! cmp -s "$O/$n.off-off.hashes" "$O/$n.off-on.hashes" || { echo "$n: FAILED: the same pictures"; return 1; }
    echo "savestates: ok"; touch "$O/$n.ok"
}
poses() {  # each animation held in Emerald Hill; the walks and runs at each angle's speed are in the levels
    local a s f p
    for p in "$@"; do
        IFS=: read -r a s f <<< "$p"
        python3 -I "$O/tools.py" hold "$O/ehz-320.nmds" "$O/pose-$a-$s-$f-at.nmds" "$a" "$s" "$f"
        case $a:$f in 20:*|14:*|1C:*|*:40) want=same;; *) want=other;; esac    # Sonic 2's own frames
        pair "pose-$a-$s-$f" "$O/title.txt" 60 $want --state "$O/pose-$a-$s-$f-at.nmds" --pc 3388
    done
    touch "$O/pose$1.ok"
}
run base "$O/title.txt" 1500
level ehz 00 60 290 0                   # the poses and the savestate start here
list=(); for a in 00 01 02 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F 10 11 12 13 14 15 16 17 18 19 1B 1C 1D 1E 20 21; do list+=("$a:0:0"); done
list+=(00:200:0 00:500:0 00:700:0 02:700:0 00:300:40)
names="ehz"
jobs_() { while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n || true; done; }
for r in "cpz 0D 600 200 0" "arz 0F 1C40 200 0" "mtz 04 200 300 0" "wide 00 B60 340 0 --width 400"; do
    jobs_; names+=" ${r%% *}"; level $r &
done
for ((i = 0; i < ${#list[@]}; i += 9)); do jobs_; names+=" pose${list[i]}"; poses "${list[@]:i:9}" & done
jobs_; names+=" resumed"; resumed &
jobs_; names+=" two"; { pair two "$O/two.txt" 1500 other && echo "two players: ok" && touch "$O/two.ok"; } &
wait
fail=0
for n in $names; do [ -e "$O/$n.ok" ] || { echo "$n: not passed"; fail=1; }; done
[ $fail = 0 ] && echo "sonic-sprites: all runs match" || { echo "sonic-sprites: DIFFERENCES" >&2; exit 1; }
