#!/bin/bash
# Bygger og kjører testene. Bruk: tests/kjor.sh [rask|fuzz|gui|privat|alt]
set -u
cd "$(dirname "$0")/.."
export UT="${UT:-$PWD/build/test-ut}"; mkdir -p "$UT"
V=tests/verktoy; E=tests/eksempler; P=../testdata/privat; FEIL=0
SOLID="src/ui/solid.cpp src/ui/tri.cpp src/ui/tools.cpp src/ui/toolmesh.cpp src/ui/cutsim.cpp src/ui/model.cpp src/ui/step.cpp src/ui/cdt.cpp src/ui/fixture.cpp src/ui/measure.cpp src/ui/checks.cpp src/ui/loads.cpp"
SJEKK="-D_GLIBCXX_ASSERTIONS"  # som i CMakeLists.txt
ok() { echo "  ok    $1"; }; nei() { echo "  FEIL  $1"; FEIL=1; }
bygg() { g++ -std=c++17 -O2 $SJEKK -pthread -I src -I third_party $V/$1.cpp $SOLID build/libncengine.a -o "$UT/$1" || nei "bygge $1"; }
san() { g++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -pthread -I src -I third_party $V/$1.cpp $SOLID src/engine/*.cpp gen/embedded.cpp -o "$UT/$1-san" || nei "bygge $1"; }
prog() { cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null && ninja -C build | tail -1; }

rask() {
  echo "== motor mot JavaScript"; python3 tools/compare.py tests/tilfeller build/nccli && ok "like" || nei "motoren avviker"
  if [ -f $P/integrex-test.eia ]; then mkdir -p "$UT/priv"; node tools/mkcases.js "$UT/priv" >/dev/null; python3 tools/compare.py "$UT/priv" build/nccli && ok "privat program" || nei "privat program"; fi
  (ulimit -c 0; exec build/nccli --grensetest) >/dev/null 2>&1 && nei "grensesjekkene virker ikke" || ok "grensesjekker"
  bygg simuler; bygg kompensering; bygg avspilling; bygg fortegn
  echo "== eksempler (fasit: volum i cm3, 0 ilgangstreff)"
  while read -r f m vol; do
    r=$("$UT/simuler" $E/$f $m); v=$(echo "$r" | sed -n 's/^volum .* -> \([0-9]*\) cm3.*/\1/p'); t=$(echo "$r" | sed -n 's/.* treff \([0-9]*\),.*/\1/p')
    [ "$v" = "$vol" ] && [ "$t" = 0 ] && ok "$f: $v cm3" || nei "$f: volum $v (skal være $vol), treff $t"
  done <<LISTE
eksempel-integrex.eia maz 208
eksempel-ntx.nc ntx 92
eksempel-quickturn.nc qt 195
eksempel-aksel.nc fl 61
LISTE
  echo "== avstand til CAD-modell (syntetisk ring)"; "$UT/fortegn" >"$UT/fortegn.log" && ok "$(cat "$UT/fortegn.log")" || { cat "$UT/fortegn.log"; nei "fortegn ved kanter"; }
  echo "== stikkstål: bredde og hjørne fra programmet (syntetiske spor)"; bygg stikk; "$UT/stikk" >"$UT/stikk.log" && ok "$(tail -1 "$UT/stikk.log")" || { cat "$UT/stikk.log"; nei "stikkstål fra programmet"; }
  echo "== nyere funksjoner (regnet for hånd)"
  for n in nytt skjaredata maal kjoks belastning; do bygg $n; "$UT/$n" >"$UT/$n.log" 2>&1 && ok "$(tail -1 "$UT/$n.log")" || { cat "$UT/$n.log"; nei "$n"; }; done
  echo "== STEP-leser (kjente volum og areal)"; g++ -std=c++17 -O2 $SJEKK -pthread -I src $V/step.cpp src/ui/step.cpp src/ui/cdt.cpp -o "$UT/step" || nei "bygge step"
  "$UT/step" tests/step/fasit.txt >"$UT/step.log" && ok "$(cat "$UT/step.log")" || { cat "$UT/step.log"; nei "STEP-leser"; }
  TOM=1 "$UT/step" tests/step/fasit.txt >"$UT/tom.log" 2>&1 && ok "$(tail -1 "$UT/tom.log")" || nei "tomme enheter i STEP, se $UT/tom.log"
  echo "== minnet tar slutt"; bygg minnefeil; "$UT/minnefeil" $E/eksempel-quickturn.nc qt tests/step/kule-hull.step >"$UT/minne.log" 2>&1 && ok "$(tail -1 "$UT/minne.log")" || nei "feilen fanges ikke, se $UT/minne.log"
  echo "== avspilling"; "$UT/avspilling" $E/eksempel-integrex.eia maz 0 | grep -q "ulik fullt nett: [1-9]" && nei "blokknettet avviker" || ok "blokknett likt fullt nett"
}
fuzz() {
  echo "== fuzz med ASan/UBSan"; san fuzz; san kommentar_fuzz
  "$UT/kommentar_fuzz-san" >/dev/null 2>"$UT/kf.log" && ok "kommentarer" || nei "kommentarer, se $UT/kf.log"
  g++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -pthread -I src $V/step.cpp src/ui/step.cpp src/ui/cdt.cpp -o "$UT/step-san" || nei "bygge step"
  FUZZ=${N:-12} timeout 600 "$UT/step-san" tests/step/fasit.txt >"$UT/stepf.log" 2>&1 && ok "ødelagte STEP-filer: $(tail -1 "$UT/stepf.log")" || nei "ødelagte STEP-filer, se $UT/stepf.log"
  TOM=4 timeout 600 "$UT/step-san" tests/step/fasit.txt >"$UT/toms.log" 2>&1 && ok "$(tail -1 "$UT/toms.log")" || nei "tomme enheter i STEP, se $UT/toms.log"
  rm -rf "$UT/inn"; python3 tests/lag_fuzz.py $E "$UT/inn" ${N:-12}
  for f in "$UT"/inn/*.nc; do timeout 300 "$UT/fuzz-san" "$f" x >"$f.log" 2>&1 && ok "$(basename $f)" || nei "$f.log"; done
}
gui() {
  echo "== GUI med ASan/UBSan (xvfb)"
  cmake -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-O1 -fsanitize=address,undefined" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined" >/dev/null; ninja -C build-asan | tail -1
  for s in tests/gui/*.txt; do
    n=$(basename $s .txt)
    if grep -q @INTEGREX@ $s && [ ! -f $P/integrex-test.eia ]; then echo "  hopper over $n (mangler privat program)"; continue; fi
    sed "s#@INTEGREX@#$P/integrex-test.eia#; s#@EKS@#$E#g; s#@UT@#$UT#g; s#@STEP@#tests/step#g" $s > "$UT/$n.txt"; rm -rf "$UT/cfg"
    XDG_CONFIG_HOME="$UT/cfg" ASAN_OPTIONS=detect_leaks=0 timeout 900 xvfb-run -a -s "-screen 0 1600x1000x24" build-asan/chiphappens --test "$UT/$n.txt" >"$UT/$n.log" 2>&1; r=$?
    [ $r = 0 ] && ! grep -qE "ERROR: Addr|runtime error|^AVVIK|terminate called" "$UT/$n.log" && ok "$n" || nei "$n (kode $r), se $UT/$n.log"
  done
}
privat() {
  echo "== testprogrammet for Integrex mot CAD-modellen"
  local M=$P/Test.stl; [ -f $P/Test.STEP ] && M=$P/Test.STEP
  if [ ! -f $P/integrex-test.eia ] || [ ! -f $M ]; then echo "  mangler $P/integrex-test.eia, og Test.STEP eller Test.stl"; return; fi
  bygg cad; bygg kompensering
  "$UT/kompensering" $P/integrex-test.eia maz | awk '{ if ($NF > 0.001) x = 1 } END { exit x }' && ok "G41/G42 bare sideveis" || nei "G41/G42 langs aksen"
  "$UT/cad" $P/integrex-test.eia $M 51 65 >"$UT/cad0.txt"  # uten mål fra modellen: stikkstålene må finnes fra programmet
  p=$(sed -n 's/.*innen 0.1: \([0-9]*\).*/\1/p' "$UT/cad0.txt"); [ "${p:-0}" -ge 87 ] && ok "uten tilpasning: $p % innenfor 0,1 mm" || nei "uten tilpasning: ${p:-0} % (var 87)"
  FIT=1 "$UT/cad" $P/integrex-test.eia $M 51 65 | tee "$UT/cad.txt" | grep -E "bredde|volum|^L "
  p=$(sed -n 's/.*innen 0.1: \([0-9]*\).*/\1/p' "$UT/cad.txt"); [ "${p:-0}" -ge 87 ] && grep -q "treff 0" "$UT/cad.txt" && ok "$p % innenfor 0,1 mm" || nei "${p:-0} % innenfor 0,1 mm (var 87)"
  build/nccli --file $P/integrex-test.eia --tools 2>/dev/null | head -4
}
prog
case "${1:-rask}" in rask) rask;; fuzz) fuzz;; gui) gui;; privat) privat;; alt) rask; privat; fuzz; gui;; *) echo "ukjent: $1"; exit 2;; esac
[ $FEIL = 0 ] && echo "ALT OK" || { echo "FEIL"; exit 1; }
