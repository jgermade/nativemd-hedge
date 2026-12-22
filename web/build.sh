#!/usr/bin/env bash
# The page that plays both games in a browser: $WORK/web/site, static files (any web server; an
# index.html opened from the disk does not work). No ROM is in it: the page asks for the player's.
#
# Usage: web/build.sh VERSION   (e.g. 0.1.0)
# Needs Emscripten (emcmake) in the PATH. WORK, NATIVEMD_DIR as in the other scripts.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$ROOT/work}"; VERSION="${1:?usage: web/build.sh VERSION}"
ENGINE="$(cd "${NATIVEMD_DIR:-$ROOT/nativemd}" && pwd)"
[[ "$VERSION" =~ ^[0-9A-Za-z.+-]+$ ]] || { echo "not a version: $VERSION" >&2; exit 2; }
command -v emcmake > /dev/null || { echo "Emscripten is needed (https://emscripten.org)" >&2; exit 2; }
mkdir -p "$WORK/web"; O="$(cd "$WORK/web" && pwd)"
S="$O/site"; rm -rf "${S:?}"; mkdir -p "$S/licenses"
for g in sonic1:s1-play sonic2:s2-play; do
    n=${g%%:*}
    { emcmake cmake -S "$ROOT/$n" -B "$O/$n" -G Ninja -DCMAKE_BUILD_TYPE=Release -DNATIVEMD_DIR="$ENGINE" &&
      cmake --build "$O/$n" --target "${g#*:}"; } > "$O/$n.log" 2>&1 || { tail -30 "$O/$n.log" >&2; exit 1; }
    cp "$O/$n/$n.js" "$O/$n/$n.wasm" "$S/"
done
sed "s/@VERSION@/$VERSION/g" "$ROOT/web/index.html" > "$S/index.html"
cp "$ROOT/web/player.js" "$ROOT/web/style.css" "$S/"
"$ROOT/packaging/licenses.sh" "$S/licenses"
echo "$S: $(du -sh "$S" | cut -f1)"
