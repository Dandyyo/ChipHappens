// Prøver motoren og omformingen av kode: ,C og ,R, kontroller, endegrenser, speiling, rotasjon med mer.
// Omformet kode kjøres i simulatoren, og banen skal være den samme som når punktene omformes direkte.
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

#include "engine/analyze.h"
#include "engine/machine.h"
#include "engine/xform.h"
using namespace nc;

static int bad = 0, n = 0;
static void ok(bool b, const std::string& what) { n++; if (!b) { bad++; std::printf("AVVIK %s\n", what.c_str()); } }
struct Run { Doc d; std::unique_ptr<Machine> m; };
static std::unique_ptr<Run> run(const std::string& t, const std::string& ctl, Opt o = Opt()) {
  auto r = std::make_unique<Run>();
  static long long ver = 1;
  r->d.id = 1; r->d.lines = splitLines(t); r->d.ctl = ctl; r->d.lathe = true; r->d.ver = ver++;
  o.tm = timeDefaults(ctl);
  r->m = std::make_unique<Machine>(std::vector<const Doc*>{&r->d}, 1, o);
  r->m->run(); r->m->finish();
  return r;
}
static bool has(const Machine& m, const std::string& s, int line = -1) { for (auto& p : m.probs) if (p.msg.find(s) != std::string::npos && (line < 0 || p.line == line)) return true; return false; }
static V3 pt(const Machine& m, int i) { return {m.pts[(size_t)i * 3], m.pts[(size_t)i * 3 + 1], m.pts[(size_t)i * 3 + 2]}; }
static bool near(const V3& a, double x, double y, double z, double e = 2e-3) { return std::fabs(a[0] - x) < e && std::fabs(a[1] - y) < e && std::fabs(a[2] - z) < e; }

static void corners() {
  const std::string H = "%\nO1\nT1 M6\nG21 G90 G94 G17 G54\nM200\nG10.9 X0\nG97 S1000 M3\nG0 X0. Y0. Z0.\n";
  auto r = run(H + "G1 X20. ,C3. F100\nY30. ,R5.\nX50.\nM30\n%", "maz");
  auto& S = r->m->steps;
  // eksempelet i boken: ,C er avstanden fra det tenkte hjørnet
  int k = 0; while (k < (int)S.size() && S[(size_t)k].t == 0) k++;
  ok((int)S.size() == k + 5, "antall steg med ,C og ,R: " + std::to_string(S.size() - (size_t)k));
  if ((int)S.size() == k + 5) {
    ok(near(pt(*r->m, S[k].b), 17, 0, 0), "slutt før fas"); ok(near(pt(*r->m, S[k + 1].b), 20, 3, 0), "slutt på fas"); ok(S[k + 1].corner && S[k + 1].line == S[k].line, "fasen hører til blokken med ,C");
    ok(near(pt(*r->m, S[k + 2].b), 20, 25, 0), "slutt før radius"); ok(near(pt(*r->m, S[k + 3].b), 25, 30, 0), "slutt på radius"); ok(near(pt(*r->m, S[k + 4].b), 50, 30, 0), "slutt");
    for (int i = S[k + 3].a; i <= S[k + 3].b; i++) { auto p = pt(*r->m, i); ok(std::fabs(std::hypot(p[0] - 25, p[1] - 25) - 5) < 1e-6, "punkt på hjørneradien"); }
    ok(S[k + 3].t == 2, "hjørneradien går med klokken");
    ok(std::fabs(S[k].len - 17) < 1e-9 && std::fabs(S[k + 2].len - 22) < 1e-9 && std::fabs(S[k + 3].len - 5 * PI / 2) < 0.01, "lengder");
  }
  // inkrementelt regnes neste blokk fra det tenkte hjørnet
  r = run(H + "G91 G1 X20. ,C3. F100\nY30.\nG90\nM30\n%", "maz");
  ok(near(pt(*r->m, (int)r->m->pts.size() / 3 - 1), 20, 30, 0), "G91 etter ,C");
  // dreiing: X i diameter, i kontur med G271 og G270
  r = run("%\nO1\nG21 G90 G18\nG10.9 X1\nT1 M6\nG97 S500 M203\nG95\nG0 X80. Z2.\nG271 U2. R0.5\nG271 P10 Q20 U0. W0. F0.2\nN10 G0 X36.\nG1 Z0.\nX50. ,C2.\nZ-20. ,R3.\nN20 X82.\nG270 P10 Q20\nM30\n%", "maz");
  bool f1 = false, f2 = false, f3 = false;
  for (auto& s : r->m->steps) { auto b = pt(*r->m, s.b), a = pt(*r->m, s.a); if (near(a, 23, 0, 0) && near(b, 25, 0, -2)) f1 = true; if (near(b, 25, 0, -17)) f2 = true; if (near(b, 28, 0, -20)) f3 = true; }
  ok(f1 && f2 && f3, "fas og radius i G270-kontur");
  r = run(H + "G1 X20. ,C30. F100\nY30.\nM30\n%", "maz"); ok(has(*r->m, "for stor", 8), "for stor fas");
  r = run(H + "G1 X20. ,C3. F100\nG0 Y30.\nM30\n%", "maz"); ok(has(*r->m, "neste bevegelse", 8), "ilgang etter fas");
  r = run(H + "G1 X20. ,R3. F100\nM30\n%", "maz"); ok(has(*r->m, "neste bevegelse", 8), "ingenting etter radius");
  r = run(H + "G1 X20. ,C3. ,R2. F100\nY30.\nM30\n%", "maz"); ok(near(pt(*r->m, r->m->steps.back().a), 20, 2, 0), "den siste av ,C og ,R gjelder");
  r = run(H + "G1 X20. ,C3. F100\nX40.\nM30\n%", "maz"); ok(near(pt(*r->m, r->m->steps.back().a), 20, 0, 0), "rett frem gir ikke hjørne");
  Opt o; o.legacyTime = true; r = run(H + "G1 X20. ,C3. F100\nY30.\nM30\n%", "maz", o); ok(has(*r->m, "vises som skarpt"), "gammel oppførsel mot JS");
}
static void checks() {
  Opt o; o.ck.smax[0] = 12000; o.ck.smax[1] = 3300; o.ck.smax[2] = 4000;
  auto r = run("%\nO1\nG21 G90 G18\nT1 M6\nG96 S200 M203\nG95\nG0 X80. Z2.\nG1 Z-5. F0.2\nM30\n%", "maz", o);
  ok(has(*r->m, "uten turtallsgrense", 4), "G96 uten grense");
  r = run("%\nO1\nG21 G90 G18\nT1 M6\nG92 S3000 R1\nG96 S200 M203\nG95\nG0 X80. Z2.\nG1 Z-5. F0.2\nM30\n%", "maz", o);
  ok(!has(*r->m, "turtallsgrense") && !has(*r->m, "går høyst"), "G96 med grense");
  r = run("%\nO1\nG21 G90 G18\nT1 M6\nG92 S5000 R1\nG96 S200 M203\nG95\nG0 X4. Z2.\nG1 Z-5. F0.2\nM30\n%", "maz", o);
  ok(has(*r->m, "hovedspindelen går høyst 3300", 5), "G96 over maks");
  r = run("%\nO1\nG21 G90 G17 G94\nT1 M6\nG97 S14000 M3\nG0 X80. Z2.\nG1 Z-5. F200\nM30\n%", "maz", o);
  ok(has(*r->m, "fresespindelen går høyst 12000", 4), "S over maks på fres");
  std::string t = "%\nO1\nG21 G90 G17 G94\n";
  for (int i = 1; i < 5; i++) { std::string q = std::to_string(i); t += "T" + q + " M6\nG97 S1000 M3\nG43 H" + (i == 3 ? "2" : q) + " Z50.\nG41 D" + std::to_string(50 + i) + " G1 X10. F100\nG40 X0.\n"; }
  r = run(t + "M30\n%", "maz", o);
  ok(has(*r->m, "H2 brukes sammen med T3"), "H mot T"); ok(!has(*r->m, "D5"), "D = T + 50 godtas");
  r = run("%\nO1\nG21 G90 G17 G94\nT01.01 M6\nG97 S1000 M3\nG43 H#3020 Z50.\nG1 X10. F100\nT02.01 M6\nG43 H1 Z50.\nG1 X20.\nM30\n%", "maz", o);
  ok(!has(*r->m, "sammen med T1.01"), "H#3020 er verktøyet i spindelen"); ok(has(*r->m, "H1 brukes sammen med T2.01"), "H1 med T2.01");
  r = run("%\nO1\nG21 G90 G17 G94\nT1005\nG361 B0 D0\nG97 S1000 M13\nG43 H5 Z50.\nG1 X10. F100\nT1006\nG361 B0 D0\nG43 H5 Z50.\nG1 X20.\nM30\n%", "ntx", o);
  ok(!has(*r->m, "sammen med T1005"), "H5 er korreksjonen til T1005"); ok(has(*r->m, "H5 brukes sammen med T1006"), "H5 med T1006");
  // endegrenser
  Limits L; L.z = L.b = L.c = true; L.z0 = -100; L.b0 = -30; L.b1 = 120; L.c0 = 0; L.c1 = 180;
  o.lim = L;
  r = run("%\nO1\nG21 G90 G17 G94\nT1 M6\nM200\nG97 S1000 M3\nG0 B150.\nB90.\nG0 X80. C190. Z2.\nC10.\nC370.\nG1 Z-105. F200\nM30\n%", "maz", o);
  ok(has(*r->m, "B 150 er utenfor", 6), "B-grense"); ok(has(*r->m, "C 190 er utenfor", 8), "C-grense"); ok(!has(*r->m, "C 10 ") && !has(*r->m, "C 370 "), "C innenfor, også etter en omdreining"); ok(has(*r->m, "Z -105 er utenfor", 11), "Z-grense");
  uint8_t m = 0; for (auto& s : r->m->steps) m |= s.lim;
  ok(m == (4 | 16) || m == (4 | 8 | 16), "bitmaske " + std::to_string(m));
}

// Kjør koden før og etter, og sammenlign endepunktene med f(punkt)
static void same(const std::string& name, const std::string& ctl, const std::string& head, const std::string& body, const std::string& tail, Xform x, const std::function<V3(V3)>& f, int skipStart = 0) {
  x.ctl = ctl;
  auto h = splitLines(head), b = splitLines(body);
  std::vector<std::string> all = h; all.insert(all.end(), b.begin(), b.end());
  int a0 = (int)h.size(), a1 = (int)all.size();
  for (auto& q : splitLines(tail)) all.push_back(q);
  auto R = xform(all, a0, a1, x);
  std::string t0 = join(all, "\n"), t1 = join(R.lines, "\n");
  auto r0 = run(t0, ctl), r1 = run(t1, ctl);
  auto err = [&](const std::string& w) { ok(false, name + ": " + w); if (bad < 4) std::printf("%s\n", t1.c_str()); };
  for (auto& s : R.skipped) return err("linje " + std::to_string(s.first + 1) + " hoppet over: " + s.second);
  for (auto& p : r1->m->probs) if (p.sev == "feil") return err("feil i omformet kode: " + p.msg);
  if (r0->m->steps.size() != r1->m->steps.size()) return err("ulikt antall steg");
  int seen = 0;
  for (size_t i = 0; i < r0->m->steps.size(); i++) {
    auto &s0 = r0->m->steps[i], &s1 = r1->m->steps[i];
    if (s0.line < a0 || s0.line >= a1) continue;
    if (s0.b - s0.a != s1.b - s1.a) {  // buer deles i ulikt antall punkter ved avrunding: sammenlign bare endepunktet
      V3 p = f(pt(*r0->m, s0.b)), q = pt(*r1->m, s1.b);
      if (s0.t < 2 || !near(p, q[0], q[1], q[2], 5e-3)) return err("endepunkt i linje " + std::to_string(s0.line + 1));
      seen++; continue;
    }
    if (seen++ < skipStart) continue;
    for (int k = (seen == 1 ? 1 : 0); k <= s0.b - s0.a; k++) {
      V3 p = f(pt(*r0->m, s0.a + k)), q = pt(*r1->m, s1.a + k);
      if (!near(p, q[0], q[1], q[2], 5e-3)) return err("linje " + std::to_string(s0.line + 1) + ": " + fmt(p[0]) + " " + fmt(p[1]) + " " + fmt(p[2]) + " mot " + fmt(q[0]) + " " + fmt(q[1]) + " " + fmt(q[2]));
    }
  }
  ok(seen > 0 && R.n > 0, name);
}
static void xforms() {
  const std::string H = "%\nO1\nG21 G90 G94 G17 G54\nT1 M6\nM200\nG10.9 X0\nG97 S1000 M3\nG0 X0. Y0. Z5.";
  const std::string B = "G0 X10. Y5. Z5.\nG1 Z-2. F100\nX30.\nG3 X40. Y15. R10.\nG1 Y25.\nG2 X30. Y35. I0. J10.\nG1 X12.\nG3 X12. Y15. R-10.\nG1 X10.\nG91 X5. Y3.\nG2 X4. Y4. I4. J0.\nG90\nG1 X10. Y5.\nG0 Z5.";
  const std::string T = "M30\n%";
  Xform x;
  x.d = {5, -3, 1}; same("flytt", "maz", H, B, T, x, [](V3 p) { return V3{p[0] + 5, p[1] - 3, p[2] + 1}; });
  for (int a = 0; a < 3; a++) { Xform q; q.kind = Xform::MIRROR; q.axis = a; q.c = {7, 7, 1}; same("speil " + std::to_string(a), "maz", H, B, T, q, [a, q](V3 p) { p[(size_t)a] = 2 * q.c[(size_t)a] - p[(size_t)a]; return p; }); }
  for (double w : {90., 180., 30., -47.}) { Xform q; q.kind = Xform::ROTATE; q.ang = w; q.c = {3, -2, 0}; same("roter " + fmt(w), "maz", H, B, T, q, [w](V3 p) { double c = std::cos(w * D2R), s = std::sin(w * D2R), u = p[0] - 3, v = p[1] + 2; return V3{3 + u * c - v * s, -2 + u * s + v * c, p[2]}; }); }
  { Xform q; q.kind = Xform::SCALE; q.k = {2, 2, 0.5}; q.c = {1, 2, 0}; same("skaler", "maz", H, B, T, q, [](V3 p) { return V3{1 + (p[0] - 1) * 2, 2 + (p[1] - 2) * 2, p[2] * 0.5}; }); }
  auto id = [](V3 p) { return p; };
  for (int k : {Xform::TO_IJK, Xform::TO_R, Xform::TO_INC, Xform::TO_ABS}) { Xform q; q.kind = k; same("omregning " + std::to_string(k), "maz", H, B, T, q, id); }
  // makrouttrykk
  const std::string BM = "#1=4.\nG0 X#1 Y[#1+2.] Z5.\nG1 X-#1 F100\nY[#1*3.]\nG0 Z5.";
  same("flytt makro", "maz", H, BM, T, x, [](V3 p) { return V3{p[0] + 5, p[1] - 3, p[2] + 1}; });
  { Xform q; q.kind = Xform::MIRROR; q.axis = 0; q.c = {-2, 0, 0}; same("speil makro", "maz", H, BM, T, q, [](V3 p) { p[0] = -4 - p[0]; return p; }); }
  { Xform q; q.kind = Xform::SCALE; q.k = {3, 3, 3}; q.c = {-2, 1, 0}; same("skaler makro", "maz", H, BM, T, q, [](V3 p) { return V3{-2 + (p[0] + 2) * 3, 1 + (p[1] - 1) * 3, p[2] * 3}; }); }
  // borsyklus: R og Z er høyder på Integrex
  const std::string BD = "G98 G81 X10. Y5. Z-12. R2. F100\nX20.\nY15.\nG80";
  same("flytt bor", "maz", H, BD, T, x, [](V3 p) { return V3{p[0] + 5, p[1] - 3, p[2]}; }, 99);
  { Xform q; q.kind = Xform::ROTATE; q.ang = 25; same("roter bor", "maz", H, BD, T, q, [](V3 p) { double c = std::cos(25 * D2R), s = std::sin(25 * D2R); return V3{p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2]}; }); }
  // dreiing med diameter, G18
  const std::string HL = "%\nO1\nG21 G18 G99\nT0101\nG97 S500 M3\nG0 X60. Z5.", BL = "G0 X20. Z2.\nG1 Z-10. F0.2\nG2 X26. Z-13. R3.\nG1 X36.\nU4. W-2.\nG3 X50. Z-20. I0. K-5.\nG1 Z-30.";
  x.d = {4, 0, -2}; same("flytt dreiing", "fl", HL, BL, T, x, [](V3 p) { return V3{p[0] + 2, p[1], p[2] - 2}; });
  { Xform q; q.kind = Xform::MIRROR; q.axis = 2; q.c = {0, 0, -5}; same("speil Z dreiing", "fl", HL, BL, T, q, [](V3 p) { p[2] = -10 - p[2]; return p; }); }
  for (int k : {Xform::TO_IJK, Xform::TO_INC, Xform::TO_ABS}) { Xform q; q.kind = k; same("omregning dreiing " + std::to_string(k), "fl", HL, k == Xform::TO_IJK ? "G0 X20. Z2.\nG1 Z-10. F0.2\nG2 X26. Z-13. R3.\nG1 X36." : BL, T, q, id); }
  { Xform q; q.kind = Xform::ROTATE; q.ang = 10; q.c = {20, 0, 0}; same("roter dreiing", "fl", HL, BL, T, q, [](V3 p) { double c = std::cos(10 * D2R), s = std::sin(10 * D2R), u = p[2], v = p[0] - 10; return V3{10 + u * s + v * c, p[1], u * c - v * s}; }); }
  // tekst
  auto one = [](const std::string& s, Xform q, const std::string& want) { auto r = xform({s}, 0, 1, q); ok(r.lines[0] == want, "tekst: «" + s + "» ga «" + r.lines[0] + "», ventet «" + want + "»"); };
  { Xform q; q.kind = Xform::SWAP; q.from = 'X'; q.to = 'Y'; one("N10 G1 X10. Z#5 (X1)", q, "N10 G1 Y10. Z#5 (X1)"); }
  { Xform q; q.kind = Xform::REMOVE; q.from = 'F'; one("N10 G1 X10. F200 (F1)", q, "N10 G1 X10. (F1)"); one("G1 X10. F200", q, "G1 X10."); q.from = 'M'; q.val = 8; one("M8 M3", q, "M3"); }
  { Xform q; q.d = {0, 0, 1}; one("/N5G1X10.Z-3.F.2", q, "/N5G1X10.Z-2.F.2"); one("G28 Z0", q, "G28 Z0"); one("G10 L2 P1 Z5.", q, "G10 L2 P1 Z5."); q.calc = false; one("G1 Z1500", q, "G1 Z2.5"); }
  { Xform q; q.kind = Xform::TO_INC; auto r = xform({"G90 G17", "G0 X10. Y5.", "G1 X12.", "X#1"}, 2, 4, q); ok(!r.ok && r.lines[2] == "G1 X12." && r.skipped.size() == 1, "G91 avvises når en linje ikke kan regnes om"); }
}
// Omnummerering: hopp og kall må peke på de samme blokkene etterpå
static void numbers() {
  auto go = [](const std::string& t, const char* mode = "alle") { return ops::renumber(splitLines(t), 100, 10, mode); };
  auto line = [](const ops::Renum& r, size_t i, const std::string& want) { ok(r.lines[i] == want, "omnummerering: «" + r.lines[i] + "», ventet «" + want + "»"); };
  auto a = go("O1\nN1 G0 X1.\nM98 H50 L2\nIF [#1 EQ 1] GOTO 1\nM30\nN50 G1 X2.\nM99");
  line(a, 2, "N110 M98 H140 L2"); line(a, 3, "N120 IF [#1 EQ 1] GOTO100"); line(a, 5, "N140 G1 X2."); ok(a.hop == 2, "to henvisninger");
  auto b = go("O1\nN1 M98 P2\nN2 G0 X1.\nN77 M98 P2 H5\nM30\nO2\nN77 G1 X1.\nN5 G1 X2.\nM99 P77");
  line(b, 3, "N120 M98 P2 H110"); line(b, 8, "N120 M99 P120");  // M99 P viser til N77 i O1, ikke i O2
  auto v = go("O1\nN1 M98 P2\nN2 G0 X1.\nN77 G0 X2.\nN3 T1 M6\nM30\nO2\nG1 X1.\nM99 P77", "verktoy");
  line(v, 2, "G0 X1."); line(v, 3, "N100 G0 X2."); line(v, 8, "M99 P100");
  auto c = go("O1\nM98 P3\nN7 G0 X1.\nM30\nO2\nN7 M98 P3\nM99\nO3\nM99 P7");
  ok(c.unsure.size() == 1 && c.unsure[0] == 8 && c.lines[8] == "N100 M99 P7", "to som kaller med ulike nummer meldes: " + c.lines[8]);
  ok(ops::usesN({"M98 H5"}) && ops::usesN({"M99 P10"}) && ops::usesN({"GOTO 5"}) && ops::usesN({"GOTO #1"}) && ops::usesN({"G71 P1 Q2"}) && !ops::usesN({"M98 P5", "N1 G1 X1.", "M99"}), "usesN");
}
// Ødelagte og uvanlige program
static void odd() {
  for (const std::string& x : {std::string(200000, '['), std::string(200000, '-'), "1" + [] { std::string s; for (int i = 0; i < 100000; i++) s += "+1"; return s; }()}) {
    auto r = run("O1\n#1=" + x + "\nM30", "fl");
    ok(!r->m->probs.empty(), "svært langt uttrykk gir en feil, ikke en stans");
  }
  auto r = run("O1\n#1=[[[[[1+1]*2]*2]*2]*2]\nG0 X#1\nM30", "maz");
  ok(r->m->steps.size() == 1 && std::fabs(pt(*r->m, r->m->steps[0].b)[0] - 16) < 1e-9, "fem nivåer med klammer");
  // G51.1 X er diameter på dreiebenk: speiling om X20 (radius 10) flytter X10 (radius 5) til X30 (radius 15)
  auto q = run("O1\nG21 G0 X100. Z0.\nG51.1 X20.\nG0 X10.\nM30", "fl");
  ok(std::fabs(pt(*q->m, q->m->steps.back().b)[0] - 15) < 1e-9, "speiling i X på dreiebenk: " + std::to_string(pt(*q->m, q->m->steps.back().b)[0]));
  ok(has(*run("O1\nG20 G0 X1.\nM30", "fl")->m, "tommer") && !has(*run("O1\nG21 G0 X1.\nM30", "fl")->m, "tommer"), "G20 gir et varsel");
}
int main() {
  corners(); checks(); xforms(); numbers(); odd();
  std::printf("%d av %d like\n", n - bad, n);
  return bad ? 1 : 0;
}
