// Emnet som stråler: nettet i blokker etter mange former, løse biter, delen som stikkes av, og steget som skar
#include "ui/model.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
static int n = 0, bad = 0;
static void ok(const char* t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s %s\n", t, w.c_str()); } }
static std::shared_ptr<RevTool> cyl(double r, double l) { auto t = std::make_shared<RevTool>(); t->seg.push_back({0, r, l, r}); t->done(); return t; }
// dreid bort: z0..z1, r0..r1
static void turn(Solid& s, std::vector<std::array<double, 4>> v) {
  auto t = std::make_shared<TurnRegion>();
  t->init(s);
  for (auto& q : v) t->add({{q[0], q[2]}, {q[1], q[2]}, {q[1], q[3]}, {q[0], q[3]}});
  applyPrims(s, {Prim::turned(t)});
}
static int unlike(const Solid& s, const SolidMesher& m) {  // blokker som ikke er like et helt nytt nett
  SolidMesher f; f.full(s);
  int k = 0;
  for (size_t i = 0; i < f.blocks.size(); i++) k += f.blocks[i].pos != m.blocks[i].pos || f.blocks[i].nrm != m.blocks[i].nrm || f.blocks[i].idx != m.blocks[i].idx;
  return k;
}
struct Run { nc::Doc doc; std::unique_ptr<nc::Machine> m; SolidRun r; Solid end; };
static std::unique_ptr<Run> program(const char* ctl, const std::string& p, double d, double l, double L) {
  static unsigned ver = 1;
  auto q = std::make_unique<Run>();
  q->doc.id = 1; q->doc.ver = ver++; q->doc.lines = nc::splitLines(p); q->doc.ctl = ctl; q->doc.lathe = true;
  nc::Opt o; o.tm = nc::timeDefaults(ctl);
  q->m = std::make_unique<nc::Machine>(std::vector<const nc::Doc*>{&q->doc}, 1, o); q->m->run(); q->m->finish();
  nc::Analysis a = nc::analyze(q->doc, {&q->doc});
  q->r.defs = toolDefs(*q->m, &a, {}, {});
  q->r.xf.L = L;
  q->r.start.initCyl(1, l, d, 0);
  runSolid(q->r, *q->m);
  q->end = solidAt(q->r, *q->m, (int)q->m->steps.size());
  return q;
}

int main() {
  simCells = 2e6;
  {  // mange former på én gang: bare blokkene de ligger i, lages på nytt, og nettet er likt et helt nytt
    Solid s; s.initBox(0, 200, 0, 200, -100, 0);
    SolidMesher ms; std::vector<int> ch;
    ms.update(s, ch);
    const size_t all = ms.blocks.size();
    auto T = cyl(2, 50);
    std::vector<Prim> p;
    for (int k = 0; k < 2000; k++) p.push_back(Prim::stamp(T, {20 + 0.01 * k, 20, -3}, {0, 0, 1}));
    applyPrims(s, p);
    ms.update(s, ch);
    ok("2000 former i et spor", !ch.empty() && ch.size() * 4 < all, std::to_string(ch.size()) + " av " + std::to_string(all) + " blokker");
    ok("nettet etter 2000 former", unlike(s, ms) == 0, std::to_string(unlike(s, ms)) + " ulike blokker");
    unsigned sd = 7;
    auto rnd = [&](double a) { sd = sd * 1664525u + 1013904223u; return a * (sd >> 8) / 16777216.0; };
    for (int k = 0; k < 6; k++) {  // spredt utover, i flere omganger uten nytt nett imellom
      for (int j = 0; j < 2; j++) { p.clear(); for (int i = 0; i < 170 + 150 * k; i++) p.push_back(Prim::stamp(T, {rnd(200), rnd(200), -rnd(30)}, {0, 0, 1})); applyPrims(s, p); }
      ms.update(s, ch);
      ok("nettet etter spredte former", unlike(s, ms) == 0, std::to_string(unlike(s, ms)) + " ulike blokker");
    }
  }
  for (double L : {60., 120., 170., 300.}) {  // del på 15 mm stukket av fra stang Ø60
    const std::string t = "stang " + std::to_string((int)L);
    Solid s; s.initCyl(0, L, 60, 0);
    turn(s, {{-18, -15, -0.5, 31}});
    Solid k = s;
    const double v = s.volume();
    dropLoose(s, 0.1);
    ok("avstukket del vises", s.has(15, 0, -7) && s.has(15, 0, -L / 2) && s.volume() == v, t);
    dropLoose(k, 0.1, false);
    ok("avstukket del faller når ingen holder den", k.has(15, 0, -7) == (L < 130) && k.has(15, 0, -L / 2), t);
  }
  {  // senterknast Ø10 foran, kappet av: det er avfall
    Solid s; s.initCyl(0, 100, 60, 0);
    turn(s, {{-10, 1, 5, 31}, {-13, -10, -0.5, 31}});
    ok("knasten er der før den faller", s.has(2, 0, -5));
    dropLoose(s, 0.1);
    ok("avkappet knast faller", !s.has(2, 0, -5) && s.has(2, 0, -50));
  }
  for (double w : {2.0, 0.5, 0.4}) {  // tynt rør: veggen er tynnere enn halvannen rute, men henger sammen
    simCells = 6e7;
    Solid s; s.initCyl(0, 100, 200, 200 - 2 * w);
    const double v = s.volume();
    dropLoose(s, 0.1);
    ok("tynt rør", s.volume() == v, "vegg " + std::to_string(w) + ": " + std::to_string(v / 1000) + " -> " + std::to_string(s.volume() / 1000) + " cm3");
    simCells = 2e6;
  }
  {  // løse biter i X, Y og Z: en terning som er skåret fri inne i emnet, forsvinner i alle tre retningene
    Solid s; s.initBox(-40, 40, -40, 40, -40, 0);
    auto T = cyl(3, 50);
    std::vector<Prim> p;
    for (double a : {-10., 10.}) { p.push_back(Prim::prism(T, {a, -10, -20}, {a, 10, -20}, {0, 0, 1})); p.push_back(Prim::prism(T, {-10, a, -20}, {10, a, -20}, {0, 0, 1})); }
    p.push_back(Prim::prism(cyl(3, 200), {-15, -100, -17}, {15, -100, -17}, {0, 1, 0}));
    applyPrims(s, p);
    const bool was = s.has(0, 0, -10);
    dropLoose(s, 0.1);
    bool left = false;
    for (int d = 0; d < 3; d++) for (int q = -3; q <= 3; q++) {
      const int ka = d == 2 ? 1 : 2, kb = d == 0 ? 1 : 0;
      const double c[3] = {0.5 * q, 0.3 * q, -10};
      const Solid::End* e = nullptr;
      const auto* r = s.ray(d, (int)std::lround((c[ka] - s.o[ka]) / s.h), (int)std::lround((c[kb] - s.o[kb]) / s.h), &e);
      for (int k = 0; k < r->n; k++) left = left || (c[d] >= e[2 * k].p && c[d] <= e[2 * k + 1].p);
    }
    ok("løs terning", was && !left && s.has(30, 30, -10), std::string(was ? "" : "var ikke der ") + (left ? "deler av den er igjen" : ""));
  }
  {  // andre spindel borer i delen som er stukket av fra en lang stang
    const std::string head = "%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (AVSTIKK 3MM)\nM901\nM202\nG97 S500 M203\nG0 X64. Z-18.\nG1 X-1. F0.08\nG0 X70.\nG0 Z50.\nM1\n";
    auto q = program("maz", head + "N2 T2 M6 (BOR D10)\nM902\nM302\nG97 S500 M303\nG0 X0. Z-10.\nG1 Z8. F0.1\nG0 Z-10.\nM30\n%\n", 60, 200, 15);
    bool sub = false; for (auto& s : q->m->steps) sub = sub || (s.sp == 2 && s.t == 1);
    ok("programmet bruker andre spindel", sub);
    ok("andre spindel borer i delen", q->end.has(12, 0, -7) && !q->end.has(2, 0, -10) && q->end.has(2, 0, -3) && q->r.vol.back() + q->r.vol[q->r.vol.size() - 2] > 400);
    ok("stangen er ikke med når delen er kjørt bort fra den", !q->end.has(12, 0, -60));
    // Stangen sto 3 mm bak delen: platen på 13 mm skar i den, og ilgangen inn til delen traff den
    const std::string dreie = "N2 T2 M6 (CNMG 120408)\nM902\nM302\nG97 S500 M303\nG0 X50. Z-2.\nG1 Z8. F0.2\nX64.\nG0 Z-5.\n";
    q = program("maz", head + dreie + "M30\n%\n", 60, 200, 16.5);
    double vol = 0; for (size_t i = 0; i < q->m->steps.size(); i++) if (q->m->steps[i].sp == 2) vol += q->r.vol[i];
    const double skal = 3.14159265 * (900 - 625) * 8;
    ok("andre spindel dreier bare i delen", q->r.hits.empty() && std::fabs(vol - skal) < 0.04 * skal, std::to_string(q->r.hits.size()) + " treff, " + std::to_string(vol) + " mm3, skal være " + std::to_string(skal));
    // verktøyet kjører til referansepunktet før M902 velger spindelen: operasjonen er like mye på andre spindel
    for (const char* H : {"G53 X0.\n", "G28 U0 W0\n", "G0 X300. Z200.\n"}) {
      auto f = program("maz", head + "N2 T2 M6 (CNMG 120408)\n" + H + "M902\nM302\nG97 S500 M303\nG0 X50. Z-2.\nG1 Z8. F0.2\nX64.\nG0 Z-5.\nM30\n%\n", 60, 200, 16.5);
      vol = 0; for (size_t i = 0; i < f->m->steps.size(); i++) if (f->m->steps[i].sp == 2) vol += f->r.vol[i];
      ok("stangen er borte også når operasjonen starter fra referansepunktet", f->r.hits.empty() && std::fabs(vol - skal) < 0.04 * skal && !f->end.has(12, 0, -60), std::string(H) + std::to_string(f->r.hits.size()) + " treff, " + std::to_string(vol) + " mm3, skal være " + std::to_string(skal));
    }
    // neste del på hovedspindelen etterpå: da trengs stangen
    q = program("maz", head + dreie + "M1\nN3 T3 M6 (CNMG 120408)\nM901\nM202\nG97 S500 M203\nG0 X50. Z-15.\nG1 Z-40. F0.2\nX64.\nG0 Z50.\nM30\n%\n", 60, 200, 16.5);
    ok("stangen er med til neste del", q->end.has(12, 0, -60) && !q->end.has(27, 0, -30));
    // uten andre spindel faller delen ned, og neste verktøy kan gå dit den var
    q = program("maz", head + "N2 T2 M6 (CNMG 120408)\nM202\nG97 S500 M203\nG0 X10. Z5.\nG0 Z-17.\nG1 X0. F0.2\nG0 Z50.\nM30\n%\n", 60, 200, 0);
    ok("neste del fra samme stang", q->r.hits.empty() && !q->end.has(12, 0, -7), std::to_string(q->r.hits.size()) + " treff");
    // steget som skar et punkt: likt med emnet fra før og når det lages på nytt
    q = program("maz", "%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (CNMG 120408)\nM202\nG97 S500 M203\nG0 X64. Z2.\nX50.\nG1 Z-30. F0.3\nG0 X52. Z2.\nX40.\nG1 Z-20. F0.2\nX50.4\nG0 X120. Z50.\nM1\nN2 T2 M6 (AVSTIKK 3MM)\nG97 S500 M203\nG0 X54. Z-10.\nG1 X-1. F0.08\nG0 X70.\nM1\nN3 T1 M6 (CNMG 120408)\nG97 S500 M203\nG0 X64. Z5.\nX61.\nG1 Z2.\nG0 Z50.\nM30\n%\n", 60, 200, 0);
    const int N = (int)q->m->steps.size();
    auto line = [&](const std::array<float, 3>& p, const Solid* e) { const int k = stepThatCut(q->r, *q->m, p, N, e); return k < 0 ? k : q->m->steps[(size_t)k].line + 1; };
    const std::array<std::array<float, 3>, 4> P = {{{0, 25, -28}, {0, 20, -15}, {0, 12, -10}, {0, 30, -60}}};
    const int want[4] = {9, 12, 19, -1};
    for (int k = 0; k < 4; k++) ok("steget som skar", line(P[(size_t)k], nullptr) == want[k] && line(P[(size_t)k], &q->end) == want[k], std::to_string(line(P[(size_t)k], nullptr)) + " og " + std::to_string(line(P[(size_t)k], &q->end)) + ", skal være " + std::to_string(want[k]));
    // en bit som falt av som løs: finnes bare ved å se på hele emnet
    const int a = line({0, 20, -5}, nullptr), b = line({0, 20, -5}, &q->end);
    ok("steget som skar, løs bit", a == b && a > 0, std::to_string(a) + " og " + std::to_string(b));
  }
  std::printf("stråler: %d av %d ok\n", n - bad, n);
  return bad != 0;
}
