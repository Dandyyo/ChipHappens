// Delaunay-triangulering med faste kanter i et rektangel. Koordinatene er heltall (0..2^26), så alle tester er eksakte.
#pragma once
#include <cstdint>
#include <utility>
#include <vector>

class Cdt {
 public:
  struct Tri {
    int v[3], n[3];        // hjørner mot klokken, nabo overfor hvert hjørne (-1: ytterkant)
    bool con[3], par[3];   // fast kant, og om den skiller innenfor fra utenfor
    bool in = false;
  };
  struct Pt { int64_t x, y; };
  std::vector<Pt> p;
  std::vector<Tri> t;
  std::vector<std::pair<int, int>> dir;  // faste kanter i den retningen de ble lagt inn

  Cdt(int64_t w, int64_t h) {
    p = {{0, 0}, {w, 0}, {w, h}, {0, h}};
    t.push_back({{0, 1, 2}, {-1, 1, -1}, {}, {}});
    t.push_back({{0, 2, 3}, {-1, -1, 0}, {}, {}});
    vt = {0, 0, 0, 1};
  }
  // Punktet må ligge i rektangelet. Gir nummeret, og det gamle nummeret når punktet finnes fra før
  int insert(int64_t x, int64_t y);
  // Neste punkt ligger nær punkt v: begynn letingen der. Uten det går den gjennom hele nettet når punktene kommer i tilfeldig rekkefølge
  void startAt(int v) { last = vt[(size_t)v]; }
  // Fast kant fra a til b. false når den krysser en annen fast kant
  bool segment(int a, int b);
  // Trekanten som har kanten a -> b mot klokken, -1 hvis den ikke finnes. i: hjørnet overfor
  int find(int a, int b, int& i) const;
  int locate(int64_t x, int64_t y, int& on) const;  // on: -1 inni, 0..2 på kanten overfor, 3..5 i hjørnet

 private:
  std::vector<int> vt;
  mutable int last = 0;
  int orient(const Pt& a, const Pt& b, const Pt& c) const {
    const int64_t d = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    return d > 0 ? 1 : d < 0 ? -1 : 0;
  }
  bool inCircle(const Pt& a, const Pt& b, const Pt& c, const Pt& d) const;
  void link(int a, int from, int to) { if (a >= 0) for (int& n : t[a].n) if (n == from) { n = to; return; } }
  void flip(int a, int i);
  void legalize(std::vector<std::pair<int, int>>& st);  // kanter som hjørnepar
  int back(int a, int nb) const { for (int k = 0; k < 3; k++) if (t[a].n[k] == nb) return k; return -1; }
};
