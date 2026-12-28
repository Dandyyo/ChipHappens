// stikk [v]: lager programmer med kjente stikkstål og prøver om inferGrooves finner dem. Feil svar er feil; uendret er lov.
// Et spor grovstikkes og slettes, og en krage eller vegg ved siden av dreies ferdig etterpå.
#include "ui/solid.h"
#include <cstdio>
using namespace nc;
struct Spor { std::string s; bool face; void add(const char* g, double u, double t) {  // u på tvers, t dybde fra flaten
  char b[96]; if (face) std::snprintf(b, 96, "%sX%.4fZ%.4f\n", g, 2 * u, -t); else std::snprintf(b, 96, "%sX%.4fZ%.4f\n", g, 100 - 2 * t, -u); s += b; } };
static double lo(double w, int r) { return r == 1 ? w : r == 2 ? 0 : w / 2; }
int main(int c, char**) {
  int n = 0, both = 0, corner = 0, none = 0, bad = 0, wrongW = 0;
  for (bool face : {true, false}) for (bool collar : {true, false}) for (double wa : {3., 4., 5., 6.}) for (double wb : {2., 2.39, 3., 4.}) for (int ra = 0; ra < 3; ra++) for (int rb = 0; rb < 3; rb++) for (double al : {0.1, 0.2, 0.3}) for (double tk : {1.0, 1.6, 3.0}) {
    if (wb > wa) continue;
    // sporet går fra a til b på tvers og er 6 mm dypt. Kragen ved siden av er tk mm bred.
    const double a = 40, b = 60;
    Spor p; p.face = face;
    const char* T[] = {"( 0.4 RAD. GROOVING )\nT1M6\nG0B0.\nM901\nG54\nM202\nG97S500M203\nG10.9X1.\nG18\nG95\n", "( 0.3 RAD. GROOVING )\nT2M6\nM202\nM203\nG18\nG95\n", "( CNMG 120404 )\nT3M6\nM202\nM203\nG18\nG95\n"};
    // for stikk på diameteren er u = -z: utover på programmert akse er motsatt vei, så hjørnene bytter ikke plass med retningen i makeTurnShape
    p.s += T[0];
    double s0 = a + al + lo(wa, ra), s1 = b - al - (wa - lo(wa, ra));
    int k = std::max(1, (int)std::ceil((s1 - s0) / (0.75 * wa)));
    for (int i = 0; i <= k; i++) { double u = s0 + (s1 - s0) * i / k; p.add("G0", u, -2); p.add("G1", u, 6 - al); p.add("G0", u, -2); }
    p.s += T[1];
    double f0 = a + lo(wb, rb), f1 = b - (wb - lo(wb, rb)), mid = (f0 + f1) / 2;
    p.add("G0", f0, -2); p.add("G1F.1", f0, 6); p.add("G1", mid, 6); p.add("G0", mid, -2);
    p.add("G0", f1, -2); p.add("G1", f1, 6); p.add("G1", mid, 6); p.add("G0", mid, -2);
    if (collar) { p.s += T[2]; p.add("G0", b + tk, -2); p.add("G1", b + tk, 3); p.add("G1", b + 12, 3); p.add("G0", b + 12, -2); p.add("G0", b - 1, 0); p.add("G1", b + tk, 0); p.add("G0", b + tk, -2);
      p.add("G0", a - tk, -2); p.add("G1", a - tk, 3); p.add("G1", a - 9, 3); p.add("G0", a - 9, -2); }
    p.s += "M30\n";
    Doc d; d.id = 1; d.name = "t"; d.lines = splitLines(p.s); d.ctl = "maz"; d.lathe = true;
    Opt o; o.tm = timeDefaults(d.ctl); Machine m({&d}, 1, o); m.run(); m.finish();
    Analysis an = analyze(d, {&d});
    auto D = toolDefs(m, &an, {}, {});
    inferGrooves(m, D);
    clearIndexCache();
    n++;
    int want[2] = {ra, rb}; double W[2] = {wa, wb}; int q = 0, inf = 0;
    for (auto& t : D) if (t.kind == ToolDef::GROOVE && q < 2) {
      if (t.inferred) { inf++; if (t.ref != want[q]) { bad++; if (c > 1) std::printf("hjørne: face %d krage %d wa %.2f wb %.2f ra %d rb %d al %.1f: stål %d fikk %.2f/%d (%d)\n", face, collar, wa, wb, ra, rb, al, q + 1, t.w, t.ref, t.inferred); }
        else if (t.inferred == 2 && std::fabs(t.w - W[q]) > 0.02) { wrongW++; if (c > 1) std::printf("bredde: face %d krage %d wa %.2f wb %.2f ra %d rb %d al %.1f: stål %d fikk %.2f\n", face, collar, wa, wb, ra, rb, al, q + 1, t.w); } }
      q++;
    }
    if (q != 2) { std::printf("fant %d stikkstål\n", q); return 1; }
    if (inf == 2) both++; else if (inf) corner++; else none++;
  }
  std::printf("%d spor: begge stål funnet i %d, ett i %d, uendret i %d. Feil hjørne %d, feil bredde %d\n", n, both, corner, none, bad, wrongW);
  return bad || wrongW || both + corner < n / 5;
}
