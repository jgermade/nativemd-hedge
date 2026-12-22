#!/usr/bin/env bash
# The sound test ROM (sound/sound.asm) on nativemd (nmd-oracle --wav) and on the reference
# emulators (refemu, REFEMU_WAV): WAV files in $WORK/refemu/sound/, then nativemd's against
# the references, segment by segment (nativemd/tools/refemu/sndcmp.py rom-check, numpy):
# levels relative to the FM sine, pitch, spectral shape, envelope. Exit status 1 if a check
# fails. See nativemd docs/harness.md, "Sound checks".
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export WORK="${WORK:-$ROOT/work}"
B="$WORK/build"
[ -x "$B/nativemd/nmd-oracle" ] || { cmake -S "$ROOT/sonic1" -B "$B" -G Ninja > /dev/null && cmake --build "$B" > /dev/null; }
[ -x "$WORK/refemu/refemu" ] || "$ROOT/nativemd/tools/refemu/fetch_cores.sh"
[ -x "$WORK/bin/asl" ] && [ -x "$WORK/bin/p2bin" ] || "$ROOT/toolchain/build.sh" > /dev/null
case "$(uname -s)" in Darwin) EXT=dylib ;; *) EXT=so ;; esac     # the reference cores
O="$WORK/refemu/sound"; mkdir -p "$O"
cd "$ROOT/test-roms"
"$WORK/bin/asl" -q -xx -U -L -olist "$O/sound.lst" -o "$O/sound.p" sound/sound.asm > "$O/build.log" 2>&1 ||
    { cat "$O/build.log" >&2; exit 1; }
"$WORK/bin/p2bin" "$O/sound.p" "$O/sound.bin" > /dev/null
"$B/nativemd/nmd-oracle" "$O/sound.bin" --frames 660 --wav "$O/nativemd.wav" 2> "$O/nativemd.log" ||
    { cat "$O/nativemd.log" >&2; exit 1; }
REFEMU_WAV="$O/gpgx.wav" "$WORK/refemu/refemu" "$WORK/refemu/gpgx/genesis_plus_gx_libretro.$EXT" \
    "$O/sound.bin" 660 /dev/null > "$O/gpgx.log" 2>&1 || { cat "$O/gpgx.log" >&2; exit 1; }
REFEMU_WAV="$O/blastem.wav" "$WORK/refemu/refemu" "$WORK/refemu/blastem/blastem_libretro.$EXT" \
    "$O/sound.bin" 660 /dev/null > "$O/blastem.log" 2>&1 || { cat "$O/blastem.log" >&2; exit 1; }
S="$ROOT/nativemd/tools/refemu/sndcmp.py"
# Segments (seconds; see sound/sound.asm), windows inside each: l level, p pitch (h by its harmonics), s spectral
# shape, e envelope.
python3 -I "$S" rom-check "$O/nativemd.wav" "$O/gpgx.wav" "$O/blastem.wav" --norm fm-sine \
    -s silence:0.2:0.6:l -s fm-sine:1.1:0.8:lps -s psg-tone:2.1:0.8:lps -s noise:3.1:0.8:ls \
    -s dac:4.1:0.8:l -s fm-timbre:5.1:0.8:lps -s fm-envelope:6.0:1.0:le -s psg-chord:7.1:0.8:ls \
    -s periodic-noise:8.1:0.8:lhs
