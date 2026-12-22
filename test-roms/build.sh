#!/usr/bin/env bash
# Assemble every test ROM in tests/ into build/NAME.bin (and NAME.lst), with this
# repository's toolchain (AS and p2bin in $WORK/bin, built by toolchain/build.sh if
# missing). ASL=... P2BIN=... override them.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
WORK="${WORK:-$ROOT/work}"
if [ -z "${ASL:-}" ] || [ -z "${P2BIN:-}" ]; then
    [ -x "$WORK/bin/asl" ] && [ -x "$WORK/bin/p2bin" ] || "$ROOT/toolchain/build.sh" > /dev/null
fi
ASL="${ASL:-$WORK/bin/asl}" P2BIN="${P2BIN:-$WORK/bin/p2bin}"
cd "$HERE"
mkdir -p build
for src in tests/*.asm; do
    name=$(basename "$src" .asm)
    "$ASL" -q -xx -U -L -olist "build/$name.lst" -o "build/$name.p" "$src" > "build/$name.log" 2>&1 ||
        { cat "build/$name.log" >&2; echo "build failed: $src" >&2; exit 1; }
    "$P2BIN" "build/$name.p" "build/$name.bin" > /dev/null
    rm -f "build/$name.p"
    echo "build/$name.bin"
done
