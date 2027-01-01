#include "analyze.h"
#include "i18n.h"

#include <cstring>
#include <algorithm>
#include <functional>
#include <regex>
#include <unordered_map>

namespace nc {

static std::string joinCm(const Block& b, bool trimEach = true) {
  std::string o;
  for (size_t i = 0; i < b.cm.size(); i++) { if (i) o += ' '; o += trimEach ? trim(b.cm[i].t) : b.cm[i].t; }
  return o;
}
static bool hasLetter(const std::string& s, char c) { return s.find(c) != std::string::npos; }

Analysis analyze(const Doc& doc, const std::vector<const Doc*>& docs) {
  Analysis A;
  A.ix = index(doc);
  const Index& ix = *A.ix;
  std::vector<IndexP> all{A.ix};
  for (auto d : docs) if (d->id != doc.id) all.push_back(index(*d));
  for (auto& p : ix.probs) { Prob q = p; q.doc = doc.id; A.probs.push_back(q); }
  auto add = [&](const std::string& k, int line, const std::string& title, const std::string& sub = "") { Item it; it.k = k; it.line = line; it.title = title; it.sub = sub; A.items.push_back(it); return &A.items.back(); };
  auto prob = [&](int line, const char* sev, const std::string& msg, int s = -1, int e = -1) { A.probs.push_back({doc.id, line, sev, msg, s, e}); };
  const std::string ctl = ctlOf(doc);
  const MachineDef& md = machineDef(ctl);
  auto isG361 = [&](const Block& b) { return md.g361 && (b.hasG(3610) || b.hasG(3620)); };
  bool atc = false;
  for (auto& b : ix.bl) if (isG361(*b) || b->hasM(6)) { atc = true; break; }
  auto cmt = [&](int i) -> std::string {
    for (int j : {i, i - 1, i + 1}) {
      if (j < 0 || j >= (int)ix.bl.size()) continue;
      const Block& b = *ix.bl[j];
      if (!b.cm.empty() && (j == i || (b.st.words.empty() && !b.o.has))) return joinCm(b);
    }
    return "";
  };
  auto tid = [&](int i) -> std::string {
    for (int j = i - 1; j > i - 14 && j >= 0; j--) {
      const Block& b = *ix.bl[j];
      if (!b.cm.empty()) {
        std::string t = b.cm[0].t, tt = trim(t);
        std::string u = upper(tt);
        if (startsWith(u, "TOOL") || startsWith(u, "VERKT") || (u.size() > 1 && u[0] == 'T' && isDig(u[1]))) {
          static const std::regex re("^TOOL ID\\s*\\d+\\s*:\\s*", std::regex::icase);
          return std::regex_replace(tt, re, "");
        }
      }
      if (b.hasM(6)) break;
    }
    return "";
  };
  std::string lastT = "0"; bool tSince = false; std::string nextT; bool hasNext = false;
  for (auto& p : ix.progs) {
    std::vector<std::pair<long long, std::vector<int>>> ls(p.labels.begin(), p.labels.end());
    std::sort(ls.begin(), ls.end(), [](auto& a, auto& b) { return a.second[0] < b.second[0]; });
    for (auto& [n, l] : ls) if (l.size() > 1) {
      std::string w;
      for (size_t k = 0; k < l.size(); k++) { if (k) w += ", "; w += std::to_string(l[k] + 1); }
      prob(l[1], "advarsel", "N" + std::to_string(n) + tr(" finnes flere steder (linje ") + w + ")");
    }
  }
  {
    std::vector<ProgId> ds;
    for (auto& p : ix.progs) if (p.o.has) {
      bool dup = false;
      for (auto& q : ds) if (q == p.o) dup = true;
      if (dup) prob(p.start, "feil", progName(p, ix) + tr(" er definert to ganger"));
      ds.push_back(p.o);
    }
  }
  auto pr0 = [&](int i) { auto p = progOf(ix, i); return p && p->par.count(i); };
  std::vector<std::pair<std::string, std::vector<int>>> miss;
  auto cycK = [](const Block& b) { for (int g : b.G) if ((g >= 730 && g <= 890) || (g >= 2830 && g <= 2890)) return true; return false; };
  for (int i = 0; i < (int)ix.bl.size(); i++) {
    if (pr0(i)) continue;
    const Block& b = *ix.bl[i];
    for (auto& e : b.errs) prob(i, "feil", e.msg, e.s, e.e);
    if (b.empty && b.cm.empty()) continue;
    auto w = [&](char L) { return b.word(L); };
    const Prog* pr = progOf(ix, i);
    const std::string& text = doc.lines[i];
    auto tx = [&](const Word* v) -> std::string {
      if (!v) return "";
      if (v->hasStatic() && !(v->L == 'T' && v->dec)) return fmt(v->v);
      return text.substr(v->s + 1, v->e - v->s - 1);
    };
    if (b.o.has) add("prog", i, progName(b.o, ix), joinCm(b));
    bool tc = isG361(b);
    std::vector<const Word*> Tw;
    for (auto& x : b.st.words) if (x.L == 'T' && !x.comma) Tw.push_back(&x);
    bool g43n = false;
    for (int g : b.G) if (g >= 430 && g < 440) g43n = true;
    const Word* T = tc || (md.g361 && g43n) ? nullptr : (Tw.empty() ? nullptr : Tw[0]);
    if (hasNext && b.hasM(6)) { if (!T) lastT = nextT; hasNext = false; }
    if (T) { lastT = tx(T); tSince = true; }
    bool g6566 = b.hasG(650) || b.hasG(660);
    bool tTool = !atc && T && !(doc.lathe && T->hasStatic() && T->v >= 100 && std::fmod(T->v, 100) == 0) && !(T->hasStatic() && T->v == 0) && !g6566;
    if (tc || b.hasM(6) || tTool) {
      const Word *S = nullptr, *F = nullptr;
      int end = pr ? pr->end : (int)ix.bl.size();
      for (int j = i; j < std::min(end, i + 60); j++) {
        const Block& q = *ix.bl[j];
        if (j > i) {
          bool hasT = false;
          for (auto& x : q.st.words) if (x.L == 'T' && !x.comma) hasT = true;
          if (q.hasM(6) || isG361(q) || (!atc && hasT)) break;
        }
        if (!S && !((doc.lathe && q.hasG(500)) || (md.mazatrol && q.hasG(920)))) S = q.word('S');
        if (!F) F = q.word('F');
        if (S && F) break;
      }
      if ((tc || b.hasM(6)) && Tw.size() > 1) { nextT = tx(Tw[1]); hasNext = true; }
      const Word *bw = w('B'), *dw = w('D');
      std::string ex = tc ? "B" + (bw ? tx(bw) : std::string("-90")) + (dw && dw->hasStatic() && dw->v ? N_(", dreieverktøy ") + jsNum(dw->v) : std::string(N_(", roterende"))) : "";
      std::string nm;
      if (doc.lathe && !(md.g361 && atc) && T && T->hasStatic() && T->v >= 100 && !T->dec) nm = "T" + pad4(dll(T->v));
      else nm = "T" + lastT;
      if (tc && !tSince) prob(i, "advarsel", tr("G361 uten T siden forrige skifte: samme verktøy blir stående"));
      tSince = false;
      std::string c1 = cmt(i);
      if (c1.empty()) c1 = tid(i);
      if (c1.empty() && tc && i > 0 && !ix.bl[i - 1]->cm.empty()) c1 = trim(ix.bl[i - 1]->cm[0].t);
      std::string sub = c1;
      if (!ex.empty()) sub = sub.empty() ? ex : sub + ", " + ex;
      Item* it = add("tool", i, nm, sub);
      if (S && S->hasStatic()) it->S = S->v;
      if (F && F->hasStatic()) it->F = F->v;
      double lt = parseNum(lastT);
      it->tn = doc.lathe && lt >= 100 ? std::floor(lt / 100) : lt;
    }
    for (double m : b.M) if (isWait(m, ctl)) add("wait", i, "M" + jsNum(m), tr("Ventekode"));
    if (md.tail) for (double m : b.M) for (auto& t : doc.tail) if (t.first == m) add("tail", i, "M" + jsNum(m) + (t.second ? tr(" bakdokke frem") : tr(" bakdokke tilbake")), trim(text));
    if (md.g109 && b.st.words.size() == 1 && b.st.words[0].L == 'P' && !b.st.words[0].comma && b.G.empty()) add("wait", i, "P" + tx(&b.st.words[0]), tr("Ventekode"));
    if (b.hasG(1090)) { auto l = w('L'); add("wait", i, "G109 L" + tx(l), l && l->hasStatic() && l->v == 2 ? tr("Nedre revolver") : tr("Øvre verktøyspindel")); }
    if (md.mt) {
      if (b.hasG(109) && b.st.words.size() > 2) prob(i, "advarsel", tr("G10.9 må stå alene i blokken"));
      for (int g : b.G) if (g >= 681 && g <= 683) add("wcs", i, "G" + jsNum(g / 10.0), trim(text));
    }
    if (md.g361) {
      if (b.hasG(430)) for (auto& x : b.st.words) if (!x.comma && !hasLetter("GHETBKDN", x.L)) { prob(i, "advarsel", tr("G43 H må stå alene i blokken på NTX (alarm PS0127)")); break; }
      if (tc) for (auto& x : b.st.words) if (x.L != 'G' && !x.comma && x.hasStatic() && x.v && !x.dec) prob(i, "advarsel", "G361: " + std::string(1, x.L) + jsNum(x.v) + tr(" mangler desimalpunkt"));
    }
    if (b.n >= 0) add("n", i, "N" + std::to_string(b.n), trim(text.substr(std::min<size_t>(b.nAt[1], text.size()))));
    if (b.hasM(0) || b.hasM(1)) {
      std::string c;
      for (size_t k = 0; k < b.cm.size(); k++) { if (k) c += ' '; c += b.cm[k].t; }
      add("stop", i, b.hasM(0) ? tr("M00 stopp") : tr("M01 valgfri stopp"), c);
    }
    if (b.hasM(30) || b.hasM(2)) add("stop", i, std::string("M") + (b.hasM(30) ? "30" : "02") + tr(" programslutt"));
    const Word* pw = w('P');
    std::string call = b.hasG(650) ? "G65" : b.hasG(660) ? "G66" : b.hasM(98) ? "M98" : "";
    if (!call.empty() && pw) {
      std::string t = tx(pw);
      while (t.size() < 4) t = "0" + t;
      add("call", i, call + " → O" + t, trim(text));
      Found f;
      if (pw->hasStatic() && !findProg(all, pidNum(dll(pw->v)), &ix, f) && !(call == "M98" && pw->v >= 10000 && findProg(all, pidNum(dll(pw->v) % 10000), &ix, f))) {
        std::string k = pad4(dll(pw->v));
        bool found = false;
        for (auto& m : miss) if (m.first == k) { m.second.push_back(i); found = true; }
        if (!found) miss.push_back({k, {i}});
      }
    }
    const Word* sq = b.hasM(98) && !pw ? (w('H') ? w('H') : w('Q')) : nullptr;
    if (b.hasM(98) && !pw && !sq) prob(i, "feil", tr("M98 mangler P eller H"));
    if (sq) {
      add("call", i, "M98 → N" + tx(sq), trim(text));
      if (sq->hasStatic() && pr && !pr->labels.count(dll(sq->v))) prob(i, "feil", "M98 H" + jsNum(sq->v) + ": N" + jsNum(sq->v) + tr(" finnes ikke i programmet"));
    }
    for (int g : b.G) if (g >= 540 && g <= 590) add("wcs", i, "G" + jsNum(g / 10.0) + (g == 541 && pw ? " P" + tx(pw) : std::string()), trim(text));
    if (b.empty && !b.cm.empty()) {  // OPERATION 12: TEKST
      static const std::regex re("^\\s*(?:OPERATION|OPERASJON|OP)\\.?\\s*(\\d+)\\s*[:.-]?\\s*(.*)$", std::regex::icase);
      std::smatch m;
      std::string c0 = b.cm[0].t;
      if (std::regex_match(c0, m, re)) {
        std::vector<std::string> x;
        for (int j = i + 1; j < i + 7 && j < (int)ix.bl.size() && !ix.bl[j]->cm.empty() && ix.bl[j]->empty && x.size() < 2; j++) {
          std::string t = trim(ix.bl[j]->cm[0].t), u = upper(t);
          if (!(startsWith(u, "CS#") || startsWith(u, "MAIN SPINDLE") || startsWith(u, "2ND SPINDLE"))) {
            static const std::regex r2("^TOOL ID\\s*", std::regex::icase);
            x.push_back(std::regex_replace(t, r2, "T"));
          }
        }
        add("op", i, "OP " + m[1].str() + " " + trim(m[2].str()), join(x, ", "));
      }
    }
    if (!b.cm.empty() && b.empty) add("cm", i, joinCm(b));
    if (b.st.go.has) {
      add("jump", i, "GOTO " + (b.st.go.f < 0 ? jsNum(b.st.go.v) : std::string(tr("(beregnet)"))), trim(text));
      if (b.st.go.f < 0 && pr && !pr->labels.count(dll(b.st.go.v))) prob(i, "feil", "GOTO " + jsNum(b.st.go.v) + ": N" + jsNum(b.st.go.v) + tr(" finnes ikke i programmet"));
    }
    if (b.whileE >= 0) add("jump", i, "DO" + std::to_string(b.doN), trim(text));
    bool cy = !md.mt;
    if (cy) for (int g : b.G) for (int x : {40, 100, 109, 1090, 3610, 3620, 2700, 2710, 2720, 2730, 2740, 2750, 2760, 430, 434, 681, 682, 920, 650, 660, 700, 710, 720, 730, 740, 750, 760}) if (g == x) cy = false;
    if (cy) for (auto& x : b.st.words) {
      if (x.comma || !x.hasStatic() || x.dec || x.v == 0 || !hasLetter("XYZUVWIJKR", x.L)) continue;
      if (x.L == 'K' && cycK(b)) continue;
      if (x.L == 'R' && md.mazatrol && !b.M.empty()) continue;
      prob(i, "advarsel", std::string(1, x.L) + jsNum(x.v) + tr(" mangler desimalpunkt – kan bli ") + jsNum(x.v / 1000) + tr(" på maskinen"), x.s, x.e);
    }
    {  // O brukt for 0: (?<![A-Z])[GMTNXYZ]O(?=[\d.\s]|$)
      std::string c = strip(text).code;
      bool bad = false;
      for (size_t k = 0; k + 1 < c.size() && !bad; k++) {
        char a = up(c[k]);
        if (!hasLetter("GMTNXYZ", a) || up(c[k + 1]) != 'O') continue;
        if (k > 0 && isAlpha(c[k - 1])) continue;
        char n = k + 2 < c.size() ? c[k + 2] : 0;
        if (!n || isDig(n) || n == '.' || n == ' ' || n == '\t') bad = true;
      }
      if (bad) prob(i, "advarsel", tr("Bokstaven O brukt der null (0) er ventet?"));
    }
    for (auto& r : b.refs) {
      bool loc = !r.n.str && r.n.n >= 1 && r.n.n <= 33;
      std::string key = loc && pr ? progName(*pr, ix) + "#" + std::to_string(r.n.n) : !r.n.str ? "#" + std::to_string(r.n.n) : "#<" + r.n.name + ">";
      auto it = A.vars.find(key);
      if (it == A.vars.end()) { it = A.vars.emplace(key, VarInfo{key, r.n, {}, loc && pr ? progName(*pr, ix) : "", ""}).first; A.varOrder.push_back(key); }
      it->second.uses.push_back({i, r.w});
      if (r.w && it->second.note.empty() && !b.cm.empty()) it->second.note = trim(b.cm[0].t);
    }
  }
  for (auto& [k, l] : miss) {
    std::string w;
    for (size_t j = 0; j < l.size() && j < 12; j++) { if (j) w += ", "; w += std::to_string(l[j] + 1); }
    prob(l[0], "info", tr("Programmet O") + k + tr(" er ikke åpnet. Kalles på linje ") + w + (l.size() > 12 ? " …" : ""));
  }
  std::vector<int> pc;
  for (int i = 0; i < (int)doc.lines.size(); i++) { auto& t = doc.lines[i]; size_t k = 0; while (k < t.size() && (t[k] == ' ' || t[k] == '\t')) k++; if (k < t.size() && t[k] == '%') pc.push_back(i); }
  if (!md.mazatrol && pc.size() == 1) prob(0, "info", tr("Bare ett %-tegn – filer til styringen har normalt % først og sist"));
  if (pc.size() >= 2) {
    int e = pc[1];
    for (int j = e + 1; j < (int)doc.lines.size(); j++) {
      std::string t = trim(doc.lines[j]);
      if (!t.empty() && t[0] == '%') t = trim(t.substr(1));
      if (!t.empty()) { prob(j, "advarsel", tr("Koden etter % på linje ") + std::to_string(e + 1) + tr(" blir normalt ikke lest inn i styringen")); break; }
    }
  }
  return A;
}

/* ---------- Differanse ---------- */
std::string normLine(const std::string& t, const NormOpt& o) {
  std::string r = o.cm ? strip(t).code : t;
  if (o.n) {  // ^(\s*\/?\d?\s*)N\s*\d+
    size_t k = 0;
    while (k < r.size() && (r[k] == ' ' || r[k] == '\t')) k++;
    if (k < r.size() && r[k] == '/') k++;
    if (k < r.size() && isDig(r[k])) k++;
    while (k < r.size() && (r[k] == ' ' || r[k] == '\t')) k++;
    if (k < r.size() && up(r[k]) == 'N') {
      size_t j = k + 1;
      while (j < r.size() && (r[j] == ' ' || r[j] == '\t')) j++;
      size_t d = j;
      while (j < r.size() && isDig(r[j])) j++;
      if (j > d) r = r.substr(0, k) + r.substr(j);
    }
  }
  if (o.ws) { std::string q; for (char c : r) if (!(c == ' ' || c == '\t' || c == '\r' || c == '\n')) q += c; r = q; }
  return o.up ? upper(r) : r;
}

std::vector<DiffBlock> diff(const std::vector<std::string>& a, const std::vector<std::string>& b) {
  std::vector<DiffBlock> out;
  auto push = [&](int a0, int a1, int b0, int b1) {
    if (a0 == a1 && b0 == b1) return;
    if (!out.empty() && out.back()[1] == a0 && out.back()[3] == b0) { out.back()[1] = a1; out.back()[3] = b1; }
    else out.push_back({a0, a1, b0, b1});
  };
  std::function<void(int, int, int, int)> myers = [&](int a0, int a1, int b0, int b1) {
    int n = a1 - a0, m = b1 - b0, mx = std::min(n + m, 3000);
    int off = mx + 2;
    std::vector<int> V(2 * off + 3, -1);
    V[off + 1] = 0;
    std::vector<std::vector<int>> tr;
    int Dd = -1;
    for (int d = 0; d <= mx; d++) {
      std::vector<int> c(2 * d + 1);
      bool fin = false;
      for (int k = -d; k <= d; k += 2) {
        int vkm = V[off + k - 1], vkp = V[off + k + 1];
        int x = (k == -d || (k != d && vkm < vkp)) ? vkp : vkm + 1;
        int y = x - k;
        while (x < n && y < m && a[a0 + x] == b[b0 + y]) { x++; y++; }
        V[off + k] = x;
        c[(k + d) / 2] = x;
        if (x >= n && y >= m) { tr.push_back(c); Dd = d; fin = true; break; }
      }
      if (fin) break;
      tr.push_back(c);
      if ((double)d * d > 4e6) break;
    }
    if (Dd < 0) { push(a0, a1, b0, b1); return; }
    auto getc = [&](int d, int k) -> int { if (k < -d || k > d || ((k + d) & 1)) return -1; return tr[d][(k + d) / 2]; };
    std::vector<std::array<int, 4>> ed;
    int x = n, y = m;
    for (int d = Dd; d > 0; d--) {
      int k = x - y;
      int ck1 = getc(d - 1, k - 1), ck2 = getc(d - 1, k + 1);
      int pk = (k == -d || (k != d && ck1 < ck2)) ? k + 1 : k - 1;
      int px = getc(d - 1, pk), py = px - pk;
      if (pk == k + 1) ed.push_back({px, px, py, py + 1}); else ed.push_back({px, px + 1, py, py});
      x = px; y = py;
    }
    std::reverse(ed.begin(), ed.end());
    for (auto& e : ed) push(a0 + e[0], a0 + e[1], b0 + e[2], b0 + e[3]);
  };
  std::function<void(int, int, int, int, int)> rec = [&](int a0, int a1, int b0, int b1, int d) {
    while (a0 < a1 && b0 < b1 && a[a0] == b[b0]) { a0++; b0++; }
    while (a0 < a1 && b0 < b1 && a[a1 - 1] == b[b1 - 1]) { a1--; b1--; }
    if (a0 == a1 || b0 == b1) { push(a0, a1, b0, b1); return; }
    if ((a1 - a0) + (b1 - b0) < 1200 || d > 40) { myers(a0, a1, b0, b1); return; }
    std::unordered_map<std::string_view, int> ca, cb;
    std::vector<std::string_view> order;
    for (int i = a0; i < a1; i++) { auto it = ca.find(a[i]); if (it == ca.end()) { ca[a[i]] = i; order.push_back(a[i]); } else it->second = -1; }
    for (int i = b0; i < b1; i++) { auto it = cb.find(b[i]); if (it == cb.end()) cb[b[i]] = i; else it->second = -1; }
    std::vector<std::pair<int, int>> pr;
    for (auto& k : order) { int i = ca[k]; if (i < 0) continue; auto j = cb.find(k); if (j != cb.end() && j->second >= 0) pr.push_back({i, j->second}); }
    if (pr.empty()) { myers(a0, a1, b0, b1); return; }
    std::vector<int> tails, prev(pr.size());
    for (size_t i = 0; i < pr.size(); i++) {
      int l = 0, h = (int)tails.size();
      while (l < h) { int mm = (l + h) >> 1; if (pr[tails[mm]].second < pr[i].second) l = mm + 1; else h = mm; }
      prev[i] = l ? tails[l - 1] : -1;
      if (l == (int)tails.size()) tails.push_back((int)i); else tails[l] = (int)i;
    }
    std::vector<std::pair<int, int>> seq;
    for (int i = tails.back(); i >= 0; i = prev[i]) seq.push_back(pr[i]);
    std::reverse(seq.begin(), seq.end());
    int x = a0, y = b0;
    for (auto& [i, j] : seq) { rec(x, i, y, j, d + 1); x = i + 1; y = j + 1; }
    rec(x, a1, y, b1, d + 1);
  };
  rec(0, (int)a.size(), 0, (int)b.size(), 0);
  return out;
}

/* ---------- Tekstoperasjoner ---------- */
std::string onCode(const std::string& t, const std::function<std::string(const std::string&)>& f) {
  Strip s = strip(t);
  std::string o;
  int i = 0;
  for (auto& c : s.cm) { o += f(t.substr(i, c.s - i)) + t.substr(c.s, c.e - c.s); i = c.e; }
  return o + f(t.substr(i));
}
namespace ops {
// ^(\s*(?:\/\d?\s*)?)N\s*\d+\s*
static size_t prefixLen(const std::string& t) {
  size_t k = 0;
  while (k < t.size() && (t[k] == ' ' || t[k] == '\t')) k++;
  if (k < t.size() && t[k] == '/') { k++; if (k < t.size() && isDig(t[k])) k++; while (k < t.size() && (t[k] == ' ' || t[k] == '\t')) k++; }
  return k;
}
static bool nAt(const std::string& t, size_t k, size_t& end) {
  if (k >= t.size() || up(t[k]) != 'N') return false;
  size_t j = k + 1;
  while (j < t.size() && (t[j] == ' ' || t[j] == '\t')) j++;
  size_t d = j;
  while (j < t.size() && isDig(t[j])) j++;
  if (j == d) return false;
  while (j < t.size() && (t[j] == ' ' || t[j] == '\t')) j++;
  end = j;
  return true;
}
std::vector<std::string> unnumber(const std::vector<std::string>& ls) {
  std::vector<std::string> o;
  for (auto& t : ls) { size_t k = prefixLen(t), e; o.push_back(nAt(t, k, e) ? t.substr(0, k) + t.substr(e) : t); }
  return o;
}
// Henvisninger til N-numre i en blokk. who: 0 samme program, 1 programmet som kaller (M99 P), 2 programmet som kalles (M98 P H)
struct NRef { char L; long long v; int who; };  // L = 'G' for GOTO
static std::vector<NRef> nRefs(const Block& b) {
  std::vector<NRef> r;
  if (b.st.go.has) { if (b.st.go.f < 0) r.push_back({'G', dll(b.st.go.v), 0}); return r; }
  auto add = [&](char L, int who) { auto w = b.word(L); if (w && w->hasStatic()) r.push_back({L, dll(w->v), who}); };
  for (int g : b.G) if (g >= 700 && g <= 730) { if (b.word('P') && b.word('Q')) { add('P', 0); add('Q', 0); } return r; }
  if (b.hasM(98)) { const char L = b.word('H') ? 'H' : 'Q'; add(L, b.word('P') ? 2 : 0); }
  else if (b.hasM(99)) add('P', 1);
  else if (b.hasM(97)) add('P', 0);
  return r;
}
bool usesN(const std::vector<std::string>& ls) {
  for (auto& t : ls) { auto b = parse(t); if ((b->st.go.has && b->st.go.f >= 0) || !nRefs(*b).empty()) return true; }
  return false;
}
Renum renumber(const std::vector<std::string>& ls, long long start, long long step, const std::string& mode) {
  Doc d; d.id = -987654; d.lines = ls; d.ver = (long long)std::hash<std::string>()(join(ls, "\n"));
  IndexP ix = index(d);
  Renum r; r.lines = ls;
  const size_t N = ix->progs.size();
  std::vector<std::unordered_map<long long, long long>> maps(N);
  std::vector<std::set<long long>> refd(N);
  // hvem som kaller hvem i filen
  auto target = [&](const Block& b) -> int {
    auto w = b.word('P');
    if (!w || !w->hasStatic()) return -1;
    for (long long o : {dll(w->v), dll(w->v) % 10000}) for (size_t k = 0; k < N; k++) if (ix->progs[k].o.has && !ix->progs[k].o.str && ix->progs[k].o.n == o) return (int)k;
    return -1;
  };
  std::vector<std::set<size_t>> callers(N);
  auto each = [&](auto&& f) { for (size_t pi = 0; pi < N; pi++) for (int i = ix->progs[pi].start; i < ix->progs[pi].end; i++) f(pi, i, *ix->bl[i]); };
  each([&](size_t pi, int, const Block& b) { if (b.hasM(98) || b.hasG(650) || b.hasG(660)) if (int k = target(b); k >= 0 && (size_t)k != pi) callers[(size_t)k].insert(pi); });
  // programmene en henvisning kan gjelde
  auto scope = [&](size_t pi, const Block& b, const NRef& q) {
    std::set<size_t> s;
    if (q.who == 2) { if (int k = target(b); k >= 0) s.insert((size_t)k); }
    else if (q.who == 1 && !callers[pi].empty()) s = callers[pi];
    else s.insert(pi);
    return s;
  };
  each([&](size_t pi, int, const Block& b) { for (auto& q : nRefs(b)) for (size_t k : scope(pi, b, q)) refd[k].insert(q.v); });
  for (size_t pi = 0; pi < N; pi++) {
    auto& p = ix->progs[pi];
    auto& mp = maps[pi];
    long long n = start;
    for (int i = p.start; i < p.end; i++) {
      const Block& b = *ix->bl[i];
      std::string tt = ls[i];
      size_t k0 = 0; while (k0 < tt.size() && (tt[k0] == ' ' || tt[k0] == '\t')) k0++;
      if (b.empty || b.o.has || (k0 < tt.size() && tt[k0] == '%')) continue;
      bool tcm = b.hasM(6), keep = b.n >= 0 && refd[pi].count(b.n);
      if (mode == "alle" || (mode == "fins" && b.n >= 0) || (mode == "verktoy" && (tcm || keep))) {
        if (b.n >= 0 && !mp.count(b.n)) mp[b.n] = n;
        std::string& t = r.lines[i];
        size_t k = prefixLen(t), e;
        std::string rest = nAt(t, k, e) ? t.substr(e) : t.substr(k);
        t = t.substr(0, k) + "N" + std::to_string(n) + " " + rest;
        n += step;
      } else if (mode == "verktoy" && b.n >= 0) r.lines[i] = unnumber({r.lines[i]})[0];
    }
  }
  each([&](size_t pi, int i, const Block& b) {
    for (auto& q : nRefs(b)) {
      // flere programmer kan kalle: da må de være enige om det nye nummeret
      long long to = -1; bool clash = false;
      for (size_t k : scope(pi, b, q)) if (auto it = maps[k].find(q.v); it != maps[k].end()) { if (to >= 0 && to != it->second) clash = true; to = it->second; }
      if (clash) { r.unsure.push_back(i); continue; }
      if (to < 0) continue;
      const std::string L = q.L == 'G' ? "GOTO" : std::string(1, q.L);
      bool done = false;
      r.lines[i] = onCode(r.lines[i], [&](const std::string& c) {
        for (size_t k = 0; !done && k + L.size() <= c.size(); k++) {
          if (!startsWithI(c, L.c_str(), k)) continue;
          size_t j = k + L.size();
          while (j < c.size() && (c[j] == ' ' || c[j] == '\t')) j++;
          size_t d0 = j;
          while (j < c.size() && isDig(c[j])) j++;
          if (j == d0 || (q.L != 'G' && j < c.size() && c[j] == '.')) continue;
          if (toLL(c.substr(d0, std::min<size_t>(j - d0, 17))) != q.v) continue;
          done = true; r.hop++;
          return c.substr(0, k) + L + std::to_string(to) + c.substr(j);
        }
        return c;
      });
    }
  });
  return r;
}
static bool macroLine(const std::string& c) {
  std::string u = upper(c);
  for (const char* k : {"GOTO", "IF", "WHILE", "END", "[", "DPRNT", "POPEN", "PCLOS", "SETVN"}) if (u.find(k) != std::string::npos) return true;
  for (size_t i = 0; i + 2 < u.size(); i++) if (u[i] == 'D' && u[i + 1] == 'O' && isDig(u[i + 2])) return true;
  auto h = u.find('#');
  if (h != std::string::npos && u.find('=', h) != std::string::npos) return true;
  return false;
}
std::vector<std::string> spaces(const std::vector<std::string>& ls) {
  std::vector<std::string> o;
  for (auto& t : ls) o.push_back(trimEnd(onCode(t, [](const std::string& c) {
    if (macroLine(c)) return c;
    std::string q;
    for (char ch : c) if (!(ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n')) q += ch;
    std::string r;
    for (size_t i = 0; i < q.size(); i++) {
      if (i > 0 && isAlpha(q[i]) && (isDig(q[i - 1]) || q[i - 1] == '.')) r += ' ';
      r += q[i];
    }
    if (!c.empty() && (c.back() == ' ' || c.back() == '\t')) r += ' ';
    return r;
  })));
  return o;
}
std::vector<std::string> nospaces(const std::vector<std::string>& ls) {
  std::vector<std::string> o;
  for (auto& t : ls) o.push_back(onCode(t, [](const std::string& c) { std::string q; for (char ch : c) if (!(ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n')) q += ch; return q; }));
  return o;
}
std::vector<std::string> upperAll(const std::vector<std::string>& ls) { std::vector<std::string> o; for (auto& t : ls) o.push_back(upper(t)); return o; }
std::vector<std::string> nocomments(const std::vector<std::string>& ls) {
  std::vector<std::string> o;
  for (auto& t : ls) { std::string c = trimEnd(strip(t).code); if (!c.empty() || trim(t).empty()) o.push_back(c); }
  return o;
}
std::vector<std::string> noblank(const std::vector<std::string>& ls) { std::vector<std::string> o; for (auto& t : ls) if (!trim(t).empty()) o.push_back(t); return o; }
Values values(const std::vector<std::string>& ls, char L, char op, double val, bool calc, int from, int to) {
  Values r;
  bool inc = false;
  bool axis = std::string("XYZUVWABCIJKR").find(L) != std::string::npos;
  for (int i = 0; i < (int)ls.size(); i++) {
    const std::string& t = ls[i];
    auto bp = parse(t);
    const Block& b = *bp;
    if (b.hasG(910)) inc = true;
    if (b.hasG(900)) inc = false;
    if (i < from || i > to) { r.lines.push_back(t); continue; }
    std::vector<const Word*> w;
    for (auto& x : b.st.words) if (x.L == L && !x.comma) w.push_back(&x);
    if (w.empty()) { r.lines.push_back(t); continue; }
    bool skipG = false;
    for (int g : b.G) for (int x : {40, 100, 280, 300, 530, 650, 660, 920}) if (g == x) skipG = true;
    bool dyn = false;
    for (auto x : w) if (x->dyn) dyn = true;
    if ((axis && skipG) || (op == '+' && axis && inc) || dyn) { r.skip++; r.lines.push_back(t); continue; }
    std::string s2 = t;
    for (auto it = w.rbegin(); it != w.rend(); ++it) {
      const Word* x = *it;
      double base = axis && !x->dec && !calc ? x->v / 1000 : x->v;
      double nv = op == '+' ? base + val : op == '*' ? base * val : val;
      std::string s = fmt(nv, 4);
      if (s.find('e') != std::string::npos) s = "0";
      if ((axis || x->dec) && s.find('.') == std::string::npos) s += ".";
      s2 = s2.substr(0, x->s + 1) + s + s2.substr(x->e);
      r.n++;
    }
    r.lines.push_back(s2);
  }
  return r;
}
}  // namespace ops

std::string subText(const Item& it) {
  std::string s = it.sub;
  if (it.k != "tool" || !i18n::en) return s;
  for (const char* t : {N_(", dreieverktøy "), N_(", roterende")}) if (auto p = s.rfind(t); p != std::string::npos) s.replace(p, std::strlen(t), tr(t));
  return s;
}
std::string varInfo(const VK& k, const std::string& ctl) {
  if (k.str) return tr("Navngitt variabel");
  long long n = k.n;
  static const char* argN[34] = {nullptr, "A", "B", "C", "I", "J", "K", "D", "E", "F", nullptr, "H", nullptr, "M", nullptr, nullptr, nullptr, "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z"};
  if (n == 0) return tr("Tom (null)");
  if (n <= 33) return std::string(tr("Lokal")) + (n >= 1 && n < 27 && argN[n] ? std::string(tr(", argument ")) + argN[n] : std::string());
  if (n < 100) return tr("Finnes ikke");
  if (n < 200) return tr("Felles, nullstilles ved av");
  if (n < 500) return tr("Felles (avhenger av styring)");
  if (n < 1000) return tr("Felles, permanent");
  static const std::map<long long, const char*> S = {{3000, N_("Alarm")}, {3001, N_("Timer, ms")}, {3002, N_("Timer, timer")}, {3003, N_("Enkeltblokk-kontroll")}, {3004, N_("Sperr overstyring")}, {3005, N_("Innstillinger")}, {3006, N_("Stopp med melding")}, {3011, N_("Dato")}, {3012, N_("Klokke")}, {3901, N_("Ferdige deler")}, {3902, N_("Antall deler som kreves")}, {4001, N_("Modal bevegelse")}, {4002, N_("Modalt plan")}, {4003, "G90/G91"}, {4005, "G94/G95"}, {4006, "G20/G21"}, {4007, "G40–G42"}, {4008, "G43/G49"}, {4010, "G98/G99"}, {4012, N_("Aktivt nullpunkt")}, {4107, N_("Modal D")}, {4109, N_("Modal F")}, {4111, N_("Modal H")}, {4113, N_("Modal M")}, {4114, N_("Modalt N")}, {4115, N_("Programnummer")}, {4119, N_("Modal S")}, {4120, N_("Modal T")}, {4130, N_("Aktiv G54.1 P")}};
  auto it = S.find(n);
  if (it != S.end()) return tr(it->second);
  const std::string ax = ctl.empty() ? "XYZABC" : machineDef(ctl).sysAx;
  static const char* WCS[] = {"EXT", "G54", "G55", "G56", "G57", "G58", "G59"};
  if (n >= 5001 && n <= 5086) {
    int g = int((n - 5001) / 20), a = int((n - 5001) % 20);
    const char* GN[] = {tr("Sluttpunkt"), tr("Maskinposisjon"), tr("Nåværende posisjon"), tr("Målt posisjon (G31)"), tr("Verktøylengde")};
    if (a < (int)ax.size()) return std::string(GN[g]) + " " + ax[a];
  }
  if (n >= 5201 && n <= 5326) { int a = int((n - 5201) % 20); if (a < (int)ax.size()) return std::string(tr("Nullpunkt ")) + WCS[(n - 5201) / 20] + " " + ax[a]; }
  if (n >= 7001 && n <= 7956) { int a = int((n - 7001) % 20); if (a < (int)ax.size()) return tr("Nullpunkt G54.1 P") + std::to_string((n - 7001) / 20 + 1) + " " + ax[a]; }
  if (n >= 1000 && n < 1200) return tr("Inn-/utgang mot PLS");
  if ((n >= 2000 && n < 3000) || (n >= 10000 && n < 14000)) return tr("Verktøykorreksjon");
  if (n >= 4000 && n < 4400) return tr("Modal informasjon");
  return tr("Systemvariabel");
}

}  // namespace nc
