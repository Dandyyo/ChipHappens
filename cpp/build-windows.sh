#!/bin/sh
# Krysskompilerer NC Editor for Windows fra Linux med MinGW-w64 (pakken g++-mingw-w64-x86-64-posix).
set -e
cd "$(dirname "$0")"
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=mingw.cmake
ninja -C build-win
x86_64-w64-mingw32-strip build-win/nceditor.exe
echo "Ferdig: build-win/nceditor.exe"
