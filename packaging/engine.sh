#!/usr/bin/env bash
# The engine for launchers (engine/): $WORK/web/hedge and $WORK/dist/hedge.tar.gz, with the games that
# web/build.sh VERSION has left in $WORK/web/site. The launchers ask for it by this name, whatever the version.
# Usage: packaging/engine.sh VERSION
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$ROOT/work}"; VERSION="${1:?usage: packaging/engine.sh VERSION}"
[[ "$VERSION" =~ ^[0-9A-Za-z.+-]+$ ]] || { echo "not a version: $VERSION" >&2; exit 2; }
S="$WORK/web/site"; O="$WORK/web/hedge"
[ -f "$S/sonic2.wasm" ] || { echo "web/build.sh first" >&2; exit 2; }
rm -rf "${O:?}"; mkdir -p "$O" "$WORK/dist"
cp -R "$ROOT/engine/." "$O/"
cp "$S"/sonic[12].js "$S"/sonic[12].wasm "$O/"
cp -R "$S/licenses" "$O/"
sed "s/0\.0\.0-dev/$VERSION/" "$ROOT/engine/hedge.sdk.js" > "$O/hedge.sdk.js"
grep -qF "version = '$VERSION'" "$O/hedge.sdk.js"
tar -czf "$WORK/dist/hedge.tar.gz" -C "$WORK/web" hedge
echo "$WORK/dist/hedge.tar.gz: $(du -h "$WORK/dist/hedge.tar.gz" | cut -f1)"
