// Kjoks og bakker: mål, plassering, treff ved dreiing og fresing, og at 3D-modellen stemmer med kontrollen
#include <cstdio>
#include <memory>

#include "../../src/ui/solid.h"
#include "../../src/ui/toolmesh.h"
static int n = 0, bad = 0;
static void ok(const char* t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s %s\n", t, w.c_str()); } }
struct R { nc::Doc doc; std::unique_ptr<nc::Machine> m; SolidRun run; };
static std::unique_ptr<R> go(const std::string& prg, const Chuck& a, const Chuck& b, double d, double l, double z, double subL = 0, double hd = 0, double out = 0, double hole = 0) {
  auto r = std::make_unique<R>();
  r->doc.id = 1; r->doc.lines = nc::splitLines(prg); r->doc.ctl = "maz"; r->doc.lathe = true; static long long ver = 1; r->doc.ver = ver++;  // motoren husker programmet per versjon
  nc::Opt o; o.tm = nc::timeDefaults("maz");
  r->m = std::make_unique<nc::Machine>(std::vector<const nc::Doc*>{&r->doc}, 1, o); r->m->run(); r->m->finish();
  for (auto& t : r->m->tools) { ToolDef q = toolDefFromText(r->doc.lines[(size_t)t.line]); q.hd = hd; q.out = out; r->run.defs.push_back(q); }
  r->run.start.initCyl(z, l, d, hole); r->run.chuck[0] = a; r->run.chuck[1] = b; r->run.xf.L = subL; r->run.xf.on = subL > 0;
  runSolid(r->run, *r->m);
  return r;
}
static std::string lines(R& r, const std::vector<int>& h) { std::string t; int last = -1; for (int i : h) { int l = r.m->steps[(size_t)i].line + 1; if (l != last) t += (t.empty() ? "" : " ") + std::to_string(l); last = l; } return t; }
int main() {
  Chuck c; c.on = true; Chuck off;
  for (int s : {8, 10, 12, 15}) for (int j : {0, 1, 2}) { c.setSize(s); c.setJaw(j); ok("mål", c.od > 200 && c.od < 400 && c.bore > 50 && c.jl > 90 && c.jh >= 35 && c.bore < c.od / 2, std::to_string(s)); }
  c.setSize(10); c.setJaw(0); ok("10 tommer", c.od == 254 && c.h == 100 && c.bore == 75 && c.jl == 110 && c.jw == 40 && c.jh == 42);
  const std::string H = "%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (CNMG 120408)\nM202\nG97 S500 M203\n";  // linje 1–6
  // Ø100 x 80, forkant Z0: bakkene griper 20 mm, fronten på Z-60
  c.z = -60;
  auto r = go(H + "G0 X110. Z2.\nX98.\nG1 Z-55. F0.3\nG0 X110.\nG0 Z2.\nX96.\nG1 Z-61. F0.3\nX104.\nG0 X320. Z2.\nM30\n%", c, off, 100, 80, 0);
  ok("bakkene griper Ø100", std::fabs(r->run.fix[0].rg - 50) < 0.6 && r->run.fix[0].zf == -60, std::to_string(r->run.fix[0].rg));
  ok("dreiing til Z-55 går klar, Z-61 treffer", lines(*r, r->run.fixHits) == "14 15" && lines(*r, r->run.fixEst) == "13", lines(*r, r->run.fixHits) + "/" + lines(*r, r->run.fixEst));
  ok("uten kjoks: ingen treff", go(H + "G0 X110. Z2.\nX96.\nG1 Z-61. F0.3\nG0 X320. Z2.\nM30\n%", off, off, 100, 80, 0)->run.fixHits.empty());
  // automatisk: 20 mm inn, men bak det som dreies
  c.z = NAN; r = go(H + "G0 X110. Z2.\nX96.\nG1 Z-50. F0.3\nG0 X110.\nM30\n%", c, off, 100, 80, 0); ok("front fra grepet", std::fabs(r->run.fix[0].zf + 60) < 0.5 && r->run.fixHits.empty(), std::to_string(r->run.fix[0].zf));
  r = go(H + "G0 X110. Z2.\nX96.\nG1 Z-70. F0.3\nG0 X110.\nM30\n%", c, off, 100, 80, 0); ok("front bak dreiingen", std::fabs(r->run.fix[0].zf + 75) < 0.5 && r->run.fixHits.empty(), std::to_string(r->run.fix[0].zf) + " " + lines(*r, r->run.fixHits));
  // en borestang inne i delen flytter ikke bakkene: fronten ble Z-75, med bare 5 mm grep
  { auto two = [&](const std::string& tool, const std::string& path) { return go(H + "G0 B90.\nG0 X110. Z2.\nX96.\nG1 Z-40. F0.3\nG0 X110.\nZ100.\nM1\nN2 T2 M6 (" + tool + ")\nM202\nG97 S500 M203\n" + path + "M30\n%", c, off, 100, 80, 0, 0, 0, 0, 50); };
    r = two("A32S-PCLNR 12 CNMG 120408", "G0 B0.\nG0 X60. Z2.\nG1 Z-70. F0.2\nG0 X56.\nZ100.\n"); ok("innvendig dreiing flytter ikke bakkene", std::fabs(r->run.fix[0].zf + 60) < 0.5, std::to_string(r->run.fix[0].zf));
    r = two("CNMG 120408", "G0 B90.\nG0 X110. Z2.\nX80.\nG1 Z-65. F0.2\nG0 X110.\nZ100.\n"); ok("utvendig dreiing etterpå gjør det", std::fabs(r->run.fix[0].zf + 70) < 0.5, std::to_string(r->run.fix[0].zf)); }
  // fresing på siden: bakken ligger i C0, mellom bakkene er det fritt
  c.z = -60; c.ang = 0;
  const std::string M = "%\nO1\nG21 G90 G94 G17 G54\nN1 T1 M6 (PINNEFRES D10)\nM200\nG97 S3000 M3\nG0 B0. X0. Y0. Z5.\n";
  r = go(M + "G0 X160. Y0.\nG1 Z-58. F500\nZ-63.\nG0 Z5.\nX-160.\nG1 Z-63.\nG0 Z5.\nM30\n%", c, off, 100, 80, 0);
  ok("fres mot bakken i C0", lines(*r, r->run.fixHits) == "10 11", lines(*r, r->run.fixHits));
  c.ang = 180; r = go(M + "G0 X160. Y0.\nG1 Z-63. F500\nG0 Z5.\nX-160.\nG1 Z-63.\nG0 Z5.\nM30\n%", c, off, 100, 80, 0);
  ok("bakkene dreid 180°", lines(*r, r->run.fixHits) == "12 13", lines(*r, r->run.fixHits));
  // holderen: anslått gir merknad, oppgitt gir treff
  c.ang = 0; const std::string K = "G0 X160. Y0.\nG1 Z-59. F500\nG0 Z5.\nM30\n%";
  r = go(M + K, c, off, 100, 80, 0); ok("fresen går klar av fronten", r->run.fixHits.empty());
  const std::string B = "%\nO1\nG21 G90 G94 G17 G54\nN1 T1 M6 (PINNEFRES D10)\nM200\nG97 S3000 M3\nG0 B90. C0.\nG0 X140. Y0. Z-52.\nG1 X104. F300\nG0 X300.\nM30\n%";
  r = go(B, c, off, 100, 80, 0); const bool est = !r->run.fixEst.empty() && r->run.fixHits.empty();
  r = go(B, c, off, 100, 80, 0, 0, 40, 30); ok("holder over bakken", est && !r->run.fixHits.empty(), lines(*r, r->run.fixEst) + "/" + lines(*r, r->run.fixHits));
  r = go(B, c, off, 100, 80, 0, 0, 12, 60); ok("slank holder går klar", r->run.fixHits.empty(), lines(*r, r->run.fixHits));
  // andre spindel: kjoksen ligger på den andre siden
  Chuck s2; s2.on = true; s2.setSize(10); s2.setJaw(0);
  r = go("%\nO1\nG21 G90 G95 G18 G54\nN1 T1 M6 (CNMG 120408)\nM902\nM302\nG97 S500 M303\nG0 X110. Z-2.\nX96.\nG1 Z20. F0.3\nZ70.\nG0 X110.\nM30\n%", off, s2, 100, 80, 0, 80);
  bool sub = false; for (auto& q : r->m->steps) sub |= q.sp == 2;
  ok("andre spindel i programmet", sub); s2.z = 60;
  if (sub) ok("andre spindel, front bak dreiingen", r->run.fix[1].dir == 1 && std::fabs(r->run.fix[1].zf - (-80 + 75)) < 0.6 && r->run.fixHits.empty(), std::to_string(r->run.fix[1].zf) + " " + lines(*r, r->run.fixHits));
  // bakkene flyttet: Ø100 i fronten, men innerste ende 20 mm fra senter, og så lenger ut enn emnet
  c.z = -60; c.ang = 0;
  auto place = [&](const Chuck& k) { return placeChuck(k, *r->m, r->run.start, 1, 0); };
  auto near = [](double a, double b) { return std::fabs(a - b) < 1e-6; };
  { Chuck k = c; k.r = 20; auto g = place(k); ok("nærmere senter", g.jaws.size() == 3 && near(g.jaws[0].ri, 20) && std::fabs(g.jaws[0].rg - 50) < 0.6 && near(g.jaws[0].ro, 20 + k.jl) && g.inside({22, 0, -85}, 0) && !g.inside({18, 0, -85}, 0) && !g.inside({40, 0, -70}, 0)); }
  { Chuck k = c; k.r = 70; auto g = place(k); ok("lenger ut", near(g.jaws[1].rg, 70) && std::fabs(g.rs - 50) < 0.6 && !g.inside({68, 0, -65}, 0) && g.inside({72, 0, -65}, 0)); }
  { Chuck k = c; k.each = true; k.jr[1] = 80; k.ja[1] = 90; auto g = place(k); ok("hver bakke for seg", near(g.jaws[1].ri, 80) && std::fabs(g.jaws[0].rg - 50) < 0.6 && g.inside({0, 82, -65}, 0) && !g.inside({0, 78, -65}, 0) && !g.inside({-40, 69, -65}, 0) && g.inside({-30, -52, -65}, 0)); }
  // segmenter: helt rundt, bortsett fra spalten midt mellom dem (60°, 180° og 300°)
  { Chuck k = c; k.setJaw(Chuck::SEG); auto g = place(k); int in = 0; for (int a = 0; a < 360; a++) in += g.inside({80 * std::cos(a * 0.0174532925), 80 * std::sin(a * 0.0174532925), -65}, 0);
    ok("segmenter rundt emnet", in >= 351 && in <= 354 && k.sod == 254 && k.jh == 50 && !g.inside({-80, 1.4, -65}, 0) && g.inside({-80, 1.6, -65}, 0) && g.inside({126, 0, -65}, 0) && !g.inside({128, 0, -65}, 0), std::to_string(in)); }
  // fres 90° fra bakken: fritt mellom vanlige bakker, treff i segmentbakker
  { const std::string F = M + "G0 X0. Y80.\nG1 Z-63. F500\nG0 Z5.\nM30\n%"; Chuck k = c; ok("fritt mellom bakkene", go(F, k, off, 100, 80, 0)->run.fixHits.empty()); k.setJaw(Chuck::SEG); ok("segmentet treffes", !go(F, k, off, 100, 80, 0)->run.fixHits.empty()); }
  // radius på toppen: R10. I 45° ligger flaten 10 - 10/√2 = 2,93 mm inn fra begge sidene
  { Chuck k = c; k.top = 10; auto g = place(k); const double ro = g.jaws[0].ro, e = 10 - 10 / std::sqrt(2.);
    ok("radius på toppen", g.inside({ro - e - 0.1, 0, -60 - e - 0.1}, 0) && !g.inside({ro - e + 0.1, 0, -60 - e + 0.1}, 0) && g.inside({ro - 0.1, 0, -70.1}, 0) && !g.inside({100, 19.9, -61}, 0) && g.inside({100, 19.9, -70.1}, 0) && g.inside({g.rg + 0.1, 0, -60.1}, 0));
    // dreiing over kanten: ytterste hjørne på bakken går i radius hypot(ro, 20)
    const double re = std::hypot(ro, 20); std::vector<std::array<double, 2>> q{{-62, re - 1}, {-62, re + 5}, {-50, re + 5}, {-50, re - 1}};
    ok("dreiing går klar av radien", g.turned(q) == 0 && place(c).turned(q) > 0.9); }
  { Chuck k = c; k.top = 200; auto g = place(k); ok("radien er ikke større enn det er plass til", near(g.jaws[0].top, 20)); }
  // 3D-modellen ligger på overflaten av det kontrollen regner med
  auto mesh = [&](const char* name, const Chuck& k, double meet = 0) {  // meet: andelen der to bakker møtes på gjæring, og begge sider er inne
    FixGeo g = place(k); ToolMesh t; chuckMesh(g, t);
    double in = 0, out = 0, tot = 0; int cnt = 0;  // vektet med arealet
    for (size_t i = 0; i + 2 < t.v.size(); i += 3) {
      if (t.v[i].part != 5) continue;
      D3 p{}, q{}, a{}, b{}; for (int v = 0; v < 3; v++) for (size_t z = 0; z < 3; z++) { p[z] += t.v[i + (size_t)v].p[z] / 3; q[z] += t.v[i + (size_t)v].n[z] / 3; }
      for (size_t z = 0; z < 3; z++) { a[z] = t.v[i + 1].p[z] - t.v[i].p[z]; b[z] = t.v[i + 2].p[z] - t.v[i].p[z]; }
      const double A = std::hypot(a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]) / 2;
      tot += A; cnt++;
      if (g.inside({p[0] - q[0] * 0.4, p[1] - q[1] * 0.4, p[2] - q[2] * 0.4}, 0)) in += A;
      if (g.inside({p[0] + q[0] * 0.4, p[1] + q[1] * 0.4, p[2] + q[2] * 0.4}, 0)) out += A;
    }
    // baksiden av bakkene ligger mot kjoksen, og er inne på begge sider
    double back = 0; for (size_t i = 0; i + 2 < t.v.size(); i += 3) if (t.v[i].part == 5 && std::fabs(t.v[i].n[2]) > 0.99 && std::fabs(g.depth(t.v[i].p[2]) - g.jh) < 1e-3 && std::fabs(g.depth(t.v[i + 1].p[2]) - g.jh) < 1e-3 && std::fabs(g.depth(t.v[i + 2].p[2]) - g.jh) < 1e-3) {
      const auto &x = t.v[i].p, &y = t.v[i + 1].p, &z = t.v[i + 2].p; back += std::fabs((y[0] - x[0]) * (z[1] - x[1]) - (y[1] - x[1]) * (z[0] - x[0])) / 2; }
    ok(name, cnt > 100 && in > tot * 0.985 && out < back + tot * (0.01 + meet), std::to_string(in / tot) + "/" + std::to_string(out / tot) + "/" + std::to_string(back / tot));
  };
  mesh("modellen stemmer", c);
  { Chuck k = c; k.r = 3; mesh("modell: nær senter", k, 0.05); k.d = 20; mesh("modell: liten spenndiameter", k, 0.08); k.r = 90; mesh("modell: langt ute", k); }
  { Chuck k = c; k.top = 10; mesh("modell: radius", k); k.grip = 5; mesh("modell: radius dypere enn trinnet", k); k.each = true; k.jr[0] = 60; k.ja[2] = 200; mesh("modell: hver for seg", k); }
  { Chuck k = c; k.setJaw(Chuck::SEG); mesh("modell: segmenter", k); k.top = 8; k.r = 0; mesh("modell: segmenter til senter", k); k.n = 6; k.gap = 10; mesh("modell: seks segmenter", k); k.n = 1; mesh("modell: ett segment", k); }
  std::printf("kjoks: %d av %d ok\n", n - bad, n);
  return bad != 0;
}
