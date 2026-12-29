// Belastningen på verktøyet langs banen: inngrep, sponlykkelse og avvirkning per steg
#pragma once
#include <vector>

#include "solid.h"

struct CutLoad { float ap = 0, ae = 0, hex = 0, q = 0, a = 0, fz = 0; bool in = false; };  // mm, mm, mm, cm3/min, mm2 (spontverrsnitt), mm
enum LoadVal { LOAD_HEX, LOAD_AREA, LOAD_Q, LOAD_AE, LOAD_AP, LOAD_N };
inline float loadVal(const CutLoad& c, int k) { return k == LOAD_HEX ? c.hex : k == LOAD_AREA ? c.a : k == LOAD_Q ? c.q : k == LOAD_AE ? c.ae : c.ap; }
// Glattes over et halvt sekund og minst én millimeter, så korte blokker ikke gir falske topper
std::vector<CutLoad> cutLoads(const nc::Machine& m, const SolidRun& run);

struct LoadPeak { int step = 0, end = 0, ti = -1; double val = 0, usual = 0; };  // end: siste steg i toppen
// Topper: høyere enn factor ganger det vanlige nivået for samme verktøy (medianen over tiden det skjærer). usual får nivået per verktøyindeks.
std::vector<LoadPeak> loadPeaks(const nc::Machine& m, const std::vector<CutLoad>& L, int val, double factor, std::vector<double>& usual);
