// Avstand til CAD-modellen: fortegn og størrelse rett ved kanter, mot en ring med kjent fasit.
// Punktene ligger noen få µm innenfor endeflaten, der veggen og kanten er nesten like nær.
#include "ui/model.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
using V = StlModel::V;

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
  uint32_t nt = (uint32_t)(t.size() / 3);
  std::string s(84 + (size_t)nt * 50, '\0');
  std::memcpy(&s[80], &nt, 4);
  for (uint32_t i = 0; i < nt; i++) for (int k = 0; k < 3; k++) std::memcpy(&s[84 + (size_t)i * 50 + 12 + k * 12], t[(size_t)i * 3 + k].data(), 12);
  return s;
}

int main() {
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
  return sign || size;
}
