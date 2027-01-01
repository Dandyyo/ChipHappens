// 75°-holdere (DCRNR, DCKNR, PCKNR) med 100°-hjørnet på platen, og krysningspunkt som programmert punkt. Regnet for hånd.
// Tuppen: de skarpe kantene møtes 0,8/sin 50 = 1,0443 fra senteret av nesen. Midtlinjen er 55° fra Z på DCRNR og 35° på DCKNR.
// Krysningspunktet: neste hjørne (80°, R0,8) ligger 12,896 mm langs kanten, og med κ 75 rekker det 2,917 mm lenger enn tuppen.
#include <cstdio>
#include <functional>
#include <memory>

#include "../../src/ui/solid.h"
static int n = 0, bad = 0;
static void ok(const std::string& t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s %s\n", t.c_str(), w.c_str()); } }
static void near(const std::string& t, double a, double b, double e) { ok(t, std::fabs(a - b) <= e, std::to_string(a) + ", ventet " + std::to_string(b)); }
struct R { nc::Doc doc; std::unique_ptr<nc::Machine> m; SolidRun run; Solid end; };
static std::unique_ptr<R> go(const std::string& prg, const std::function<void(ToolDef&)>& set = {}, double hole = 0, const char* ctl = "maz") {
  auto r = std::make_unique<R>();
  r->doc.id = 1; r->doc.lines = nc::splitLines(prg); r->doc.ctl = ctl; r->doc.lathe = true; static long long ver = 1; r->doc.ver = ver++;
  nc::Opt o; o.tm = nc::timeDefaults(ctl);
  r->m = std::make_unique<nc::Machine>(std::vector<const nc::Doc*>{&r->doc}, 1, o); r->m->run(); r->m->finish();
  for (auto& t : r->m->tools) { ToolDef q = toolDefFromText(r->doc.lines[(size_t)t.line]); if (set) set(q); r->run.defs.push_back(q); }
  r->run.start.initCyl(0, 80, 100, hole); r->run.xf.on = false;
  std::vector<ToolInfo> ti(r->run.defs.size()); for (size_t i = 0; i < ti.size(); i++) ti[i].geo.r = compRadius(r->run.defs[i]);
  r->run.comp = compensate(*r->m, ti);
  runSolid(r->run, *r->m);
  r->end = solidAt(r->run, *r->m, (int)r->m->steps.size());
  return r;
}
static double deg(double a) { return a * 180 / nc::PI; }
// ytre (eller indre) radius nær høyden z; z settes til høyden strålen faktisk ligger i
static double rad(const R& r, double& z, bool inner = false) {
  const Solid& e = r.end; const Solid::End* E; const int y = (int)std::lround(-e.o[1] / e.h), k = (int)std::lround((z - e.o[2]) / e.h);
  z = e.o[2] + k * e.h; auto* q = e.ray(0, k, y, &E); if (!q->n) return 0;
  return inner ? E[2 * q->n - 2].p : E[2 * q->n - 1].p;
}
// høyden på endeflaten nær radien x
static double top(const R& r, double& x) {
  const Solid& e = r.end; const Solid::End* E; const int y = (int)std::lround(-e.o[1] / e.h), k = (int)std::lround((x - e.o[0]) / e.h);
  x = e.o[0] + k * e.h; auto* q = e.ray(2, y, k, &E); return q->n ? E[2 * q->n - 1].p : -1e9;
}
int main() {
  const double T15 = std::tan(15 * nc::PI / 180);
  // kommentarene
  auto D = [](const char* t) { return toolDefFromText(t); };
  { ToolDef d = D("DCRNR 16 4DM1"); ok("DCRNR", d.kind == ToolDef::TURN && d.shape == 'C' && d.ang == 100 && d.kr == 75 && !d.face); near("DCRNR 1 tomme skaft", d.hd, 25.4, 1e-9); }
  { ToolDef d = D("DCKNR 12 4B"); ok("DCKNR", d.shape == 'C' && d.ang == 100 && d.kr == 75 && d.face); near("DCKNR 3/4 tomme skaft", d.hd, 19.05, 1e-9); }
  { ToolDef d = D("DCKNR-124B"); near("uten mellomrom", d.hd, 19.05, 1e-9); }
  { ToolDef d = D("DCRNR 2525M12 CNMG 120408"); ok("med plate", d.ang == 100 && d.kr == 75 && d.R == 0.8 && d.ic == 12.7 && d.hd == 25 && d.name == "CNMG 120408"); }
  for (const char* t : {"A25R-PCKNR 12", "S25R PCKNR 12"}) { ToolDef d = D(t); ok(std::string("borestang ") + t, d.ang == 100 && d.kr == 75 && !d.face && d.hd == 25 && d.R == 0.8 && !d.known); }
  { ToolDef d = D("PCLNR 2525M12"); ok("PCLNR som før", d.ang == 80 && d.kr == 95 && !d.face && d.hd == 25); d = D("DSKNR 2525M12"); ok("DSKNR", d.ang == 90 && d.kr == 75 && d.face); d = D("PCBNR 2525M12"); ok("PCBNR", d.ang == 100 && d.kr == 75 && !d.face); d = D("CNMG 120408"); ok("bare plate", d.ang == 80 && d.kr == 0); }
  // stilene i ISO 5608, tabell 3. «End cutting» (C, F, K, U, W) planer på rett skaft og dreier langs på borestang. P: 117,5°. Form F og G (90°) regnes som 91°, så de går klar av en skulder på 90°
  { struct H { const char* t; double ang, kr; bool face; double dir; };  // dir: midtlinjen fra Z når kappen er 180 - κ (90 - det ved planing)
    for (const H& h : std::initializer_list<H>{{"SVPBR 2525M16", 35, 117.5, false, 45}, {"DCMNN 2525M12", 80, 50, false, 90}, {"PTFNR 2525M16", 60, 91, true, 31}, {"STFCR 1616H11", 60, 91, true, 31}, {"A16R-STFCR 11", 60, 91, false, 59}, {"S20S-STUCR 11", 60, 93, false, 57}, {"PTGNR 2525M16", 60, 91, false, 59}, {"SCLCR 1212F09", 80, 95, false, 45}}) {
      const ToolDef d = D(h.t); ok(std::string(h.t) + " form", d.ang == h.ang && d.kr == h.kr && d.face == h.face, std::to_string(d.ang) + " " + std::to_string(d.kr) + " " + std::to_string(d.face));
      const double l = 180 - d.kr - d.ang / 2; near(std::string(h.t) + " midtlinje", d.face ? 90 - l : l, h.dir, 1e-9); } }
  // vinklene mot holderaksen
  auto H = [](const char* c) { for (auto& h : turnHolders()) if (std::string(h.code).find(c) != std::string::npos) return h; std::printf("mangler %s\n", c); bad++; return turnHolders()[0]; };
  near("PCLNR 45", holderAngle(H("PCLNR")), 45, 1e-9); near("DCRNR 35", holderAngle(H("DCRNR")), 35, 1e-9); near("DCKNR 55", holderAngle(H("DCKNR")), 55, 1e-9); near("PCKNR innvendig 55", holderAngle(H("A..-PCKNR")), 55, 1e-9); near("SVVBN nøytral", holderAngle(H("SVVBN")), 0, 1e-9);
  for (size_t i = 0; i < turnHolders().size(); i++) for (bool rel : {false, true}) { ToolDef d = D("CNMG 120408"); applyHolder(d, turnHolders()[i], rel); ok(std::string("kjenner igjen ") + turnHolders()[i].code, holderOf(d, turnHolders()[i].bar) == (int)i, std::to_string(holderOf(d, turnHolders()[i].bar))); }

  const std::string A = "%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (CNMG 120408)\nM202\nG97 S500 M203\nG0 B90.\n", B0 = "%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (CNMG 120408)\nM202\nG97 S500 M203\nG0 B0.\n";
  const std::string FACE = "G0 X110. Z-3.\nG1 X40. F0.2\nG0 Z5.\nX200.\nM30\n%";
  const std::string OD2 = "G0 X110. Z2.\nX90.\nG1 Z-40. F0.2\nG0 X110.\nZ2.\nM30\n%", ID2 = "G0 X50. Z2.\nG1 Z-40. F0.2\nG0 X38.\nZ2.\nM30\n%";
  auto use = [&](const char* c, bool rel, int ref = 0) { return [=](ToolDef& d) { applyHolder(d, H(c), rel); d.ref = ref; }; };
  const double q = 0.8 / std::sin(50 * nc::PI / 180), c55 = std::cos(55 * nc::PI / 180), s55 = std::sin(55 * nc::PI / 180);
  const double lo = 0.8 - q * s55, hi = 0.8 - q * c55;  // der kantene møtes, sett fra tuppen: -0,055 og 0,201
  const double RD = nc::PI / 180, ext = -(hi - 12.7 / std::sin(80 * RD) * std::cos(75 * RD) + 0.8 / std::sin(40 * RD) * std::cos(35 * RD) - 0.8);  // hvor langt neste hjørne stikker forbi tuppen
  near("ytterpunktet", ext, 2.917, 1e-3);
  near("0,8 - 1,0443 sin 55", lo, -0.0555, 1e-3); near("0,8 - 1,0443 cos 55", hi, 0.2010, 1e-3);
  for (int ref : {0, (int)ToolDef::CROSS}) for (bool rel : {false, true}) {
    const std::string nm = std::string(ref ? "krysningspunkt " : "tupp ") + (rel ? "mot holder " : "κ ");
    const double a = ref ? hi + ext : hi, b = lo, up = 0;  // krysningspunktet flytter skjæret 2,917 mm i materetningen, og ingenting på tvers
    // utvendig lengdedreiing: 45 mm radius, og skulderen heller 15°
    auto r = go(A + OD2, use("DCRNR", rel, ref));
    near(nm + "DCRNR midtlinje", deg(r->run.shapes[0].dir), 55, 1e-6); near(nm + "DCRNR går klar", r->run.shapes[0].gouge, 0, 1e-9);
    if (rel) near(nm + "DCRNR κ", r->run.shapes[0].kr, 75, 1e-6);
    double z = -20, v = rad(*r, z); near(nm + "DCRNR radius", v, 45 + up, 0.01);
    z = -40.9 + (ref ? ext : 0); v = rad(*r, z); near(nm + "DCRNR skulder", v, 45 + b + (a - z - 40) / T15, 0.03);
    ok(nm + "DCRNR uten treff", r->run.hits.empty());
    // planing mot senter: flaten i Z-3, og skulderen heller 15° den andre veien
    r = go(A + FACE, use("DCKNR", rel, ref));
    near(nm + "DCKNR midtlinje", deg(r->run.shapes[0].dir), 35, 1e-6); near(nm + "DCKNR går klar", r->run.shapes[0].gouge, 0, 1e-9);
    if (rel) near(nm + "DCKNR κ", r->run.shapes[0].kr, 75, 1e-6);
    double x = 30; v = top(*r, x); near(nm + "DCKNR flate", v, -3 + up, 0.01);
    x = 19.7 + (ref ? ext : 0); v = top(*r, x); near(nm + "DCKNR skulder", v, -3 + b + (20 + a - x) / T15, 0.03);
    // innvendig lengdedreiing i Ø40: hull Ø50, skulderen heller 15°
    r = go(B0 + ID2, use("A..-PCKNR", rel, ref), 40);
    near(nm + "PCKNR midtlinje", deg(r->run.shapes[0].dir), -55, 1e-6);
    ok(nm + "PCKNR er borestang", r->run.shapes[0].bore);
    z = -20; v = rad(*r, z, true); near(nm + "PCKNR radius", v, 25 - up, 0.01);
    z = -40.9 + (ref ? ext : 0); v = rad(*r, z, true); near(nm + "PCKNR skulder", v, 25 - b - (a - z - 40) / T15, 0.03);
  }
  // 75° kan ikke dreie en skulder på 90°, og det skal meldes
  near("75° mot 90° skulder meldes", go(A + "G0 X110. Z2.\nX90.\nG1 Z-40. F0.2\nX99.\nX104. Z-42.\nG0 Z2.\nM30\n%", use("DCRNR", false))->run.shapes[0].gouge, 4.5, 0.1);
  // Fanuc uten B-akse, holderkoden rett fra kommentaren
  { auto r = go("%\nO1\nG21 G40 G97 G99 S500 M3\nT0101 (DCKNR 2525M12)\n" + FACE, {}, 0, "fl"); near("Fanuc DCKNR", deg(r->run.shapes[0].dir), 35, 1e-6); }
  // SVPBR: kantene står 62,5° (foran) og 27,5° (bak) fra Z. Den går klar av en skulder på 90° og 18° nedover, men ikke 45° nedover. Med 62,5° som vinkel sto platen speilvendt
  for (double dz : {15., 5.}) { auto r = go("%\nO1\nG21 G40 G97 G99 S500 M3\nT0101 (SVPBR 2525M16)\nG0 X70. Z-10.\nG1 X60. F0.2\nX50. Z-" + nc::fmt(10 + dz) + ".\nZ-40.\nX70.\nG0 Z5.\nM30\n%", {}, 0, "fl"); near("SVPBR midtlinje", deg(r->run.shapes[0].dir), 45, 1e-6); if (dz > 10) near("SVPBR 18° nedover og skulder", r->run.shapes[0].gouge, 0, 1e-6); else ok("SVPBR 45° nedover meldes", r->run.shapes[0].gouge > 1, std::to_string(r->run.shapes[0].gouge)); }
  // samme flate med G41: banen er konturen, og X måles til nesen på begge punktene
  { const std::string G = "G0 X110. Z2.\nG42 X90.\nG1 Z-40. F0.2\nG40 G0 X110.\nZ2.\nM30\n%"; double z = -20; for (int ref : {0, (int)ToolDef::CROSS}) near("G42 radius", rad(*go(A + G, use("DCRNR", false, ref)), z), 45, 0.02); }
  // κ over 90°: nesen er ytterst begge veier, så krysningspunktet er tuppen
  for (const char* c : {"PCLNR", "PDJNR", "SVJBR"}) { ToolDef d = D("CNMG 120408"); applyHolder(d, H(c), false); d.ic = 12.7; const double w = d.ang * RD, m = (180 - d.kr) * RD - w / 2; double e, f, g, h; insertPoly(d, m, -w / 2, w, e, f); d.ref = ToolDef::CROSS; insertPoly(d, m, -w / 2, w, g, h); near(std::string(c) + " Z", g, e, 1e-9); near(std::string(c) + " X", h, f, 1e-9); }
  // alle holderne: ingen del av skjæret ligger utenfor linjene, og begge linjene tangerer det
  for (auto& t : turnHolders()) { ToolDef d = D("CNMG 120408"); applyHolder(d, t, false); d.ref = ToolDef::CROSS; const double w = d.ang * RD, l = (180 - d.kr) * RD - w / 2, m = d.face ? nc::PI / 2 - l : l; double e, f; auto P = insertPoly(d, m, -w / 2, w, e, f); double z = 1e9, x = 1e9; for (auto& p : P) { z = std::min(z, p[0]); x = std::min(x, p[1]); } near(std::string(t.code) + " tangerer X", x, 0, 1e-9); if (std::cos(m) > 0.2) near(std::string(t.code) + " tangerer Z", z, 0, 1e-9); }
  // rund plate har ikke noe krysningspunkt
  { ToolDef d = D("RCMT 1204M0"); double a, b, c, e; insertPoly(d, 1, -0.7, 1.4, a, b); d.ref = ToolDef::CROSS; insertPoly(d, 1, -0.7, 1.4, c, e); ok("rund plate uendret", a == c && b == e); }
  // lagring
  { ToolDef d = D("DCKNR 2525M12"), e; d.ref = ToolDef::CROSS; ok("lagres", toolFromJson(toolToJson(d), e) && e.face && e.ref == ToolDef::CROSS && e.ang == 100 && e.kr == 75); auto j = toolToJson(d); j["ref"] = 1; ok("ugyldig punkt på dreiestål", toolFromJson(j, e) && e.ref == 0); d = D("MGMN 300"); j = toolToJson(d); j["ref"] = 3; ok("ugyldig punkt på stikkstål", toolFromJson(j, e) && e.ref == 0); j = toolToJson(D("GJENGE 60 GRADER")); j["ref"] = 3; ok("ugyldig punkt på gjengestål", toolFromJson(j, e) && e.ref == 0); j = toolToJson(d); j["ref"] = 2; ok("stikkstål som før", toolFromJson(j, e) && e.ref == 2); ok("eldre lagring uten feltene", !toolToJson(D("CNMG 120408")).contains("face")); }
  std::printf("%d kontroller, %d feil\n", n, bad);
  return bad ? 1 : 0;
}
