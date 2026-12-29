#!/bin/bash
# Installerer det som trengs for å bygge og teste på Ubuntu/Debian (også i WSL)
set -e
S=""; [ "$(id -u)" = 0 ] || S=sudo
$S apt-get update
$S apt-get install -y git cmake ninja-build g++ g++-mingw-w64-x86-64-posix python3 python3-pip nodejs zip unzip curl file \
  libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev libgl1-mesa-dri xvfb xauth zenity ccache wine64 ccache
python3 -m pip install --user ziglang 2>/dev/null || python3 -m pip install --user --break-system-packages ziglang || echo "Zig ble ikke installert. Linux-bygget bruker da systemets kompilator."
echo "Ferdig. Prøv: cd cpp && tests/kjor.sh"
