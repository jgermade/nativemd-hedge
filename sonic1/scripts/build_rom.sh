#!/usr/bin/env bash
# Rebuild Sonic 1 (REV01) from sonicretro/s1disasm with the toolchain of this repository
# and check it is bit-perfect. Output: $WORK/s1/s1built.bin and $WORK/s1/s1.sym.
# NATIVEMD_DIR: the nativemd tree to take tools from (default: the submodule).
set -euo pipefail
trap 'echo "build_rom.sh: failed at line $LINENO (logs in $WORK/s1)" >&2' ERR
command -v lua > /dev/null || { echo "build_rom.sh: lua not found (the disassembly's build runs on it: brew install lua, apt install lua5.4)" >&2; exit 1; }
# md5sum (Linux) or md5 -q (macOS)
md5() { if command -v md5sum > /dev/null; then md5sum "$1" | cut -d' ' -f1; else command md5 -q "$1"; fi; }
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"
NATIVEMD_DIR="${NATIVEMD_DIR:-$ROOT/nativemd}"
S1DISASM_COMMIT=abcb582841954a47faf73b2e4c483fddce9f8e55
REV01_MD5=09dadb5071eb35050067a32462e39c5f

# The toolchain, (re)built when missing or made for another AS commit (toolchain/build.sh).
asl_commit=$(sed -n 's/^ASL_COMMIT=//p' "$ROOT/toolchain/build.sh")
[ -x "$WORK/bin/asl" ] && [ -x "$WORK/bin/p2bin" ] && [ "$(cat "$WORK/bin/asl.commit" 2>/dev/null)" = "$asl_commit" ] ||
    "$ROOT/toolchain/build.sh"
D="$WORK/s1/s1disasm"
if [ ! -d "$D/.git" ]; then
    mkdir -p "$WORK/s1"
    git init -q "$D"
    git -C "$D" fetch -q --depth 1 https://github.com/sonicretro/s1disasm "$S1DISASM_COMMIT"
    git -C "$D" checkout -q FETCH_HEAD
fi
# Our tools in every platform's folder: the build picks the one of this machine (Linux-x86_64,
# Mac-arm, Mac-x86_64...), and ours are built for it.
for B in "$D"/build_tools/*-*/; do case "$B" in */Windows-*) continue;; esac; cp "$WORK/bin/asl" "$WORK/bin/p2bin" "$B"; done
(cd "$D" && lua build_tools/chkbitperfect.lua) > "$WORK/s1/build.log" 2>&1 || { tail -20 "$WORK/s1/build.log"; exit 1; }
sum=$(md5 "$D/s1built.bin")
[ "$sum" = "$REV01_MD5" ] || { echo "not bit-perfect: $sum" >&2; exit 1; }
cp "$D/s1built.bin" "$WORK/s1/s1built.bin"
python3 -I "$NATIVEMD_DIR/tools/as_lst2sym.py" "$D/sonic.lst" "$WORK/s1/s1.sym"
if [ -n "${S1_DUMP:-}" ]; then
    cmp "$S1_DUMP" "$WORK/s1/s1built.bin" && echo "identical to $S1_DUMP"
fi
echo "bit-perfect REV01: $WORK/s1/s1built.bin"
# The disassembly's FixBugs build (the reference of the fixbugs mod: scripts/fixbugs.sh):
# a copy of the tree with FixBugs = 1. Output: $WORK/s1/s1fix.bin and $WORK/s1/s1fix.sym.
F="$WORK/s1/s1disasm-fixbugs"
rm -rf "$F"
cp -r "$D" "$F"
sed -i.bak 's/^FixBugs = 0$/FixBugs = 1/' "$F/sonic.asm"
grep -q '^FixBugs = 1$' "$F/sonic.asm" || { echo "FixBugs switch not found" >&2; exit 1; }
rm -f "$F/s1built.bin" "$F/sonic.lst"
(cd "$F" && lua build.lua) > "$WORK/s1/build-fixbugs.log" 2>&1 && [ -f "$F/s1built.bin" ] ||
    { tail -20 "$WORK/s1/build-fixbugs.log"; exit 1; }
cp "$F/s1built.bin" "$WORK/s1/s1fix.bin"
python3 -I "$NATIVEMD_DIR/tools/as_lst2sym.py" "$F/sonic.lst" "$WORK/s1/s1fix.sym"
echo "FixBugs build: $WORK/s1/s1fix.bin"
