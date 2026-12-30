// Skjæret mot grunnholderen: retning ved B45, B0 og B90, begge sider, emnet etterpå, holderen og lagring. Regnet for hånd.
#include <cstdio>
#include <memory>

#include "../../src/ui/solid.h"
#include "../../src/ui/loads.h"
#include "../../src/ui/toolmesh.h"
static int n = 0, bad = 0;
static void ok(const std::string& t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s %s\n", t.c_str(), w.c_str()); } }
struct R { nc::Doc doc; std::unique_ptr<nc::Machine> m; SolidRun run; };
static std::unique_ptr<R> go(const std::string& prg, double sa = -1, int side = 0, double lc = 0, double hd = 0, const char* ctl = "maz") {
  auto r = std::make_unique<R>();
  r->doc.id = 1; r->doc.lines = nc::splitLines(prg); r->doc.ctl = ctl; r->doc.lathe = true; static long long ver = 1; r->doc.ver = ver++;
  nc::Opt o; o.tm = nc::timeDefaults(ctl);
  r->m = std::make_unique<nc::Machine>(std::vector<const nc::Doc*>{&r->doc}, 1, o); r->m->run(); r->m->finish();
  for (auto& t : r->m->tools) { ToolDef q = toolDefFromText(r->doc.lines[(size_t)t.line]); q.sa = sa; q.saSide = side; if (lc > 0) q.lc = lc; q.hd = hd; if (sa >= 0) q.kr = 0; r->run.defs.push_back(q); }
  r->run.start.initCyl(0, 80, 100, 0); r->run.xf.on = false;
  runSolid(r->run, *r->m);
  return r;
}
static double deg(double a) { return a * 180 / nc::PI; }
static std::string dirs(const R& r) { std::string s; char b[64]; for (auto& q : r.run.shapes) { std::snprintf(b, 64, "%s%.1f>%.1f", s.empty() ? "" : " ", deg(q.base) + 0.0, std::fabs(deg(q.dir)) < 0.01 ? 0.0 : deg(q.dir)); s += b; } return s; }
static void is(const char* t, const R& r, const std::string& want) { ok(t, dirs(r) == want, dirs(r) + ", ventet " + want); }
// ytterradien i høyden z, langs X
static double rad(const R& r, double z) {
  Solid e = solidAt(r.run, *r.m, (int)r.m->steps.size());
  const Solid::End* E; const int y = (int)std::lround(-e.o[1] / e.h), k = (int)std::lround((z - e.o[2]) / e.h);
  auto* q = e.ray(0, k, y, &E);
  return q->n ? E[2 * q->n - 1].p : 0;
}
int main() {
  auto H = [](const char* tool, const char* b) { return std::string("%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (") + tool + ")\nM202\nG97 S500 M203\nG0 B" + b + "\n"; };
  // stikk på diameteren, 3 mm bredt og 5 mm dypt ved Z-20
  const std::string OD = "G0 X110. Z-20.\nG1 X90. F0.1\nG0 X110.\nZ50.\nM30\n%", FACE = "G0 X60. Z5.\nG1 Z-5. F0.1\nG0 Z5.\nX200.\nM30\n%", SKEW = "G0 X110. Z-15.\nG1 X90. Z-25. F0.1\nG0 X110. Z-15.\nX200.\nM30\n%";
  auto r = go(H("MGMN 300", "45.") + OD, 45); is("stikk B45, 45°", *r, "45.0>90.0");
  auto prof = [&](const R& q) { return std::fabs(rad(q, -20) - 45) < 0.05 && std::fabs(rad(q, -21.2) - 45) < 0.05 && std::fabs(rad(q, -22) - 50) < 0.05 && std::fabs(rad(q, -18) - 50) < 0.05; };
  ok("sporet er 3 mm bredt og rett", prof(*r), std::to_string(rad(*r, -21.2)) + " " + std::to_string(rad(*r, -22)));
  is("stikk B45, side valgt", *go(H("MGMN 300", "45.") + OD, 45, 1), "45.0>90.0");
  auto w = go(H("MGMN 300", "45.") + OD, 45, 2); is("stikk B45, feil side valgt", *w, "45.0>0.0"); ok("feil side gir et annet spor", !prof(*w));
  ok("rett fram i holderen gir skrått spor", !prof(*go(H("MGMN 300", "45.") + OD, 0)));
  r = go(H("MGMN 300", "45.") + OD); is("stikk B45 uten vinkel: fra banen", *r, "45.0>90.0"); ok("sporet uten vinkel", prof(*r));
  is("skrått stikk B45: fra banen", *go(H("MGMN 300", "45.") + SKEW), "45.0>45.0");
  is("planstikk B45", *go(H("MGMN 300", "45.") + FACE, 45), "45.0>0.0"); is("planstikk B45 fra banen", *go(H("MGMN 300", "45.") + FACE), "45.0>0.0");
  is("B90 rett fram", *go(H("MGMN 300", "90.") + OD, 0), "90.0>90.0"); is("B0 på tvers", *go(H("MGMN 300", "0.") + OD, 90), "0.0>90.0");
  is("B60, 30°", *go(H("MGMN 300", "60.") + OD, 30), "60.0>90.0"); is("B135, 45°", *go(H("MGMN 300", "135.") + OD, 45), "135.0>90.0");
  is("uten vinkel, B0 og B90 som før", *go(H("MGMN 300", "90.") + OD), "90.0>90.0"); is("liten skråstilling følger holderen", *go(H("MGMN 300", "95.") + OD), "95.0>95.0");
  // gjenger: utvendig, og innvendig med negativ side
  const std::string TH = "G0 X104. Z5.\nX98.\nG32 Z-30. F2.\nG0 X104.\nZ5.\nX97.\nG32 Z-30. F2.\nG0 X104.\nZ50.\nM30\n%";
  r = go(H("GJENGE 60 GRADER", "45.") + TH, 45); ok("er gjengestål", r->run.defs[0].kind == ToolDef::THREAD); is("gjenge B45, 45°", *r, "45.0>90.0");
  is("gjenge B45 fra banen", *go(H("GJENGE 60 GRADER", "45.") + TH), "45.0>90.0"); is("gjenge B45, feil side", *go(H("GJENGE 60 GRADER", "45.") + TH, 45, 2), "45.0>0.0");
  const std::string TI = "G0 X50. Z5.\nX56.\nG32 Z-30. F2.\nG0 X50.\nZ5.\nX57.\nG32 Z-30. F2.\nG0 X50.\nZ50.\nM30\n%";
  is("innvendig gjenge B0, 90°", *go(H("GJENGE 60 GRADER", "0.") + TI, 90), "0.0>-90.0"); is("innvendig gjenge B45", *go(H("GJENGE 60 GRADER", "45.") + TI), "45.0>-90.0");
  // innmating med G1 før og etter gjengen skal ikke vri skjæret
  const std::string TG = "G0 X104. Z5.\nG1 X98. F0.2\nG32 Z-30. F2.\nG1 X104. F0.2\nG0 Z5.\nG1 X97. F0.2\nG32 Z-30. F2.\nG1 X104. F0.2\nZ50.\nM30\n%";
  is("gjenge med G1 inn og ut", *go(H("GJENGE 60 GRADER", "90.") + TG), "90.0>90.0"); is("gjenge B45 med G1 inn og ut", *go(H("GJENGE 60 GRADER", "45.") + TG), "45.0>90.0");
  // samme verktøy ved flere B-vinkler: vinkelen følger holderen, og operasjonene deles
  const std::string TWO = "G0 X110. Z-20.\nG1 X90. F0.1\nG0 X110.\nZ50.\nB90.\nG0 X110. Z-40.\nG1 X90.\nG0 X110.\nB45.\nZ50.\nM30\n%";
  is("B45 og B90 med samme stål", *go(H("MGMN 300", "45.") + TWO, 45, 1), "45.0>90.0 90.0>135.0"); is("B45 og B90 fra banen", *go(H("MGMN 300", "45.") + TWO), "45.0>90.0 90.0>90.0");
  { auto q = go(H("MGMN 300", "45.") + TWO, 45); int miss = 0; for (size_t i = 0; i < q->m->steps.size(); i++) if (!q->m->steps[i].ref && q->run.shapeOf[i] < 0) miss++; ok("alle steg har en form", miss == 0, std::to_string(miss)); }
  // dreiestål: midtlinjen på platen. PCLNR er 45 fra skaftet, og gir 95° mot konturen
  const std::string T = "G0 X110. Z2.\nX90.\nG1 Z-40. F0.2\nX104.\nG0 Z2.\nM30\n%";
  r = go(H("CNMG 120408", "90.") + T, 45); is("dreiestål B90, 45°", *r, "90.0>45.0"); ok("κ 95", std::fabs(r->run.shapes[0].kr - 95) < 0.01, std::to_string(r->run.shapes[0].kr)); ok("går klar", r->run.shapes[0].gouge < 0.01);
  { ToolDef k = toolDefFromText("CNMG 120408"); k.kr = 95; k.sa = -1; std::vector<int> st; for (size_t i = 0; i < r->run.shapeOf.size(); i++) if (r->run.shapeOf[i] == 0) st.push_back((int)i); r->run.defs[0] = k; auto a = r->run.shapes[0].poly; runSolid(r->run, *r->m); auto& b = r->run.shapes[0].poly; bool same = a.size() == b.size(); for (size_t i = 0; same && i < a.size(); i++) same = std::hypot(a[i][0] - b[i][0], a[i][1] - b[i][1]) < 1e-6; ok("samme form som κ 95", same); }
  is("nøytral holder B45", *go(H("CNMG 120408", "45.") + T, 0), "45.0>45.0");
  r = go(H("CNMG 120408", "90.") + T, 0); ok("feil vinkel meldes", r->run.shapes[0].gouge > 0, std::to_string(r->run.shapes[0].gouge));
  // uten B-akse: skaftet på tvers, eller langs spindelen inne i et hull
  const std::string F = "%\nO1\nG21 G40 G97 G99 S500 M3\nT0101 (MGMN 300)\n";
  is("Fanuc, utvendig", *go(F + OD, 0, 0, 0, 0, "fl"), "90.0>90.0"); is("Fanuc, planstikk", *go(F + FACE, 90, 0, 0, 0, "fl"), "90.0>0.0");
  // holderen: skaftet ligger bak stikkdybden og går klar, men et kort blad treffer ikke uten grunn
  r = go(H("MGMN 300", "45.") + OD, 45, 0, 10, 20); ok("holder B45 går klar", r->run.bodyHits.empty() && r->run.hits.empty());
  { bool in = true; for (auto& h : r->run.shapes[0].hold) in = in && h.size() >= 4; ok("blad og skaft", in && r->run.shapes[0].hold.size() == 2 && std::fabs(r->run.shapes[0].az - r->run.shapes[0].ar) < 1e-6 && turnMesh(r->run.defs[0], r->run.shapes[0]).v.size() > 100); }
  r = go(H("MGMN 300", "45.") + OD, 45, 0, 3, 20); ok("for kort blad treffer", !r->run.bodyHits.empty());
  for (double b : {0., 45., 90., 120.}) for (double a : {0., 45., 70., 135., 180.}) for (int s : {1, 2}) for (const char* t : {"MGMN 300", "GJENGE 60 GRADER", "CNMG 120408", "RCMT 1204"}) {
    r = go(H(t, (std::to_string((int)b) + ".").c_str()) + OD, a, s);
    const double want = std::remainder(b + (s == 1 ? a : -a), 360.0);
    bool fine = r->run.shapes.size() == 1 && std::fabs(std::remainder(deg(r->run.shapes[0].dir) - want, 360.0)) < 0.01 && r->run.shapes[0].poly.size() >= 3;
    for (auto& h : r->run.shapes[0].hold) { fine = fine && h.size() >= 3; for (auto& p : h) fine = fine && std::isfinite(p[0]) && std::isfinite(p[1]); }
    ok(std::string("alle vinkler ") + t, fine, std::to_string(b) + " " + std::to_string(a) + " " + dirs(*r));
  }
  // lagring: 0 er en vinkel, og eldre innstillinger uten feltet er «fra banen»
  ToolDef d = toolDefFromText("MGMN 300"), e; d.sa = 0; ok("0 lagres", toolFromJson(toolToJson(d), e) && e.sa == 0 && e.saSide == 0);
  d.sa = 45; d.saSide = 2; ok("45 lagres", toolFromJson(toolToJson(d), e) && e.sa == 45 && e.saSide == 2); d.sa = -1; ok("tom lagres ikke", !toolToJson(d).contains("sa") && toolFromJson(toolToJson(d), e) && e.sa == -1 && e.saSide == 0);
  std::printf("%d kontroller, %d feil\n", n, bad);
  return bad ? 1 : 0;
}
