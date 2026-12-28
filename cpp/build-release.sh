#!/bin/bash
# Lager alle pakkene i ../ut: build-release.sh X.Y.Z
set -e
V=${1:?bruk: build-release.sh X.Y.Z}
cd "$(dirname "$0")"; ROT=$(cd .. && pwd); O=$ROT/ut; mkdir -p "$O"
grep -q "$V" README.md || { echo "README.md nevner ikke $V"; exit 1; }
./build-windows.sh; cp build-win/chiphappens.exe "$O/ChipHappens-$V-Windows.exe"
./build-linux.sh
if [ -x build-zig/chiphappens ]; then B=build-zig/chiphappens; else B=build/chiphappens; fi
W=$(mktemp -d); mkdir -p "$W/ChipHappens-$V" "$W/App/usr/bin"
cp $B "$W/ChipHappens-$V/chiphappens"; strip "$W/ChipHappens-$V/chiphappens"; cp README.md "$W/ChipHappens-$V/"
tar czf "$O/ChipHappens-$V-Linux.tar.gz" -C "$W" "ChipHappens-$V"
cp "$W/ChipHappens-$V/chiphappens" "$W/App/usr/bin/"; cp res/appimage/* "$W/App/"; chmod +x "$W/App/AppRun"
AT=${APPIMAGETOOL:-$ROT/ut/appimagetool}
[ -x "$AT" ] || { curl -fL -o "$AT" https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage; chmod +x "$AT"; }
APPIMAGE_EXTRACT_AND_RUN=1 ARCH=x86_64 "$AT" "$W/App" "$O/ChipHappens-$V-Linux.AppImage"
rm -rf "$W"
# kildekoden slik den er lagret i git, så private filer aldri kommer med
git -C "$ROT" diff --quiet HEAD || echo "NB: endringer som ikke er lagret i git, er ikke med i kildekodepakken"
git -C "$ROT" archive --format=zip -o "$O/ChipHappens-$V-kildekode.zip" HEAD
ls -la "$O"/*"$V"*
