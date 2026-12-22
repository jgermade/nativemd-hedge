#!/usr/bin/env bash
# The games as WebAssembly against the native build: the attract mode (the logo, the title and a
# demo; Sonic 2's is its two-player game, with waits inside a frame) on the engine alone, by
# bus access, final state and sound. The WebAssembly runs in node.
# Needs Emscripten in the PATH. WORK, NATIVEMD_DIR as in the other scripts.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$ROOT/work}"
ENGINE="$(cd "${NATIVEMD_DIR:-$ROOT/nativemd}" && pwd)"
command -v emcmake > /dev/null || { echo "Emscripten is needed (https://emscripten.org)" >&2; exit 2; }
mkdir -p "$WORK/web"; O="$(cd "$WORK/web" && pwd)"
export NATIVEMD_DIR="$ENGINE"
check() {  # GAME N FRAMES OPTIONS...
    local g=$1 n=$2 frames=$3 d="$O/check-$1" ok=1; shift 3
    [ -f "$WORK/s$n/s$n.sym" ] || WORK="$WORK" "$ROOT/$g/scripts/build_rom.sh"
    rm -rf "${d:?}/runs"; mkdir -p "$d/runs"
    { cmake -S "$ROOT/$g" -B "$d/native" -G Ninja -DCMAKE_BUILD_TYPE=Release -DNATIVEMD_DIR="$ENGINE" &&
      cmake --build "$d/native" --target "s$n-hybrid" nmd-tracediff nmd-statediff &&
      emcmake cmake -S "$ROOT/$g" -B "$d/wasm" -G Ninja -DCMAKE_BUILD_TYPE=Release -DNATIVEMD_DIR="$ENGINE" \
          -DCMAKE_EXE_LINKER_FLAGS="-sNODERAWFS -sEXIT_RUNTIME" &&
      cmake --build "$d/wasm" --target "s$n-hybrid"; } > "$d/build.log" 2>&1 || { tail -30 "$d/build.log" >&2; exit 1; }
    local run r="$d/runs"
    for run in "native $d/native/s$n-hybrid" "wasm node $d/wasm/s$n-hybrid.js"; do
        # shellcheck disable=SC2086
        ${run#* } "$WORK/s$n/s${n}built.bin" --sym "$WORK/s$n/s$n.sym" --native --frames "$frames" "$@" \
            --trace-z80-chips --trace "$r/${run%% *}.trace" --state-out "$r/${run%% *}.nmds" --wav "$r/${run%% *}.wav" \
            > "$r/${run%% *}.log" 2>&1 || { echo "$g: the ${run%% *} run FAILED" >&2; tail -5 "$r/${run%% *}.log" >&2; exit 1; }
    done
    "$d/native/nativemd/nmd-tracediff" "$r/native.trace" "$r/wasm.trace" || ok=0
    "$d/native/nativemd/nmd-statediff" "$r/native.nmds" "$r/wasm.nmds" || ok=0
    cmp "$r/native.wav" "$r/wasm.wav" || ok=0
    rm -f "$r"/*.trace "$r"/*.wav
    [ $ok = 1 ] || { echo "$g: WebAssembly FAILED" >&2; exit 1; }
    echo "$g: WebAssembly as native, $frames frames"
}
check sonic1 1 2500 --idle 29A4:29AA
check sonic2 2 3000 --idle 3388:338E --line-wait 16A7A:16A80
echo "web: all checks pass"
