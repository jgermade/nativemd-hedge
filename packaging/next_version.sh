#!/usr/bin/env bash
# The version after the highest vX.Y.Z tag of a list (a tag on each line of the input; none:
# after 0.0.0). Usage: git tag | packaging/next_version.sh major|minor|patch
set -euo pipefail
last=$(grep -E '^v[0-9]+\.[0-9]+\.[0-9]+$' | sort -V | tail -1 || true)
IFS=. read -r x y z <<< "${last#v}"
x=${x:-0} y=${y:-0} z=${z:-0}
case "${1:-}" in
    major) echo "$((x + 1)).0.0" ;;
    minor) echo "$x.$((y + 1)).0" ;;
    patch) echo "$x.$y.$((z + 1))" ;;
    *) echo "usage: next_version.sh major|minor|patch" >&2; exit 2 ;;
esac
