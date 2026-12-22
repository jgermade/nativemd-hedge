#!/usr/bin/env bash
# Mutation check: apply a deliberate bug to a C source file, rebuild, run a routine's suite
# on each group of states (captured / random / edge), then restore the file. A mutation
# that every group passes is either equivalent to the original or a hole in the suite.
#
# Usage: mutate.sh ROUTINE FILE SED-EXPRESSION [SUITE-OPTIONS...]
#   e.g. mutate.sh CalcAngle sonic1/src/math.c 's/if (ay < ax) {/if (ay <= ax) {/' --regs d0,d1,d2,d3,d4
# Needs the states left by check.sh in $WORK/s1/states and $WORK/s1/fuzz (KEEP_STATES=1 check.sh).
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"
B="$WORK/build"
r="$1" file="$2" expr="$3"
shift 3
cd "$ROOT"
cp "$file" "$WORK/mutate.orig"
restore() { cp "$WORK/mutate.orig" "$file"; cmake --build "$B" > /dev/null 2>&1; }
trap restore EXIT

sed -i "$expr" "$file"
if cmp -s "$file" "$WORK/mutate.orig"; then echo "the expression changed nothing in $file" >&2; exit 2; fi
if ! cmake --build "$B" > "$WORK/mutate-build.log" 2>&1; then echo "mutant does not build" >&2; exit 2; fi

shopt -s nullglob
OPTS=("$@")
group() {  # label files...
    local label=$1
    shift
    [ $# -eq 0 ] && return
    "$B/s1-suite" "$WORK/s1/s1built.bin" --sym "$WORK/s1/s1.sym" --call "$r" "${OPTS[@]}" "$@" > "$WORK/mutate.log" 2>&1
    echo "  $label: $(tail -1 "$WORK/mutate.log" | sed 's/.*: //')"
}
echo "mutant of $r: $expr"
group captured "$WORK/s1/states/$r".*.nmds
group random   "$WORK/s1/fuzz/$r".*.nmds "$WORK/s1/fuzz/$r"-r*.nmds "$WORK/s1/fuzz/$r"-far*.nmds
group edge     "$WORK/s1/fuzz/$r"-edge*.nmds
# Other derived states (sweeps and edge sets with their own names: -file, -left, -id...).
other=()
for f in "$WORK/s1/fuzz/$r"-*.nmds; do
    case ${f##*/} in "$r"-r*|"$r"-far*|"$r"-edge*) ;; *) other+=("$f");; esac
done
group derived "${other[@]}"
