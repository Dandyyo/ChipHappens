// Tolkingen av enkeltlinjer og Macro B, og verdiene i makro-feilsøkeren. Ventede verdier er regnet for hånd
#include <cmath>
#include <cstdio>

#include "../../src/engine/analyze.h"
#include "../../src/engine/machine.h"
#include "../../src/ui/dbgvalue.h"

using namespace nc;
static int n = 0, bad = 0;
static void ok(const std::string& t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s %s\n", t.c_str(), w.c_str()); } }

struct R { double v = NIL, x = NIL; std::string e; };  // #101 og X til slutt, og feilene
static R run(const std::string& code, const char* ctl = "maz") {
  static int ver = 1;
  Doc d; d.id = 1; d.ver = ver++; d.ctl = ctl; d.lathe = true; d.lines = splitLines("%\nO1\n" + code + "\nM30\n%");
  Opt o; o.tm = timeDefaults(ctl);
  Machine m({&d}, 1, o); m.run(); m.finish();
  R r; r.v = m.valueAt("#101", (int)m.tl.size());
  if (!m.steps.empty()) r.x = m.pts[(size_t)m.steps.back().b * 3] * 2;
  for (auto& p : m.probs) if (p.sev == "feil") r.e += p.msg + "; ";
  for (auto& p : analyze(d, {&d}).probs) if (p.sev == "feil") r.e += p.msg + "; ";
  return r;
}
static void lik(const std::string& t, const R& r, double v, double x) {
  auto like = [](double a, double b) { return (isNil(a) && isNil(b)) || std::fabs(a - b) < 1e-6; };
  ok(t, r.e.empty() && like(r.v, v) && like(r.x, x), "#101 = " + fmt(r.v) + ", X " + fmt(r.x) + " " + r.e);
}

int main() {
  // ---- IF [..] ELSE: THEN er utelatt (Matrix-håndboken 13-16-6, «Omission of THEN or ELSE») ----
  const std::string A = "IF [#100 EQ 0] ELSE\nG0 X10.\n#101=5\nENDIF";
  lik("IF ELSE, blokk, vilkåret er usant", run("G0 X2.\n#100=1\n" + A), 5, 10);
  lik("IF ELSE, blokk, vilkåret er sant", run("G0 X2.\n#100=0\n" + A), NIL, 2);
  lik("IF ELSE, én setning, usant", run("G0 X2.\n#100=1\nIF [#100 EQ 0] ELSE #101=5\nENDIF\nX4."), 5, 4);
  lik("IF ELSE, én setning, sant", run("G0 X2.\n#100=0\nIF [#100 EQ 0] ELSE #101=5\nX4."), NIL, 4);
  lik("IF ELSE inni IF THEN", run("G0 X2.\n#100=1\nIF [#100 EQ 1] THEN\n" + A + "\nX6.\nELSE\nX8.\nENDIF"), 5, 6);
  for (const char* c : {"fl", "ntx"}) ok(std::string("IF ELSE er feil på ") + c, !run("#100=1\nIF [#100 EQ 0] ELSE #101=5", c).e.empty());
  ok("IF uten THEN, ELSE og GOTO er feil", !run("IF [#100 EQ 0] #101=5").e.empty());

  // ---- ATN er kortformen av ATAN ----
  lik("ATN[1]", run("#101=ATN[1]"), 45, NIL);
  lik("ATN[-1]/[-1]", run("#101=ATN[-1]/[-1]"), 225, NIL);
  lik("ATN[1,-1]", run("#101=ATN[1,-1]"), 135, NIL);

  // ---- En ødelagt linje skal gi feil, ikke stoppe programmet ----
  lik("##100", run("#100=101\n#101=7\n#102=##100\n#101=#102+1"), 8, NIL);
  for (int k : {200, 400000}) ok("mange # på rad", !run("#101=" + std::string((size_t)k, '#') + "1").e.empty());
  ok("# og [ om hverandre", !run([] { std::string s = "#101="; for (int i = 0; i < 100000; i++) s += "#["; return s; }()).e.empty());

  // ---- G140: teksten i hakeparentes er ikke kode ----
  lik("G140 med tekst", run("G0 X2.\nF500\nG140 X[10.+2.] D0.2 H5. [OLE F2 #1]\nG0 X4."), NIL, 4);
  ok("[ uten G140 er feil", !run("G1 X2. [OLE]").e.empty());
  ok("G140 uten ] er feil", !run("G140 X2. [OLE").e.empty());

  // ---- Makro-feilsøkeren: verdiene etter en blokk, også dem programmet aldri har skrevet selv ----
  Doc d; d.id = 1; d.ver = 1000; d.ctl = "maz"; d.lathe = true;
  d.lines = splitLines("%\nO1\nG21 G90 G94\nG55\n#100=5\nG0 X20. Y10. Z50.\nG1 Z-3. F200\nSETVN101[DYBDE]\n#[DYBDE]=7\nG65 P2 A2.\nG0 Z80.\nM30\nO2\n#2=#1*2\nG1 X#2\nM99\n%");
  Opt o; auto m = std::make_shared<Machine>(std::vector<const Doc*>{&d}, 1, o); m->run(); m->finish();
  dbg::Values V; V.use(1, m, {&d}, 1);
  auto etter = [&](const char* uttrykk, int linje) {  // verdien rett etter linjen
    auto b = parse(std::string("IF[") + uttrykk + "]GOTO1");
    for (int t = 0; t < (int)m->tl.size(); t++) if (m->tl[(size_t)t] == linje) { double v; return V.eval(*b, t + 1, v) ? isNil(v) ? std::string("tom") : fmt(v) : "feil"; }
    return std::string("linjen er ikke kjørt");
  };
  struct F { const char* u; int linje; const char* vent; };
  for (auto& f : {F{"#5003", 5, "50"}, {"#5003", 6, "-3"}, {"#5003", 5, "50"}, {"#5001", 5, "20"}, {"#5002", 6, "10"}, {"#4001", 5, "0"}, {"#4001", 6, "1"}, {"#4109", 6, "200"}, {"#4012", 6, "55"},
                  {"#5003 LT 0", 5, "0"}, {"#5003 LT 0", 6, "1"}, {"#5003+#100", 10, "85"}, {"#[5000+3]", 6, "-3"}, {"#[DYBDE]", 8, "7"}, {"#5001", 14, "4"},
                  {"#1", 13, "2"}, {"#2", 13, "4"}, {"#1", 10, "tom"}, {"#100", 3, "tom"}, {"#100", 4, "5"}, {"#0", 6, "tom"}, {"#1/0", 6, "feil"}, {"SQRT[-1]", 6, "feil"}}) {
    const std::string f2 = etter(f.u, f.linje);
    ok(std::string("feilsøker: ") + f.u + " etter linje " + std::to_string(f.linje + 1), f2 == f.vent, "er " + f2 + ", ikke " + f.vent);
  }
  // variabellisten i sidepanelet: verdien av dem simulatoren regner, og historikken til navn fra SETVN
  auto sys = [&](long long n2, int t) { double v; return V.system(VK{false, n2, ""}, t, v) ? isNil(v) ? std::string("tom") : fmt(v) : "ikke satt"; };
  const int N = (int)m->tl.size();
  ok("variabellisten: #5003 til slutt", sys(5003, N) == "80", sys(5003, N)); ok("variabellisten: #5003 før start", sys(5003, 0) == "200", sys(5003, 0));
  ok("variabellisten: #4012", sys(4012, N) == "55", sys(4012, N)); ok("variabellisten: #3020", sys(3020, N) == "0", sys(3020, N));
  for (long long n2 : {5221LL, 5007LL, 3000LL, 2001LL, 500LL}) ok("variabellisten: #" + std::to_string(n2) + " regnes ikke", sys(n2, N) == "ikke satt", sys(n2, N));
  { const Hist* h = m->findHist("#<DYBDE>"); ok("historikken til et navn fra SETVN", h && h->w == 1 && h->max == 7); }

  // M98 har de samme lokale variablene som programmet som kalte, G65 får egne (Matrix-håndboken 13-9)
  Doc q; q.id = 1; q.ver = 1001; q.ctl = "maz"; q.lathe = true;
  q.lines = splitLines("%\nO1\n#1=3\nM98 P2\nG0 X#1\nG65 P3 A7.\n#2=#1\nM30\nO2\nG0 Z#1\n#1=#1+1\nM99\nO3\n#4=#1\nM98 P2\n#3=#1\nM99\n%");
  auto mq = std::make_shared<Machine>(std::vector<const Doc*>{&q}, 1, o); mq->run(); mq->finish();
  V.use(2, mq, {&q}, 1);
  auto b1 = parse("IF[#1]GOTO1");
  const std::vector<std::pair<int, int>> fasit{{3, 3}, {4, 3}, {9, 3}, {10, 3}, {11, 4}, {12, 4}, {5, 4}, {6, 4}, {13, 7}, {14, 7}, {15, 7}, {9, 7}, {10, 7}, {11, 8}, {12, 8}, {16, 8}, {17, 8}, {7, 4}, {8, 4}};  // linje, #1 etter linjen
  ok("M98 og G65: blokkene", mq->tl.size() == fasit.size() + 1, std::to_string(mq->tl.size()));
  for (int runde = 0; runde < 2; runde++)  // forfra og bakfra, slik man går fram og tilbake i vinduet
    for (size_t k = 0; k < fasit.size(); k++) {
      const size_t j = runde ? fasit.size() - 1 - k : k;
      double v = NIL;
      const bool r = V.eval(*b1, (int)j + 2, v);  // blokk 1 er O1
      ok("lokal #1 etter linje " + std::to_string(fasit[j].first), r && mq->tl[j + 1] == fasit[j].first - 1 && v == fasit[j].second, "linje " + std::to_string(mq->tl[j + 1] + 1) + ": " + fmt(v) + ", ikke " + std::to_string(fasit[j].second));
    }

  // ---- En alarm etter mange meldinger skal med i Kontroll ----
  Doc w; w.id = 1; w.ver = 1002; w.ctl = "maz"; w.lathe = true;
  w.lines = splitLines("%\nO1\n#1=0\nWHILE[#1 LT 600]DO1\n#1=#1+1\n#3006=#1\nEND1\n#3000=1(FEIL DEL)\nM30\n%");
  Machine mw({&w}, 1, o); mw.run(); mw.finish();
  ok("alarm etter 600 meldinger", mw.alarm && std::any_of(mw.probs.begin(), mw.probs.end(), [](auto& p) { return p.sev == "feil" && p.line == 7; }), std::to_string(mw.probs.size()) + " meldinger");

  // også feil som først er kjent når neste blokk er lest, som et hjørne det ikke er plass til
  w.ver = 1003; w.lines = splitLines("%\nO1\n#1=0\nWHILE[#1 LT 600]DO1\n#1=#1+1\n#3006=#1\nEND1\nG95 G97 S500 M203\nG0 X50. Z0.\nG1 X40. F0.1 ,R20.\nZ-1.\nM30\n%");
  Machine mh({&w}, 1, o); mh.run(); mh.finish();
  ok("for stort hjørne etter 600 meldinger", std::any_of(mh.probs.begin(), mh.probs.end(), [](auto& p) { return p.sev == "feil" && p.line == 9; }), std::to_string(mh.probs.size()) + " meldinger");

  std::printf("tolking: %d av %d ok\n", n - bad, n);
  return bad ? 1 : 0;
}
