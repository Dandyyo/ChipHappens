#!/bin/bash
# Lager alle pakkene, samlepakken og utgivelsesteksten i ../ut. Versjonen står i filen VERSJON.
set -e
cd "$(dirname "$0")"; V=$(cat VERSJON); ROT=$(cd .. && pwd); O=$ROT/ut; mkdir -p "$O"
[ -z "$1" ] || [ "$1" = "$V" ] || { echo "VERSJON sier $V, ikke $1"; exit 1; }
grep -q "^## Nytt i $V\$" README.md || { echo "README.md mangler «## Nytt i $V»"; exit 1; }
# begge systemene samtidig
./build-windows.sh > "$O/windows.log" 2>&1 & PW=$!
./build-linux.sh > "$O/linux.log" 2>&1 || { tail -30 "$O/linux.log"; exit 1; }
wait $PW || { tail -30 "$O/windows.log"; exit 1; }
cp build-win/chiphappens.exe "$O/ChipHappens-$V-Windows.exe"
# det build-linux.sh nettopp bygget. En gammel build-zig kan ligge igjen fra før, også når Zig er borte
B=$(sed -n 's/^Ferdig: \([^ ]*\).*/\1/p' "$O/linux.log" | tail -1); [ -x "$B" ] || { echo "Linux-programmet mangler. Se $O/linux.log"; exit 1; }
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
python3 tools/utgivelse.py "$O"
ls -la "$O"/*"$V"*
