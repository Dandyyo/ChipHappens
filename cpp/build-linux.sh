#!/bin/sh
# Bygger ChipHappens for Linux. Med Zig (pip install ziglang) bygges det mot glibc 2.28,
# så programmet også kjører på eldre distribusjoner. Uten Zig brukes systemets kompilator.
set -e
cd "$(dirname "$0")"
if python3 -m ziglang version >/dev/null 2>&1; then
  mkdir -p /tmp/zigw /tmp/x11inc
  printf '#!/bin/sh\nexec python3 -m ziglang cc -target x86_64-linux-gnu.2.28 "$@"\n' > /tmp/zigw/zcc
  printf '#!/bin/sh\nexec python3 -m ziglang c++ -target x86_64-linux-gnu.2.28 "$@"\n' > /tmp/zigw/zcxx
  chmod +x /tmp/zigw/zcc /tmp/zigw/zcxx
  cp -r /usr/include/X11 /tmp/x11inc/
  L=/usr/lib/x86_64-linux-gnu; D=""
  for x in X11 Xrandr Xinerama Xkb Xcursor Xi Xshape Xrender Xext; do D="$D -DX11_${x}_INCLUDE_PATH=/tmp/x11inc"; done
  for x in X11 Xrandr Xinerama Xcursor Xi Xrender Xext; do f=$L/lib$x.so; [ -e $f ] || f=$L/libX11.so; D="$D -DX11_${x}_LIB=$f"; done
  CC=/tmp/zigw/zcc CXX=/tmp/zigw/zcxx cmake -S . -B build-zig -G Ninja -DCMAKE_AR=/usr/bin/ar -DCMAKE_RANLIB=/usr/bin/ranlib $D
  ninja -C build-zig
  strip build-zig/chiphappens
  if (ulimit -c 0; exec build-zig/nccli --grensetest) >/dev/null 2>&1; then echo "FEIL: grensesjekkene er ikke med i bygget"; exit 1; fi
  echo "Ferdig: build-zig/chiphappens"
else
  cmake -S . -B build -G Ninja
  ninja -C build
  echo "Ferdig: build/chiphappens (krever samme eller nyere glibc som byggemaskinen)"
fi
