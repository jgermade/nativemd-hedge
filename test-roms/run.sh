#!/usr/bin/env bash
# Build the test ROMs and run them on nativemd (nmd-oracle of this repository's build) and
# on the reference emulators (nativemd/tools/refemu; cores fetched and built into
# $WORK/refemu on first use). Exit status 1 if any machine disagrees with the contract.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export WORK="${WORK:-$ROOT/work}"
B="$WORK/build"
[ -x "$B/nativemd/nmd-oracle" ] || { cmake -S "$ROOT/sonic1" -B "$B" -G Ninja > /dev/null && cmake --build "$B" > /dev/null; }
[ -x "$WORK/refemu/refemu" ] || "$ROOT/nativemd/tools/refemu/fetch_cores.sh"
ORACLE="$B/nativemd/nmd-oracle" "$ROOT/nativemd/tools/refemu/run.sh" "$ROOT/test-roms" "$@"
