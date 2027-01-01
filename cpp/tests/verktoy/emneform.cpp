// emneform: formen verktøyet etterlater i emnet, og treffene, mot svar regnet for hånd. Platens stilling, boring og gjenging i
// senter, stikkstål målt i hjørnet, ilgang i materialet, buer med liten radius, forslag til emne og sjekkpunkter.
#include <cstdio>
#include <ctime>
#include <functional>
#include <memory>

#include "ui/cutsim.h"
#include "ui/solid.h"
using namespace nc;
static int antall = 0, feil = 0;
static void ok(const std::string& hva, bool b, const std::string& fikk = "") { antall++; if (!b) { feil++; std::printf("FEIL %s%s%s\n", hva.c_str(), fikk.empty() ? "" : ": ", fikk.c_str()); } }
static void near(const std::string& hva, double fikk, double skal, double tol) { ok(hva, std::fabs(fikk - skal) <= tol, fmt(fikk, 3) + ", skal være " + fmt(skal, 3)); }

struct Emne { double d = 100, l = 60, id = 0; Chuck kjoks; double subL = 0; };
using Endre = std::function<void(ToolDef&)>;
struct Kjort {
  Doc doc; std::unique_ptr<Machine> m; Analysis a; SolidRun run;
  double tatt() const { return run.start.volume() - solidAt(run, *m, (int)m->steps.size()).volume(); }
  int pa(int linje, const std::vector<int>& treff) const { int n = 0; for (int i : treff) n += m->steps[(size_t)i].line + 1 == linje; return n; }
};
static std::unique_ptr<Kjort> go(const std::string& prg, const char* maskin, const Emne& e = {}, const Endre& endre = {}, bool regn = true) {
  static long long ver = 1;
  auto k = std::make_unique<Kjort>();
  k->doc.id = 1; k->doc.ver = ver++; k->doc.name = "t"; k->doc.ctl = maskin; k->doc.lathe = true; k->doc.lines = splitLines(prg);
  Opt o; o.tm = timeDefaults(maskin);
  k->m = std::make_unique<Machine>(std::vector<const Doc*>{&k->doc}, 1, o); k->m->run(); k->m->finish();
  k->a = analyze(k->doc, {&k->doc});
  auto& r = k->run;
  r.defs = toolDefs(*k->m, &k->a, {}, {});
  if (endre) for (auto& d : r.defs) endre(d);
  inferGrooves(*k->m, r.defs);
  std::vector<ToolInfo> T(r.defs.size());
  for (size_t i = 0; i < T.size(); i++) { T[i].geo.r = compRadius(r.defs[i]); T[i].geo.comp = r.defs[i].comp; }
  r.comp = compensate(*k->m, T);
  if (!regn) return k;
  r.chuck[0] = e.kjoks;
  r.start.initCyl(0, e.l, e.d, e.id);
  if (e.subL > 0) { r.xf.on = true; r.xf.L = e.subL; }
  runSolid(r, *k->m);
  return k;
}
static double ring(double ytre, double indre, double l) { return PI * (ytre * ytre - indre * indre) / 4 * l; }
// der materialet begynner og slutter langs Z ved radius r
static std::vector<std::array<double, 2>> langsZ(const Solid& e, double r) {
  const Solid::End* x = nullptr; std::vector<std::array<double, 2>> ut;
  const auto* q = e.ray(2, (int)std::lround(-e.o[1] / e.h), (int)std::lround((r - e.o[0]) / e.h), &x);
  if (q) for (int k = 0; k < q->n; k++) ut.push_back({x[2 * k].p, x[2 * k + 1].p});
  return ut;
}
static ToolDef fast(int slag, double R) { ToolDef d; d.kind = slag; d.R = R; d.src = 2; d.known = true; return d; }

static const std::string FL = "%\nO1\nG21 G40 G80 G97 G99\nN1 T0101 (", SP = ")\nG97 S800 M3\n", SLUTT = "M30\n%";

// Platen skal peke mot materialet også når kuttene slutter med en kort retrett på skrå, og når en borestang går rett ut av hullet
static void plate() {
  for (const char* T : {"CNMG 120408", "DNMG 150608", ""}) {
    const std::string n = std::string(*T ? T : "uten kommentar") + ": ", H = FL + T + SP;
    for (const char* U : {"10.", "5."}) {
      auto k = go(H + "G0 X105. Z2.\nG71 U" + U + " R0.5\nG71 P10 Q20 U0 W0 F0.3\nN10 G0 X50.\nG1 Z-20. F0.2\nX70.\nZ-50.\nN20 G1 X105.\nG0 X120. Z10.\n" + SLUTT, "fl");
      const double skal = ring(100, 50, 20) + ring(100, 70, 30);
      near(n + "G71 U" + U + " med rette trinn", k->tatt(), skal, 0.02 * skal);
      ok(n + "G71 uten treff", k->run.hits.empty());
    }
    for (const char* ut : {"G0 Z5.\n", "U-1. W0.5\nG0 Z5.\n", "X38.\nG0 Z5.\n"}) {
      auto k = go(H + "G0 X46. Z2.\nG1 Z-30. F0.2\n" + ut + SLUTT, "fl", {100, 60, 40});
      near(n + "innvendig, ut med " + std::string(ut).substr(0, 5), k->tatt(), ring(46, 40, 30), 0.02 * ring(46, 40, 30));
    }
    auto k = go(H + "G0 X96. Z2.\nG1 Z-30. F0.2\nG0 Z5.\n" + SLUTT, "fl");  // samme bane utenpå: ingen ting tyder på et hull
    near(n + "utvendig, rett ut i Z", k->tatt(), ring(100, 96, 30), 0.02 * ring(100, 96, 30));
    // Ett kutt mot en vegg, med ilgang inn: veggen skal bli rett, og ilgangen ut langs den er ikke et treff
    for (const char* ut : {"G0 X94.\nZ2.\n", "G0 U1. W0.5\nZ2.\n", "G0 X200. Z100.\n", "G1 X103.\nG0 Z2.\n"}) {
      auto r = go(H + "G0 X90. Z2.\nG1 Z-20. F0.2\n" + ut + SLUTT, "fl");
      near(n + "mot en vegg, ut med " + std::string(ut).substr(0, 5), r->tatt(), ring(100, 90, 20), (*T == 'D' ? 0.06 : 0.02) * ring(100, 90, 20));  // en spiss plate kan stå så den etterlater en skrå vegg
      ok(n + "mot en vegg, uten treff", r->run.hits.empty() && r->run.bodyHits.empty());
    }
    k = go(H + "G0 X46. Z2.\nG1 Z-30. F0.2\nG0 X38.\nZ5.\n" + SLUTT, "fl", {100, 60, 40});
    near(n + "innvendig mot en vegg", k->tatt(), ring(46, 40, 30), 0.02 * ring(46, 40, 30));
    ok(n + "innvendig mot en vegg, uten treff", k->run.hits.empty());
    k = go(H + "G0 X104. Z-3.\nG1 X40. F0.2\nG0 Z5.\n" + SLUTT, "fl");  // planing inn til et trinn
    near(n + "planing inn til et trinn", k->tatt(), ring(100, 40, 3), 0.03 * ring(100, 40, 3));
  }
  // Et langsgående kutt med vegg og et kutt på skrå innover: platen skal ligge utenfor banen, ikke snus inn i godset. Ilgangen ut er et treff
  for (const char* T : {"DNMG R0.8", "DNMG 150608", "CNMG 120408", "VNMG 160404"}) for (bool inne : {false, true}) {
    const std::string n = std::string(T) + (inne ? ", innvendig" : "") + ": ";
    auto k = go(FL + T + SP + (inne ? "G0 X50. Z2.\nG1 Z-30. F0.2\nG0 X30. Z50.\nG0 X50. Z2.\nG1 X80. Z-10. F0.1\nG0 X30. Z50.\n" : "G0 X50. Z2.\nG1 Z-30. F0.2\nG0 X100. Z50.\nG0 X50. Z2.\nG1 X20. Z-10. F0.1\nG0 X100. Z50.\n") + SLUTT, "fl",
                inne ? Emne{100, 60, 40} : Emne{60, 60});
    const auto z = langsZ(solidAt(k->run, *k->m, (int)k->m->steps.size()), inne ? 45 : 7);
    ok(n + "godset på den andre siden av banen står igjen", z.size() == 1 && std::fabs(z[0][0] + 60) < 0.01 && std::fabs(z[0][1]) < 0.01, z.size() ? fmt(z[0][0], 2) + " til " + fmt(z[0][1], 2) : "ingenting");
    ok(n + "ilgang ut gjennom godset", k->pa(11, k->run.hits) == 1 && (*T == 'C' || k->run.hits.size() == 1), std::to_string(k->run.hits.size()) + " treff");  // 80° får ikke plass mellom veggen og skråen
  }
  // ilgang på tvers av en vegg er fortsatt et treff
  auto t = go(FL + "CNMG 120408" + SP + "G0 X90. Z2.\nG1 Z-20. F0.2\nG0 Z-26.\nG0 X110.\n" + SLUTT, "fl");
  ok("ilgang videre inn i veggen", t->pa(8, t->run.hits) == 1);
  // G42 der en sylinder møter en bue rett utover: skjæret snur der de forskjøvne banene krysser hverandre, og tar ikke av sylinderen
  for (const char* T : {"CNMG 120412", "DNMG 150608"}) {
    auto k = go(FL + T + SP + "G0 X27. Z3.\nG42 G0 X23. Z1.\nG1 Z-8.5 F0.1\nG3 X37. Z-15.5 R7.\nG1 Z-20.\nX45.\nG40 G0 Z5.\n" + SLUTT, "fl", {42, 40});
    const Solid e = solidAt(k->run, *k->m, (int)k->m->steps.size());
    for (double z : {-5., -6.3, -7.}) {
      const Solid::End* x = nullptr; const auto* q = e.ray(0, (int)std::lround((z - e.o[2]) / e.h), (int)std::lround(-e.o[1] / e.h), &x);
      near(std::string("G42 fra sylinder til bue, ") + T + " Z" + fmt(z), q && q->n ? x[1].p : 0, 11.5, 0.05);
    }
  }
}

// Planing forbi senter med X-1.6 og R0,8: flaten skal være helt plan, uten en tapp etter neseradien i midten
static void overSenter() {
  const Emne e{42, 30};
  for (const char* T : {"CNMG 120408", "VBMT 160408", "DNMG 110404"}) for (const char* inn : {"G1 X-1.6 F0.2\n", "G1 X5. F0.2\nX0.\nX-1.6\n", "G41 G1 X30. F0.2\nX-1.6\n"}) for (const char* ut : {"G40 G0 X100. Z50.\n", "G40 G0 Z2.\n", "G40 G1 X10. Z5.\n"}) {
    auto k = go(FL + T + SP + "G0 X48. Z-1.\n" + inn + ut + SLUTT, "fl", e);
    const Solid s = solidAt(k->run, *k->m, (int)k->m->steps.size());
    int igjen = 0; bool dypt = false;
    for (double x = -2; x <= 2; x += 0.05) for (double y = -2; y <= 2; y += 0.05) { igjen += s.has(x, y, -0.95); dypt = dypt || !s.has(x, y, -1.05); }
    ok(std::string("planing forbi senter, ") + T + " " + inn + ut, igjen == 0 && !dypt, std::to_string(igjen) + " punkter igjen" + (dypt ? " og for dypt" : ""));
  }
  // rett til X0 står neseradien igjen, og et stål som arbeider på andre siden av senter, skal ikke snus
  auto k = go(FL + "CNMG 120408" + SP + "G0 X48. Z-1.\nG1 X0. F0.2\nG0 X100. Z50.\n" + SLUTT, "fl", e);
  ok("planing til X0: tappen er der", solidAt(k->run, *k->m, (int)k->m->steps.size()).has(0.3, 0, -0.95));
  for (const char* f : {"", "-"}) {
    k = go(FL + "CNMG 120408" + SP + "G0 X" + f + "36. Z2.\nG1 Z-10. F0.2\nX" + f + "46.\nG0 Z5.\n" + SLUTT, "fl", e);
    near(std::string("dreiing på X") + (*f ? "-" : "+"), k->tatt(), ring(42, 36, 10), 0.02 * ring(42, 36, 10));
  }
}

// Bor i senter på dreiebenk: ilgang i fullt emne og holder mot enden meldes, og boring med retrett er ikke et treff
static void bor() {
  const Emne e{60, 100};
  auto k = go(FL + "20. DIA. DRILL" + SP + "G0 X0 Z5.\nZ-20.\nG1 Z-40. F0.2\nG0 Z5.\n" + SLUTT, "fl", e);
  ok("bor: ilgang i materialet", k->pa(7, k->run.hits) == 1 && k->run.hits.size() == 1);
  k = go(FL + "20. DIA. DRILL" + SP + "G0 X0 Z5.\nG83 Z-40. R-3. Q10000 F0.2\nG80\nG0 Z5.\n" + SLUTT, "fl", e);
  ok("G83: ingen treff", k->run.hits.empty() && k->run.bodyHits.empty() && k->run.estHits.empty());
  auto holder = [](ToolDef& d) { d.hd = 50; d.out = 60; d.src = 2; };
  const std::string M = "%\nO1\nG21 G90 G95 G40 G80\nN1 T01 T02 M6 (20. DIA. DRILL)\nM202\nG97 S800 M203\nG0 B0. X0. Z5.\nG1 Z-";
  ok("bor: holderen går inn i enden", !go(M + "80. F0.2\nG0 Z5.\n" + SLUTT, "maz", e, holder)->run.bodyHits.empty());
  ok("bor: holderen går klar", go(M + "55. F0.2\nG0 Z5.\n" + SLUTT, "maz", e, holder)->run.bodyHits.empty());
}

// Gjengetapp M10x1.5 i hull Ø8,5: gjengen skal stå igjen når tappen er gått ut
static void tapp() {
  const std::string F = "%\nO1\nG21 G40 G80 G97 G99\nN1 T0101 (DRILL D8.5)\nG97 S800 M3\nG0 X0 Z5.\nG1 Z-25. F0.2\nG0 Z50.\nN2 T0202 (TAP M10 X 1.5)\nG97 S500 M3\nG0 X0 Z5.\n";
  const std::string M = "%\nO1\nG21 G90 G94 G40 G80\nN1 T01 T02 M6 (DRILL D8.5)\nM200\nG97 S800 M3\nG0 B0. C0. X0. Y0. Z5.\nG1 Z-25. F200\nG0 Z50.\nN2 T02 T03 M6 (TAP M10 X 1.5)\nM200\nG17\nG97 S500 M3\nG0 B0. C0. X0. Y0. Z5.\n";
  struct { const char *navn, *maskin; std::string prg; } T[] = {
    {"G84 på dreiebenk", "fl", F + "G84 Z-18. R-2. F1.5\nG80\n"}, {"G32 med tapp", "fl", F + "G32 Z-18. F1.5\nM5\nG32 Z5. F1.5 M4\n"},
    {"G84 roterende, G94", "maz", M + "G84 X0. Y0. Z-18. R3. F750\nG80\n"}, {"G84 roterende, G95", "maz", M + "G95\nG84 X0. Y0. Z-18. R3. F1.5\nG80\n"}};
  for (auto& t : T) {
    auto k = go(t.prg + "G0 Z50.\n" + SLUTT, t.maskin, {40, 60});
    const Solid e = solidAt(k->run, *k->m, (int)k->m->steps.size());
    double lo = 1e9, hi = 0, ut = 0;
    for (double z = -14; z < -2; z += 0.05) { const Solid::End* x = nullptr; const auto* q = e.ray(0, (int)std::lround((z - e.o[2]) / e.h), (int)std::lround(-e.o[1] / e.h), &x); if (q && q->n > 1) { lo = std::min(lo, (double)x[2].p); hi = std::max(hi, (double)x[2].p); } }
    near(std::string(t.navn) + ": kjernen", lo, 4.25, 0.05); near(std::string(t.navn) + ": bunnen av gjengen", hi, 5, 0.05);
    for (size_t i = 0; i < k->m->steps.size(); i++) { const Step& s = k->m->steps[i]; if (k->run.defs[(size_t)s.ti].kind == ToolDef::TAP && s.t > 0 && k->m->pts[(size_t)s.b * 3 + 2] > k->m->pts[(size_t)s.a * 3 + 2]) ut += k->run.vol[i]; }
    near(std::string(t.navn) + ": fjernet på vei ut", ut, 0, 1);
  }
}

// «Ø90» i kommentaren til et dreiestål er delen. Før ble det lest som en pinnefres Ø90, som tok bort hele delen
static void maalPaaDelen() {
  const std::string B = "G0 X102. Z2.\nX90.\nG1 Z-20. F0.2\nG0 X102.\nZ2.\n";
  for (const char* T : {"SLETT Ø90H7", "UTV SLETT Ø90", "OD FINISH RIGHT - 80 DEG.", "ID FINISH MIN. 12. DIA. - 55 DEG."}) {
    auto k = go(FL + T + SP + B + SLUTT, "fl");
    near(std::string(T) + ": dreid", k->tatt(), ring(100, 90, 20), 0.02 * ring(100, 90, 20));
    ok(std::string(T) + ": målet er anslått", !k->run.defs[0].known);
  }
}
// Er G1 glemt, går hele operasjonen i ilgang, og da skal den meldes. Stangstopp og griper er ukjente verktøy og står inntil med vilje
static void glemtG1() {
  auto k = go(FL + "CNMG 120408" + SP + "G0 X90. Z2.\nZ-20. F0.2\nX102.\nZ2.\n" + SLUTT, "fl");
  ok("dreiestål uten G1", k->pa(7, k->run.hits) == 1 && k->tatt() < 1);
  k = go(FL + "BOR Ø20" + SP + "G0 X0 Z5.\nZ-30. F0.1\nG0 Z5.\n" + SLUTT, "fl");
  ok("bor uten G1", k->pa(7, k->run.hits) == 1);
  k = go(FL + "CNMG 120408" + SP + "G0 X102. Z2.\nZ-20.\nX110.\nZ2.\n" + SLUTT, "fl");
  ok("utenfor emnet", k->run.hits.empty() && k->run.estHits.empty());
  k = go(FL + "STANGSTOPP" + SP + "G0 X0 Z0.\nG0 Z50.\n" + SLUTT, "fl");
  ok("stangstopp", k->run.hits.empty());
}
// Operasjonen slutter med mating og G28: kjøringen til referansepunktet er retretten. Uten den ble stålet snudd inn mot midten
static void hjem() {
  for (const char* H : {"G28 U0 W0\n", "G28 U0\nG28 W0\n"}) for (const char* T : {"CNMG 120408", "PCLNL 2525 CNMG 120408", "SLETTSTAL R0.8"}) {
    auto k = go(FL + T + SP + "G0 X90. Z2.\nG1 Z-20. F0.2\nX102.\n" + H + "M30\n%", "fl");
    near(std::string(T) + ", G28 etter mating: volum", k->tatt(), ring(100, 90, 20), 0.02 * ring(100, 90, 20));
    ok(std::string(T) + ", G28 etter mating: uten treff", k->run.hits.empty() && k->run.bodyHits.empty() && k->run.estHits.empty());
  }
  auto k = go(FL + "CCMT 09T304" + SP + "G0 X44. Z2.\nG1 Z-25. F0.1\nX38.\nG28 W0\nG28 U0\nM30\n%", "fl", {100, 60, 40});
  near("boring, G28 etter mating: volum", k->tatt(), ring(44, 40, 25), 0.03 * ring(44, 40, 25));
  // nullpunktet i innstillingene (X200.) ligger inne i et emne på Ø280: den første ilgangen sier da ingenting før den er fremme
  for (const char* T : {"STIKKSTAL B3", "AVSTIKK 3MM", "GJENGESTAL 60", "CNMG 120408", ""}) for (const char* H : {"", "G28 U0 W0\n"}) {
    auto inn = [&](const char* X) { return go(std::string("%\nO1\nG21 G40 G80 G97 G99\n") + H + "N1 T0101 (" + T + SP + "G0 X" + X + " Z-60.\nG1 X274. F0.1\nG0 X284.\nX300.\nZ200.\n" + SLUTT, "fl", {280, 150}); };
    k = inn("284.");
    ok(std::string("første ilgang til stort emne: ") + T, k->run.hits.empty() && k->run.bodyHits.empty(), std::to_string(k->run.hits.size()) + " treff");
    k = inn("270.");
    ok(std::string("første ilgang inn i stort emne: ") + T, !k->run.hits.empty() && k->m->steps[(size_t)k->run.hits[0]].line == (*H ? 6 : 5), std::to_string(k->run.hits.size()) + " treff");
  }
}
// Rett inn i X og rett ut igjen: platen går ut der den kom inn
static void innstikk() {
  for (const char* T : {"CNMG 120408", "WNMG 080408", "TNMG 160408", "RCMT 1204", "CCMT 09T304 BORESTANG"}) for (const char* d : {"84.", "68.", "60."}) {
    auto k = go(FL + T + SP + "G0 X104. Z-30.\nG1 X" + d + " F0.1\nG0 X104.\nX200.\nZ100.\n" + SLUTT, "fl", {100, 80});
    ok(std::string("rett inn til X") + d + " og rett ut: " + T, k->run.hits.empty(), std::to_string(k->run.hits.size()) + " treff");
    k = go(FL + T + SP + "G0 X104. Z-30.\nG1 X" + d + " F0.1\nG0 X104. W6.\nX200.\nZ100.\n" + SLUTT, "fl", {100, 80});
    ok(std::string("rett inn til X") + d + " og skrått ut gjennom veggen: " + T, k->pa(8, k->run.hits) == 1, std::to_string(k->run.hits.size()) + " treff");
  }
}
// Andre spindel: tallet for referansepunktet ligger på feil side av delen, og den første ilgangen går ikke gjennom den
static void annenSpindel() {
  const std::string H = "%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (", S = ")\nM902\nM302\nG97 S500 M303\n", F = ")\nM902\nM302\nG97 S500 M3\nG0 B180.\n";
  const Emne e{80, 60, 0, {}, 60};
  struct { const char* navn; std::string prg; double vol; bool treff; } T[] = {
    {"bor", H + "BOR D18" + S + "G0 X0. Z-5.\nG1 Z25. F0.1\nG0 Z-5.\n", 0, false},
    {"bor, X først", H + "BOR D18" + S + "G0 X0.\nG0 Z-5.\nG1 Z25. F0.1\nG0 Z-5.\n", 0, false},
    {"bor, for langt inn", H + "BOR D18" + S + "G0 X0. Z5.\nG1 Z25. F0.1\nG0 Z-5.\n", 0, true},
    {"dreiing", H + "CNMG 120408" + S + "G0 X70. Z-2.\nG1 Z20. F0.2\nX82.\nG0 Z-2.\n", ring(80, 70, 20), false},
    {"fresing", H + "PINNEFRES D10" + F + "G0 X40. Y0.\nZ-5.\nG94 G1 Z8. F200\nX0.\nG0 Z-5.\n", (20 * 10 + PI * 25) * 8, false}};
  for (auto& t : T) {
    auto k = go(t.prg + "G28 U0 W0\nM30\n%", "maz", e);
    ok(std::string("andre spindel, ") + t.navn + (t.treff ? ": treff" : ": uten treff"), k->run.hits.empty() != t.treff && k->run.bodyHits.empty());
    if (t.vol > 0) near(std::string("andre spindel, ") + t.navn + ": volum", k->tatt(), t.vol, 0.04 * t.vol);
  }
}
// Stikkstål som mater ut av sporet igjen: ilgangen etterpå går til neste sted og sier ingenting om hvor holderen er
static void stikkretning() {
  struct { const char* navn; const char* prg; double skal; Emne e; double vol; } T[] = {
    {"utvendig, mater ut", "G0 X104. Z-22.\nG1 X90. F0.1\nG1 X104.\nG0 X200. Z100.\n", 90, {}, ring(100, 90, 3)},
    {"utvendig, mater ut og ilgang i Z", "G0 X104.\nG0 Z-22.\nG1 X90. F0.1\nX104.\nG0 Z-25.\nG1 X90.\nX104.\nG0 Z50.\nX200.\n", 90, {}, ring(100, 90, 6)},
    {"innvendig, mater ut", "G0 X36. Z5.\nG0 Z-22.\nG1 X50. F0.1\nG1 X36.\nG0 Z5.\nG0 X200. Z100.\n", -90, {100, 60, 40}, ring(50, 40, 3)},
    {"plan, mater ut", "G0 X60. Z2.\nG1 Z-5. F0.1\nG1 Z2.\nG0 X200.\nZ100.\n", 0, {}, ring(63, 57, 5)}};
  for (auto& t : T) {
    auto k = go(FL + "STIKKSTAL B3 R0.1" + SP + t.prg + SLUTT, "fl", t.e, [](ToolDef& d) { d.ref = 0; d.src = 2; });
    near(std::string("stikkstål ") + t.navn + ": retning", k->run.shapes[0].beta * 180 / PI, t.skal, 1e-6);
    near(std::string("stikkstål ") + t.navn + ": volum", k->tatt(), t.vol, 0.05 * t.vol);
    ok(std::string("stikkstål ") + t.navn + ": uten treff", k->run.hits.empty());
  }
}
// Stikkstål målt i venstre eller høyre hjørne, B3 R0,4, med G41/G42 langs veggen: veggen skal stå der den er programmert
static void stikk() {
  for (int ref : {1, 2}) {
    const bool v = ref == 1;  // venstre vegg i Z-20, eller høyre i Z-10
    auto k = go(std::string("%\nO1\nG21 G40 G80\nN1 T0101 (GROOVE W3. R0.4)\nG97 S800 M3\nG0 X120. Z-15.\n") + (v ? "G41 G1 X104. Z-20." : "G42 G1 X104. Z-10.") + " F0.1\nX80.\nZ-15.\nG40 G0 X120.\nG0 Z5.\n" + SLUTT, "fl", {},
                [&](ToolDef& d) { d = fast(ToolDef::GROOVE, 0.4); d.w = 3; d.ref = ref; d.lc = 20; });
    const Solid e = solidAt(k->run, *k->m, (int)k->m->steps.size());
    const auto q = langsZ(e, 45);
    const std::string n = v ? "stikk, venstre hjørne: " : "stikk, høyre hjørne: ";
    ok(n + "ett spor", q.size() == 2);
    if (q.size() == 2) near(n + "veggen", v ? q[0][1] : q[1][0], v ? -20 : -10, 0.02);
    ok(n + "bunnen", e.has(39.9, 0, -15) && !e.has(40.1, 0, -15));
  }
}

// Ilgang med stikk- og gjengestål, og ståltyper uten oppgitt plate. Bare det som står inne i materialet skal meldes
static void ilgang() {
  struct { int ref; double z; bool treff; } S[] = {{1, -2, true}, {1, 0, false}, {1, 1, false}, {2, 1, true}, {2, 6.1, false}, {0, 1, true}, {0, 3.1, false}};
  for (auto& s : S) {
    auto k = go(FL + "GROOVE" + SP + "G0 X110. Z" + fmt(s.z) + "\nX80.\nG1 X70. F0.1\nG0 X110.\nG0 Z20.\n" + SLUTT, "fl", {}, [&](ToolDef& d) { d = fast(ToolDef::GROOVE, 0.4); d.w = 6; d.ref = s.ref; d.lc = 20; });
    ok("stikk B6 i ilgang, hjørne " + std::to_string(s.ref) + ", Z" + fmt(s.z), (k->run.hits.size() == 1) == s.treff && k->run.hits.size() < 2, std::to_string(k->run.hits.size()) + " treff");
  }
  for (const char* T : {"STIKKSTAL B3 R0.2", "GJENGESTAL 60", "CNMG 120404", "0.2 RAD. 55-DEG. DIAMOND", ""}) {
    auto k = go(FL + T + SP + "G0 X110. Z5.\nX90.\nZ-20.\nG1 X88. F0.1\nG0 X110.\n" + SLUTT, "fl");
    ok(std::string("ilgang 5 mm inne i materialet: ") + T, k->pa(8, k->run.hits) == 1);
    k = go(FL + T + SP + "G0 X110. Z5.\nX100.5\nZ-20.\nG1 X98. F0.1\nG0 X110.\n" + SLUTT, "fl");
    ok(std::string("ilgang like utenfor emnet: ") + T, k->run.hits.empty());
  }
}

// Et verktøy uten kommentar som bare går i senter, er et bor: opp og ned i sitt eget hull er ikke treff, men ilgang rett inn er det
static void ukjentBor() {
  const auto a = go(FL + SP + "G0 X0. Z5.\nG83 Z-30. R-3. Q6000 F0.12\nG80\nG0 Z50.\n" + SLUTT, "fl");
  ok("ukjent bor i eget hull", a->run.hits.empty() && a->run.estHits.empty(), std::to_string(a->run.hits.size()) + " og " + std::to_string(a->run.estHits.size()));
  const auto b = go(FL + SP + "G0 X0. Z5.\nG1 Z-10. F0.1\nG0 Z5.\nZ-14.\n" + SLUTT, "fl");
  ok("ukjent bor i ilgang 4 mm inn i bunnen", b->pa(9, b->run.hits) == 1 && b->run.hits.size() == 1, std::to_string(b->run.hits.size()));
  // Roterende bor der målet i kommentaren er usikkert: spissen etterlater en kjegle, og veien ut av den er ikke et treff
  for (const char* T : {"DRILL 6.8", "DRILL 12", "TAPPEBOR", "CENTER DRILL"}) for (const char* G : {"G81 X0. Y0. Z-20. R3. F200\nG80\n", "G83 X0. Y0. Z-20. R3. Q5. F200\nG80\n", "G73 X0. Y0. Z-20. R3. Q5. F200\nG80\n", "G0 Z3.\nG1 Z-20. F200\nG0 Z5.\n"}) {
    const std::string M = std::string("%\nO1\nG21 G90 G94 G40 G80\nN1 T01 T02 M6 (") + T + ")\nM200\nG17\nG97 S800 M3\nG0 B0. C0. X0. Y0. Z5.\n" + G;
    const auto c = go(M + "G0 Z50.\n" + SLUTT, "maz", {60, 60});
    ok(std::string(T) + ", " + std::string(G).substr(0, 3) + ": ingen treff på vei ut", c->run.hits.empty() && c->tatt() > 1, std::to_string(c->run.hits.size()) + " treff");
    const auto d = go(M + "G0 Z5.\nX30.\nZ-10.\n" + SLUTT, "maz", {60, 60});
    ok(std::string(T) + ", " + std::string(G).substr(0, 3) + ": ilgang ned i fullt emne", d->run.hits.size() == 1, std::to_string(d->run.hits.size()) + " treff");
  }
  // i et stort emne er rutene over en halv millimeter. Det som prøves, skal likevel ikke være større enn hullet
  for (const char* T : {"", "BOR", "SENTERBOR"}) {
    const Emne stort{300, 150};
    auto k = go(FL + T + SP + "G0 X0. Z5.\nG83 Z-30. R-3. Q6000 F0.12\nG80\nG0 Z50.\n" + SLUTT, "fl", stort);
    ok(std::string("stort emne, eget hull: ") + T, k->run.hits.empty() && k->run.bodyHits.empty(), std::to_string(k->run.hits.size()) + " treff");
    k = go(FL + T + SP + "G0 X0. Z5.\nG1 Z-10. F0.1\nG0 Z5.\nZ-14.\n" + SLUTT, "fl", stort);
    ok(std::string("stort emne, ilgang 4 mm inn i bunnen: ") + T, k->pa(9, k->run.hits) == 1 && k->run.hits.size() == 1, std::to_string(k->run.hits.size()) + " treff");
  }
}

// Gjengestål inn i bakkene meldes som et vanlig stål
static void gjenge() {
  Emne e{60, 80}; e.kjoks.on = true; e.kjoks.setSize(10); e.kjoks.setJaw(0); e.kjoks.z = -40;
  auto R = [](ToolDef& d) { d.R = 0.1; d.known = true; };
  auto k = go(FL + "GJENGESTAL 60" + SP + "G0 X70. Z5.\nX58.\nG32 Z-45. F2.\nG0 X70.\nZ5.\n" + SLUTT, "fl", e, R);
  ok("gjenge 5 mm inn i bakkene", k->pa(8, k->run.fixHits) > 0);
  k = go(FL + "GJENGESTAL 60" + SP + "G0 X70. Z5.\nX58.\nG32 Z-25. F2.\nG0 X70.\nZ5.\n" + SLUTT, "fl", e, R);
  ok("gjenge foran bakkene", k->run.fixHits.empty() && k->run.hits.empty());
}

// Ned og opp langs aksen skal gi samme hull som den samme bevegelsen med en ørliten skråning, som regnes med tette avtrykk
static void langsAksen() {
  auto T = [](int slag, double R, double cr, double w, double lc) { ToolDef d = fast(slag, R); d.cr = cr; d.w = w; d.lc = lc; return d; };
  struct { const char* navn; ToolDef d; } A[] = {{"T-sporfres", T(ToolDef::TSLOT, 8, 0, 5, 0)}, {"T-sporfres R0,5", T(ToolDef::TSLOT, 8, 0.5, 5, 0)}, {"endefres R2", T(ToolDef::ENDMILL, 8, 2, 0, 30)}, {"lollipop", T(ToolDef::LOLLI, 8, 0, 0, 0)}};
  const std::string H = "%\nO1\nG21 G90 G94 G40 G80 G49 G69\nN1 T03 T04 M6 (X)\nM200\nG53 B0.\nG10.9 X0\nG54 G17\nG97 S4000 M3\nG0 X0. Y25. C0. Z5.\n";
  auto vol = [&](const ToolDef& t, const char* p) { return go(H + p + SLUTT, "maz", {}, [&](ToolDef& d) { d = t; })->tatt(); };
  for (auto& q : A) {
    const double a = vol(q.d, "G1 Z-20. F200\n"), b = vol(q.d, "G1 Z-20. X0.02 F200\n"), c = vol(q.d, "G0 Y80.\nZ-20.\nG1 Y25. F200\nG1 Z0.\n"), d = vol(q.d, "G0 Y80.\nZ-20.\nG1 Y25. F200\nG1 X0.02 Z0.\n");
    near(std::string(q.navn) + " ned", a, b, 0.015 * b); near(std::string(q.navn) + " opp", c, d, 0.015 * d);
  }
  // rett langs aksen er lollipopen én form. Delt i korte biter tok den over tjue ganger så lang tid som en endefres
  std::string P; for (int i = 0; i < 40; i++) P += "G0 X" + fmt(40 * std::cos(i * 0.157), 3) + " Y" + fmt(40 * std::sin(i * 0.157), 3) + " Z5.\nG1 Z-50. F800\n";
  auto tid = [&](int slag) { const clock_t t0 = clock(); vol(T(slag, 4, 0, 0, 60), P.c_str()); return (double)(clock() - t0) / CLOCKS_PER_SEC; };
  const double lol = tid(ToolDef::LOLLI), ende = tid(ToolDef::ENDMILL);
  ok("lollipop langs aksen går fort", lol < 8 * ende + 0.05, fmt(lol, 3) + " s mot " + fmt(ende, 3) + " s");
}

// Hele hull med sirkelinterpolasjon, der fresen er større enn radien den går i: ytterkanten skal ikke ha hakk i knekkene
static void bue() {
  const std::string H = "%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (PINNEFRES D";
  struct { double D, r; } A[] = {{4, 1}, {6, 1}, {6, 3}, {6, 10}, {8, 25}, {12, 25}, {16, 6}};
  for (auto& q : A) {
    auto k = go(H + fmt(q.D) + ")\nM200\nG10.9 X0\nG97 S5000 M3\nG94 G17\nG0 B0. C0.\nG0 X" + fmt(q.r) + " Y0. Z5.\nG1 Z-10. F100\nG3 X" + fmt(q.r) + " Y0. I-" + fmt(q.r) + " J0.\nG0 Z50.\n" + SLUTT, "maz", {80, 40});
    const double ut = q.r + q.D / 2, inn = std::max(0.0, q.r - q.D / 2), skal = PI * (ut * ut - inn * inn) * 10;
    near("sirkel r" + fmt(q.r) + " med Ø" + fmt(q.D), k->tatt(), skal, 0.01 * skal);
  }
}

// Forslag til emne: avstikkingen er baksiden av delen, og et bor viser lengden når programmet ellers bare planer
static void forslag() {
  const std::string H = "%\nO1\nG21 G40 G80 G97 G99\nT0101 (CNMG 120408)\nG96 S200 M3\n", P = "G0 X44. Z0.\nG1 X-1.6 F0.2\nG0 Z2.\n", D = "X36.\nG1 Z-52. F0.25\nG0 X44. Z5.\n", K = "T0303 (GROOVE 3. WIDE)\nG0 X44. Z-50.\nG1 X-0.5 F0.08\nG0 X44.\n";
  auto g = [&](const std::string& p) { auto k = go(p + SLUTT, "fl", {}, {}, false); return guessStock(*k->m, &k->run.defs); };
  for (bool kapp : {false, true}) { const auto e = g(H + P + D + (kapp ? K : "")); const std::string n = kapp ? "emne med avstikking: " : "emne: "; near(n + "forkant", e.z, 1, 0.01); near(n + "lengde", e.l, 58, 0.01); near(n + "diameter", e.d, 44, 0.01); }
  { const auto e = g(H + "G0 X44. Z1.\nG1 X-1.6 F0.2\nG0 Z2.\nX44.\nZ0.\nG1 X-1.6\nG0 Z2.\n" + D + K); near("planing i to kutt: forkant", e.z, 2, 0.01); }
  { const auto e = g("%\nO1\nG21 G40 G80 G97 G99\nT0303 (GROOVE 3. WIDE)\nG97 S500 M3\nG0 X44. Z-10.\nG1 X-0.5 F0.08\nG0 X44.\n"); ok("bare avstikking: forkanten følger den", e.z > -10.1 && e.z < -8.9, fmt(e.z, 2)); }
  { const auto e = g(H + P + "T0202 (BOR D20)\nG97 S500 M3\nG0 X0 Z5.\nG1 Z-40. F0.1\nG0 Z5.\n"); near("planing og boring: lengde", e.l, 46, 0.01); }
  { const auto e = g(H + P + "T0202 (BOR D10)\nG97 S1500 M3\nG0 X30. Z5. C0.\nG1 Z-25. F0.1\nG0 Z5.\n"); near("planing og hull utenfor senter: lengde", e.l, 31, 0.01); }
  // nullpunktet bak på delen: emnet går bak til Z0. Uten planing er forkanten ukjent, og da er 50 mm et bedre forslag enn 5
  { const auto e = g(H + "G0 X44. Z60.\nG1 X-1.6 F0.2\nG0 X36.\nG1 Z10.\nG0 X44.\nZ65.\n"); near("Z0 bak på delen: lengde", e.l, 66, 0.01); }
  { const auto e = g(H + "G0 X36. Z65.\nG1 Z10. F0.2\nG0 X44.\nZ65.\n"); near("Z0 bak på delen, ingen planing: lengde", e.l, 50, 0.01); }
}

// Sjekkpunktene skal ligge der arbeidet er, og et hopp skal gi samme emne som å regne fra starten
static void sjekkpunkt() {
  std::string p = "%\nO1\nG21 G90 G94 G40 G80\nN1 T01 T02 M6 (ENDEFRES D50)\nM200\nG10.9 X0\nG54 G17\nG97 S4000 M3\nG0 B0. C0. X0. Y0. Z100.\nG1 Z90. F9000\n";
  const int LETT = 3000, TUNG = 240;
  for (int i = 0; i < LETT; i++) p += i & 1 ? "X0.\n" : "X1.\n";
  for (int i = 0; i < TUNG; i++) p += "X" + std::string(i & 1 ? "-" : "") + "120. Y" + fmt(i % 20 * 5 - 50) + " Z-" + fmt(20 + i * 0.05) + "\n";
  auto k = go(p + "G0 Z100.\n" + SLUTT, "maz", {150, 60});
  const auto& ck = k->run.ck; const int N = (int)k->m->steps.size();
  ok("sjekkpunkter", !ck.empty() && ck.size() <= 16 && ck[0].first == 0, std::to_string(ck.size()));
  int hull = 0;  // flest tunge steg uten sjekkpunkt
  for (size_t i = 0; i < ck.size(); i++) { ok("sjekkpunktene er i rekkefølge", i == 0 || ck[i].first > ck[i - 1].first); hull = std::max(hull, (i + 1 < ck.size() ? ck[i + 1].first : N) - std::max(ck[i].first, N - TUNG)); }
  ok("sjekkpunkter i den tunge delen", hull < TUNG / 2, std::to_string(hull) + " tunge steg uten");
  Solid fra = k->run.start; solidAdvance(k->run, *k->m, fra, 0, N - TUNG / 3);
  near("hopp midt i den tunge delen", solidAt(k->run, *k->m, N - TUNG / 3).volume(), fra.volume(), 0.5);
}

// Programmet kan beholde emnet når solidKey er lik før og etter en endring. Da må alt som er regnet, være likt også
static void beholdes() {
  const std::string MAZ = "%\nO1\nG21 G90 G94 G40 G80\nN1 T01.01 M6 (CNMG 120408)\nG10.9 X1\nM202\nG53 B90.\nG54 G18\nG92 S3000 R1\nG96 S200 M203\nG95\nG0 X102. Z2.\nG1 Z-30. F0.3\nG0 X104. Z2.\nX90.\n"
                          "G1 G42 X96. F0.15\nZ-10.\nG2 X100. Z-12. R2.\nG40 G1 X106.\nG0 Z5.\nG0 G53 X0.\nM205\nN2 T02.01 M6 (GJENGETAPP M10X1.5)\nM200\nG53 B0.\nG94 G17\nG97 S300 M3\nG0 X0. Y0. C0. Z10.\nG84 Z-20. R3. F1.5\n"
                          "G80\nX30. C30.\nG84 Z-15. R3. F450.\nG80\nG0 Z50.\nN3 T03.01 M6 (PINNEFRES D12)\nG97 S4000 M3\nG0 X0. Y-60. C0. Z5.\nZ-4.\nG1 G41 X10. D3 F600.\nY40.\nG40 X40.\nG0 Z50.\nM30\n%\n";
  const std::string FL = "%\nO1\nG21 G40 G80 G97 G99\nT0101 (CNMG 120408)\nG97 S500 M3\nG0 X102. Z2.\nG1 Z-20. F0.2\nG0 X104. Z3.\nT0202 (GJENGESTAL 60 GRADER)\nG97 S400 M3\nG0 X104. Z5.\nG92 X99. Z-15. F2.\nX98.\nG0 Z20.\n"
                         "T0303 (BOR D20)\nG97 S800 M3\nG0 X0 Z5.\nG83 Z-30. Q5000 F0.1\nG80\nM30\n%\n";
  int like = 0, ulike = 0;
  for (const char* c : {"maz", "fl"}) {
    const auto L0 = splitLines(c[0] == 'm' ? MAZ : FL);
    auto kjor = [&](const std::vector<std::string>& l, bool regn) { std::string t; for (auto& x : l) t += x + "\n"; auto k = go(t, c, {}, {}, regn); k->run.path = solidPath(*k->m); k->run.key = solidKey(k->run, ""); return k; };
    const auto fas = kjor(L0, true);
    for (size_t i = 2; i + 2 < L0.size(); i++) for (int e = 0; e < 6; e++) {
      auto L = L0; std::string& x = L[i];
      auto tall = [&](char b) { const size_t q = x.find(b); if (q == std::string::npos || q + 1 >= x.size() || !(isDig(x[q + 1]) || x[q + 1] == '-') || x.find('(') < q) return false; x.insert(q + (x[q + 1] == '-' ? 2 : 1), "1"); return true; };
      if (e == 0) x += " (KONTROLL)"; else if (e == 1) L.insert(L.begin() + (long)i, {"", "(NY LINJE)"}); else if (e == 2) { if (!tall('F')) continue; } else if (e == 3) { if (!tall('S')) continue; } else if (e == 4) { if (!tall('X')) continue; } else if (!tall('Z')) continue;
      const auto q = kjor(L, false); const std::string hva = std::string(c) + " linje " + std::to_string(i + 1) + " endring " + std::to_string(e);
      if (q->run.key != fas->run.key) { ulike++; ok(hva + ": kommentaren gjelder ikke verktøyet", e > 1 || x.find(" (KONTROLL)") == std::string::npos || L0[i].find('T') != std::string::npos || (i > 0 && L0[i - 1].find('T') != std::string::npos) || L0[i + 1].find('T') != std::string::npos); continue; }
      like++; ok(hva + ": flyttet, men nøkkelen er lik", e < 4);
      if (e < 2 && (i + (size_t)e) % 8) continue;  // kommentarer: et utvalg er nok
      const auto n = kjor(L, true);
      ok(hva + ": samme emne", n->run.vol == fas->run.vol && n->run.cut == fas->run.cut && n->run.mark == fas->run.mark && n->run.hits == fas->run.hits && n->run.bodyHits == fas->run.bodyHits && n->tatt() == fas->tatt());
    }
    auto k = kjor(L0, false); const uint64_t f = solidKey(k->run, ""); ok("annet emne", solidKey(k->run, "D") != f);
    k->run.defs[0].R += 0.1; ok("annet verktøy", solidKey(k->run, "") != f);
  }
  ok("endringer som beholder emnet, og som ikke gjør det", like > 60 && ulike > 20, std::to_string(like) + " og " + std::to_string(ulike));
}

int main() {
  plate(); overSenter(); bor(); tapp(); maalPaaDelen(); glemtG1(); hjem(); innstikk(); annenSpindel(); stikkretning(); stikk(); ilgang(); ukjentBor(); gjenge(); langsAksen(); bue(); forslag(); sjekkpunkt(); beholdes();
  std::printf("%d kontroller, %d feil\n", antall, feil);
  return feil != 0;
}
