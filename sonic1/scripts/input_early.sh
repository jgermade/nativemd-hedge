#!/usr/bin/env bash
# The input-early mod (nativemd docs/mods.md): VBlank's pad read is made when the next
# frame's code starts (WaitForVBlank returns), so frame N's code acts on the pad sampled for
# frame N, not N - 1. An equality follows: a run with the mod and its input one frame later
# (a released pad prepended) must give the pictures of the run without the mod, frame by
# frame. The mod is off in demos (recorded input); these runs press nothing during one.
#
# Usage: sonic1/scripts/input_early.sh [RUN...]   (default: all)
# ORDER=" " runs in the contract's frame order instead of early display (s1-play's default).
# Needs check.sh's inputs in work/s1 (or fixbugs.sh's: the same pad scripts).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"
B="${BUILD:-$WORK/build}"
ROM="$WORK/s1/s1built.bin"; SYM="$WORK/s1/s1.sym"
O="$WORK/s1/input-early"; mkdir -p "$O"
cmake --build "$B" --target s1-hybrid > /dev/null
declare -A FRAMES INPUT
for z in lz mz syz slz sbza fzl ss; do FRAMES[$z]=5000; INPUT[$z]="$WORK/s1/levsel-$z-engine.txt"; done
FRAMES[ghz]=9000; INPUT[ghz]="$WORK/s1/ghz-run9k.txt"
FRAMES[ghzmix]=8000; INPUT[ghzmix]="$WORK/s1/ghz-mix.txt"
FRAMES[ghzend]=11000; INPUT[ghzend]="$WORK/s1/ghz-end-engine.txt"
ALL=(ghz ghzmix ghzend lz mz syz slz sbza fzl ss)
[ $# -gt 0 ] && RUNS=("$@") || RUNS=("${ALL[@]}")
fail=0
one() {  # NAME
    local n=$1
    { echo 0; cat "${INPUT[$n]}"; } > "$O/$n.later.txt"
    "$B/s1-hybrid" "$ROM" --frames "${FRAMES[$n]}" --input "${INPUT[$n]}" --sym "$SYM" --idle 29A4:29AA \
        --region jp --native ${ORDER:---early-display} --frame-hashes "$O/$n.off" > "$O/$n.off.log" 2>&1 || { echo "$n: FAILED (mod off)"; return 1; }
    "$B/s1-hybrid" "$ROM" --frames "${FRAMES[$n]}" --input "$O/$n.later.txt" --sym "$SYM" --idle 29A4:29AA \
        --region jp --native ${ORDER:---early-display} --mod input-early --frame-hashes "$O/$n.on" > "$O/$n.on.log" 2>&1 ||
        { echo "$n: FAILED (mod on)"; tail -2 "$O/$n.on.log"; return 1; }
    local d; d=$(paste -d' ' "$O/$n.off" "$O/$n.on" | awk '$2 != $4 { print $1; exit }')
    [ -z "$d" ] || { echo "$n: pictures differ from frame $d"; return 1; }
    echo "$n: ok (${FRAMES[$n]} frames: the mod's pictures with the input one frame later)"
}
for n in "${RUNS[@]}"; do one "$n" || fail=1; done
[ $fail = 0 ] && echo "input-early: all runs match" || { echo "input-early: DIFFERENCES" >&2; exit 1; }
