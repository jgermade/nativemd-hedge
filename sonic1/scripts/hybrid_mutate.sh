#!/usr/bin/env bash
# Mutation check for C that routine suites cannot run (a wait point, a loop that does not
# return: Level_MainLoop, the waits in WaitForVBlank / PauseGame): replace one exact piece
# of a C file, rebuild, run the hybrid with C on the title demos, the GHZ game and the pause
# run, and compare each with the hybrid without C (references made on first use in
# $WORK/s1/hm). The file is restored (with a new mtime, so ninja rebuilds it) afterwards.
#
# Usage: hybrid_mutate.sh FILE OLD-TEXT NEW-TEXT
#   e.g. hybrid_mutate.sh sonic1/src/mainloop.c 'wr16_flags(S1_v_generictimer, 60);' 'wr16_flags(S1_v_generictimer, 59);'
# Prints, per run, "same" (the mutant survived there) or "CAUGHT". Delete $WORK/s1/hm after
# an engine, ROM or pad-script change: the references are kept between calls.
set -u
[ $# -eq 3 ] || { echo "usage: $0 FILE OLD-TEXT NEW-TEXT" >&2; exit 2; }
file=$1 old=$2 new=$3
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"
cd "$ROOT"
W="$WORK/s1"; T="$WORK/build/nativemd"; H="$W/hm"; mkdir -p "$H"
python3 "$ROOT/sonic1/scripts/make_input.py" ghz-pause 6000 > "$W/ghz-pause.txt"
python3 "$ROOT/sonic1/scripts/make_input.py" ghz-run 9000 > "$W/ghz-run9k.txt"
python3 "$ROOT/sonic1/scripts/make_input.py" title-tour 3000 > "$W/title-tour.txt"
python3 "$ROOT/sonic1/scripts/make_input.py" title-late 2500 > "$W/title-late.txt"
RUNS=("t 10000 -" "g 9000 $W/ghz-run9k.txt" "p 6000 $W/ghz-pause.txt" "tour 3000 $W/title-tour.txt"
      "late 2500 $W/title-late.txt")
run() {  # TOOL NAME FRAMES INPUT
    local inp=(); [ "$4" != - ] && inp=(--input "$4")
    timeout 600 "$1" "$W/s1built.bin" --frames "$3" "${inp[@]}" --sym "$W/s1.sym" --idle 29A4:29AA \
        --trace "$H/$2.trace" --state-out "$H/$2.nmds" > /dev/null 2>&1
}
for r in "${RUNS[@]}"; do
    set -- $r
    [ -f "$H/noc-$1.trace" ] || run "$T/nmd-hybrid" "noc-$1" "$2" "$3"
done
cp "$file" "$H/mutate.orig"
restore() { cp "$H/mutate.orig" "$file"; touch "$file"; cmake --build "$WORK/build" > /dev/null 2>&1; }
trap restore EXIT
python3 -c "import sys; p,o,n=sys.argv[1:4]; s=open(p).read(); assert s.count(o)==1; open(p,'w').write(s.replace(o,n))" \
    "$file" "$old" "$new" || { echo "the text is not in $file exactly once" >&2; exit 2; }
cmake --build "$WORK/build" > "$H/build.log" 2>&1 || { echo "mutant does not build" >&2; exit 2; }
res=""
for r in "${RUNS[@]}"; do
    set -- $r
    run "$WORK/build/s1-hybrid" "c-$1" "$2" "$3"
    if "$T/nmd-tracediff" "$H/noc-$1.trace" "$H/c-$1.trace" > /dev/null 2>&1 &&
       "$T/nmd-statediff" --ignore-ram FFFCC0-FFFDFF "$H/noc-$1.nmds" "$H/c-$1.nmds" > /dev/null 2>&1; then
        res="$res $1:same"
    else
        res="$res $1:CAUGHT"
    fi
    rm -f "$H/c-$1.trace"
done
echo "mutant: $new ->$res"
