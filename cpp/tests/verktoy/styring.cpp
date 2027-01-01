// styring: reglene i styringen som JavaScript-versjonen ikke har. Posisjoner, tider og turtall er regnet for hånd.
// Kilden er EIA-håndboken til Mazatrol Matrix der ikke annet er sagt.
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "engine/analyze.h"
#include "engine/machine.h"
#include "ui/cutsim.h"
using namespace nc;

static int feil = 0, antall = 0;
static void ok(bool b, const std::string& hva) { antall++; if (!b) { feil++; std::printf("FEIL %s\n", hva.c_str()); } }
static void lik(double fikk, double skal, const std::string& hva, double tol = 1e-3) { ok(std::fabs(fikk - skal) <= tol, hva + ": " + fmt(fikk, 5) + ", skal være " + fmt(skal, 5)); }

struct Ut {
  Doc d; std::unique_ptr<Machine> m;
  const Step& steg(int linje, int nr = 0) const {  // steg nummer nr fra linjen (fra 1). Negativt nr teller bakfra
    static const Step tom;
    std::vector<const Step*> v;
    for (auto& s : m->steps) if (s.line == linje - 1) v.push_back(&s);
    const int k = nr < 0 ? (int)v.size() + nr : nr;
    if (k < 0 || k >= (int)v.size()) { ok(false, "mangler steg på linje " + std::to_string(linje)); return tom; }
    return *v[(size_t)k];
  }
  int antall(int linje) const { int n = 0; for (auto& s : m->steps) n += s.line == linje - 1; return n; }
  V3 slutt(const Step& s) const { return {m->pts[(size_t)s.b * 3], m->pts[(size_t)s.b * 3 + 1], m->pts[(size_t)s.b * 3 + 2]}; }
  bool sier(const std::string& t) const { for (auto& p : m->probs) if (p.msg.find(t) != std::string::npos) return true; return false; }
  bool harFeil() const { for (auto& p : m->probs) if (p.sev != "info") { std::printf("  %s: %s\n", p.sev.c_str(), p.msg.c_str()); return true; } return false; }
  double var(const std::string& k) const { return m->valueAt(k, 1 << 30); }
  double pause() const { double t = 0; for (auto& e : m->events) if (e.kind == TK_DWELL) t += e.sec; return t; }
};
static std::unique_ptr<Ut> go(const std::string& ctl, const std::string& t, Opt o = Opt()) {
  auto r = std::make_unique<Ut>();
  static long long ver = 1;
  r->d.id = 1; r->d.ver = ver++; r->d.ctl = ctl; r->d.lathe = true; r->d.lines = splitLines(t);
  o.tm = timeDefaults(ctl);
  r->m = std::make_unique<Machine>(std::vector<const Doc*>{&r->d}, 1, o);
  r->m->run(); r->m->finish();
  return r;
}
static void sted(const Ut& u, const Step& s, double x, double y, double z, const std::string& hva) {  // X i radius
  const V3 p = u.slutt(s);
  ok(std::fabs(p[0] - x) < 2e-3 && std::fabs(p[1] - y) < 2e-3 && std::fabs(p[2] - z) < 2e-3, hva + ": slutter i " + fmt(p[0]) + " " + fmt(p[1]) + " " + fmt(p[2]) + ", skal være " + fmt(x) + " " + fmt(y) + " " + fmt(z));
}
static Opt uten() { Opt o; o.calc = false; return o; }  // tall uten desimalpunkt er i µm
static const std::string MAZ = "G21 G90 G94 G17\nT1 M6\nM200\nG97 S500 M3\n";  // linje 1–4

static void gjenging() {
  // F er stigningen også i G94/G98: 1,25 mm · 500 o/min = 625 mm/min, 22 mm ned tar 2,112 s
  auto u = go("maz", MAZ + "G0 X0. Y0. Z50.\nG84 Z-20. R2. F1.25\nG80\nM30");
  lik(u->steg(6, 1).rate, 625, "G84 i G94 på Integrex, ned"); lik(u->steg(6, 2).rate, 625, "G84, opp"); lik(u->steg(6, 1).dt * 60, 2.112, "G84, tid ned");
  u = go("maz", MAZ + "G0 X0. Y0. Z50.\nG84 Z-20. R2. F300. H0\nG80\nM30"); lik(u->steg(6, 1).rate, 300, "G84 med H0 er ikke synkron");
  u = go("maz", MAZ + "G0 X0. Y0. Z50.\nG84.2 Z-20. R2. F1.25 H0\nG80\nM30"); lik(u->steg(6, 1).rate, 625, "G84.2");
  u = go("maz", MAZ + "G0 X0. Y0. Z50.\nG284.2 Z-20. R-5. F625.\nG95 G284.2 Z-20. R-5. F1.25\nG80\nM30"); lik(u->steg(6, 1).rate, 625, "G284.2 i G94 er mm/min"); lik(u->steg(7, 1).rate, 625, "G284.2 i G95");
  u = go("fl", "G21 G98\nT0101\nG97 S500 M3\nG0 X0. Z5.\nG84 Z-20. R-3. F625.\nG80\nM30"); lik(u->steg(5, 1).rate, 625, "G84 i G98 på Fanuc er mm/min");
  // 300 mm finnes ikke som stigning: da er F mm/min, slik bokens egne eksempler er skrevet (G84 Z-90. R3. F250 M03)
  u = go("maz", MAZ + "G0 X0. Y0. Z50.\nG84 Z-20. R2. F625.\nG80\nM30"); lik(u->steg(6, 1).rate, 625, "G84 med mm/min i G94 på Integrex"); lik(u->steg(6, 1).dt * 60, 2.112, "G84 med mm/min, tid ned");
  u = go("maz", "G20 G90 G94 G17\nT1 M6\nM200\nG97 S500 M3\nG0 X0. Y0. Z2.\nG84 Z-1. R0.1 F0.05\nG84 Z-1. R0.1 F25.\nG80\nM30"); lik(u->steg(6, 1).rate, 25, "G84 i tommer, stigning"); lik(u->steg(7, 1).rate, 25, "G84 i tommer per minutt");
  // synkron gjenging starter spindelen selv, og da gjelder det veien opp også
  for (const char* c : {"maz", "fl", "ntx"}) { u = go(c, "G21\nT1 M6\nS500\nG0 X0. Z5.\n" + std::string(c[0] == 'm' ? "G95 G90 G17 " : "G99 ") + "G84 Z-20. R2. F1.25\nG80\nM30"); ok(!u->sier("ingen spindel går"), std::string(c) + ": G84 uten M3 varsler ikke"); }
  // en målesonde står stille, og den skal ikke skjule at et senere verktøy mangler M3
  for (std::string F : {"1", ""}) { u = go("maz", MAZ + "M5\nT99 M6\nM19\nG0 X0. Y0. Z5.\nG1 Z2. F1000\nG31 Z-10. F200\nG0 Z50.\nT2 M6\nG0 X5.\nG1 Z-2." + (F.empty() ? "" : " M3") + "\nM30"); ok(u->sier("ingen spindel går") == F.empty(), "måling med G31, og M3 etterpå: " + F); }
  for (const char* c : {"fl", "maz"}) {
    const bool m = std::string(c) == "maz";
    const std::string H = m ? "G21 G90 G94 G18\nG97 S500 M203\nG0 X32. Z2.\n" : "G21 G98\nG97 S500 M3\nG0 X32. Z2.\n";
    u = go(c, H + (m ? "G292" : "G92") + " X29. Z-30. F1.5\nG0 X40.\nG1 Z0. F100.\nM30");
    lik(u->steg(4, 1).rate, 750, std::string(c) + ": gjenge med G92/G292 per minutt"); lik(u->steg(6).rate, 100, std::string(c) + ": mating etter gjengen");
    u = go(c, H + "G33 Z-30. F1.5\nM30"); lik(u->steg(4).rate, 750, std::string(c) + ": G33 per minutt");
    u = go(c, H + "G1 Z1. F100.\nG33 Z-30. E1.5\nG1 X40.\nM30"); lik(u->steg(5).rate, 750, std::string(c) + ": stigning med E"); lik(u->steg(6).rate, 100, std::string(c) + ": F etter E"); ok(!u->harFeil(), "E gir ingen melding");
  }
  u = go("fl", "G21 G98\nG97 S500 M3\nG0 X32. Z2.\nG76 P010060 Q50 R0.02\nG76 X28.16 Z-30. P920 Q200 F1.5\nM30"); lik(u->steg(5, 1).rate, 750, "G76 i G98");
}
static void tid() {
  // Planing med G96 S200 F0.2 fra Ø100 til senter, høyst 3000 o/min. Under Ø21,2207 står turtallet på 3000.
  // Innenfor: 10,6103 mm / 600 mm/min = 1,0610 s. Utenfor: pi/(200·1000·0,2)·(50² - 10,6103²) min = 11,2505 s. Sum 12,3115 s.
  auto u = go("fl", "G21 G99\nT0101\nG50 S3000\nG96 S200 M3\nG0 X100. Z0.\nG1 X0. F0.2\nG0 Z5.\nG1 X100.\nM30");
  const double grense = 200000 / PI / 3000, inne = grense / 2 / 600 * 60, ute = PI / (200000 * 0.2) * (2500 - grense * grense / 4) * 60;
  lik(inne + ute, 12.3115, "håndregningen", 1e-4);
  lik(50 / u->steg(6).rate * 60, inne + ute, "planing inn", 1e-6); lik(50 / u->steg(8).rate * 60, inne + ute, "planing ut", 1e-6);
  lik(u->steg(6).rpm * 0.2, u->steg(6).rate, "turtallet passer til hele steget", 1e-6);
  u = go("fl", "G21 G99\nT0101\nG50 S3000\nG96 S200 M3\nG0 X50. Z0.\nG1 Z-30. F0.2\nM30"); lik(u->steg(6).rpm, 200000 / PI / 50, "lengdedreiing", 1e-6);
  Opt o; o.ck.smax[1] = 2500;  // høyeste turtall i steget kontrolleres, ikke snittet
  ok(go("fl", "G21 G99\nT0101\nG50 S3000\nG96 S200 M3\nG0 X100. Z0.\nG1 X0. F0.2\nM30", o)->sier("Turtallet når 3000"), "turtallet i senter mot det maskinen går");
  // pause: 3 omdreininger ved 500 o/min er 0,36 s. Sekunder i G94 og på andre maskiner
  lik(go("maz", "G21 G90 G95\nM202\nG97 S500 M203\nG4 X3.\nM30")->pause(), 0.36, "G4 i G95"); lik(go("maz", "G21 G90 G95\nM202\nG97 S500 M203\nG4 P3000\nM30")->pause(), 0.36, "G4 P i G95");
  lik(go("maz", MAZ + "G4 X3.\nM30")->pause(), 3, "G4 i G94"); lik(go("maz", "G21 G90 G95\nG4 X3.\nM30")->pause(), 3, "G4 uten spindel"); lik(go("fl", "G21 G99\nG97 S500 M3\nG4 X3.\nM30")->pause(), 3, "G4 på Fanuc");
  lik(go("maz", "G21 G90 G95 G17\nG97 S500 M3\nG0 X0. Y0. Z50.\nG82 Z-5. R2. P1000 F0.1\nM30")->pause(), 0.12, "P i G82 i G95"); lik(go("maz", "G21 G90 G95 G17\nG97 S500 M3\nG0 X0. Y0. Z50.\nG84 Z-5. R2. P1000 F1.\nM30")->pause(), 1, "P i G84 er alltid tid");
  // rundakse: F er grader per minutt, og en grad regnes som en mm sammen med en lineær akse (7-4)
  for (const char* x : {"0.", "10.", "100."}) {
    u = go("maz", MAZ + "G10.9 X1\nG0 X" + x + " Y0. Z0. C0.\nG1 C180. F720.\nC360. Z-180.\nM30");
    lik(u->steg(7).dt * 60, 15, std::string("C180 med F720 på X") + x, 0.02); lik(u->steg(8).dt * 60, 15 * std::sqrt(2.0), std::string("C og Z på X") + x, 0.05);
  }
  lik(go("maz", MAZ + "G0 X50. Y0. Z0. C0.\nG7.1 C50.\nG1 C90. F500.\nM30")->steg(7).rate, 500, "G7.1: F på overflaten");
  // G92 C gir C et nytt navn, og aksen står stille
  lik(go("maz", MAZ + "G0 X50. Z0. C0.\nG92 C3600.\nG0 X52.\nM30")->steg(7).dt, go("maz", MAZ + "G0 X50. Z0. C0.\nM8\nG0 X52.\nM30")->steg(7).dt, "ilgang etter G92 C", 1e-9);
  // G7.1 rett etter G0 til mer enn 180 grader: C går den programmerte veien videre derfra, ikke en hel runde
  { const double g = 25 * PI / 180;
    lik(go("maz", MAZ + "G0 X50. Y0. Z0. C0.\nG0 C190.\nG7.1 C50.\nG1 C200. F500.\nM30")->steg(8).len, 10 * g, "G7.1 etter G0 C190", 0.05);
    lik(go("maz", MAZ + "G0 X50. Y0. Z0. C0.\nG0 C-190.\nG7.1 C50.\nG1 C-200. F500.\nM30")->steg(8).len, 10 * g, "G7.1 etter G0 C-190", 0.05);
    lik(go("maz", MAZ + "G0 X50. Y0. Z0. C0.\nG0 C190.\nG7.1 C50.\nG1 Z-1. F100.\nM30")->steg(8).dt * 60, 0.6, "G7.1 etter G0 C190: bare Z går", 0.01);
    lik(go("maz", MAZ + "G0 X50. Y0. Z0. C0.\nG7.1 C50.\nG1 C350. F500.\nM30")->steg(7).len, 350 * g, "G7.1 fra C0 til C350", 0.05);
    lik(go("maz", MAZ + "G0 X50. Y0. Z0. C0.\nG0 C350.\nG1 C10. F500.\nM30")->steg(7).len, 20 * g, "uten G7.1: korteste vei", 0.05); }
  // G93: 1/min for en linje, fart delt på radien for en bue (7-14). F gjelder bare blokken
  u = go("maz", MAZ + "G10.9 X0\nG0 X0. Y0. Z0.\nG93 G1 X10. F5.\nG2 X30. Y20. R20. F5.\nG1 X40.\nG94 G1 X50. F100.\nM30");
  lik(u->steg(7).dt * 60, 12, "G93, linje", 0.01); lik(u->steg(8).rate, 100, "G93, bue"); lik(u->steg(9).rate, 0, "G93 uten F"); ok(u->sier("uten F"), "G93 uten F meldes"); lik(u->steg(10).rate, 100, "G94 etter G93");
}
static void bevegelser() {
  // H i M98 er blokknummeret, ikke C-aksen
  auto u = go("qt", "T0101\nG97 S500 M3\nG0 X50. Z2.\nM98 H100\nG0 X60.\nM30\nN100 G1 Z-5. F0.1\nM99");
  ok(u->antall(4) == 0 && u->steg(7).C == 0 && !u->steg(7).mill, "M98 H100 dreier ikke C"); sted(*u, u->steg(7), 25, 0, -5, "etter M98 H100");
  u = go("qt", "T0101\nG0 X50. Z2.\nG0 H90.\nM30"); lik(u->steg(3).C, 90, "H alene er inkrementell C");
  u = go("ntx", "T1 M6\nG0 X50. Z2.\nG43.1 H5.\nG43.5 H1.\nG44 H1.\nG0 X60.\nM30"); lik(u->steg(6).C, 0, "H i G43.1, G43.5 og G44");
  // G112 går til den andre kanalen, og G113 er ikke G13.1
  u = go("maz", "G21 G90 G94 G17\nT1 M6\nM200\nG97 S3000 M3\nG0 X30. Z0. C0.\nG112 L2 M203 S500\nG0 C90.\nG113\nG1 Z-5. F100.\nM30");
  sted(*u, u->steg(9), 0, 15, -5, "C90 etter G112"); lik(u->steg(9).S, 3000, "S etter G112");
  u = go("fl", "G98\nM13\nG0 X100. Z2. C0.\nG112\nG1 C5. F100.\nG113\nM30"); sted(*u, u->steg(5), 50, 5, 2, "G112 på Fanuc er polar interpolasjon");
  // akseord som ikke er bevegelser
  u = go("maz", MAZ + "G0 X100. Z50.\nG110 X2 C2\nG22 X-200. Y-50. Z-300. I200. J50. K0.\nG92.5 X0 Y0 R30.\nG51.1 X0.\nG50.1 X0.\nG0 X100.\nM30");
  for (int l = 6; l < 11; l++) ok(u->antall(l) == 0, "ingen bevegelse på linje " + std::to_string(l));
  sted(*u, u->steg(11), 50, 0, 50, "etter G110, G22 og G50.1"); ok(u->sier("G92.5"), "G92.5 meldes");
  // M97 uten P: makroavbrudd av
  u = go("maz", "M96 P9000\nG0 X20.\nM97\nG0 X30.\nM30\nO9000\nM99"); ok(!u->harFeil(), "M97 uten P"); sted(*u, u->steg(4), 15, 0, 200, "etter M97");
  // G4 U: ikke andre spindel
  u = go("maz", "T1 M6\nM202\nG97 S500 M203\nG0 X50. Z2.\nG4 U1.\nG0 X60.\nM30"); sted(*u, u->steg(6), 30, 0, 2, "etter G4 U1."); lik(u->steg(6).C, 0, "C etter G4 U1.");
  // G28 B0 gir B i referansestilling. Er B ukjent, er den fortsatt det
  u = go("maz", "T1 M6\nG0 B90.\nG0 X100. Z50.\nG91 G28 B0.\nG90 G0 X50.\nM30"); lik(u->steg(5).B, 0, "B etter G28 B0.");
  ok(isNil(go("maz", "G91 G28 B0.\nG90 G0 X50.\nM30")->steg(2).B), "G28 B0. før B er kjent");
  // M99 P i hovedprogrammet hopper framover (Fanuc). Bakover er det en løkke uten ende
  u = go("fl", "T0101\nG0 X20. Z2.\nM99 P50\nG0 X99.\nN50 G0 X30.\nM30"); ok(u->antall(4) == 0 && u->antall(5) == 1, "M99 P50 i hovedprogrammet");
  u = go("fl", "N10 G0 X20. Z2.\nM99 P10\nM30"); ok(u->antall(1) == 1 && u->m->done, "M99 P bakover slutter"); ok(go("fl", "G0 X20.\nM99 P7\nM30")->sier("finner ikke N7"), "M99 P uten blokk");
  // T0000 slår bare av korreksjonen
  u = go("fl", "T0101\nG0 X50. Z2.\nT0000\nG0 X60.\nM30"); ok(u->m->tools.size() == 1 && u->steg(4).T == 1, "T0000");
}
static void geometri() {
  // linje med vinkel: X20 > X40 i 150° fra +Z gir Z = -10/tan(30°)
  auto u = go("maz", "G10.9 X1\nG95\nG97 S500 M203\nG0 X20. Z0.\nG1 X40. A150. F0.2\nZ-30.\nM30"); sted(*u, u->steg(5), 20, 0, -17.3205, "A150 med X"); sted(*u, u->steg(6), 20, 0, -30, "linjen etter");
  for (const char* c : {"fl", "qt", "ntx"}) { u = go(c, "G97 S500 M3\nG0 X20. Z0.\nG1 X40. ,A135. F0.2\nW-10. ,A170.\nM30"); sted(*u, u->steg(3), 20, 0, -10, std::string(c) + ": ,A135 med X"); sted(*u, u->steg(4), 21.7633, 0, -20, std::string(c) + ": ,A170 med W"); }
  u = go("maz", "G10.9 X1\nG95\nG97 S500 M203\nG0 X20. Z0.\nG1 X40. Z-5. A150. F0.2\nM30"); sted(*u, u->steg(5), 20, 0, -5, "A overses når begge aksene er gitt");
  ok(go("fl", "G97 S500 M3\nG0 X20. Z0.\nG1 ,A135. F0.2\nX40. Z-20.\nM30")->sier("bare vinkel"), "bare vinkel meldes"); ok(go("fl", "G97 S500 M3\nG0 X20. Z0.\nG1 X40. ,A180. F0.2\nM30")->sier("passer ikke"), "vinkel uten krysning meldes");
  // skruelinje: P3 er tre omdreininger med radius 5
  u = go("maz", MAZ + "G0 X10. Y0. Z0.\nG3 X10. Y0. Z-6. I-10. J0. P3 F100.\nM30"); ok(u->steg(6).t == 3, "G3");
  {
    u = go("maz", MAZ + "G10.9 X0\nG0 X10. Y0. Z0.\nG3 X10. Y0. Z-6. I-10. J0. P3 F100.\nG0 Z0.\nG3 X10. Y0. Z-6. I-10. J0. F100.\nM30");
    lik(u->steg(7).len, std::hypot(3 * 2 * PI * 10, 6), "tre omdreininger", 0.3); lik(u->steg(9).len, std::hypot(2 * PI * 10, 6), "uten P: én omdreining", 0.1); sted(*u, u->steg(7), 10, 0, -6, "slutten på skruelinjen");
  }
  // R gjelder foran I/J/K, men ikke i en hel sirkel
  u = go("maz", MAZ + "G10.9 X0\nG0 X0. Y0. Z0.\nG2 X10. Y10. R10. J3. F100.\nG2 I5. J0. R9.\nM30"); ok(!u->harFeil(), "R og J i samme blokk"); lik(u->steg(7).len, 5 * PI, "kvart sirkel med R10", 0.02); lik(u->steg(8).len, 10 * PI, "hel sirkel med I og R", 0.05);
  // G16 i G12.1: X er radius og C er vinkel
  u = go("maz", MAZ + "G0 X100. C0. Z0.\nG12.1\nG16\nG1 X50. C30. F100.\nC60.\nG13.1\nM30"); sted(*u, u->steg(8), 50 * std::cos(30 * D2R), 25, 0, "X50 C30 i G16"); sted(*u, u->steg(9), 25, 50 * std::cos(30 * D2R), 0, "C60 i G16");
  u = go("maz", MAZ + "G0 X100. Y0. Z50.\nG16\nG81 Y30. Z-5. R2. F100.\nY90.\nM30"); sted(*u, u->steg(7, 0), 50 * std::cos(30 * D2R), 25, 50, "bare vinkel i G16 og G81"); sted(*u, u->steg(8, 0), 0, 50, 50, "neste hull i G16");
  u = go("maz", MAZ + "G0 X100. C0. Z0.\nG12.1\nG91\nG1 C5. F100.\nG1 C5.\nM30"); sted(*u, u->steg(9), 50, 10, 0, "G91 C i G12.1");
  u = go("fl", "G98\nM13\nG0 X100. Z2. C0.\nG12.1\nG1 H5. F100.\nH5.\nM30"); sted(*u, u->steg(6), 50, 10, 2, "H i G12.1 på Fanuc");
  // speiling med M91 og M92 om det aktive nullpunktet. G41 og G42 bytter side når én akse speiles
  u = go("maz", MAZ + "G10.9 X0\nG0 X10. Y5. Z0.\nM91\nG0 X50.\nM92\nG0 Y7.\nM90\nG0 X50. Y7.\nM30"); sted(*u, u->steg(8), -50, 5, 0, "M91"); sted(*u, u->steg(10), -50, -7, 0, "M92"); sted(*u, u->steg(12), 50, 7, 0, "M90");
  u = go("maz", MAZ + "M91\nG41 D1 G1 X10. F100.\nM92\nG1 Y10.\nM30"); ok(u->steg(6).comp == 42 && u->steg(8).comp == 41, "siden for G41 i speilet program"); ok(go("maz", "M93\nM30")->sier("M93"), "M93 meldes");
}
// Figurrotasjon (13-12): vinkelen for hver gang er den underprogrammet dreier rundt senteret
static void figur() {
  // eksempel 1 i boken: en tann på 10 grader, 36 ganger. Etter hele runden står verktøyet der det startet
  auto u = go("maz", "G21 G90 G94 G17\nG10.9 X0\nG97 S500 M3\nG0 X50. Y0.\nM98 P7 L36 I-50.\nG0 X60.\nM30\nO7\nG3 X54.358 Y.190 J50. F100.\nX54.135 Y4.927 I-54.354 J-.190\nX49.810 Y4.358 J-50.\nX49.240 Y8.682 I-49.810 J-4.358\nM99");
  ok(u->antall(12) == 36, "36 tenner"); sted(*u, u->steg(12), 49.240, 8.682, 200, "første tann"); sted(*u, u->steg(12, 1), 50 * std::cos(20 * D2R), 50 * std::sin(20 * D2R), 200, "andre tann");
  const V3 p = u->slutt(u->steg(12, -1)), q = u->slutt(u->steg(6));  // boken runder av til 0,001: 36 ganger gir 0,012
  ok(std::hypot(p[0] - 50, p[1]) < 0.02, "hele runden"); ok(std::hypot(q[0] - 60, q[1]) < 0.02, "uten dreiing etterpå");
  // eksempel 2: en firkant med fire gjentakelser om X-10 Y10
  u = go("maz", "G21 G90 G94 G17\nG10.9 X0\nG97 S500 M3\nG0 X0. Y0.\nM98 P10 H1 I-10. J10. L4 F100.\nM30\nO10\nN1 G1 X-5. Y10.\nX0 Y20.\nM99");
  ok(u->antall(9) == 4, "fire gjentakelser"); sted(*u, u->steg(9), 0, 20, 200, "første"); sted(*u, u->steg(8, 1), -10, 15, 200, "andre, første punkt"); sted(*u, u->steg(9, 1), -20, 20, 200, "andre"); sted(*u, u->steg(9, 2), -20, 0, 200, "tredje"); sted(*u, u->steg(9, 3), 0, 0, 200, "fjerde");
  ok(go("maz", "G17 G0 X0. Y0.\nG68 X0. Y0. R45.\nM98 P10 I-10. L4\nM30\nO10\nG0 X5.\nM99")->sier("Figurrotasjon"), "ikke sammen med G68");
  u = go("maz", "G17 G0 X10. Y0.\nM98 P10 L3\nM30\nO10\nG91 G0 X5.\nM99"); sted(*u, u->steg(5, 2), 12.5, 0, 200, "L uten senter er vanlig gjentakelse");
}
static void sykluser() {
  // G70 bruker F, S og G42 fra konturen. Grovkuttene bruker det som sto før, uten kompensering
  const std::string G = "G21 G99\nT0101 (UTV. STAL R0.8)\nG97 S1000 M3\nG0 X52. Z2.\nG71 U2. R0.5\nG71 P10 Q20 U0.5 W0.1 F0.3\n", K = "N10 G0 G42 X30.\nG1 Z-10. F0.1 S2000\nX40. Z-20. F0.05\nN20 G40 X52.\n";
  auto u = go("fl", G + K + "G70 P10 Q20\nG0 X100. Z50.\nM30");
  for (auto& s : u->m->steps) if (s.line == 5) ok(s.comp == 40 && (s.t == 0 || (s.F == 0.3 && s.S == 1000)), "G71 overser F, S og G42 i konturen");
  ok(u->steg(8).F == 0.1 && u->steg(8).S == 2000 && u->steg(8).comp == 42, "G70, Z-10"); lik(u->steg(8).dt * 60, 3.6, "G70, tid", 0.01); ok(u->steg(9).F == 0.05 && u->steg(9).comp == 42, "G70, konen"); ok(u->steg(12).F == 0.3 && u->steg(12).S == 1000 && u->steg(12).comp == 40, "etter G70");
  // samme bane som når konturen er skrevet rett ut, og som når G42 står foran G70
  auto baner = [](const Ut& a) { auto T = toolInfos(*a.m, nullptr, {}); for (auto& x : T) { x.geo.r = 0.8; x.geo.known = true; } std::vector<double> r; for (auto& c : compensate(*a.m, T)) r.insert(r.end(), c.p.begin(), c.p.end()); return r; };
  const std::string H = "G21 G99\nT0101 (UTV. STAL R0.8)\nG97 S1000 M3\nG0 X52. Z2.\n", KT = "G1 Z-10. F0.1\nX40. Z-20.\nX50.\n";
  auto a = baner(*go("fl", H + "G0 G42 X30.\n" + KT + "G40 X52.\nG0 X52. Z2.\nM30")), b = baner(*go("fl", H + "G70 P10 Q20\nM30\nN10 G0 G42 X30.\n" + KT + "N20 G40 X52."));
  bool like = !a.empty() && a.size() == b.size(); for (size_t i = 0; like && i < a.size(); i++) like = std::fabs(a[i] - b[i]) < 1e-9;
  ok(like, "G42 i konturen til G70 gir samme kompenserte bane som skrevet rett ut (" + std::to_string(a.size()) + " og " + std::to_string(b.size()) + " tall)");
  u = go("fl", H + "G42 X51.\nG70 P10 Q20\nG40 X60.\nM30\nN10 G0 X30.\n" + KT + "N20 X52."); ok(u->steg(10).comp == 42, "G42 foran G70");
  // G283: R er avstanden fra startpunktet, uansett fortegn. Q gjelder bare blokken den står i
  for (const char* r : {"R3.", "R-3."}) { u = go("maz", MAZ + "G0 X0. Y0. Z5.\nG283 X0. C0. Z-20. " + r + " Q10. F100.\nC90.\nM30"); sted(*u, u->steg(6, 1), 0, 0, 2, std::string("G283 ") + r); ok(u->antall(6) > u->antall(7), "Q i G283 er ikke modal"); }
  u = go("fl", "G98\nG97 S500 M3\nG0 X0. Z5.\nG83 Z-20. R3. F100.\nM30"); sted(*u, u->steg(4, 0), 0, 0, 8, "R med fortegn på Fanuc");
  // G87 går alltid til startpunktet på Integrex. På QuickTurn er G87 boring fra siden
  u = go("maz", MAZ + "G10.9 X0\nG0 X0. Y0. Z50.\nG99 G87 X10. R-30. Z-20. F100.\nG0 X30.\nM30"); sted(*u, u->steg(8), 30, 0, 50, "etter G87 i G99"); u = go("maz", MAZ + "G0 X0. Y0. Z50.\nG99 G81 R2. Z-20. F100.\nG0 X30.\nM30"); sted(*u, u->steg(7), 15, 0, 2, "etter G81 i G99");
  // G92 gjentatt uten Z og R bruker dem fra forrige blokk. En annen bevegelse nullstiller
  u = go("fl", "G99\nG97 S500 M3\nG0 X32. Z2.\nG92 X29. Z-30. R-1. F1.5\nG92 X28.\nG0 X32. Z2.\nG92 X27.\nM30"); sted(*u, u->steg(5, 1), 14, 0, -30, "G92 gjentatt"); lik(u->slutt(u->steg(5, 0))[0], 13, "G92 gjentatt, R"); sted(*u, u->steg(7, 1), 13.5, 0, 2, "G92 etter G0");
  // tall uten desimalpunkt i µm: blokknumre og antall skaleres ikke
  u = go("fl", "G97 S1000 M3\nG0 X52. Z2.\nG73 U3000 W1000 R3\nG73 P10 Q20 U500 W100 F0.3\nN10 G0 X30.\nG1 Z-10. F0.1\nN20 X52.\nG70 P10 Q20\nM30", uten());
  ok(!u->harFeil() && u->antall(5) == 1, "G73 P Q uten calc"); { int n = 0; for (auto& s : u->m->steps) n += s.line == 3 && s.t == 1; ok(n == 6, "tre kutt i G73: " + std::to_string(n)); }
  u = go("maz", "M98 P2 Q50\nM30\nO2\nG0 X10.\nN50 G0 X20.\nM99", uten()); ok(!u->harFeil() && u->antall(4) == 0 && u->antall(5) == 1, "M98 Q uten calc");
  u = go("fl", "G99\nG97 S500 M3\nG0 X50. Z5.\nG83 Z-5. R2. K3 F0.1\nX40. K2\nM30", uten()); int n = 0, k = 0; for (auto& s : u->m->steps) { n += s.line == 3 && s.t == 1; k += s.line == 4 && s.t == 1; } ok(n == 3 && k == 2, "K i borsyklus uten calc"); sted(*u, u->steg(5, 0), 20, 0, 5, "X uten calc");
  // G76 uten X eller Z, og et tall som er for stort, er feil. Banen og tiden skal ikke bli uten verdi
  auto hel = [](const Ut& q) { for (double v : q.m->pts) if (!std::isfinite(v)) return false; for (auto& x : q.m->steps) if (!std::isfinite(x.dt) || !std::isfinite(x.len)) return false; return true; };
  for (const char* g : {"Z-20.", "X22."}) { u = go("fl", std::string("G97 S500 M3\nG0 X30. Z5.\nG76 P021060 Q100 R0.05\nG76 ") + g + " P974 Q200 F1.5\nG0 X40.\nM30"); ok(u->sier("G76 trenger både X og Z") && hel(*u), std::string("G76 med bare ") + g); }
  u = go("maz", MAZ + "#1=EXP[999.]\nG0 X10.\nX#1\nZ[0-#1]\nM30"); ok(u->sier("X: tallet er for stort") && hel(*u), "uendelig tall i X");
  u = go("maz", MAZ + "G10.9 X0\nG0 X0. Y0.\nG51 X0. Y0. I2000 J2000\nG0 X10. Y5.\nM30", uten()); sted(*u, u->steg(8), 20, 10, 200, "G51 uten calc");
}
static void variabler() {
  // akse 2 er Z på Fanuc dreiebenk
  auto u = go("fl", "T0101\nG0 X20. Z-7.\n#101=#5002\n#102=#5041\n#103=#5022\n#5222=-50.\nG0 Z0.\nG10 L2 P2 Z-30.\nG55 G0 Z0.\nM30");
  lik(u->var("#101"), -7, "#5002 er Z"); lik(u->var("#102"), 20, "#5041 er X"); lik(u->var("#103"), -207, "#5022 er Z"); sted(*u, u->steg(7), 10, 0, -50, "#5222 flytter Z"); sted(*u, u->steg(9), 10, 0, -30, "G10 L2 P2 Z"); lik(u->var("#5242"), -30, "G55 Z ligger i #5242");
  u = go("fl", "G0 C90.\nG0 X20. Y3. Z-7.\n#101=#5003\n#102=#5004\nM30"); lik(u->var("#101"), 90, "#5003 er C"); lik(u->var("#102"), 3, "#5004 er Y");
  for (const char* c : {"qt", "ntx", "maz"}) { u = go(c, "G0 X20. Z-7.\n#101=#5002\n#102=#5003\nM30"); ok(u->var("#101") == 0 && u->var("#102") == -7, std::string(c) + ": #5003 er Z"); }
  ok(varInfo(VK{false, 5222, ""}, "fl").find("G54 Z") != std::string::npos && varInfo(VK{false, 5222, ""}, "maz").find("G54 Y") != std::string::npos, "forklaringen følger maskinen");
  // G10 uten P gjelder det aktive nullpunktet, og U/V/W legges til
  u = go("maz", "G55\nG10 L2 X0 Z-100.\nG0 Z0.\nG54\nG0 Z0.\nG10 L20 P1 Z-50.\nG10 L20 P1 W-5.\nG10 L2 P0 Z-1.\nG54.1 P1\nG10 L20 Z-60.\nG0 Z0.\nG10 L20 P49 Z-9.\nG54.1 P49\nG0 Z0.\nM30");
  sted(*u, u->steg(3), 100, 0, -100, "G55 Z0"); sted(*u, u->steg(5), 100, 0, 0, "G54 Z0"); ok(u->m->valueAt("#7003", 9) == -55, "G10 L20 W"); lik(u->var("#5203"), -1, "P0 er felles"); sted(*u, u->steg(11), 100, 0, -61, "G10 L20 uten P"); sted(*u, u->steg(14), 100, 0, -10, "G54.1 P49");
  // historikken er hel også etter 20 000 verdier, og navn fra SETVN kan slås opp
  u = go("maz", "#100=0\nWHILE [#100 LT 30000] DO1\n#100=#100+1\nEND1\n#100=12345\nM30"); lik(u->var("#100"), 12345, "verdien til slutt"); lik(u->m->valueAt("#100", 3 * 25000), 25000, "midt i løkken", 2);
  u = go("maz", "SETVN510[TOPP]\n#[TOPP]=5.\nM30"); auto A = analyze(u->d, {&u->d}); bool fant = false; for (auto& k : A.varOrder) { double v; if (k.find("TOPP") != std::string::npos) fant = u->m->valueAtFound(k, 1 << 30, v) && v == 5; } ok(fant, "verdien til en variabel med navn");
  // ID-koden i T er ikke en del av nummeret
  ok(!go("maz", "T001.01 M6\nG43 H1 Z50.\nT002.02 M6\nG43 H2 Z50.\nM30")->sier("brukes sammen med"), "H1 til T1.01"); ok(go("maz", "T001.01 M6\nG43 H2 Z50.\nM30")->sier("H2 brukes sammen med T1.01"), "H2 til T1.01");
  { std::string t; for (int i = 1; i < 5; i++) { auto q = std::to_string(i); t += "T" + q + ".01 M6\nG41 D" + std::to_string(50 + i) + " G1 X10. F100.\nG40 X0.\n"; } ok(!go("maz", t + "M30")->sier("brukes sammen med"), "D = T + 50 med ID-kode"); }
  { std::string t; for (int i = 1; i < 4; i++) { auto q = std::to_string(i); t += "T100" + q + " M6\nG43 H" + q + " Z50.\n"; }
    ok(!go("ntx", t + "G41 D3 G1 X10. F0.1\nG40 X0.\nM30")->sier("brukes sammen med"), "D følger H når T er 1001–1003"); ok(go("ntx", t + "G41 D2 G1 X10. F0.1\nG40 X0.\nM30")->sier("D2 brukes sammen med T1003"), "feil D når T er 1001–1003"); }
}
// Regler som virker samtidig
static void samspill() {
  const std::string R = MAZ + "G10.9 X0\nG0 X0. Y0. Z5.\n", T30 = "G68 X0 Y0 R30.\n";  // linje 1–6
  const double c = 20 * std::cos(30 * D2R);
  // koordinatrotasjonen regnes før speilingen (14-13), så den går motsatt vei når én akse er speilet (13-9)
  auto u = go("maz", R + "M91\n" + T30 + "G0 X20.\nM30"); sted(*u, u->steg(9), -c, 10, 5, "G68 R30 i M91");
  u = go("maz", R + "M92\n" + T30 + "G0 X20.\nM30"); sted(*u, u->steg(9), c, -10, 5, "G68 R30 i M92");
  u = go("maz", R + T30 + "M91\nG0 X20.\nM90\nG0 X20. Y0.\nM30"); sted(*u, u->steg(9), -c, 10, 5, "M91 etter G68"); sted(*u, u->steg(11), c, 10, 5, "M90 etter G68");
  u = go("maz", R + "G51.1 X0\n" + T30 + "G0 X20.\nG91 X5.\nM30"); sted(*u, u->steg(9), -c, 10, 5, "G68 i G51.1"); sted(*u, u->steg(10), -25 * std::cos(30 * D2R), 12.5, 5, "G91 i G68 og G51.1");
  // i et vippet plan er speilingen en del av planet (28-3): X5 blir -5 langs planets X-akse, som peker mot -Z når planet er vippet 90 grader om Y
  u = go("maz", R + "G68.2 P1 X10. Y0. Z0. I0. J90. K0.\nG51.1 X0\nG0 X5. Y0. Z5.\nG50.1 X0\nG0 X5. Y0. Z5.\nG69\nM30"); sted(*u, u->steg(9), 15, 0, 5, "G51.1 i G68.2"); sted(*u, u->steg(11), 15, 0, -5, "etter G50.1");
  // G68.1 uten I, J og K er rotasjon i planet på Fanuc dreiebenk: fra Z10 X0 30 grader mot X
  u = go("fl", "G98\nM13 S1000\nG18\nG0 X0. Z0.\nG68.1 X0 Z0 R30.\nG1 Z10. F100.\nG69.1\nG1 X0. Z20.\nM30"); sted(*u, u->steg(6), 5, 0, 10 * std::cos(30 * D2R), "G68.1 i G18"); sted(*u, u->steg(8), 0, 0, 20, "etter G69.1");
  // figuren dreies også motsatt vei: andre gang er (20, 0) dreid 90 grader mot klokken til (0, 20), og så speilet om Y0
  u = go("maz", R + "M92\nG0 X20. Y0.\nM98 P2 I-20. J0. L4\nM30\nO2\nG1 X0. Y20. F100.\nM99");
  sted(*u, u->steg(12, 0), 0, -20, 5, "figurrotasjon i M92, første gang"); sted(*u, u->steg(12, 1), -20, 0, 5, "andre gang"); sted(*u, u->steg(12, 3), 20, 0, 5, "etter hele runden");
  // I og J i M98 er senteret for figuren, også når G2 er modal
  u = go("maz", R + "G0 X10. Y0.\nG2 X0. Y-10. R10. F100.\nM98 P2 I0. J10. L2\nM30\nO2\nG1 X0. Y-10.\nM99"); ok(u->antall(9) == 0, "M98 med I og J etter G2 lager ingen sirkel");
  // H i M98 er blokknummeret, også når en borsyklus er aktiv
  u = go("fl", "G98\nG97 S500 M3\nG0 X50. Z5.\nG83 X40. C0. Z-5. R-3. F100.\nM98 P2 H10\nG80\nM30\nO2\nN10 C90.\nM99"); ok(u->antall(5) == 0, "M98 H borer ikke"); lik(u->steg(9).C, 90, "hullet i underprogrammet");
  // G50.1 med én akse lar speilingen av de andre stå, også når aksen er C
  u = go("maz", R + "G51.1 X0\nG50.1 C0\nG0 X20.\nG50.1 X0\nG0 X20.\nM30"); ok(u->antall(8) == 0, "G50.1 C0 er ingen bevegelse"); sted(*u, u->steg(9), -20, 0, 5, "etter G50.1 C0"); sted(*u, u->steg(11), 20, 0, 5, "etter G50.1 X0");
  // C i G52 og G51.1 er ikke en bevegelse
  u = go("maz", R + "G0 X20. C90.\nG52 X0 Y0 Z0 C0\nG0 X30.\nM30"); ok(u->antall(8) == 0, "G52 C0 dreier ikke"); lik(u->steg(9).C, 90, "C etter G52 C0"); ok(!u->sier("G52"), "G52 C0 gir ingen melding");
  ok(go("maz", R + "G52 C15.\nM30")->sier("G52: forskyvning av B og C"), "G52 C15. meldes"); ok(go("maz", R + "G51.1 C0\nM30")->sier("G51.1: speiling av B og C"), "G51.1 C0 meldes");
  // G53 går alltid i ilgang (14-6, og slik er det på Fanuc). Matingen etterpå står
  for (const char* m : {"fl", "ntx", "qt", "maz"}) { u = go(m, "G0 X50. Z2.\nG1 Z-5. F100.\nG53 Z0.\nG1 X60.\nM30"); ok(u->steg(3).t == 0 && u->steg(4).t == 1, std::string(m) + ": G53 etter G1"); }
  // B er dreid ferdig i ilgang før G1, og mates ikke en gang til: 10 mm med F100 tar 6 s. B i samme blokk som G1 mates
  u = go("maz", MAZ + "G10.9 X0\nG0 B0. X0. Y0. Z5.\nG0 B90.\nG1 X10. F100.\nG1 X10. Y10. B45. F90.\nM30"); lik(u->steg(8).dt * 60, 6, "G1 etter B90. alene", 0.01); lik(u->steg(9).dt * 60, std::hypot(10, 45) / 90 * 60, "G1 Y10. B45.", 0.05);
  // tall uten desimalpunkt: H på dreiebenk er en vinkel i 0,001 grader, og ,R og ,C er lengder
  u = go("fl", "G98\nM13 S1000\nG0 X100. Z5.\nH30000\nG43 H1\nG0 X40. Z0\nG1 X60000 ,R2000 F100.\nZ-20000\nX80000 ,C1000\nZ-30000\nM30", uten()); lik(u->steg(4).C, 30, "H30000 uten calc"); ok(!u->harFeil() && u->steg(7, 1).t >= 2, ",R2000 uten calc"); lik(u->steg(7, 1).len, PI, "runding på 2 mm", 0.01); lik(u->steg(9, 1).len, std::sqrt(2.0), "fas på 1 mm", 1e-3);
}
// Hullsyklusene G283–G289 på Integrex (13-3-1) følger G90/G91, og U er ikke et inkrementelt X-mål
static void hull() {
  const std::string R = MAZ + "G10.9 X1\nG0 X40. Y0. Z5. C30.\n";  // linje 1–6
  auto u = go("maz", R + "G91 G283 C30. Z-10. R2. K2 F100.\nG90 G80\nM30");
  lik(u->steg(7, 0).C, 60, "G91 C30. i G283"); lik(u->steg(7, -1).C, 90, "K2 gjentar C"); { double z = 1e9; for (auto& s : u->m->steps) if (s.line == 6) z = std::min(z, u->slutt(s)[2]); lik(z, -7, "dybden måles fra R-punktet: 5 - 2 - 10"); }
  u = go("maz", R + "G90 G283 C60. Z-10. R2. F100.\nG80\nM30"); { double z = 1e9; for (auto& s : u->m->steps) if (s.line == 6) z = std::min(z, u->slutt(s)[2]); lik(z, -10, "G90: dybden er koordinaten"); } lik(u->steg(7, 0).C, 60, "G90 C60.");
  u = go("maz", R + "G283 X40. U90. Z-10. R2. F100.\nG80\nM30"); lik(std::hypot(u->slutt(u->steg(7, -1))[0], u->slutt(u->steg(7, -1))[1]), 20, "U i G283 flytter ikke X");
  // Q uten desimalpunkt er tusendeler (13-3-9: Q5000), og P.2 er sekunder. 20 mm med Q5. gir fire stikk
  for (const char* q : {"Q5000", "Q5.", "Q5"}) { u = go("maz", R + "G283 X40. C30. Z-20. R5. " + q + " P.2 F200.\nG80\nM30"); int k = 0; for (auto& x : u->m->steps) k += x.line == 6 && x.t == 1; ok(k == 4, std::string("G283 ") + q + ": " + std::to_string(k) + " stikk"); lik(u->pause(), 0.2, std::string("P.2 i G283 ") + q); }
  // Oppslagets egne linjer for G74–G76 gir like mange kutt på QuickTurn som på Fanuc: Q uten desimalpunkt er tusendeler
  for (const char* c : {"G0 X0 Z5.\nG74 R0.5\nG74 Z-40. Q5000 F0.1", "G0 X60. Z-5.\nG75 R0.5\nG75 X20. Z-15. P2000 Q2000 F0.08", "G0 X35. Z5.\nG76 P020060 Q80 R0.04\nG76 X27.546 Z-27. P1227 Q350 F2.", "G0 X35. Z5.\nG76 P020060 Q100 R50\nG76 X27.546 Z-27. P1227 Q350 F2."}) {
    int n[2]; for (int k : {0, 1}) { u = go(k ? "qt" : "fl", std::string("G21 G40 G99\nT0101\nG97 S800 M3\n") + c + "\nG0 X100.\nM30"); n[k] = 0; for (auto& s : u->m->steps) n[k] += s.t > 0; }
    ok(n[0] > 5 && n[0] == n[1], std::string(c).substr(std::string(c).rfind('\n') + 1) + ": " + std::to_string(n[0]) + " kutt på Fanuc, " + std::to_string(n[1]) + " på QuickTurn");
  }
  // Kommentarer og tomme linjer mellom syklusen og konturen endrer ingenting: konturen kjøres ikke en gang til etterpå
  for (const char* g : {"G71", "G72", "G73", "G271"}) {
    const bool mz = std::string(g) == "G271";
    auto prg = [&](const std::string& mellom) { return std::string(mz ? "G21 G90 G18 G95\nG10.9 X1\nT1 M6\nG97 S800 M203\n" : "G21 G40 G99\nT0101 (CNMG 120408)\nG97 S800 M3\n") + "G0 X64. Z2.\n" + (std::string(g) == "G73" ? "G73 U4. W1. R3\n" : std::string(g) + (g[2] == '2' && !mz ? " W2. R0.5\n" : " U2. R0.5\n")) + g + " P10 Q20 U0.4 W0.1 F0.3\n" + mellom + (std::string(g) == "G72" ? "N10 G0 Z-20.\nG1 X30. F0.1\nN20 Z2.\n" : "N10 G0 X30.\nG1 Z-10. F0.1\nN20 X62.\n") + mellom + (mz ? "G270" : "G70") + " P10 Q20\nG0 X100. Z50.\nM30"; };
    const auto x = go(mz ? "maz" : "fl", prg("")), y = go(mz ? "maz" : "fl", prg("(KONTUR)\n\n"));
    ok(x->m->steps.size() > 8 && x->m->steps.size() == y->m->steps.size() && std::fabs(x->m->time - y->m->time) < 1e-9, std::string(g) + " med kommentar før konturen: " + std::to_string(y->m->steps.size()) + " steg, skal være " + std::to_string(x->m->steps.size()));
  }
  // R i den første G76-blokken er sletterommet, og uten desimalpunkt er det tusendeler som Q: gjengen stopper i bunnen, ikke 50 mm forbi
  for (const char* r : {"R50", "R0.05", ""}) for (const char* q : {"", "uten"}) { u = go("fl", std::string("G21 G40 G99\nT0101 (GJENGESTAL 60)\nG97 S800 M3\nG0 X26. Z5.\nG76 P021060 Q100 ") + r + "\nG76 X22. Z-20. P1227 Q400 F2.\nG0 X50.\nM30", *q ? uten() : Opt()); double x = 1e9; for (auto& s : u->m->steps) if (s.t == 4) x = std::min(x, u->slutt(s)[0]); lik(x, 11, std::string("bunnen i G76 med ") + r + " " + q); }
  // K er antall hull også på QuickTurn, og svært små stikk gir likevel et helt hull
  u = go("qt", "G98\nM200\nS2000 M203\nG0 X30. Z5. C0.\nG83 Z-15. H90. R-3. F150. K3\nG80\nM30"); lik(u->steg(5, -1).C, 270, "G83 H90. K3 på QuickTurn");
  u = go("maz", MAZ + "G0 X0. Y0. Z5.\nG83 Z-150. R2. Q0.01 F200.\nG80\nM30"); { double z = 1e9; for (auto& x : u->m->steps) z = std::min(z, u->slutt(x)[2]); lik(z, -150, "G83 med Q0.01"); }
  u = go("maz", MAZ + "G10.9 X1\nG0 X40000 Y0 Z5000\nM30", uten()); sted(*u, u->steg(6), 20, 0, 5, "G10.9 X1 når tall uten desimalpunkt er tusendeler");
  // X og Z i G274–G276 følger G90/G91 på Integrex (13-6-5). Startpunktet er X50. Z2.
  const std::string T = "G21 G90 G95 G18\nT1 M6\nG97 S500 M203\nG0 X50. Y0. Z2.\n";
  const char* par[][2] = {{"G274 X30. Z-18. P2. Q3. F0.1", "G274 X-20. Z-20. P2. Q3. F0.1"}, {"G275 X30. Z-18. P2. Q3. F0.1", "G275 X-20. Z-20. P2. Q3. F0.1"}, {"G276 X47. Z-18. P1.5 Q0.3 F1.5", "G276 X-3. Z-20. P1.5 Q0.3 F1.5"}};
  for (auto& k : par) {
    const auto a = go("maz", T + k[0] + "\nM30"), b = go("maz", T + "G91 " + k[1] + "\nM30");
    ok(a->antall(5) > 4 && a->m->pts.size() == b->m->pts.size() && a->m->steps.size() == b->m->steps.size(), std::string(k[1]) + " i G91: antall steg");
    double d = 0; for (size_t i = 0; i < std::min(a->m->pts.size(), b->m->pts.size()); i++) d = std::max(d, std::fabs(a->m->pts[i] - b->m->pts[i])); lik(d, 0, std::string(k[1]) + " i G91 mot G90");
  }
  // G16 i G12.1: C er vinkelen også i borsyklusene
  u = go("maz", MAZ + "G0 X100. C0. Z5.\nG12.1\nG16\nG81 X50. C30. Z-5. R2. F100.\nC60.\nG80\nM30"); sted(*u, u->steg(8, 0), 50 * std::cos(30 * D2R), 25, 5, "G81 X50. C30. i G16 og G12.1"); sted(*u, u->steg(9, 0), 25, 50 * std::cos(30 * D2R), 5, "C60.");
}
// Koder som ikke er med i simuleringen: tallene i blokken skal ikke bli en bevegelse, og en matebevegelse skal ikke gå i ilgang
static void ukjente() {
  const std::string R = MAZ + "G10.9 X0\nG0 X50. Y0. Z5.\n";  // linje 1–6
  auto u = go("maz", R + "G81 Z-5. R2. F200. L0\nG34.1 X0. Y0. I30. J0. K6\nG80\nM30"); ok(u->antall(8) == 0, "G34.1 borer ikke et hull i sentrum"); ok(u->sier("G34.1 har ingen effekt") && u->harFeil(), "G34.1 meldes");
  for (const char* q : {"G35 X0. Y0. I10. J0. K5", "G148 X10. Y0.", "G8.5 P2 X0 I1.5 K1.", "G7 Y0", "G68.4 X5. Y0. Z0. I0. J0. K10."}) ok(go("maz", R + q + "\nM30")->steg(6).line >= 0 && go("maz", R + q + "\nM30")->antall(7) == 0, std::string(q) + " er ingen bevegelse");
  u = go("maz", R + "G2.1 X0. Y20. I-50. J0. F100.\nG0 Z50.\nM30"); ok(u->steg(7).t == 1, "G2.1 er mating"); sted(*u, u->steg(7), 0, 20, 5, "G2.1");
  u = go("maz", R + "G72.1 X10. Y20. Z-1. R2. Q8. F100.\nG80\nM30"); ok(u->antall(7) >= 4, "G72.1 går ned fra R-punktet"); sted(*u, u->steg(7, 0), 10, 20, 5, "G72.1, over hullet"); sted(*u, u->steg(7, 2), 10, 20, -1, "G72.1, bunnen"); ok(u->steg(7, 2).t == 1, "G72.1 mater ned");
  for (const char* g : {"G74.5", "G84.5", "G284.5"}) {  // gjenging i ett drag: F er stigningen også i G94 (S500 og 1 mm gir 500 mm/min)
    u = go("maz", R + g + " X0. Y0. Z-14. R2. F1. I-30.\nG80\nM30"); int n = 0;
    for (auto& s : u->m->steps) if (s.line == 6 && s.t == 4) { n++; lik(s.rate, 500, std::string(g) + ", farten ned"); lik(u->slutt(s)[2], -14, std::string(g) + ", bunnen"); }
    ok(n == 1, std::string(g) + " gjenger én gang"); ok(u->sier("vanlig boring eller gjenging"), std::string(g) + " meldes");
  }
  u = go("fl", "G98\nT0101\nG0 X50. Z5.\nG36 X40.\nM30"); ok(u->antall(4) == 1, "G36 på Fanuc dreiebenk går fortsatt til X40.");
}
// Argumentene i et makrokall er ikke verktøy, stopp og bevegelser
static void makrokall() {
  auto u = go("maz", MAZ + "G0 X0. Y0. Z5.\nG130 R2. Z-10. D10. T1.5 V5. F100. H5. I1. J2. K1. Q1. E0.5 M1\nX20. Y20.\nG67\nM30");
  ok(u->antall(6) == 0, "G130 er ingen bevegelse"); sted(*u, u->steg(7), 10, 20, 5, "hullet etter G130"); ok(u->sier("G130: tornadogjenging"), "G130 meldes"); ok(u->m->tools.size() == 1, "T i G130 er ikke et verktøy");
  auto A = analyze(u->d, {&u->d}); for (auto& x : A.items) ok(x.line != 5, "G130 gir ikke post i oversikten: " + x.k + " " + x.title);
  u = go("fl", "T0101\nG0 X20. Z2.\nG65 P9000 T2. M1\nM30\nO9000\nM99"); A = analyze(u->d, {&u->d}); for (auto& x : A.items) ok(x.line != 2 || (x.k != "tool" && x.k != "stop"), "G65: " + x.k + " " + x.title);
}
// Siste bevegelse når t blokker er utført, hører til blokk t, når den laget bevegelser
static void posisjon() {
  auto u = go("fl", "T0101\nG0 X90. Z2.\nG1 Z-20. F0.3\n#1=5\nX92.\nG70 P10 Q20\nG0 Z5.\nM30\nN10 G0 X50.\nN20 G1 Z-5.");
  const Machine& m = *u->m;
  ok(m.stepEnd(0) == 0 && m.stepEnd((int)m.tl.size() + 9) == (int)m.steps.size(), "start og slutt");
  for (int t = 1; t <= (int)m.tl.size(); t++) {
    const int n0 = m.stepEnd(t - 1), n1 = m.stepEnd(t), l = m.tl[(size_t)t - 1];
    bool lager = false; for (auto& s : m.steps) lager = lager || s.line == l;
    if (l != 5) ok(n1 > n0 == lager && (n1 == n0 || m.steps[(size_t)n1 - 1].line == l), "stepEnd etter linje " + std::to_string(l + 1));
  }
}
int main() {
  gjenging(); tid(); bevegelser(); geometri(); figur(); sykluser(); variabler(); samspill(); hull(); ukjente(); makrokall(); posisjon();
  std::printf("%d kontroller, %d feil\n", antall, feil);
  return feil ? 1 : 0;
}
