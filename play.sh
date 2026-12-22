#!/usr/bin/env bash
# Play a game: ./play.sh sonic1|sonic2 [options of the player, e.g. --windowed --mod springs=off]
# The first time it builds the assembler, the ROM (from the disassembly) and the player, in work/.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
W="${WORK:-$ROOT/work}"
E="${NATIVEMD_DIR:-$ROOT/nativemd}"
case "${1:-}" in sonic1) n=1;; sonic2) n=2;; *) echo "usage: ./play.sh sonic1|sonic2 [options]" >&2; exit 2;; esac
G="$1"; shift
[ -f "$E/CMakeLists.txt" ] || { echo "the engine is missing: git submodule update --init" >&2; exit 2; }
[ -f "$W/s$n/s${n}built.bin" ] || NATIVEMD_DIR="$E" WORK="$W" "$ROOT/$G/scripts/build_rom.sh"
cmake -S "$ROOT/$G" -B "$W/play-$G" -G Ninja -DCMAKE_BUILD_TYPE=Release -DNATIVEMD_DIR="$E" > /dev/null
cmake --build "$W/play-$G" --target "s$n-play" ||
    { echo "the player was not built (is SDL2 installed?)" >&2; exit 2; }
exec "$W/play-$G/s$n-play" "$W/s$n/s${n}built.bin" "$@"
