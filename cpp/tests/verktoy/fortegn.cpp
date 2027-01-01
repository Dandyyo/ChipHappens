// Avstand til CAD-modellen: fortegn og størrelse rett ved kanter, mot en ring med kjent fasit.
// Punktene ligger noen få µm innenfor endeflaten, der veggen og kanten er nesten like nær.
// Så avviket når det er skåret dypt inn i modellen, og STL-filer som er skrevet på uvanlige måter.
#include "ui/model.h"
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
using V = StlModel::V;

static std::string stl(const std::vector<V>& t) {
  uint32_t nt = (uint32_t)(t.size() / 3);
  std::string s(84 + (size_t)nt * 50, '\0');
  std::memcpy(&s[80], &nt, 4);
  for (uint32_t i = 0; i < nt; i++) for (int k = 0; k < 3; k++) std::memcpy(&s[84 + (size_t)i * 50 + 12 + k * 12], t[(size_t)i * 3 + k].data(), 12);
  return s;
}
// ring r0..r1, z0..z1, delt i n sektorer
static std::string ring(double r0, double r1, double z0, double z1, int n) {
  std::vector<V> t;
  auto P = [&](double r, double z, int i) { double a = 2 * nc::PI * (i % n) / n; return V{(float)(r * std::cos(a)), (float)(r * std::sin(a)), (float)z}; };
  auto quad = [&](V a, V b, V c, V d) { for (auto& v : {a, b, c, a, c, d}) t.push_back(v); };
  for (int i = 0; i < n; i++) {
    int j = i + 1;
    quad(P(r1, z0, i), P(r1, z0, j), P(r1, z1, j), P(r1, z1, i));  // utside
    quad(P(r0, z0, j), P(r0, z0, i), P(r0, z1, i), P(r0, z1, j));  // hull
    quad(P(r0, z1, i), P(r1, z1, i), P(r1, z1, j), P(r0, z1, j));  // ende +Z
    quad(P(r0, z0, j), P(r1, z0, j), P(r1, z0, i), P(r0, z0, i));  // ende -Z
  }
  return stl(t);
}
// terning -a..a i X og Y, -2a..0 i Z. inn: trekantene har innsiden ut
static std::vector<V> cube(float a, bool inn) {
  V P[8];
  for (int i = 0; i < 8; i++) P[i] = {i & 1 ? a : -a, i & 2 ? a : -a, i & 4 ? 0 : -2 * a};
  const int q[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
  std::vector<V> t;
  for (auto& f : q) for (int k : {0, 1, 2, 0, 2, 3}) t.push_back(P[f[k]]);
  if (inn) for (size_t i = 0; i < t.size(); i += 3) std::swap(t[i + 1], t[i + 2]);
  return t;
}
static int fail = 0, done = 0;
static void ok(const char* t, bool r, const std::string& w = "") { done++; if (!r) { fail++; std::printf("FEIL %s %s\n", t, w.c_str()); } }

// Terning på 60 mm med et hull Ø20 x 40 som ikke finnes i modellen: alt er tatt for mye, uansett hvor dypt det er
static void deep() {
  for (bool inn : {false, true}) {
    StlModel m; std::string err;
    ok("les terning", m.load(stl(cube(30, inn)), err), err);
    m = m.placed(ModelRef{}); m.build();
    for (double z : {-3., -4.9, -5.1, -10., -25.}) { const double d = m.dist({0, 0, (float)z}, 5); ok("avstand inne i modellen", std::fabs(d - std::max(z, -5.)) < 1e-4, std::to_string(z) + ": " + std::to_string(d)); }
    ok("avstand utenfor", std::fabs(m.dist({0, 0, 3}, 5) - 3) < 1e-4 && m.dist({0, 0, 40}, 5) == 5 && m.dist({100, 0, -10}, 5) == 5);
    Solid s; s.initBox(-30, 30, -30, 30, -60, 0);
    auto T = std::make_shared<RevTool>(); T->seg.push_back({0, 10, 100, 10}); T->done();
    applyPrims(s, {Prim::stamp(T, {0, 0, -40}, {0, 0, 1})});
    SolidMesh M; meshSolid(s, M);
    DevStats D; deviation(M, m, 0.1, D);
    const double want = nc::PI * 10 * 10 + 2 * nc::PI * 10 * 40;  // veggen og bunnen
    ok("hull som ikke finnes i modellen", D.ok && D.more < 1 && std::fabs(D.less - want) < 0.02 * want && D.maxMore == 0 && D.maxLess == -5, "igjen " + std::to_string(D.more) + " mm2, for mye " + std::to_string(D.less) + " (" + std::to_string(want) + "), dypest " + std::to_string(D.maxLess));
  }
}
// Samme svar når søket får vite om forrige punkt, som når det starter på nytt. Modell med både små og store trekanter
static void trail() {
  StlModel m; std::string err;
  std::vector<V> t = cube(30, false);
  std::string r = ring(5, 8, 10, 30, 720), k = stl(t);
  uint32_t a = 0, b = 0; std::memcpy(&a, &k[80], 4); std::memcpy(&b, &r[80], 4);
  k += r.substr(84); a += b; std::memcpy(&k[80], &a, 4);
  if (!m.load(k, err)) { ok("les modell", false, err); return; }
  m = m.placed(ModelRef{}); m.build();
  unsigned sd = 11;
  auto rnd = [&](double w) { sd = sd * 1664525u + 1013904223u; return w * ((sd >> 8) / 16777216.0 * 2 - 1); };
  int n = 0, diff = 0;
  for (double st : {0.05, 0.7, 4., 30.}) for (int q = 0; q < 40; q++) {
    StlModel::Near at;
    V p{(float)rnd(45), (float)rnd(45), (float)(-15 + rnd(60))};
    for (int i = 0; i < 300; i++) {
      for (int c = 0; c < 3; c++) p[c] += (float)rnd(st);
      n++; diff += std::fabs(m.dist(p, 5, &at) - m.dist(p, 5)) > 1e-6;
    }
  }
  ok("avstand med og uten forrige punkt", diff == 0, std::to_string(diff) + " av " + std::to_string(n) + " ulike");
}
// Samme trekant skrevet som tekst og binært
static void files() {
  auto read = [](const char* t, const std::string& d) { StlModel m; std::string e; const bool r = m.load(d, e); ok(t, r && m.p.size() == 3 && m.p[1][0] == 1.5f, e); };
  const std::string a = "solid x\nfacet normal 0 0 1\n outer loop\n  vertex 0 0 0\n  vertex 1.5e0 0 0\n  vertex 0 1 0\n endloop\nendfacet\nendsolid x\n";
  std::string A = a, b = stl({{0, 0, 0}, {1.5f, 0, 0}, {0, 1, 0}});
  for (char& c : A) c = (char)std::toupper(c);
  std::string K = a;
  K.replace(K.find("0 0 0"), 5, "0,0 0,000 0"); K.replace(K.find("1.5e0"), 5, "1,5e+00");
  read("tekst med desimalkomma", K);
  read("tekst", a); read("tekst med store bokstaver", A); read("binær", b); read("binær med byte til overs", b + "ab");
  std::memcpy(&b[0], "solid part", 10);
  read("binær med «solid»", b); read("binær med «solid» og byte til overs", b + std::string(2, '\0'));
  StlModel m; std::string e;
  ok("ikke en modell", !m.load("solid x\nendsolid x\n", e) && !e.empty() && !m.load(std::string(200, 'a'), e));
  // en åpen flate har ingen innside og skal ikke snus
  std::vector<V> t = cube(30, true); t.resize(t.size() - 6);
  ok("åpen flate røres ikke", m.load(stl(t), e) && m.p == t);
}

int main() {
  deep(); trail(); files();
  int n = 0, sign = 0, size = 0;
  const double r0 = 60, r1 = 70, z0 = -30, z1 = -10;
  for (int seg : {90, 180, 360, 720}) {
    StlModel m; std::string err;
    if (!m.load(ring(r0, r1, z0, z1, seg), err)) { std::printf("%s\n", err.c_str()); return 1; }
    m = m.placed(ModelRef{});
    m.build();
    const double half = nc::PI / seg;
    for (int k = 0; k < 400; k++) {
      double a = 0.1234 + k * 0.7071, mid = std::floor(a / (2 * half)) * 2 * half + half, c = std::cos(a - mid);
      for (double dz : {-0.004, -0.0015, -0.0005, 0.0005, 0.0015, 0.004, 3.0}) for (double e : {-1.04, -0.63, 0.63, 1.04}) for (int side = 0; side < 4; side++) {
        const bool bore = side & 1, top = side & 2;
        const double r = (bore ? r0 : r1) + e, z = top ? z1 - dz : z0 + dz;
        V q{(float)(r * std::cos(a)), (float)(r * std::sin(a)), (float)z};
        // fasit: ringens fasett er plan, avstanden regnes i sektoren
        const double x = r * c, x0 = r0 * std::cos(half), x1 = r1 * std::cos(half);
        const double dr = std::max(x0 - x, x - x1), de = std::max(z0 - z, z - z1);
        const double want = dr > 0 && de > 0 ? std::hypot(dr, de) : std::max(dr, de);
        if (std::fabs(want) < 2e-4) continue;  // på flaten
        const double got = m.dist(q, 5);
        n++;
        if ((got < 0) != (want < 0)) { if (sign++ < 5) std::printf("feil fortegn: %d sektorer r %.3f z %.4f: %.4f, skal være %.4f\n", seg, r, z, got, want); }
        else if (std::fabs(got - want) > 0.06) { if (size++ < 5) std::printf("feil avstand: %d sektorer r %.3f z %.4f: %.4f, skal være %.4f\n", seg, r, z, got, want); }
      }
    }
  }
  std::printf("%d punkter, feil fortegn %d, feil avstand %d\n", n, sign, size);
  std::printf("avvik og filer: %d av %d ok\n", done - fail, done);
  return sign || size || fail;
}
