#!/usr/bin/env bash
# Input latency inside the engine, in frames: from GHZ 3's start state (check.sh's
# ghz3-start.nmds), Sonic standing, jump (C) pressed at frame F; the same run without the
# press; the first frame whose picture differs is the response. Several F (different
# phases of the game's frame). Runs native (the engine alone).
#
# Frames counted from the frame that reads the press: 1 = the picture presented at the end
# of that same frame. In the desktop host the pad is sampled right after a frame is
# presented, the next frame is computed and drawn at once (~1 ms) and only then the host
# waits for its time slot: a press waits on average half a frame to be sampled, and the
# response is on screen (N - 1) frames after that, plus VSync and the display's own delay.
#
# Both frame orders: the contract's (verification) and early display (s1-play's default:
# VBlank before the active display, nativemd.h); then early display with the input-early
# mod (the pad read again as the frame's code starts).
#
# Usage: sonic1/scripts/input_latency.sh [BUTTON_HEX (default 20: C)]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"
B="${BUILD:-$WORK/build}"
ROM="$WORK/s1/s1built.bin"; SYM="$WORK/s1/s1.sym"
START="$WORK/s1/ghz3-start.nmds"
[ -f "$START" ] || { echo "no $START: run scripts/check.sh first" >&2; exit 1; }
cmake --build "$B" --target s1-hybrid > /dev/null
BTN="${1:-20}"
T="$WORK/s1/latency"; mkdir -p "$T"
first=400                                           # Sonic standing in GHZ 3 by then
last=$((first + 30))
MODE=()
run() {  # NAME INPUT FRAMES
    "$B/s1-hybrid" "$ROM" --frames "$3" --input "$2" --sym "$SYM" --idle 29A4:29AA --native \
        --state "$START" --pc MainGameLoop --frame-hashes "$T/$1.hashes" "${MODE[@]}" > /dev/null
}
measure() {  # LABEL
    python3 -c "print('\n'.join(['0'] * $last))" > "$T/none.txt"
    run none "$T/none.txt" "$last"
    sum=0; n=0; min=999; max=0
    for f in $(seq "$first" 3 $((first + 21))); do
        python3 -c "print('\n'.join(['0'] * $f + ['$BTN'] * ($last - $f)))" > "$T/press.txt"
        run press "$T/press.txt" "$last"
        d=$(paste -d' ' "$T/none.hashes" "$T/press.hashes" | awk '$2 != $4 { print $1; exit }')
        [ -n "$d" ] || { echo "F=$f: no response within $last frames" >&2; exit 1; }
        k=$((d - f))
        echo "pressed at frame $f: picture changes in frame $d: $k frame(s)"
        sum=$((sum + k)); n=$((n + 1)); [ $k -lt $min ] && min=$k; [ $k -gt $max ] && max=$k
    done
    python3 -c "print('$1: %d-%d frames (mean %.2f); at 59.92 Hz: %.1f-%.1f ms from the sample to the picture shown' % ($min, $max, $sum / $n, ($min - 1) * 1000 / 59.92, ($max - 1) * 1000 / 59.92))"
}
measure "contract order"
MODE=(--early-display)
measure "early display"
MODE=(--early-display --mod input-early)
measure "early display + input-early mod"
