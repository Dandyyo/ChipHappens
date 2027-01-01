// Måling på emnet: treff, kanter, hjørner, sylindre og steget som laget flaten
#include <cstdio>
#include <functional>
#include <memory>

#include "../../src/ui/measure.h"
static int n = 0, bad = 0;
static void ok(const char* t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s %s\n", t, w.c_str()); } }
static std::string P(const D3& p) { char b[90]; std::snprintf(b, 90, "(%.4f %.4f %.4f)", p[0], p[1], p[2]); return b; }
static bool eq(const D3& a, double x, double y, double z, double e) { return std::fabs(a[0] - x) < e && std::fabs(a[1] - y) < e && std::fabs(a[2] - z) < e; }
static std::shared_ptr<RevTool> cyl(double r, double l) { auto t = std::make_shared<RevTool>(); t->seg.push_back({0, r, l, r}); t->done(); return t; }
// dreid form med skarpt skjær: banen er konturen
static Solid turn(const std::string& path, double d) {
  static long long ver = 100;
  nc::Doc doc; doc.id = 2; doc.lines = nc::splitLines("%\nO2\nG21 G90 G95 G18 G54\nN1 T1 M6 (CNMG 120404)\nM202\nG10.9 X1\nG97 S500 M203\nG0 B90.\nG42 " + path + "\nG40 G0 Z5.\nM30\n%"); doc.ctl = "maz"; doc.lathe = true; doc.ver = ver++;
  nc::Opt o; o.tm = nc::timeDefaults("maz");
  nc::Machine m({&doc}, 1, o); m.run(); m.finish();
  SolidRun run; run.defs = toolDefs(m, nullptr, {}, {}, nullptr, nullptr); run.start.initCyl(0, 60, d, 0);
  std::vector<ToolInfo> ti(run.defs.size()); for (size_t i = 0; i < ti.size(); i++) ti[i].geo.r = compRadius(run.defs[i]);
  run.comp = compensate(m, ti); runSolid(run, m);
  return solidAt(run, m, (int)m.steps.size());
}
int main() {
  Solid s;
  s.initBox(-40, 40, -30, 30, -20, 0);
  std::vector<Prim> p;
  p.push_back(Prim::stamp(cyl(6, 50), {10, 5, -12}, {0, 0, 1}));               // hull Ø12, 12 dypt
  p.push_back(Prim::prism(cyl(5, 50), {-60, -30, -7.5}, {60, -30, -7.5}, {0, 0, 1}));  // avsats til Y-25, 7,5 dyp
  p.push_back(Prim::stamp(cyl(4, 200), {-20, -60, -10}, {0, 1, 0}));  // hull Ø8 langs Y
  applyPrims(s, p);
  const double q = std::sqrt(0.5);
  Eye top{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, -1}, 0.1, false};
  auto at = [&](Eye e, double x, double y) { e.o = {e.o[0] + e.ex[0] * x + e.ey[0] * y, e.o[1] + e.ex[1] * x + e.ey[1] * y, e.o[2] + e.ex[2] * x + e.ey[2] * y}; return e; };
  SurfPick r = pickSurface(s, at(top, -10.13, 11.7), 0);
  ok("toppflate", r.kind == SurfPick::FACE && eq(r.p, -10.13, 11.7, 0, 1e-4) && r.n[2] > 0.999, P(r.p));
  r = pickSurface(s, at(top, 10.2, 5.1), 0); ok("bunnen i hullet", r.kind == SurfPick::FACE && std::fabs(r.p[2] + 12) < 1e-4, P(r.p));
  r = pickSurface(s, at(top, 0.33, -25.4), 8); ok("kanten på avsatsen", r.kind == SurfPick::EDGE && std::fabs(r.p[1] + 25) < 0.01 && std::fabs(r.p[0] - 0.33) < 0.4 && std::fabs(r.p[2]) < 0.01, P(r.p));
  r = pickSurface(s, at(top, 39.6, 29.7), 8); ok("hjørnet", r.kind == SurfPick::CORNER && eq(r.p, 40, 30, 0, 0.01), P(r.p));
  r = pickSurface(s, at(top, 45, 35), 8); ok("utenfor", !r.ok());
  r = pickSurface(s, at(top, -5, 15), 8); ok("ikke fest midt på flaten", r.kind == SurfPick::FACE, P(r.p));
  Eye iso{{0, 0, 0}, {q, -q, 0}, {q * q, q * q, q}, {q * q, q * q, -q}, 0.1, false};  // skrått ovenfra
  r = pickSurface(s, at(iso, 3, 2), 0); ok("skrå sikt", r.kind == SurfPick::FACE && std::fabs(r.p[2]) < 1e-4, P(r.p));
  Eye sec{{10, 5, 0}, {1, 0, 0}, {0, 0, 1}, {0, 1, 0}, 0.1, true};  // snitt i Y5 gjennom hullet
  r = pickSurface(s, at(sec, 12, -5), 0); ok("snittflaten", r.kind == SurfPick::SECTION, P(r.p));
  r = pickSurface(s, at(sec, 6.3, -5), 8); ok("hullveggen i snitt", r.kind == SurfPick::EDGE && std::fabs(r.p[0] - 16) < 0.01, P(r.p));
  r = pickSurface(s, at(sec, 6.3, -12.3), 8); ok("bunnhjørnet i snitt", r.kind == SurfPick::CORNER && std::fabs(r.p[0] - 16) < 0.02 && std::fabs(r.p[2] + 12) < 0.02, P(r.p));
  CylFit c = fitCylinder(s, {16, 5, -4}, {-1, 0, 0});
  ok("hull Ø12", c.ok && c.inside && std::fabs(2 * c.R - 12) < 0.005 && std::fabs(c.c[0] - 10) < 0.005 && std::fabs(c.axis[2]) > 0.9999 && c.arc > 300, std::to_string(2 * c.R) + " bue " + std::to_string(c.arc));
  c = fitCylinder(s, {-20, 3, -6}, {0, 0, -1}); ok("hull Ø8 langs Y", c.ok && c.inside && std::fabs(2 * c.R - 8) < 0.005 && std::fabs(c.axis[1]) > 0.9999, std::to_string(2 * c.R));
  c = fitCylinder(s, {-10, 10, 0}, {0, 0, 1}); ok("plan flate", c.plane && !c.ok);
  // dreid del, og steg som laget flatene
  const char* prg = "%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (CNMG 120408)\nM202\nG97 S500 M203\nG0 X110. Z2.\nX90.\nG1 Z-30. F0.3\nG0 X92. Z2.\nX80.\nG1 Z-20. F0.2\nX90.4\nG0 X120. Z50.\nM1\nN2 T2 M6 (PINNEFRES D10)\nM200\nG94 G17\nG97 S3000 M3\nG0 C0. X0. Y0. Z5.\nG1 Z-6. F300\nX30.\nG0 Z50.\nM30\n%\n";
  nc::Doc doc; doc.id = 1; doc.lines = nc::splitLines(prg); doc.ctl = "maz"; doc.lathe = true; doc.ver = 1;
  nc::Opt o; o.tm = nc::timeDefaults("maz");
  auto m = std::make_unique<nc::Machine>(std::vector<const nc::Doc*>{&doc}, 1, o); m->run(); m->finish();
  SolidRun run;
  run.defs = toolDefs(*m, nullptr, {}, {}, nullptr, nullptr);
  run.defs[0] = toolDefFromText("CNMG 120408"); run.defs[1] = toolDefFromText("PINNEFRES D10");
  run.start.initCyl(1, 60, 100, 0);
  runSolid(run, *m);
  Solid e = solidAt(run, *m, (int)m->steps.size());
  auto line = [&](const D3& p, const D3& nn) { int k = stepOfSurface(run, *m, e, p, nn, (int)m->steps.size()); return k < 0 ? k : m->steps[(size_t)k].line + 1; };
  ok("steg: Ø90", line({0, 45, -25}, {0, 1, 0}) == 9, std::to_string(line({0, 45, -25}, {0, 1, 0})));
  ok("steg: Ø80", line({0, 40, -10}, {0, 1, 0}) == 12, std::to_string(line({0, 40, -10}, {0, 1, 0})));
  ok("steg: råemnet", line({0, 50, -45}, {0, 1, 0}) == -1, std::to_string(line({0, 50, -45}, {0, 1, 0})));
  c = fitCylinder(e, {0, 40, -10}, {0, 1, 0}); ok("dreid Ø80", c.ok && !c.inside && std::fabs(2 * c.R - 80) < 0.01, std::to_string(2 * c.R));
  // Faser, kjegler og forsenkninger er ikke sylindre. Ø20 med fas 2x45° ga Ø25,6 (riktig Ø18 midt på), og en forsenkning Ø12,3 i stedet for Ø8
  auto at12 = [&](const Solid& b, double cx, double cy, double r, double z, double nr, double nz, const std::function<void(const CylFit&)>& f) { for (int i = 0; i < 12; i++) { const double a = (i * 30 + 7) * nc::PI / 180; f(fitCylinder(b, {cx + r * std::cos(a), cy + r * std::sin(a), z}, {nr * std::cos(a), nr * std::sin(a), nz})); } };
  auto none = [&](const std::string& t, const Solid& b, double cx, double r, double z, double nr, double nz) { int k = 0; double v = 0; at12(b, cx, 0, r, z, nr, nz, [&](const CylFit& f) { if (f.ok) { k++; v = 2 * f.R; } }); ok(t.c_str(), !k, std::to_string(k) + " av 12 ga sylinder, Ø" + std::to_string(v)); };
  auto dia = [&](const std::string& t, const Solid& b, double cx, double cy, double r, double z, double nr, double nz, double want, double tol) { int k = 0; double v = want; at12(b, cx, cy, r, z, nr, nz, [&](const CylFit& f) { k += f.ok; if (f.ok && std::fabs(2 * f.R - want) > std::fabs(v - want)) v = 2 * f.R; }); ok(t.c_str(), k == 12 && std::fabs(v - want) < tol, std::to_string(k) + " av 12, Ø" + std::to_string(v) + ", ventet Ø" + std::to_string(want)); };
  struct Cone { double d, w, deg; };
  for (const Cone& k : {Cone{20, 2, 45}, {20, 2, 30}, {40, 5, 45}, {40, 2, 15}, {80, 5, 30}, {80, 1, 15}}) {
    const double b = k.deg * nc::PI / 180, lz = k.w / std::tan(b);
    const Solid e2 = turn("G0 X" + nc::fmt(k.d - 2 * k.w, 4) + " Z2.\nG1 Z0. F0.2\nX" + nc::fmt(k.d, 4) + " Z-" + nc::fmt(lz, 4) + "\nZ-" + nc::fmt(lz + 20, 3) + "\nX" + nc::fmt(k.d + 12), k.d + 10);
    none("fas " + nc::fmt(k.w) + "x" + nc::fmt(k.deg) + "° på Ø" + nc::fmt(k.d), e2, 0, (k.d - k.w) / 2, -lz / 2, std::cos(b), std::sin(b));
    dia("sylinderen bak fasen Ø" + nc::fmt(k.d), e2, 0, 0, k.d / 2, -lz - 10, 1, 0, k.d, 0.01);
  }
  // hulkil rundt spindelen: R3 på Ø40 ga Ø5,38 til 5,70. Banen deles i korte linjer, derfor 1 %
  for (double R : {1.0, 3.0, 8.0}) { const Solid e2 = turn("G0 X40. Z2.\nG1 Z-" + nc::fmt(20 - R) + " F0.2\nG2 X" + nc::fmt(40 + 2 * R) + " Z-20. R" + nc::fmt(R) + "\nG1 X62.", 64); dia("dreid hulkil R" + nc::fmt(R), e2, 0, 0, 20 + R - R * q, -20 + R - R * q, q, q, 2 * R, 0.02 * R); }
  { const Solid e2 = turn("G0 X34. Z2.\nG1 Z0. F0.2\nG3 X40. Z-3. R3.\nG1 Z-20.\nX52.", 50); dia("utvendig radius R3", e2, 0, 0, 17 + 3 * q, -3 + 3 * q, q, q, 6, 0.06); }
  // utenfor aksen: forsenkning, trappet hull, hulkil i bunnen av et hull og kule
  auto tool = [&](double r, double c, bool sink) { auto t = std::make_shared<RevTool>(); if (sink) t->seg.push_back({0, 0, r, r}); else { if (r > c) t->seg.push_back({0, r - c, 0, r - c}); for (int i = 0; i < 24; i++) { const double a = i * nc::PI / 48, d = (i + 1) * nc::PI / 48; t->seg.push_back({c - c * std::cos(a), r - c + c * std::sin(a), c - c * std::cos(d), r - c + c * std::sin(d)}); } } t->seg.push_back({sink ? r : c, r, 50, r}); t->done(); return t; };
  Solid h; h.initCyl(0, 40, 80, 0);
  applyPrims(h, {Prim::stamp(cyl(3.3, 50), {20, 0, -25}, {0, 0, 1}), Prim::stamp(tool(6, 0, true), {20, 0, -6}, {0, 0, 1}), Prim::stamp(cyl(5, 50), {-20, 0, -25}, {0, 0, 1}), Prim::stamp(cyl(5.25, 50), {-20, 0, -6}, {0, 0, 1}), Prim::stamp(tool(8, 3, false), {0, 22, -10}, {0, 0, 1}), Prim::stamp(tool(3, 3, false), {0, -22, -10}, {0, 0, 1})});
  none("forsenkning 90°", h, 20, 4.5, -1.5, -q, q);
  dia("hull Ø10 under Ø10,5", h, -20, 0, 5, -9, -1, 0, 10, 0.01); dia("hull Ø10,5 over Ø10", h, -20, 0, 5.25, -3, -1, 0, 10.5, 0.01);
  dia("hulkil R3 i bunnen av et hull", h, 0, 22, 5 + 3 * q, -7 - 3 * q, -q, q, 6, 0.06); dia("kulebunn R3", h, 0, -22, 3 * std::cos(nc::PI / 6), -8.5, -std::cos(nc::PI / 6), 0.5, 6, 0.12);
  // veggen over bunnen: normalene i hulkilen nærmest veggen trakk med seg, så hullet ga feil diameter eller ingen
  { Solid g; g.initBox(-35, 35, -35, 35, -60, 0);
    applyPrims(g, {Prim::stamp(tool(8.8, 8.8, false), {10, -10, -30}, {0, 0, 1}), Prim::stamp(tool(5, 5, false), {-18, 14, -22}, {0, 0, 1}), Prim::stamp(tool(9, 4, false), {-15, -15, -30}, {0, 0, 1})});
    for (double z : {-5., -12., -16.}) { dia("hull med kulebunn R8.8, Z" + nc::fmt(z), g, 10, -10, 8.8, z, -1, 0, 17.6, 0.02); dia("hull med kulebunn R5, Z" + nc::fmt(z), g, -18, 14, 5, z, -1, 0, 10, 0.02); dia("hull med hulkil R4, Z" + nc::fmt(z), g, -15, -15, 9, z, -1, 0, 18, 0.02); } }
  bool mil = false; for (auto& q2 : m->steps) mil |= q2.mill && q2.t == 1;
  ok("fresing i programmet", mil);
  int k = line({8, 0, -6}, {0, 0, 1}); ok("steg: bunn i sporet", k == 22, std::to_string(k));
  std::printf("måling: %d av %d ok\n", n - bad, n);
  return bad != 0;
}
