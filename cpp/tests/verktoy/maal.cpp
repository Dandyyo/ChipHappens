// Måling på emnet: treff, kanter, hjørner, sylindre og steget som laget flaten
#include <cstdio>
#include <memory>

#include "../../src/ui/measure.h"
static int n = 0, bad = 0;
static void ok(const char* t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s %s\n", t, w.c_str()); } }
static std::string P(const D3& p) { char b[90]; std::snprintf(b, 90, "(%.4f %.4f %.4f)", p[0], p[1], p[2]); return b; }
static bool eq(const D3& a, double x, double y, double z, double e) { return std::fabs(a[0] - x) < e && std::fabs(a[1] - y) < e && std::fabs(a[2] - z) < e; }
static std::shared_ptr<RevTool> cyl(double r, double l) { auto t = std::make_shared<RevTool>(); t->seg.push_back({0, r, l, r}); t->done(); return t; }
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
  bool mil = false; for (auto& q2 : m->steps) mil |= q2.mill && q2.t == 1;
  ok("fresing i programmet", mil);
  int k = line({8, 0, -6}, {0, 0, 1}); ok("steg: bunn i sporet", k == 22, std::to_string(k));
  std::printf("måling: %d av %d ok\n", n - bad, n);
  return bad != 0;
}
