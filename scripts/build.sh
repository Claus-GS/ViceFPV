#!/usr/bin/env bash
# Tests and builds ViceDrone.asi, and makes dist/ViceDrone-<version>.zip. Linux or WSL.
# Needs g++, a MinGW-w64 cross compiler and zip. The test of the finished plugin needs Wine too, and is left out without.
set -euo pipefail
cd "$(dirname "$0")/.."
v() { sed -n "s/^#define VD_VERSION_$1 //p" plugin/version.h; }
VERSION=$(v MAJOR).$(v MINOR).$(v PATCH)
grep -q "^## $VERSION" CHANGELOG.md || { echo "CHANGELOG.md has no '## $VERSION' section" >&2; exit 1; }
CXX=x86_64-w64-mingw32-g++
W=(-std=c++17 -O2 -Wall -Wextra -Werror -static -s)
rm -rf build && mkdir -p build/whole dist
echo "== ViceDrone $VERSION: flight and race rules"
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror plugin/test/pilot_test.cpp -o build/pilot_test
build/pilot_test
echo "== ViceDrone.asi"
x86_64-w64-mingw32-windres -I plugin plugin/ViceDrone.rc -O coff -o build/ViceDrone.res.o
$CXX "${W[@]}" -shared -o build/ViceDrone.asi plugin/ViceDrone.cpp build/ViceDrone.res.o -lhid -lsetupapi \
  -Wl,--no-insert-timestamp,--exclude-all-symbols
imports=$(x86_64-w64-mingw32-objdump -p build/ViceDrone.asi | sed -n 's/^\tDLL Name: //p' | tr 'A-Z' 'a-z' | sort | tr '\n' ' ')
[ "$imports" = "hid.dll kernel32.dll msvcrt.dll setupapi.dll user32.dll " ] || { echo "unexpected imports: $imports" >&2; exit 1; }
if command -v wine > /dev/null; then
  echo "== the finished plugin, beside stand-ins for ViceHook and the radio"
  T=plugin/test D=build/whole
  $CXX "${W[@]}" -shared -o $D/ViceHook.dll $T/fake_vicehook.cpp
  $CXX "${W[@]}" -shared -o $D/hid.dll $T/fake_hid.cpp $T/hid.def
  $CXX "${W[@]}" -shared -DFAKE_SETUPAPI -o $D/setupapi.dll $T/fake_hid.cpp $T/setupapi.def
  $CXX "${W[@]}" -o $D/whole_test.exe $T/whole_test.cpp
  cp build/ViceDrone.asi $D/
  for order in alone other-first other-last; do  # another mod's hook on the same call of the game's camera: none, before ours, after ours
    echo "-- $order"
    (cd $D && env -i PATH="$PATH" HOME="$HOME" WINEPREFIX="${WINEPREFIX:-$HOME/.wine}" WINEDEBUG=-all WINEDLLOVERRIDES="hid,setupapi=n;mscoree,mshtml=" timeout 200 wine whole_test.exe $order)
  done
fi
echo "== zip"
S=build/stage
mkdir -p $S/asi
cp build/ViceDrone.asi $S/asi/
cat > $S/vicemod.json <<JSON
{
  "id": "vicedrone",
  "name": "ViceDrone",
  "version": "$VERSION",
  "author": "Claus",
  "game_build": "1.0.2.1",
  "needs": { "vicehook": "0.24.0" }
}
JSON
find $S -exec touch -d "@${SOURCE_DATE_EPOCH:-1798400000}" {} +
rm -f "dist/ViceDrone-$VERSION.zip"
(cd $S && zip -X -q -r "../../dist/ViceDrone-$VERSION.zip" vicemod.json asi/ViceDrone.asi)
ls -l "dist/ViceDrone-$VERSION.zip" build/ViceDrone.asi
