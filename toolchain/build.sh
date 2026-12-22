#!/usr/bin/env bash
# Build the assembler toolchain for the Sonic disassemblies (see toolchain/README.md): AS
# (flamewing's fork) and Clownacy's p2bin, fetched from GitHub at pinned commits.
# Output: $WORK/bin/{asl,p2bin}. WORK defaults to ./work.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$ROOT/work}"
T="$WORK/toolchain"
rm -rf "$T" && mkdir -p "$T" "$WORK/bin"

# fetch OWNER/REPO COMMIT DIR: by commit id (content-addressed: the pinned source or a failure)
fetch() {
    rm -rf "$3"
    git init -q "$3"
    git -C "$3" fetch -q --depth 1 "https://github.com/$1" "$2"
    git -C "$3" checkout -q FETCH_HEAD
    [ "$(git -C "$3" rev-parse HEAD)" = "$2" ] || { echo "$1: not $2" >&2; exit 1; }
}

# AS: flamewing/asl-releases at the snapshot-v1.4.2.20261010 tag, fetched by its commit id
# (content-addressed: the fetch is the pinned source or fails). The asl in s1disasm and
# s2disasm since 2026-10-11 is that snapshot's binary; built here from source, both games
# rebuild bit-perfect.
ASL_COMMIT=4d342b193bd116785dce6fdd730860c563bc57bb
A2="$T/asl-releases"
fetch flamewing/asl-releases "$ASL_COMMIT" "$A2"
cmake -S "$A2" -B "$T/asl-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DASL_CPU_BACKENDS="M68K;Z80" > "$T/asl-configure.log"
cmake --build "$T/asl-build" --parallel > "$T/asl-build.log"
cp "$T/asl-build/asl" "$WORK/bin/asl"
echo "$ASL_COMMIT" > "$WORK/bin/asl.commit"     # build_rom.sh rebuilds the toolchain when it differs

# p2bin, with its submodules at the commits it pins
P="$T/p2bin"
fetch Clownacy/p2bin 396d050fb0d127fe9fcac9801598543b4a5d8930 "$P"
fetch Clownacy/accurate-kosinski 45abe26a5882ef27a18f3f0052b6ef063bbbc3a8 "$P/accurate-kosinski"
fetch Clownacy/clownlzss 283db3c2fbfca63330fc9634b2f64df7c9476c43 "$P/clownlzss"
fetch Clownacy/clowncommon 8e5b225477f743df98c1a630a2a0482ef37f0f1d "$P/accurate-kosinski/lib/clowncommon/clowncommon"
fetch Clownacy/clowncommon 8edd476301737a61870fadf43a2dd634ce40cf09 "$P/clownlzss/clowncommon"
cmake -S "$P" -B "$P/build" -G Ninja -DCMAKE_BUILD_TYPE=Release > "$T/p2bin-configure.log"
cmake --build "$P/build" > "$T/p2bin-build.log"
cp "$P/build/p2bin" "$WORK/bin/p2bin"

echo "toolchain ready in $WORK/bin"
