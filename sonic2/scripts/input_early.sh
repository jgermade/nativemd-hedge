#!/usr/bin/env bash
# The input-early mod (nativemd docs/mods.md; src/mods.c): V-INT's pad read is made when the
# next frame's code starts (WaitForVint returns), so frame N's code acts on the pads sampled
# for frame N, not N - 1. An equality follows: a run with the mod and its input one frame
# later (a released pad prepended) must give the pictures of the run without the mod, frame
# by frame. A control: the mod without that shift must give other pictures.
#
# Then the latency, from Emerald Hill 1: frames from the one that samples a jump to the
# first picture that differs (1 = that frame's own).
#
# Usage: sonic2/scripts/input_early.sh   (needs work/s2's ROM: build_rom.sh; about 35 s)
# WORK, BUILD (a build of sonic2/), JOBS as in check.sh.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"; B="${BUILD:-$WORK/build-s2}"
JOBS="${JOBS:-4}"
ROM="$WORK/s2/s2built.bin"
O="$WORK/s2/input-early"; mkdir -p "$O"
[ -x "$B/s2-hybrid" ] || cmake -S "$ROOT/sonic2" -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    ${NATIVEMD_DIR:+-DNATIVEMD_DIR="$NATIVEMD_DIR"} > /dev/null
cmake --build "$B" --target s2-hybrid > /dev/null
run() {  # OUT FRAMES INPUT [OPTIONS...]
    local out=$1 frames=$2 input=$3; shift 3
    "$B/s2-hybrid" "$ROM" --sym "$WORK/s2/s2.sym" --idle 3388:338E --line-wait 16A7A:16A80 --native \
        --frames "$frames" --input "$input" --frame-hashes "$out" "$@" > "$out.log" 2>&1 ||
        { echo "$out: FAILED"; tail -2 "$out.log"; return 1; }
}
python3 -I - "$O" <<'PY'
import random, sys
O = sys.argv[1]
def save(name, o): open(f'{O}/{name}.txt', 'w').write('\n'.join('%X' % v for v in o) + '\n')
def moves(n, seed):                     # right most of the time, jumps, ducks, spin dashes
    r, o = random.Random(seed), []
    while len(o) < n:
        k = r.randrange(10)
        if k < 5: o += [0x08] * r.randrange(20, 90)
        elif k < 7: o += [0x28] * r.randrange(3, 25)
        elif k == 7: o += [0x04] * r.randrange(5, 40)
        elif k == 8: o += [0x02] * 8 + [0x22, 0x22, 0x02, 0x02] * 3 + [0] * 3
        else: o += [0] * r.randrange(1, 20)
    return o[:n]
title = [0] * 800 + [0x80] * 4
save('game', title + [0] * 296 + moves(6900, 1))
save('start', [0x80 if f % 40 < 2 else 0 for f in range(3000)])     # also the game's pause
t2 = [0] * 3000
for f in (780, 781): t2[f] = 0x02
for f in range(800, 3000, 45): t2[f] = t2[f + 1] = 0x80
save('title2p', t2)
save('moves', moves(4000, 2))
save('none', [0] * 1600)
PY
run "$O/base" 1500 "$O/game.txt" --state-out "$O/base.nmds"
declare -A RUNS=([game]="game 8000" [start]="start 3000" [title2p]="title2p 3000")
for z in 0D:cpz 0F:arz 0C:cnz 07:htz 0B:mcz 0A:ooz 04:mtz 10:scz 06:wfz 0E:dez ss:ss; do
    n=${z#*:} mode=0C zone=${z%%:*}
    [ "$n" != ss ] || { mode=10; zone=00; }
    python3 -I "$ROOT/sonic2/scripts/teleport.py" "$O/base.nmds" "$O/$n.nmds" $mode $zone 0
    RUNS[$n]="moves 4000 --state $O/$n.nmds --pc MainGameLoop"
done
one() {  # NAME INPUT FRAMES [OPTIONS...]
    local n=$1 in=$2 frames=$3 d; shift 3
    { echo 0; cat "$O/$in.txt"; } > "$O/$n.later.txt"
    run "$O/$n.off" "$frames" "$O/$in.txt" "$@" ${ORDER:---early-display}
    run "$O/$n.on" "$frames" "$O/$n.later.txt" "$@" ${ORDER:---early-display} --mod input-early
    run "$O/$n.same" "$frames" "$O/$in.txt" "$@" ${ORDER:---early-display} --mod input-early
    d=$(paste -d' ' "$O/$n.off" "$O/$n.on" | awk '$2 != $4 { print $1; exit }')
    [ -z "$d" ] || { echo "$n: FAILED: pictures differ from frame $d"; return 1; }
    ! cmp -s "$O/$n.off" "$O/$n.same" || { echo "$n: FAILED: the mod changes nothing"; return 1; }
    echo "$n: ok ($frames frames)"
    touch "$O/$n.ok"
}
fail=0
rm -f "$O"/*.ok
for n in "${!RUNS[@]}"; do
    while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n || true; done
    # shellcheck disable=SC2086
    one "$n" ${RUNS[$n]} &
done
wait
for n in "${!RUNS[@]}"; do [ -e "$O/$n.ok" ] || fail=1; done

latency() {  # LABEL [OPTIONS...]
    local label=$1 f d got=""; shift
    run "$O/lat-none" 1130 "$O/quiet.txt" "$@"
    for f in 1100 1101 1102 1103; do
        awk -v f=$f 'NR > f { $0 = "20" } { print }' "$O/quiet.txt" > "$O/lat-$f.txt"
        run "$O/lat-press" 1130 "$O/lat-$f.txt" "$@"
        d=$(paste -d' ' "$O/lat-none" "$O/lat-press" | awk '$2 != $4 { print $1; exit }')
        got="$got $((${d:-9999} - f))"
    done
    echo "latency, $label:$got frame(s)"
}
awk 'NR > 1200 { exit } NR <= 804 { print; next } { print 0 }' "$O/game.txt" > "$O/quiet.txt"
latency "contract order"
latency "early display" --early-display
latency "early display + input-early" --early-display --mod input-early
[ $fail = 0 ] && echo "input-early: all runs match" || { echo "input-early: DIFFERENCES" >&2; exit 1; }
