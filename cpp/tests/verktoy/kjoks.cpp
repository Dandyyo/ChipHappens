// Kjoks og bakker: mål, plassering, treff ved dreiing og fresing, og at 3D-modellen stemmer med kontrollen
#include <cstdio>
#include <memory>

#include "../../src/ui/solid.h"
#include "../../src/ui/toolmesh.h"
static int n = 0, bad = 0;
static void ok(const char* t, bool r, const std::string& w = "") { n++; if (!r) { bad++; std::printf("FEIL %s %s\n", t, w.c_str()); } }
struct R { nc::Doc doc; std::unique_ptr<nc::Machine> m; SolidRun run; };
static std::unique_ptr<R> go(const std::string& prg, const Chuck& a, const Chuck& b, double d, double l, double z, double subL = 0, double hd = 0, double out = 0) {
  auto r = std::make_unique<R>();
  r->doc.id = 1; r->doc.lines = nc::splitLines(prg); r->doc.ctl = "maz"; r->doc.lathe = true; static long long ver = 1; r->doc.ver = ver++;  // motoren husker programmet per versjon
  nc::Opt o; o.tm = nc::timeDefaults("maz");
  r->m = std::make_unique<nc::Machine>(std::vector<const nc::Doc*>{&r->doc}, 1, o); r->m->run(); r->m->finish();
  for (auto& t : r->m->tools) { ToolDef q = toolDefFromText(r->doc.lines[(size_t)t.line]); q.hd = hd; q.out = out; r->run.defs.push_back(q); }
  r->run.start.initCyl(z, l, d, 0); r->run.chuck[0] = a; r->run.chuck[1] = b; r->run.xf.L = subL; r->run.xf.on = subL > 0;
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
  // 3D-modellen ligger på overflaten av det kontrollen regner med
  FixGeo g = placeChuck(c, *r->m, r->run.start, 1, 0); ToolMesh t; chuckMesh(g, t);
  int in = 0, out = 0, tot = 0;
  for (size_t i = 0; i + 2 < t.v.size(); i += 3) {
    if (t.v[i].part == 3) continue;
    D3 p{}, q{}; for (int k = 0; k < 3; k++) for (size_t z = 0; z < 3; z++) { p[z] += t.v[i + (size_t)k].p[z] / 3; q[z] += t.v[i + (size_t)k].n[z] / 3; }
    tot++; in += g.inside({p[0] - q[0] * 0.4, p[1] - q[1] * 0.4, p[2] - q[2] * 0.4}, 0); out += g.inside({p[0] + q[0] * 0.4, p[1] + q[1] * 0.4, p[2] + q[2] * 0.4}, 0);
  }
  ok("modellen stemmer", in > tot * 0.99 && out < tot * 0.35, std::to_string(in) + "/" + std::to_string(out) + "/" + std::to_string(tot));
  std::printf("kjoks: %d av %d ok\n", n - bad, n);
  return bad != 0;
}
