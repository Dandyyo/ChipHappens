// Belastning: inngrep, sponlykkelse og topper mot kjente svar
#include <cstdio>
#include <memory>

#include "../../src/ui/calc.h"
#include "../../src/ui/loads.h"
static int n = 0, bad = 0;
static void near(const std::string& t, double a, double b, double e) { n++; if (!(std::fabs(a - b) <= e)) { bad++; std::printf("FEIL %s: %.5g, ventet %.5g\n", t.c_str(), a, b); } }
struct R { nc::Doc doc; std::unique_ptr<nc::Machine> m; SolidRun run; std::vector<CutLoad> L; };
static std::unique_ptr<R> go(const std::string& prg, bool box, double kr = 0) {
  auto r = std::make_unique<R>();
  static long long ver = 1;
  r->doc.id = 1; r->doc.lines = nc::splitLines(prg); r->doc.ctl = "maz"; r->doc.lathe = true; r->doc.ver = ver++;
  nc::Opt o; o.tm = nc::timeDefaults("maz");
  r->m = std::make_unique<nc::Machine>(std::vector<const nc::Doc*>{&r->doc}, 1, o); r->m->run(); r->m->finish();
  for (auto& t : r->m->tools) { ToolDef q = toolDefFromText(r->doc.lines[(size_t)t.line]); refineTool(q, r->doc.lines[(size_t)t.line]); q.kr = kr; r->run.defs.push_back(q); }
  if (box) r->run.start.initBox(-60, 60, -40, 40, -30, 0); else r->run.start.initCyl(0, 60, 100, 0);
  runSolid(r->run, *r->m); r->L = cutLoads(*r->m, r->run);
  return r;
}
static const CutLoad& at(R& r, int line) { static CutLoad no; const CutLoad* b = &no; double len = 0; for (size_t i = 0; i < r.L.size(); i++) if (r.m->steps[i].line + 1 == line && r.L[i].in && r.m->steps[i].len > len) { len = r.m->steps[i].len; b = &r.L[i]; } return *b; }
int main() {
  const std::string H = "%\nO1\nG21 G90 G94 G17 G54\nN1 T1 M6 (";  // linje 1–4
  auto mill = [&](const std::string& tool, const std::string& path) { return go(H + tool + ")\nM200\nG10.9 X0\nG97 S5000 M3\n" + path + "\nM30\n%", true); };  // banen fra linje 8
  // langs kanten: ae 2, ap 5, fz = 1000/(5000*4) = 0,05
  auto r = mill("PINNEFRES D10 Z4", "G0 X-80. Y-43. Z-5.\nG1 X80. F1000");
  near("ae", at(*r, 9).ae, 2, 0.35); near("ap", at(*r, 9).ap, 5, 0.25); near("fz", at(*r, 9).fz, 0.05, 0.001); near("hex", at(*r, 9).hex, calc::hex(0.05, 2, 10), 0.005);
  // spor i full bredde, så en smalere passering
  r = mill("PINNEFRES D10 Z4", "G0 X-80. Y0. Z-3.\nG1 X80. F1000\nG0 Z5.\nX-80. Y6.\nZ-3.\nG1 X80.");
  near("spor ap", at(*r, 9).ap, 3, 0.2); near("spor ae", at(*r, 9).ae, 10, 1.4); near("spor hex", at(*r, 9).hex, 0.05, 0.001); near("neste ae", at(*r, 13).ae, 6, 0.8);
  // planfres 45°
  r = mill("PLANFRES D63 Z5", "G0 X-100. Y-10. Z-2.\nG1 X100. F2000"); near("planfres ap", at(*r, 9).ap, 2, 0.3);
  // spor med akse langs X (B90)
  r = go(H + "PINNEFRES D10 Z4)\nM200\nG10.9 X0\nG97 S5000 M3\nG0 B90. C0.\nG0 X52. Y-50. Z-15.\nG1 Y50. F1000\nM30\n%", true);
  near("B90 ap", at(*r, 10).ap, 8, 0.4); near("B90 ae", at(*r, 10).ae, 10, 1.3);
  // boring og dreiing
  r = mill("BOR D8", "G0 X0. Y0. Z2.\nG1 Z-20. F1000"); near("bor fz", at(*r, 9).fz, 0.1, 0.002);
  r = go("%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (CNMG 120408)\nM202\nG10.9 X1\nG97 S500 M203\nG0 X94. Z2.\nG1 Z-30. F0.3\nG0 X96. Z2.\nX90.\nG1 Z-20. F0.2\nM30\n%", false, 95);
  near("dreiing ap", at(*r, 9).ap, 3.09, 0.15); near("dreiing f", at(*r, 9).fz, 0.3, 0.002); near("dreiing ap 2", at(*r, 12).ap, 2, 0.15);
  // konstant skjærefart: S er m/min, og matingen per omdreining er den som står i programmet, på diameteren og ved planing
  for (const char* S : {"G97 S500 M203\n(samme)\n", "G50 S3000\nG96 S200 M203\n"}) {
    r = go(std::string("%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (CNMG 120408)\nM202\nG10.9 X1\n") + S + "G0 X94. Z2.\nG1 Z-30. F0.25\nG0 X104. Z5.\nX94. Z-2.\nG1 X40.\nG0 Z5.\nX86.\nG1 Z-20.\nM30\n%", false, 95);
    const std::string n = S[2] == '7' ? "G97 " : "G96 ";
    near(n + "lengde f", at(*r, 10).fz, 0.25, 0.002); near(n + "planing f", at(*r, 13).fz, 0.25, 0.003); near(n + "planing ap", at(*r, 13).ap, 2, 0.15); near(n + "lengde 2 f", at(*r, 16).fz, 0.25, 0.002);
    std::vector<double> u; const auto p = loadPeaks(*r->m, r->L, LOAD_HEX, 1.6, u);
    near(n + "topper i sponlykkelse", (double)p.size(), 0, 0);
  }
  // topp: samme fres tar jevnt 1 mm, og så et steg med 6 mm
  std::string P; int l = 8; for (int i = 0; i < 6; i++) { char b[200]; std::snprintf(b, sizeof b, "G0 X-80. Y%d. Z-5.\nG1 X80. F1000\nG0 Z5.\n", -44 + i); P += b; }
  P += "G0 X-80. Y-33. Z-5.\nG1 X80. F1000"; l += 6 * 3 + 1;
  r = mill("PINNEFRES D10 Z4", P);
  std::vector<double> us; auto pk = loadPeaks(*r->m, r->L, LOAD_AREA, 1.6, us);
  n++; if (pk.size() != 1 || r->m->steps[(size_t)pk[0].step].line + 1 != l) { bad++; std::printf("FEIL topper: %d, linje %d, ventet %d\n", (int)pk.size(), pk.empty() ? 0 : r->m->steps[(size_t)pk[0].step].line + 1, l); }
  std::printf("belastning: %d av %d ok\n", n - bad, n);
  return bad != 0;
}
