#!/usr/bin/env bash
# Rebuild Sonic 2 (REV01) from sonicretro/s2disasm with this repository's toolchain and check
# it is bit-perfect. Output: $WORK/s2/s2built.bin and $WORK/s2/s2.sym.
# NATIVEMD_DIR: the nativemd tree to take tools from (default: the submodule).
# S2_DUMP: the user's own dump, compared byte for byte if given.
set -euo pipefail
trap 'echo "build_rom.sh: failed at line $LINENO (logs in $WORK/s2)" >&2' ERR
command -v lua > /dev/null || { echo "build_rom.sh: lua not found (the disassembly's build runs on it: brew install lua, apt install lua5.4)" >&2; exit 1; }
# md5sum (Linux) or md5 -q (macOS)
md5() { if command -v md5sum > /dev/null; then md5sum "$1" | cut -d' ' -f1; else command md5 -q "$1"; fi; }
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"
NATIVEMD_DIR="${NATIVEMD_DIR:-$ROOT/nativemd}"
S2DISASM_COMMIT=fe84155bfa0763c03056b28852c7bb7750e9ae6f
REV01_MD5=9feeb724052c39982d432a7851c98d3e

# The toolchain, (re)built when missing or made for another AS commit (toolchain/build.sh).
asl_commit=$(sed -n 's/^ASL_COMMIT=//p' "$ROOT/toolchain/build.sh")
[ -x "$WORK/bin/asl" ] && [ -x "$WORK/bin/p2bin" ] && [ "$(cat "$WORK/bin/asl.commit" 2>/dev/null)" = "$asl_commit" ] ||
    "$ROOT/toolchain/build.sh"
D="$WORK/s2/s2disasm"
if [ ! -d "$D/.git" ]; then
    mkdir -p "$WORK/s2"
    git init -q "$D"
    git -C "$D" fetch -q --depth 1 https://github.com/sonicretro/s2disasm "$S2DISASM_COMMIT"
    git -C "$D" checkout -q FETCH_HEAD
fi
# saxman from the disassembly's own sources; then our tools in place of its binaries.
{ cmake -S "$D/build_tools/source_code" -B "$WORK/s2/saxman-build" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 && cmake --build "$WORK/s2/saxman-build"; } > "$WORK/s2/saxman.log" 2>&1 ||
    { tail -20 "$WORK/s2/saxman.log"; echo "build_rom.sh: saxman did not build ($WORK/s2/saxman.log)" >&2; exit 1; }
# In every platform's folder: the build picks the one of this machine (Linux-x86_64, Mac-arm,
# Mac-x86_64...), and ours are built for it.
for B in "$D"/build_tools/*-*/; do case "$B" in */Windows-*) continue;; esac; cp "$WORK/bin/asl" "$WORK/bin/p2bin" "$WORK/s2/saxman-build/saxman" "$B"; done
rm -f "$D/s2built.bin"
(cd "$D" && lua build_tools/chkbitperfect.lua) > "$WORK/s2/build.log" 2>&1 || { tail -20 "$WORK/s2/build.log"; exit 1; }
git -C "$D" checkout -q -- build_tools   # the tree as fetched
sum=$(md5 "$D/s2built.bin")
[ "$sum" = "$REV01_MD5" ] || { echo "not bit-perfect: $sum" >&2; exit 1; }
cp "$D/s2built.bin" "$WORK/s2/s2built.bin"
python3 -I "$NATIVEMD_DIR/tools/as_lst2sym.py" "$D/s2.lst" "$WORK/s2/s2.sym"
if [ -n "${S2_DUMP:-}" ]; then
    cmp "$S2_DUMP" "$WORK/s2/s2built.bin" && echo "identical to $S2_DUMP"
fi
echo "bit-perfect REV01: $WORK/s2/s2built.bin"
