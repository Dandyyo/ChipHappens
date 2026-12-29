// Omforming av kode: se xform.h
#include "xform.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>

#include "index.h"
#include "parse.h"
#include "i18n.h"

namespace nc {
namespace {

// Tall med desimalpunkt, slik koordinater skrives
std::string num(double v, int dec) {
  std::string s = fmt(v, dec);
  if (s == "-0") s = "0";
  if (s.find('.') == std::string::npos) s += '.';
  return s;
}

struct Track {  // modal tilstand og programmert posisjon, uten å kjøre programmet
  bool la = false, maz = true;     // la: G-kodesystem A (U/V/W er inkrementelle)
  bool abs = true, dia = true, inch = false, polar = false, g12 = false;
  int plane = 18, mot = 0, cyc = 0;
  bool retR = false;               // G99: tilbake til R-planet
  std::array<double, 6> p;         // X Y Z A B C som skrevet, NaN = ukjent
  Track() { p.fill(NIL); }
  void lost() { p.fill(NIL); }
  std::array<int, 3> ax(int pl) const { return pl == 17 ? std::array<int, 3>{0, 1, 2} : pl == 18 ? std::array<int, 3>{2, 0, 1} : std::array<int, 3>{1, 2, 0}; }
  double xs(int i) const { return i == 0 && dia ? 2 : 1; }
};

const char* const AXES = "XYZABC";
bool drillG(int g) { return (g >= 730 && g <= 890 && g != 800 && g != 750 && g != 770 && g != 780 && g != 790) || (g >= 2830 && g <= 2890) || g == 835 || g == 836; }

struct Edit { int s, e; std::string t; };

struct Job {
  const Xform& x;
  XformRes R;
  Track t;
  std::string line;
  std::vector<Edit> ed;
  int at = 0;
  std::string why;
  int seenMode = 0;       // G90/G91 som er skrevet i utvalget
  bool preArc = false;    // G2/G3 gjaldt da utvalget startet, og er ikke skrevet på nytt

  explicit Job(const Xform& q) : x(q) { t.la = machineDef(q.ctl).sysA; t.maz = !t.la; }
  double val(const Word& w) const {
    if (!w.hasStatic()) return NIL;
    if (w.dec || x.calc || w.comma) return w.v;
    return std::strchr("XYZUVWABCIJKRQ", w.L) ? w.v * (t.inch && !std::strchr("ABC", w.L) ? 1e-4 : 1e-3) : w.v;
  }
  bool spaced() const { return line.find(' ') != std::string::npos; }  // skriver linjen mellomrom mellom ordene?
  int dp() const { return t.inch ? 4 : 3; }
  std::string raw(const Word& w) const { std::string s = line.substr(w.s, w.e - w.s); size_t k = s.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"); return trim(s.substr(k == std::string::npos ? 0 : k + 1)); }
  std::string head(const Word& w) const { return std::string(w.comma ? "," : "") + w.L; }
  void put(const Word& w, double v) { ed.push_back({w.s, w.e, head(w) + num(v, dp())}); }
  void put(const Word& w, const std::string& s) { ed.push_back({w.s, w.e, s}); }
  void insAfter(int pos, const std::string& s) { ed.push_back({pos, pos, s}); }
  void cut(const Word& w) { int e = w.e; while (e < (int)line.size() && line[e] == ' ') e++; if (e >= (int)line.size()) { int s = w.s; while (s > 0 && line[s - 1] == ' ') s--; ed.push_back({s, e, ""}); } else ed.push_back({w.s, e, ""}); }
  static const Word* find(const Block& b, char L, bool comma = false) { for (auto& w : b.st.words) if (w.L == L && w.comma == comma) return &w; return nullptr; }

  void block(const Block& b, bool edit);
  void geometry(const Block& b, int mot, bool abs, const std::array<double, 6>& p0, const std::array<double, 6>& p1);
};

void Job::block(const Block& b, bool edit) {
  why.clear(); ed.clear();
  if (b.empty || b.bad) return;
  // hopp og løkker: posisjonen kan ikke følges
  const bool flow = b.ifb || b.isElse || b.elseIn || b.endif || b.whileE >= 0 || b.endN >= 0 || b.st.go.has || b.ifE >= 0 || b.o.has;
  if (edit && (x.kind == Xform::SWAP || x.kind == Xform::REMOVE)) {
    for (auto& w : b.st.words) {
      if (w.comma || w.L != x.from) continue;
      if (x.kind == Xform::SWAP) { put(w, std::string(1, x.to) + line.substr(w.s + 1, w.e - w.s - 1)); R.n++; }
      else if (isNil(x.val) || (w.hasStatic() && std::fabs(w.v - x.val) < 1e-9)) { cut(w); R.n++; }
    }
  }
  bool ref = false, cycle = false, dwell = false, macro = false, reset = false, arcG = false;
  for (int g : b.G) switch (g) {
    case 0: case 10: case 20: case 30: t.mot = g / 10; t.cyc = 0; arcG = g >= 20; if (g < 20) preArc = false; break;
    case 320: case 330: case 340: t.mot = 33; t.cyc = 0; break;
    case 170: case 180: case 190: t.plane = g / 10; break;
    case 200: t.inch = true; break;
    case 210: t.inch = false; break;
    case 900: case 910: if (!t.la) { t.abs = g == 900; if (edit) seenMode = g; } break;
    case 980: case 990: if (!t.la) t.retR = g == 990; break;
    case 800: t.cyc = 0; break;
    case 109: { auto w = find(b, 'X'); if (w && w->hasStatic()) t.dia = w->v == 1; dwell = true; break; }
    case 1221: t.dia = false; t.lost(); break;
    case 1231: t.dia = true; t.lost(); break;
    case 121: case 1120: t.g12 = true; t.lost(); break;
    case 131: case 1130: t.g12 = false; t.lost(); break;
    case 150: t.polar = false; break;
    case 160: t.polar = true; t.lost(); break;
    case 280: case 300: case 310: case 530: ref = true; break;
    case 650: case 660: case 661: macro = true; break;
    case 40: dwell = true; break;
    case 100: case 520: case 510: case 511: case 501: case 680: case 681: case 682: case 683: case 690: case 691: case 71: case 1070: case 531: reset = true; dwell = true; break;
    case 920: if (!t.la || find(b, 'X') || find(b, 'Z')) { if (find(b, 'X') || find(b, 'Y') || find(b, 'Z')) reset = true; dwell = true; } break;
    case 500: if (find(b, 'S')) dwell = true; else reset = true; break;
    case 540: case 550: case 560: case 570: case 580: case 590: case 541: reset = true; break;
    default:
      if ((g >= 2700 && g <= 2760) || (t.la && g >= 700 && g <= 760)) cycle = true;
      else if (drillG(g)) t.cyc = g;
  }
  if (b.hasM(98) || b.hasM(198) || b.hasM(97) || b.hasM(99)) macro = true;
  if (flow) { if (edit && x.kind < Xform::SWAP && !b.st.words.empty()) { bool c = false; for (auto& w : b.st.words) if (std::strchr("XYZUVW", w.L)) c = true; if (c) why = tr("står sammen med IF, WHILE eller GOTO"); } t.lost(); return; }
  if (reset) t.lost();
  if (macro) { bool c = false; for (auto& w : b.st.words) if (std::strchr("XYZUVW", w.L)) c = true; if (edit && x.kind < Xform::SWAP) why = c ? tr("makrokall med koordinater") : tr("underprogram- eller makrokall"); t.lost(); return; }
  if (cycle) { if (edit && x.kind != Xform::MOVE && x.kind < Xform::SWAP) why = tr("dreiesyklus: U, W, R og kuttdybde må endres for hånd"); return; }
  if (dwell) { if (edit && reset && x.kind < Xform::SWAP && (find(b, 'X') || find(b, 'Y') || find(b, 'Z'))) why = tr("nullpunkt eller koordinatsystem er ikke endret"); return; }
  if (ref) {
    for (int i = 0; i < 3; i++) if (find(b, AXES[i]) || (t.la && find(b, "UVW"[i]))) t.p[(size_t)i] = NIL;
    if (find(b, 'B')) t.p[4] = NIL;
    if (find(b, 'C')) t.p[5] = NIL;
    if (edit && (x.kind == Xform::TO_INC || x.kind == Xform::TO_ABS) && !t.la && (find(b, 'X') || find(b, 'Y') || find(b, 'Z')) && !b.hasG(530)) why = tr("G28/G30/G31 betyr noe annet i G91");
    return;
  }
  // ny posisjon
  std::array<double, 6> p0 = t.p, p1 = t.p;
  bool any = false;
  for (int i = 0; i < 6; i++) {
    auto w = find(b, AXES[i]);
    if (w) {
      any = true;
      double v = val(*w);
      p1[(size_t)i] = t.abs || t.la ? v : p0[(size_t)i] + v;
    } else if (t.la && i < 3) if (auto q = find(b, "UVW"[i])) { any = true; p1[(size_t)i] = p0[(size_t)i] + val(*q); }
  }
  if (edit && x.kind != Xform::SWAP && x.kind != Xform::REMOVE && (any || find(b, 'I') || find(b, 'J') || find(b, 'K') || find(b, 'R') || t.mot == 2 || t.mot == 3)) {
    if (t.polar) why = tr("polare koordinater (G16)");
    else if (t.g12 && x.kind <= Xform::SCALE) why = tr("polar interpolasjon (G12.1)");
    else geometry(b, t.cyc ? 0 : t.mot, t.abs, p0, p1);
  }
  if (arcG) preArc = false;
  if (t.cyc) {
    int d = t.ax(t.plane)[2];
    p1[(size_t)d] = p0[(size_t)d];
    if (t.retR) { auto r = find(b, 'R'); if (r && t.maz) p1[(size_t)d] = t.abs ? val(*r) : NIL; else if (t.la) p1[(size_t)d] = NIL; }
  }
  t.p = p1;
}

void Job::geometry(const Block& b, int mot, bool abs, const std::array<double, 6>& p0, const std::array<double, 6>& p1) {
  const bool A = abs || t.la;                       // X/Y/Z er absolutte
  const bool arc = mot == 2 || mot == 3;
  const Word* W[3]; const Word* I[3];               // koordinater og senter
  const Word* U[3] = {nullptr, nullptr, nullptr};   // inkrementelle på dreiebenk
  for (int i = 0; i < 3; i++) { W[i] = find(b, AXES[i]); I[i] = arc ? find(b, "IJK"[i]) : nullptr; if (t.la) U[i] = find(b, "UVW"[i]); }
  const Word* Rw = find(b, 'R');
  const auto ax = t.ax(t.plane);
  const int da = ax[2];                             // boreaksen
  auto coord = [&](const Word& w, auto f, auto expr) {  // fast verdi regnes ut, uttrykk pakkes inn
    if (w.hasStatic()) put(w, f(val(w)));
    else put(w, head(w) + "[" + expr(raw(w)) + "]");
    R.n++;
  };
  auto n_ = [&](double v) { return num(v, dp()); };
  const bool absR = t.cyc && t.maz && abs;          // R i borsyklus er en høyde
  switch (x.kind) {
    case Xform::MOVE: {
      if (!A) return;
      for (int i = 0; i < 3; i++) if (W[i] && x.d[(size_t)i] != 0) { double d = x.d[(size_t)i]; coord(*W[i], [&](double v) { return v + d; }, [&](const std::string& r) { return r + (d < 0 ? "-" : "+") + n_(std::fabs(d)); }); }
      if (absR && Rw && x.d[(size_t)da] != 0) { double d = x.d[(size_t)da] / t.xs(da); coord(*Rw, [&](double v) { return v + d; }, [&](const std::string& r) { return r + (d < 0 ? "-" : "+") + n_(std::fabs(d)); }); }
      return;
    }
    case Xform::MIRROR: {
      const int i = x.axis; const double c = x.c[(size_t)i];
      if (t.cyc && i == da) { why = tr("borsyklus: dybden kan ikke speiles langs boreaksen"); return; }
      if (W[i]) { double q = A ? 2 * c : 0; coord(*W[i], [&](double v) { return q - v; }, [&](const std::string& r) { return n_(q) + "-[" + r + "]"; }); }
      if (U[i]) coord(*U[i], [&](double v) { return -v; }, [&](const std::string& r) { return "0-[" + r + "]"; });
      if (I[i]) coord(*I[i], [&](double v) { return -v; }, [&](const std::string& r) { return "0-[" + r + "]"; });
      return;
    }
    case Xform::SCALE: {
      const double ka = x.k[(size_t)ax[0]], kb = x.k[(size_t)ax[1]];
      const Word* cC = find(b, 'C', true); const Word* cR = find(b, 'R', true);
      if ((arc || cC || cR) && std::fabs(ka - kb) > 1e-9) { why = tr("bue eller hjørne med ulik faktor på aksene i planet"); return; }
      for (int i = 0; i < 3; i++) {
        const double k = x.k[(size_t)i], c = x.c[(size_t)i];
        if (k == 1) continue;
        if (W[i]) coord(*W[i], [&](double v) { return A ? c + (v - c) * k : v * k; }, [&](const std::string& r) { return A && c != 0 ? "[" + r + "-" + (c < 0 ? "[" + n_(c) + "]" : n_(c)) + "]*" + num(k, 6) + (c < 0 ? "-" : "+") + n_(std::fabs(c)) : "[" + r + "]*" + num(k, 6); });
        if (U[i]) coord(*U[i], [&](double v) { return v * k; }, [&](const std::string& r) { return "[" + r + "]*" + num(k, 6); });
        if (I[i]) coord(*I[i], [&](double v) { return v * k; }, [&](const std::string& r) { return "[" + r + "]*" + num(k, 6); });
      }
      auto mul = [&](const Word* w, double k) { if (w && k != 1) coord(*w, [&](double v) { return v * k; }, [&](const std::string& r) { return "[" + r + "]*" + num(k, 6); }); };
      if (arc && Rw) mul(Rw, ka);
      if (t.cyc) {
        const double k = x.k[(size_t)da], c = x.c[(size_t)da] / t.xs(da);
        if (Rw && k != 1) { if (absR) coord(*Rw, [&](double v) { return c + (v - c) * k; }, [&](const std::string& r) { return "[" + r + "]*" + num(k, 6) + (c * (1 - k) < 0 ? "-" : "+") + n_(std::fabs(c * (1 - k))); }); else mul(Rw, k); }
      }
      mul(cC, ka); mul(cR, ka);
      return;
    }
    case Xform::ROTATE: {
      const int pl = x.plane ? x.plane : t.plane;
      const auto q = t.ax(pl); const size_t a = (size_t)q[0], c = (size_t)q[1];
      if (!W[a] && !W[c] && !U[a] && !U[c] && !I[a] && !I[c]) return;
      if (t.cyc && (q[0] == da || q[1] == da)) { why = tr("borsyklus: boreaksen ligger i planet som roteres"); return; }
      if (arc && pl != t.plane) { why = tr("buen ligger i et annet plan"); return; }
      for (const Word* w : {W[a], W[c], U[a], U[c], I[a], I[c]}) if (w && !w->hasStatic()) { why = tr("koordinat med variabel eller uttrykk"); return; }
      const double cs = std::cos(x.ang * D2R), sn = std::sin(x.ang * D2R), sa = t.xs(q[0]), sb = t.xs(q[1]);
      auto two = [&](const Word* wa, const Word* wb, char La, char Lb, double va, double vb) {
        if (wa) { put(*wa, va); }
        if (wb) { put(*wb, vb); }
        if (!wa) insAfter(wb->e, std::string(spaced() ? " " : "") + La + num(va, dp()));
        if (!wb) insAfter(wa->e, std::string(spaced() ? " " : "") + Lb + num(vb, dp()));
        R.n++;
      };
      if (W[a] || W[c] || U[a] || U[c]) {
        const bool inc = !A || U[a] || U[c];
        if (inc && (W[a] || W[c]) && t.la) { why = tr("blander absolutte og inkrementelle koordinater"); return; }
        if (inc) {
          const Word *wa = A ? U[a] : W[a], *wb = A ? U[c] : W[c];
          double da_ = wa ? val(*wa) / sa : 0, db = wb ? val(*wb) / sb : 0;
          two(wa, wb, A ? "UVW"[a] : AXES[a], A ? "UVW"[c] : AXES[c], (da_ * cs - db * sn) * sa, (da_ * sn + db * cs) * sb);
        } else {
          if (isNil(p1[a]) || isNil(p1[c])) { why = std::string(tr("posisjonen i ")) + AXES[isNil(p1[a]) ? a : c] + tr(" er ikke kjent her. Ta med begge aksene i blokken."); return; }
          double u = (p1[a] - x.c[a]) / sa, v = (p1[c] - x.c[c]) / sb;
          two(W[a], W[c], AXES[a], AXES[c], x.c[a] + (u * cs - v * sn) * sa, x.c[c] + (u * sn + v * cs) * sb);
        }
      }
      // halvsirkel med R: avrundingen kan gjøre avstanden større enn 2R, så senteret skrives i stedet
      if (arc && Rw && Rw->hasStatic() && !I[a] && !I[c]) {
        const double r = val(*Rw), dx = (p1[a] - p0[a]) / sa, dy = (p1[c] - p0[c]) / sb, D = std::hypot(dx, dy);
        if (D > 2 * std::fabs(r) * 0.9995) {
          double h = std::sqrt(std::max(0.0, r * r - D * D / 4)) * (((r < 0) != (mot == 2)) ? -1 : 1), u = dx / 2 - dy / D * h, v = dy / 2 + dx / D * h;
          put(*Rw, std::string(1, "IJK"[a]) + num(u * cs - v * sn, dp()) + (spaced() ? " " : "") + "IJK"[c] + num(u * sn + v * cs, dp()));
        }
      }
      if (I[a] || I[c]) {
        double u = I[a] ? val(*I[a]) : 0, v = I[c] ? val(*I[c]) : 0;
        two(I[a], I[c], "IJK"[a], "IJK"[c], u * cs - v * sn, u * sn + v * cs);
      }
      return;
    }
    case Xform::TO_R: case Xform::TO_IJK: {
      if (!arc) return;
      const size_t a = (size_t)ax[0], c = (size_t)ax[1];
      const bool ijk = I[a] || I[c];
      if (x.kind == Xform::TO_R ? !ijk : (ijk || !Rw)) return;
      for (const Word* w : {I[a], I[c], Rw}) if (w && !w->hasStatic()) { why = tr("bue med variabel eller uttrykk"); return; }
      const double sa = t.xs((int)a), sb = t.xs((int)c), dx = (p1[a] - p0[a]) / sa, dy = (p1[c] - p0[c]) / sb, D = std::hypot(dx, dy);
      if (isNil(D)) { why = tr("startpunktet for buen er ikke kjent"); return; }
      if (D < 1e-6) { why = tr("hel sirkel kan ikke skrives med R"); return; }
      if (x.kind == Xform::TO_R) {
        const double ci = I[a] ? val(*I[a]) : 0, cj = I[c] ? val(*I[c]) : 0, r = std::hypot(ci, cj);
        double w = std::atan2(dy - cj, dx - ci) - std::atan2(-cj, -ci);
        if (mot == 2) w = -w;
        while (w < 1e-9) w += 2 * PI;
        while (w > 2 * PI) w -= 2 * PI;
        const Word* first = I[a] && (!I[c] || I[a]->s < I[c]->s) ? I[a] : I[c];
        put(*first, "R" + num(w > PI + 1e-6 ? -r : r, dp()));
        for (int i = 0; i < 3; i++) if (I[i] && I[i] != first) cut(*I[i]);
        R.n++;
      } else {
        const double r = val(*Rw);
        double h = r * r - D * D / 4;
        if (h < -0.05 * std::fabs(r)) { why = tr("radien er mindre enn halve avstanden mellom punktene"); return; }
        h = std::sqrt(std::max(0.0, h)) * (((r < 0) != (mot == 2)) ? -1 : 1);
        put(*Rw, std::string(1, "IJK"[a]) + num(dx / 2 - dy / D * h, dp()) + (spaced() ? " " : "") + "IJK"[c] + num(dy / 2 + dx / D * h, dp()));
        R.n++;
      }
      return;
    }
    case Xform::TO_INC: case Xform::TO_ABS: {
      const bool inc = x.kind == Xform::TO_INC;
      if (t.cyc && !t.la) { why = tr("borsyklus: R og dybde regnes annerledes i G91"); return; }
      for (int i = 0; i < 6; i++) {
        const Word* w = i < 3 ? (t.la && !inc ? U[i] : W[i]) : t.la ? nullptr : find(b, AXES[i]);
        if (!w || (!t.la && abs != inc)) continue;
        const double v = inc ? p1[(size_t)i] - p0[(size_t)i] : p1[(size_t)i];
        if (!w->hasStatic()) { why = tr("koordinat med variabel eller uttrykk"); return; }
        if (isNil(v)) { why = std::string(tr("posisjonen i ")) + AXES[i] + tr(" er ikke kjent her"); return; }
        double q = v;
        if (i == 5 && inc) { q = std::fmod(std::fmod(v, 360) + 540, 360) - 180; if (q == -180) q = 180; }  // korteste vei rundt
        put(*w, std::string(1, t.la ? (inc ? "UVW"[i] : AXES[i]) : AXES[i]) + num(q, dp()));
        R.n++;
      }
      return;
    }
  }
}

}  // namespace

XformRes xform(const std::vector<std::string>& ls, int from, int to, const Xform& x) {
  Job J(x);
  J.R.lines = ls;
  from = std::max(0, from); to = std::min((int)ls.size(), to);
  const bool mode = (x.kind == Xform::TO_INC || x.kind == Xform::TO_ABS) && !J.t.la;
  const int want = x.kind == Xform::TO_INC ? 91 : 90;
  int firstMove = -1;
  for (int i = 0; i < to; i++) {
    auto bp = parse(ls[(size_t)i]);
    const Block& b = *bp;
    J.line = ls[(size_t)i]; J.at = i;
    if (i == from) J.preArc = J.t.mot == 2 || J.t.mot == 3;
    const bool in = i >= from;
    const bool pre = J.preArc;
    J.block(b, in);
    if (!in) continue;
    // G-koder som må byttes
    bool arcHere = false;
    if (x.kind == Xform::MIRROR && J.why.empty()) {
      const auto ax = J.t.ax(J.t.plane);
      if (x.axis == ax[0] || x.axis == ax[1]) {
        for (auto& w : b.st.words) if (w.L == 'G' && !w.comma && w.hasStatic()) {
          int g = g10(w.v), n = g == 20 ? 3 : g == 30 ? 2 : g == 410 ? 42 : g == 420 ? 41 : 0;
          if (g == 20 || g == 30) arcHere = true;
          if (n) { J.put(w, "G" + std::string(J.line.substr((size_t)w.s, (size_t)(w.e - w.s)).find("G0") == 0 || J.line.substr((size_t)w.s, 2) == "g0" ? "0" : "") + std::to_string(n)); J.R.n++; }
        }
        if (pre && J.preArc && !arcHere && !b.empty && (Job::find(b, 'X') || Job::find(b, 'Y') || Job::find(b, 'Z') || Job::find(b, 'I') || Job::find(b, 'J') || Job::find(b, 'K'))) {
          int s = b.st.words.empty() ? 0 : b.st.words.front().s;
          J.insAfter(s, std::string("G") + (J.t.mot == 2 ? "3" : "2") + (J.spaced() ? " " : ""));
          J.preArc = false; J.R.n++;
        }
      }
    }
    if (mode) for (auto& w : b.st.words) if (w.L == 'G' && !w.comma && w.hasStatic() && (g10(w.v) == 900 || g10(w.v) == 910)) { J.put(w, "G" + std::to_string(want)); if (firstMove < 0) firstMove = -2; }
    if (mode && firstMove == -1 && !b.st.words.empty()) {
      bool c = false;
      for (auto& w : b.st.words) if (!w.comma && std::strchr("XYZABC", w.L) && w.L) c = true;
      if (c) { firstMove = i; J.insAfter(b.st.words.front().s, "G" + std::to_string(want) + (J.spaced() ? " " : "")); }
    }
    if (!J.why.empty()) { J.R.skipped.push_back({i, J.why}); continue; }
    if (J.ed.empty()) continue;
    std::stable_sort(J.ed.begin(), J.ed.end(), [](const Edit& a, const Edit& c) { return a.s != c.s ? a.s < c.s : a.e < c.e; });
    std::string o; int k = 0;
    for (auto& e : J.ed) { if (e.s < k) continue; o += J.line.substr((size_t)k, (size_t)(e.s - k)) + e.t; k = std::max(e.e, e.s); }
    o += J.line.substr((size_t)k);
    J.R.lines[(size_t)i] = o;
  }
  if (mode) {
    if (!J.R.skipped.empty() || J.R.n == 0) { J.R.lines = ls; J.R.n = 0; J.R.ok = false; return std::move(J.R); }  // halvveis omregnet kode er farlig
    const bool now = J.t.abs;  // slik koden sluttet før endringen
    if (now != (want == 90)) J.R.lines.insert(J.R.lines.begin() + to, now ? "G90" : "G91");
  }
  if (x.kind == Xform::MIRROR) {
    if (J.R.n) J.R.notes.push_back(tr("G2/G3 og G41/G42 er byttet der speilingen snur retningen. C-akse og gjenger er ikke endret."));
  }
  return std::move(J.R);
}

}  // namespace nc
