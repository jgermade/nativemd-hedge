#!/usr/bin/env bash
# Sonic 2 as a macOS app (arm64, macOS 12 or later): "Sonic 2.app" and its zip in work/app. The ROM is not
# in it: the app asks the player for theirs (app/main.m). SDL2 is built from its source and linked
# in, so that nothing has to be installed; signed ad hoc only (no developer certificate).
#
# Usage: sonic2/scripts/app_macos.sh VERSION   (e.g. 0.1.0)
# WORK, NATIVEMD_DIR as in the other scripts.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/work}"; VERSION="${1:?usage: app_macos.sh VERSION}"
ENGINE="$(cd "${NATIVEMD_DIR:-$ROOT/nativemd}" && pwd)"
[ "$(uname -sm)" = "Darwin arm64" ] || { echo "a Mac with Apple silicon is needed" >&2; exit 2; }
mkdir -p "$WORK/app"; O="$(cd "$WORK/app" && pwd)"
SDL_TAG=release-2.32.10 SDL_COMMIT=5d249570393f7a37e037abf22cd6012a4cc56a71
# the paths of the machine it is made on stay out of the program
MAP="-ffile-prefix-map=$O=. -ffile-prefix-map=$ENGINE=nativemd -ffile-prefix-map=$ROOT=."
MIN=(-DCMAKE_C_FLAGS="$MAP" -DCMAKE_CXX_FLAGS="$MAP" -DCMAKE_OBJC_FLAGS="$MAP" -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0 -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_BUILD_TYPE=Release)
if [ ! -f "$O/sdl/$SDL_COMMIT" ]; then
    rm -rf "${O:?}/SDL" "${O:?}/sdl-build" "${O:?}/sdl"
    git clone -q --depth 1 --branch "$SDL_TAG" https://github.com/libsdl-org/SDL "$O/SDL" 2> "$O/sdl.log"
    [ "$(git -C "$O/SDL" rev-parse HEAD)" = "$SDL_COMMIT" ] || { echo "$SDL_TAG is not $SDL_COMMIT" >&2; exit 1; }
    { cmake -S "$O/SDL" -B "$O/sdl-build" -G Ninja "${MIN[@]}" -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF \
          -DCMAKE_INSTALL_PREFIX="$O/sdl" && cmake --build "$O/sdl-build" --target install; } >> "$O/sdl.log" 2>&1 ||
        { tail -20 "$O/sdl.log" >&2; exit 1; }
    touch "$O/sdl/$SDL_COMMIT"
fi
{ cmake -S "$ROOT/sonic2" -B "$O/build" -G Ninja "${MIN[@]}" -DNATIVEMD_DIR="$ENGINE" \
      -DSDL2_DIR="$O/sdl/lib/cmake/SDL2" && cmake --build "$O/build" --target s2-app; } > "$O/build.log" 2>&1 ||
    { tail -30 "$O/build.log" >&2; exit 1; }
if otool -L "$O/build/s2-app" | tail -n +2 | grep -vE '^\s(/usr/lib|/System)/'; then
    echo "s2-app needs a library a player may not have" >&2; exit 1
fi

A="$O/Sonic 2.app"; rm -rf "${A:?}"; mkdir -p "$A/Contents/MacOS" "$A/Contents/Resources/Licenses"
cp "$O/build/s2-app" "$A/Contents/MacOS/s2-app"
strip -x "$A/Contents/MacOS/s2-app"
if strings "$A/Contents/MacOS/s2-app" | grep -F "$HOME"; then echo "a path of this machine in the program" >&2; exit 1; fi
L="$A/Contents/Resources/Licenses"
cp "$ENGINE/LICENSE" "$L/nativemd.txt"
cp "$ENGINE/third_party/inter/LICENSE.txt" "$L/Inter.txt"
cp "$ENGINE/third_party/ymfm/LICENSE" "$L/ymfm.txt"
cp "$ENGINE/third_party/musashi/readme.txt" "$L/Musashi.txt"
tail -45 "$ENGINE/third_party/stb/stb_truetype.h" > "$L/stb.txt"
cp "$O/SDL/LICENSE.txt" "$L/SDL2.txt"
cat > "$A/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>CFBundleName</key><string>Sonic 2</string>
  <key>CFBundleIdentifier</key><string>nativemd.sonic2</string>
  <key>CFBundleExecutable</key><string>s2-app</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>$VERSION</string>
  <key>CFBundleVersion</key><string>$VERSION</string>
  <key>LSMinimumSystemVersion</key><string>12.0</string>
  <key>LSApplicationCategoryType</key><string>public.app-category.games</string>
  <key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
plutil -lint -s "$A/Contents/Info.plist"
codesign --force --sign - "$A"
codesign --verify --strict "$A"
Z="$O/Sonic2-nativemd-$VERSION-macos-arm64.zip"; rm -f "$Z"
ditto -c -k --keepParent "$A" "$Z"
# Never the ROM, nor a file as large as one that is not the program
if unzip -l "$Z" | grep -iE '\.(bin|md|gen|smd)$'; then echo "a ROM in the zip" >&2; exit 1; fi
echo "$Z: $(du -h "$Z" | cut -f1)"; shasum -a 256 "$Z"
