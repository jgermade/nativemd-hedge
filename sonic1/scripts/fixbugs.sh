#!/usr/bin/env bash
# The fixbugs mod against its reference (nativemd docs/mods.md): the disassembly built with
# FixBugs = 1 (build_rom.sh: s1fix.bin), run as original code (--no-c), and the game's C
# with --mod fixbugs on the original ROM (--native): the same input, the pictures compared
# frame by frame (--frame-hashes) and the sound byte by byte (--wav). Runs from the title and the level select only (states
# captured on the original ROM hold its addresses). Mods-on robustness as mods.sh, plus an
# equality: the C's fixes are the disassembly's.
#
# Usage: sonic1/scripts/fixbugs.sh [RUN...]   (default: all)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"
B="${BUILD:-$WORK/build}"
ROM="$WORK/s1/s1built.bin"; SYM="$WORK/s1/s1.sym"
FIX="$WORK/s1/s1fix.bin"; FIXSYM="$WORK/s1/s1fix.sym"
[ -f "$FIX" ] || "$ROOT/sonic1/scripts/build_rom.sh" > /dev/null
O="$WORK/s1/fixbugs"; mkdir -p "$O"
cmake --build "$B" --target s1-hybrid > /dev/null
idle() { python3 -c "import sys
for l in open(sys.argv[1]):
    a, n = l.split()[:2]
    if n == 'WaitForVBlank.wait': print('%X:%X' % (int(a, 16), int(a, 16) + 6))" "$1"; }
python3 "$ROOT/sonic1/scripts/make_input.py" explore 5000 > "$O/explore.txt"
declare -A FRAMES=([title]=10000) INPUT=([title]="")
for z in lz lz2 lz3 mz mz2 mz3 syz syz2 syz3 slz slz2 slz3 sbza sbzb sbzc sbzb5 fzl ss; do
    FRAMES[$z]=5000; INPUT[$z]="$WORK/s1/levsel-$z-engine.txt"
done
FRAMES[ghz]=9000; INPUT[ghz]="$WORK/s1/ghz-run9k.txt"
FRAMES[ghzmix]=8000; INPUT[ghzmix]="$WORK/s1/ghz-mix.txt"
FRAMES[ghzend]=11000; INPUT[ghzend]="$WORK/s1/ghz-end-engine.txt"
ALL=(title ghz ghzmix ghzend lz lz2 lz3 mz mz2 mz3 syz syz2 syz3 slz slz2 slz3 sbza sbzb sbzc sbzb5 fzl ss)
RUNS=("${@:-${ALL[@]}}")
[ $# -gt 0 ] || RUNS=("${ALL[@]}")
fail=0
one() {  # NAME
    local n=$1 inp=(); [ -n "${INPUT[$n]}" ] && inp=(--input "${INPUT[$n]}")
    "$B/s1-hybrid" "$FIX" --frames "${FRAMES[$n]}" "${inp[@]}" --sym "$FIXSYM" --idle "$(idle "$FIXSYM")" \
         --region jp --no-c --frame-hashes "$O/$n.ref" --wav "$O/$n.ref.wav" > "$O/$n.ref.log" 2>&1 || { echo "$n: reference FAILED"; return 1; }
    "$B/s1-hybrid" "$ROM" --frames "${FRAMES[$n]}" "${inp[@]}" --sym "$SYM" --idle "$(idle "$SYM")" \
        --region jp --native --mod fixbugs --frame-hashes "$O/$n.mod" --wav "$O/$n.mod.wav" > "$O/$n.mod.log" 2>&1 ||
        { echo "$n: FAILED"; tail -2 "$O/$n.mod.log"; return 1; }
    local d; d=$(paste -d' ' "$O/$n.ref" "$O/$n.mod" | awk '$2 != $4 { print $1; exit }')
    [ -z "$d" ] || { echo "$n: pictures differ from frame $d"; return 1; }
    local b; b=$(cmp "$O/$n.ref.wav" "$O/$n.mod.wav" 2>&1 | awk '/differ/ { print $5 }')
    rm -f "$O/$n.ref.wav" "$O/$n.mod.wav"   # large
    [ -z "$b" ] || { echo "$n: sound differs from byte $b"; return 1; }
    echo "$n: ok (${FRAMES[$n]} frames, identical pictures and sound)"
}
for n in "${RUNS[@]}"; do one "$n" || fail=1; done
[ $fail = 0 ] && echo "fixbugs: all runs match the FixBugs build" || { echo "fixbugs: DIFFERENCES" >&2; exit 1; }
