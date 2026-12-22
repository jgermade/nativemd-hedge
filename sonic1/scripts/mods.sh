#!/usr/bin/env bash
# Mods on (nativemd docs/mods.md, "Checks"): native runs through the places a mod touches,
# with the mod on. Each run must finish (no fatal error, no unmapped access) and be
# deterministic (a second run gives the same pictures: --frame-hashes); screenshots at
# fixed frames go to work/s1/mods/ for a person to look at. check.sh (mods off) is what
# proves the verified path untouched; this proves the mods' path sound.
#
# Usage: sonic1/scripts/mods.sh [WIDTH (default 400)]
# Needs check.sh's inputs and start states in work/s1 (run check.sh once).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"
B="${BUILD:-$WORK/build}"
ROM="$WORK/s1/s1built.bin"; SYM="$WORK/s1/s1.sym"
W="${1:-400}"
O="$WORK/s1/mods"; mkdir -p "$O"
cmake --build "$B" --target s1-hybrid > /dev/null
python3 "$ROOT/sonic1/scripts/make_input.py" explore 3000 > "$O/explore.txt"
fail=0
run() {  # NAME FRAMES [OPTIONS...]
    local name=$1 frames=$2; shift 2
    local shots=()
    for f in $((frames / 4)) $((frames / 2)) $((frames * 3 / 4)); do shots+=(--screenshot "$f:$O/$name-$f.png"); done
    for k in 1 2; do
        if ! "$B/s1-hybrid" "$ROM" --frames "$frames" --sym "$SYM" --idle 29A4:29AA --native --region jp \
                --width "$W" --frame-hashes "$O/$name.$k.hashes" "${shots[@]}" "$@" > "$O/$name.log" 2>&1; then
            echo "$name: FAILED"; tail -2 "$O/$name.log"; fail=1; return
        fi
    done
    if cmp -s "$O/$name.1.hashes" "$O/$name.2.hashes"; then echo "$name: ok ($frames frames, deterministic)"
    else echo "$name: NOT deterministic"; fail=1; fi
}
run title 3000                                             # title, demos
run ghz 3000 --state "$WORK/s1/ghz3-start.nmds" --pc MainGameLoop --input "$O/explore.txt"
for z in lz lz2 lz3 mz mz2 mz3 syz syz2 syz3 slz slz2 slz3 sbza sbzb sbzc sbzb5 fzl ss; do
    inp="$WORK/s1/levsel-$z-engine.txt"
    [ -f "$inp" ] && run "$z" 3000 --input "$inp"
done
run mz-hudview 3000 --input "$WORK/s1/levsel-mz-engine.txt" --mod wide-hud=view   # the HUD option
[ $fail = 0 ] && echo "mods ($W px): all runs pass" || { echo "mods: FAILURES" >&2; exit 1; }
