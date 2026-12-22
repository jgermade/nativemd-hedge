#!/usr/bin/env bash
# The licences of what is inside a build, into a folder. Usage: packaging/licenses.sh DIR
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; L="${1:?usage: licenses.sh DIR}"
E="${NATIVEMD_DIR:-$ROOT/nativemd}"
mkdir -p "$L"
cp "$ROOT/LICENSE.md" "$L/LICENSE.md"
cp "$E/LICENSE" "$L/nativemd.txt"
cp "$E/third_party/inter/LICENSE.txt" "$L/Inter.txt"
cp "$E/third_party/ymfm/LICENSE" "$L/ymfm.txt"
cp "$E/third_party/musashi/readme.txt" "$L/Musashi.txt"
tail -45 "$E/third_party/stb/stb_truetype.h" > "$L/stb.txt"
