#!/bin/sh
# Krysskompilerer ChipHappens for Windows fra Linux med MinGW-w64 (pakken g++-mingw-w64-x86-64-posix).
set -e
cd "$(dirname "$0")"
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=mingw.cmake
ninja -C build-win
grep -qa "__n < this->size()" build-win/chiphappens.exe || { echo "FEIL: grensesjekkene er ikke med i bygget"; exit 1; }
x86_64-w64-mingw32-strip build-win/chiphappens.exe
echo "Ferdig: build-win/chiphappens.exe"
