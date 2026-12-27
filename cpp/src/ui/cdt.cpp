// Delaunay-triangulering med faste kanter: se cdt.h
#include "cdt.h"

#include <algorithm>
#include <deque>

namespace {
inline int nx(int i) { return i == 2 ? 0 : i + 1; }
inline int pv(int i) { return i == 0 ? 2 : i - 1; }
}  // namespace

bool Cdt::inCircle(const Pt& a, const Pt& b, const Pt& c, const Pt& d) const {
  const int64_t ax = a.x - d.x, ay = a.y - d.y, bx = b.x - d.x, by = b.y - d.y, cx = c.x - d.x, cy = c.y - d.y;
  using I = __int128;
  const I s = (I)(ax * ax + ay * ay) * (bx * cy - by * cx) + (I)(bx * bx + by * by) * (cx * ay - cy * ax) + (I)(cx * cx + cy * cy) * (ax * by - ay * bx);
  return s > 0;
}

int Cdt::locate(int64_t x, int64_t y, int& on) const {
  const Pt q{x, y};
  int c = last < (int)t.size() ? last : 0, from = -1;
  for (size_t it = 0; it < t.size() * 3 + 10; it++) {
    const Tri& T = t[c];
    int o[3], go = -1;
    for (int k = 0; k < 3; k++) {
      const int i = (k + (int)it) % 3;
      o[i] = orient(p[T.v[nx(i)]], p[T.v[pv(i)]], q);
      if (o[i] < 0 && T.n[i] >= 0 && (T.n[i] != from || go < 0)) go = i;
    }
    if (go >= 0) { from = c; c = T.n[go]; continue; }
    last = c;
    if (o[0] < 0 || o[1] < 0 || o[2] < 0) return -1;
    on = -1;
    for (int i = 0; i < 3; i++) if (o[i] == 0) { if (o[nx(i)] == 0) on = 3 + pv(i); else if (on < 0) on = i; }
    return c;
  }
  return -1;
}

int Cdt::find(int a, int b, int& i) const {
  // rundt hjørnet a, først den ene veien og så den andre hvis a ligger på ytterkanten
  for (int way = 0; way < 2; way++) {
    int c = vt[a];
    const int c0 = c;
    do {
      const Tri& T = t[c];
      const int k = T.v[0] == a ? 0 : T.v[1] == a ? 1 : 2;
      if (T.v[nx(k)] == b) { i = pv(k); return c; }
      c = way ? T.n[pv(k)] : T.n[nx(k)];
    } while (c >= 0 && c != c0);
    if (c == c0) return -1;
  }
  return -1;
}

// Bytt diagonalen i firkanten på begge sider av kanten overfor hjørne i
void Cdt::flip(int a, int i) {
  const int b = t[a].n[i], j = back(b, a);
  const Tri A = t[a], B = t[b];
  const int P = A.v[i], Q = B.v[j], R = A.v[nx(i)], S = A.v[pv(i)];
  // A: P R S, B: Q S R  ->  A: P R Q, B: P Q S
  t[a] = {{P, R, Q}, {B.n[nx(j)], b, A.n[pv(i)]}, {B.con[nx(j)], false, A.con[pv(i)]}, {B.par[nx(j)], false, A.par[pv(i)]}, A.in};
  t[b] = {{P, Q, S}, {B.n[pv(j)], A.n[nx(i)], a}, {B.con[pv(j)], A.con[nx(i)], false}, {B.par[pv(j)], A.par[nx(i)], false}, A.in};
  link(B.n[nx(j)], b, a);
  link(A.n[nx(i)], a, b);
  vt[P] = vt[R] = vt[Q] = a; vt[S] = b;
}

void Cdt::legalize(std::vector<std::pair<int, int>>& st) {
  size_t lim = 1000 + 200 * p.size();
  while (!st.empty() && lim--) {
    const auto e = st.back();
    st.pop_back();
    int i;
    const int a = find(e.first, e.second, i);
    if (a < 0 || t[a].con[i] || t[a].n[i] < 0) continue;
    const int b = t[a].n[i], j = back(b, a), P = t[a].v[i], Q = t[b].v[j];
    if (!inCircle(p[t[a].v[0]], p[t[a].v[1]], p[t[a].v[2]], p[Q])) continue;
    flip(a, i);
    st.push_back({e.first, Q}); st.push_back({Q, e.second}); st.push_back({e.second, P}); st.push_back({P, e.first});
  }
  st.clear();
}

int Cdt::insert(int64_t x, int64_t y) {
  int on = -1;
  const int a = locate(x, y, on);
  if (a < 0) return -1;
  if (on >= 3) return t[a].v[on - 3];
  const int q = (int)p.size(), nt = (int)t.size();
  p.push_back({x, y});
  std::vector<std::pair<int, int>> st;
  const Tri A = t[a];
  if (on < 0) {
    const int v0 = A.v[0], v1 = A.v[1], v2 = A.v[2];
    t[a] = {{q, v1, v2}, {A.n[0], nt, nt + 1}, {A.con[0], false, false}, {A.par[0], false, false}, A.in};
    t.push_back({{q, v2, v0}, {A.n[1], nt + 1, a}, {A.con[1], false, false}, {A.par[1], false, false}, A.in});
    t.push_back({{q, v0, v1}, {A.n[2], a, nt}, {A.con[2], false, false}, {A.par[2], false, false}, A.in});
    link(A.n[1], a, nt); link(A.n[2], a, nt + 1);
    vt.push_back(a); vt[v0] = nt; vt[v1] = a; vt[v2] = a;
    st = {{v0, v1}, {v1, v2}, {v2, v0}};
  } else {
    // på en kant: del trekanten på begge sider, og la de nye kantene arve egenskapene
    const int i = on, b = A.n[i], P = A.v[i], R = A.v[nx(i)], S = A.v[pv(i)];
    const int a2 = nt, b2 = b >= 0 ? nt + 1 : -1, bs = b;
    t[a] = {{P, R, q}, {b >= 0 ? b2 : -1, a2, A.n[pv(i)]}, {A.con[i], false, A.con[pv(i)]}, {A.par[i], false, A.par[pv(i)]}, A.in};
    t.push_back({{P, q, S}, {bs, A.n[nx(i)], a}, {A.con[i], A.con[nx(i)], false}, {A.par[i], A.par[nx(i)], false}, A.in});
    link(A.n[nx(i)], a, a2);
    vt.push_back(a); vt[P] = a; vt[R] = a; vt[S] = a2;
    st = {{P, R}, {S, P}};
    if (b >= 0) {
      const Tri B = t[b];
      const int j = B.n[0] == a ? 0 : B.n[1] == a ? 1 : 2, Q = B.v[j];
      // B: Q S R  ->  b: Q S q (mot a2), b2: Q q R (mot a)
      t[b] = {{Q, S, q}, {a2, b2, B.n[pv(j)]}, {A.con[i], false, B.con[pv(j)]}, {A.par[i], false, B.par[pv(j)]}, B.in};
      t.push_back({{Q, q, R}, {a, B.n[nx(j)], b}, {A.con[i], B.con[nx(j)], false}, {A.par[i], B.par[nx(j)], false}, B.in});
      link(B.n[nx(j)], b, b2);
      vt[Q] = b;
      st.push_back({Q, S}); st.push_back({R, Q});
    }
  }
  legalize(st);
  last = vt[q];
  return q;
}

bool Cdt::segment(int a, int b) {
  bool good = true;
  auto mark = [&](int u, int v) {
    int i, j;
    const int A = find(u, v, i), B = find(v, u, j);
    if (A >= 0) { t[A].con[i] = true; t[A].par[i] = !t[A].par[i]; }
    if (B >= 0) { t[B].con[j] = true; t[B].par[j] = !t[B].par[j]; }
    dir.push_back({u, v});
  };
  for (size_t guard = 0; a != b && guard <= p.size(); guard++) {
    int i;
    if (find(a, b, i) >= 0 || find(b, a, i) >= 0) { mark(a, b); return good; }
    // trekanten ved a som linjen går gjennom, eller et punkt som ligger rett på linjen
    int cur = -1, hit = -1, R = -1, S = -1;
    for (int way = 0; way < 2 && cur < 0 && hit < 0; way++) {
      int c = vt[a];
      const int c0 = c;
      do {
        const Tri& T = t[c];
        const int k = T.v[0] == a ? 0 : T.v[1] == a ? 1 : 2, r = T.v[nx(k)], s = T.v[pv(k)];
        const int o1 = orient(p[a], p[b], p[r]), o2 = orient(p[a], p[b], p[s]);
        auto ahead = [&](int v) { return (p[v].x - p[a].x) * (p[b].x - p[a].x) + (p[v].y - p[a].y) * (p[b].y - p[a].y) > 0; };
        if (o1 == 0 && ahead(r)) { hit = r; break; }
        if (o2 == 0 && ahead(s)) { hit = s; break; }
        if (o1 < 0 && o2 > 0) { cur = c; R = r; S = s; break; }
        c = way ? T.n[pv(k)] : T.n[nx(k)];
      } while (c >= 0 && c != c0);
    }
    if (hit >= 0) { mark(a, hit); a = hit; continue; }
    if (cur < 0) return false;
    // kantene som krysses fram til b eller et punkt på linjen
    std::deque<std::pair<int, int>> cross;
    int end = -1;
    while (end < 0) {
      const int k = t[cur].v[0] != R && t[cur].v[0] != S ? 0 : t[cur].v[1] != R && t[cur].v[1] != S ? 1 : 2;
      if (t[cur].con[k]) return false;
      const int nb = t[cur].n[k];
      if (nb < 0 || cross.size() > p.size() * 3) return false;
      cross.push_back({R, S});
      const int q = t[nb].v[back(nb, cur)], o = q == b ? 0 : orient(p[a], p[b], p[q]);
      if (o == 0) end = q; else if (o < 0) R = q; else S = q;
      cur = nb;
    }
    std::vector<std::pair<int, int>> made;
    size_t lim = 100 + cross.size() * cross.size() * 4 + cross.size() * 50;
    while (!cross.empty()) {
      if (!lim--) return false;
      const auto e = cross.front();
      cross.pop_front();
      const int A = find(e.first, e.second, i);
      if (A < 0) return false;
      const int B = t[A].n[i], P = t[A].v[i], Q = t[B].v[back(B, A)];
      // bare en strengt konveks firkant kan bytte diagonal
      if (orient(p[P], p[Q], p[e.first]) * orient(p[P], p[Q], p[e.second]) >= 0) { cross.push_back(e); continue; }
      flip(A, i);
      const int o1 = P == a || P == end ? 0 : orient(p[a], p[end], p[P]), o2 = Q == a || Q == end ? 0 : orient(p[a], p[end], p[Q]);
      if (o1 * o2 < 0) cross.push_back({P, Q}); else made.push_back({P, Q});
    }
    mark(a, end);
    legalize(made);
    a = end;
  }
  return good && a == b;
}
