#!/bin/bash
# Lager alle pakkene i ../ut: build-release.sh X.Y.Z
set -e
V=${1:?bruk: build-release.sh X.Y.Z}
cd "$(dirname "$0")"; ROT=$(cd .. && pwd); O=$ROT/ut; mkdir -p "$O"
grep -q "$V" README.md || { echo "README.md nevner ikke $V"; exit 1; }
./build-windows.sh; cp build-win/nceditor.exe "$O/NC-Editor-$V-Windows.exe"
./build-linux.sh
if [ -x build-zig/nceditor ]; then B=build-zig/nceditor; else B=build/nceditor; fi
W=$(mktemp -d); mkdir -p "$W/NC-Editor-$V" "$W/App/usr/bin"
cp $B "$W/NC-Editor-$V/nceditor"; strip "$W/NC-Editor-$V/nceditor"; cp README.md "$W/NC-Editor-$V/"
tar czf "$O/NC-Editor-$V-Linux.tar.gz" -C "$W" "NC-Editor-$V"
cp "$W/NC-Editor-$V/nceditor" "$W/App/usr/bin/"; cp res/appimage/* "$W/App/"; chmod +x "$W/App/AppRun"
AT=${APPIMAGETOOL:-$ROT/ut/appimagetool}
[ -x "$AT" ] || { curl -fL -o "$AT" https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage; chmod +x "$AT"; }
APPIMAGE_EXTRACT_AND_RUN=1 ARCH=x86_64 "$AT" "$W/App" "$O/NC-Editor-$V-Linux.AppImage"
rm -rf "$W"
# kildekoden slik den er lagret i git, så private filer aldri kommer med
git -C "$ROT" diff --quiet HEAD || echo "NB: endringer som ikke er lagret i git, er ikke med i kildekodepakken"
git -C "$ROT" archive --format=zip -o "$O/NC-Editor-$V-kildekode.zip" HEAD
ls -la "$O"/*"$V"*
