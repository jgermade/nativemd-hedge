#!/usr/bin/env bash
# Pictures of the Sonic 1 C running on nativemd: the hybrid runner with every routine that
# has C, drawn by nativemd's renderer. Output: $WORK/s1/shots/*.png (OUT to change it).
# Needs scripts/build_rom.sh first. ORIGINAL=1 also writes the same pictures from the run
# without C (orig-*.png) and checks that they are identical.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"
OUT="${OUT:-$WORK/s1/shots}"
ROM="$WORK/s1/s1built.bin"
SYM="$WORK/s1/s1.sym"
B="$WORK/build"
[ -f "$ROM" ] || "$ROOT/sonic1/scripts/build_rom.sh"
cmake -S "$ROOT/sonic1" -B "$B" -G Ninja > /dev/null
cmake --build "$B" > "$WORK/build.log" || { tail -30 "$WORK/build.log"; exit 1; }
mkdir -p "$OUT"
mk() { python3 "$ROOT/sonic1/scripts/make_input.py" "$@"; }
mk ghz-run 9000 > "$WORK/s1/ghz-run9k.txt"
# name  frames  input  shots (frame:name ...)
RUNS=("title 900 - 120:sega 420:title"
      "ghz 9000 $WORK/s1/ghz-run9k.txt 900:ghz-titlecard 1500:ghz 4000:ghz-2 9000:ghz-3")
for z in mz:3 syz:6 lz:9 slz:12 sbza:15 sbzb:16; do
    mk "levsel:${z##*:}:engine" 3000 > "$WORK/s1/levsel-${z%%:*}-engine.txt"
    RUNS+=("${z%%:*} 3000 $WORK/s1/levsel-${z%%:*}-engine.txt 2200:${z%%:*} 3000:${z%%:*}-2")
done
shoot() {  # TOOL PREFIX name frames input shots...
    local tool=$1 prefix=$2 frames=$4 inp=() shots=(); shift 4
    [ "$1" != - ] && inp=(--input "$1"); shift
    for s in "$@"; do shots+=(--screenshot "${s%%:*}:$OUT/$prefix${s#*:}.png"); done
    "$tool" "$ROM" --frames "$frames" "${inp[@]}" --sym "$SYM" --idle 29A4:29AA "${shots[@]}" > /dev/null
}
for r in "${RUNS[@]}"; do
    shoot "$B/s1-hybrid" "" $r &
    [ "${ORIGINAL:-0}" = 1 ] && shoot "$B/nativemd/nmd-hybrid" orig- $r &
done
wait
if [ "${ORIGINAL:-0}" = 1 ]; then
    for f in "$OUT"/orig-*.png; do
        cmp -s "$f" "$OUT/${f##*/orig-}" || { echo "different from the original: ${f##*/orig-}" >&2; exit 1; }
    done
    echo "pictures with C identical to those without C"
fi
ls "$OUT"/*.png | grep -v /orig- 
