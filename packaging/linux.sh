#!/usr/bin/env bash
# The players of both games for Linux, this machine's architecture: a .tar.gz in $WORK/dist.
# The ROMs are not in it: the player gives their own. It uses the system's SDL2.
#
# Usage: packaging/linux.sh VERSION   (e.g. 0.1.0)
# WORK, NATIVEMD_DIR as in the other scripts.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$ROOT/work}"; VERSION="${1:?usage: linux.sh VERSION}"
ENGINE="$(cd "${NATIVEMD_DIR:-$ROOT/nativemd}" && pwd)"
[ "$(uname -s)" = Linux ] || { echo "for Linux, on Linux" >&2; exit 2; }
mkdir -p "$WORK/dist"; O="$(cd "$WORK/dist" && pwd)"
NAME="nativemd-hedge-$VERSION-linux-$(uname -m)"; D="$O/$NAME"
rm -rf "${D:?}" "$D.tar.gz"; mkdir -p "$D"
# the paths of the machine it is made on stay out of the programs
MAP="-ffile-prefix-map=$ENGINE=nativemd -ffile-prefix-map=$ROOT=. -ffile-prefix-map=$O=."
for g in sonic1:s1-play sonic2:s2-play; do
    n=${g%%:*} p=${g#*:}
    { cmake -S "$ROOT/$n" -B "$O/build-$n" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="$MAP" \
          -DCMAKE_CXX_FLAGS="$MAP" -DNATIVEMD_DIR="$ENGINE" &&
      cmake --build "$O/build-$n" --target "$p"; } > "$O/$n.log" 2>&1 ||
        { tail -30 "$O/$n.log" >&2; echo "$p was not built (is SDL2 installed?)" >&2; exit 1; }
    cp "$O/build-$n/$p" "$D/$p"
    strip "$D/$p"
done
NATIVEMD_DIR="$ENGINE" "$ROOT/packaging/licenses.sh" "$D/licenses"
cat > "$D/README.txt" <<TXT
nativemd-hedge $VERSION: Sonic the Hedgehog and Sonic the Hedgehog 2 as C, for Linux.

No ROM is included: use your own dumps, revision 01, unmodified.
  s1-play  SHA-256 1b7f6635bd713f37f3c2f44f302b872c2e3c5f56e63637918dad4637146900fd
  s2-play  SHA-256 193bc4064ce0daf27ea9e908ed246d87ec576cc294833badebb590b6ad8e8f6b

SDL2 is needed (Debian, Ubuntu: libsdl2-2.0-0; Fedora: SDL2 or sdl2-compat; Arch: sdl2 or sdl2-compat).

  ./s1-play sonic1.bin
  ./s2-play sonic2.bin            (--windowed: not fullscreen)

Esc opens the menu. The options and the savestates are kept next to the ROM.
Keys and options: https://github.com/jgermade/nativemd-hedge

The original games belong to SEGA; this is a non-commercial decompilation, not made, approved
or supported by SEGA. See licenses/.
TXT
tar -C "$O" --owner=0 --group=0 -czf "$D.tar.gz" "$NAME"
echo "$D.tar.gz: $(du -h "$D.tar.gz" | cut -f1)"
