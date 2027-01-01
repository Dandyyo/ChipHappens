#include "textdoc.h"

#include <algorithm>

#include "../engine/analyze.h"

static Pos endOf(Pos a, const std::string& t) {
  for (char c : t) { if (c == '\n') { a.line++; a.col = 0; } else a.col++; }
  return a;
}
void TextDoc::setText(const std::string& t) {
  lines.clear();
  std::string cur;
  for (size_t i = 0; i < t.size(); i++) {
    char c = t[i];
    if (c == '\r') { lines.push_back(cur); cur.clear(); if (i + 1 < t.size() && t[i + 1] == '\n') i++; }
    else if (c == '\n') { lines.push_back(cur); cur.clear(); }
    else cur += c;
  }
  lines.push_back(cur);
  undoS.clear(); redoS.clear(); cleanId = baseId = 0; forcedDirty = false; ver++;
}
std::string TextDoc::text(const char* eol) const {
  std::string o;
  size_t n = 0;
  for (auto& l : lines) n += l.size() + 2;
  o.reserve(n);
  for (size_t i = 0; i < lines.size(); i++) { if (i) o += eol; o += lines[i]; }
  return o;
}
Pos TextDoc::clamp(Pos p) const {
  p.line = std::max(0, std::min(p.line, (int)lines.size() - 1));
  p.col = std::max(0, std::min(p.col, (int)lines[p.line].size()));
  return p;
}
std::string TextDoc::get(Pos a, Pos b) const {
  a = clamp(a); b = clamp(b);
  if (b < a) std::swap(a, b);
  if (a.line == b.line) return lines[a.line].substr(a.col, b.col - a.col);
  std::string o = lines[a.line].substr(a.col);
  for (int l = a.line + 1; l < b.line; l++) { o += '\n'; o += lines[l]; }
  o += '\n';
  o += lines[b.line].substr(0, b.col);
  return o;
}
Pos TextDoc::rawReplace(Pos a, Pos b, const std::string& t) {
  a = clamp(a); b = clamp(b);
  if (b < a) std::swap(a, b);
  std::string head = lines[a.line].substr(0, a.col), tail = lines[b.line].substr(b.col);
  std::vector<std::string> ins;
  std::string cur = head;
  for (char c : t) { if (c == '\n') { ins.push_back(cur); cur.clear(); } else if (c != '\r') cur += c; }
  int endCol = (int)cur.size();
  cur += tail;
  ins.push_back(cur);
  const int removedN = b.line - a.line, delta = (int)ins.size() - 1 - removedN;
  auto inside = [&](const std::set<int>& m) { auto i = m.lower_bound(a.line); return i != m.end() && *i <= b.line; };
  // hvor linjene i det som byttes ut, havner: like linjer følger med, resten til samme plass i det nye (negativt: -1 - plass)
  std::vector<int> to;
  if ((removedN || delta) && (inside(marks) || inside(stops) || inside(folded))) {
    std::vector<std::string> old(lines.begin() + a.line, lines.begin() + b.line + 1), nw = ins;
    for (auto& l : old) if (l.empty()) l = "\1";  // tomme linjer sier ikke hvor noe hører hjemme: de regnes aldri som like
    for (auto& l : nw) if (l.empty()) l = "\2";
    int o = 0, n = 0;
    auto equal = [&](int end) { for (; o < end; o++, n++) to.push_back(n); };
    for (auto& d : nc::diff(old, nw)) {
      equal(d[0]);
      for (; o < d[1]; o++) to.push_back(-1 - std::min(d[2] + o - d[0], std::max(d[2], d[3] - 1)));
      n = d[3];
    }
    equal((int)old.size());
  }
  lines.erase(lines.begin() + a.line, lines.begin() + b.line + 1);
  lines.insert(lines.begin() + a.line, ins.begin(), ins.end());
  ver++;
  // bokmerker og stoppunkter følger linjene, og det samme gjør områder som er brettet sammen (en overskrift som er borte, åpnes)
  if (removedN || delta) for (auto* m : {&marks, &stops, &folded}) {
    if (m->empty()) continue;
    std::set<int> nm;
    for (int l : *m) {
      if (l >= a.line && l <= b.line) {
        const int q = to[(size_t)(l - a.line)];
        if (m == &folded && q < 0 && delta != 0 && l > a.line) continue;
        l = a.line + std::min((int)ins.size() - 1, q < 0 ? -1 - q : q);
      } else if (l > b.line) l += delta;
      nm.insert(l);
    }
    if (m == &folded && *m != nm) foldVer++;
    m->swap(nm);
  }
  // flytt brettede områder etter endringen
  if (delta != 0 && !folds.empty()) {
    auto mv = [&](int l, bool& keep) { keep = true; if (l <= a.line) return l; if (l <= b.line) { keep = false; return l; } return l + delta; };
    std::vector<Fold> nfo;
    for (auto f : folds) { bool k1, k2; f.a = mv(f.a, k1); int e = f.b > b.line ? f.b + delta : f.b > a.line ? std::max(a.line, f.b + std::min(0, delta)) : f.b; f.b = std::min(e, (int)lines.size() - 1); if (k1 && f.b > f.a) nfo.push_back(f); (void)k2; }
    folds.swap(nfo);
    foldVer++;
  }
  return {a.line + (int)ins.size() - 1, endCol};
}
static std::set<int> part(const std::set<int>& m, int a, int b) { std::set<int> r; for (auto i = m.lower_bound(a); i != m.end() && *i <= b; ++i) r.insert(*i - a); return r; }
void TextDoc::apply(Edit& e) {
  const Pos b = endOf(e.a, e.removed);
  const std::set<int>* m[2] = {&marks, &stops};
  for (int k = 0; k < 2; k++) e.was[k] = part(*m[k], e.a.line, b.line);
  e.afterCur = rawReplace(e.a, b, e.inserted);
  for (int k = 0; k < 2; k++) e.is[k] = part(*m[k], e.a.line, e.afterCur.line);
}
Pos TextDoc::replace(Pos a, Pos b, const std::string& t, Pos curBefore, bool merge) {
  a = clamp(a); b = clamp(b);  // angre og gjenta går ut fra stedet, så det må finnes
  if (b < a) std::swap(a, b);
  Edit e{a, get(a, b), t, curBefore, {}, 0, merge, {}, {}};
  e.inserted.erase(std::remove(e.inserted.begin(), e.inserted.end(), '\r'), e.inserted.end());
  apply(e);
  redoS.clear();
  if (merge && !undoS.empty() && undoS.back().merge && e.removed.empty() && t.find('\n') == std::string::npos) {
    Edit& l = undoS.back();
    Pos le = endOf(l.a, l.inserted);
    if (le == a && l.inserted.size() < 200) { l.inserted += e.inserted; l.afterCur = e.afterCur; ver++; return e.afterCur; }
  }
  e.id = nextId++;
  undoS.push_back(std::move(e));
  if (undoS.size() > 5000) { baseId = undoS[999].id; undoS.erase(undoS.begin(), undoS.begin() + 1000); }
  return undoS.back().afterCur;
}
void TextDoc::setFolds(std::vector<Fold> f) {
  folds = std::move(f);
  std::set<int> keep;
  for (int h : folded) for (auto& x : folds) if (x.a == h) { keep.insert(h); break; }
  folded.swap(keep);
  foldVer++;
}
const TextDoc::Fold* TextDoc::foldAt(int line) const { for (auto& f : folds) if (f.a == line) return &f; return nullptr; }
bool TextDoc::toggleFold(int line) {
  if (!foldAt(line)) return false;
  if (!folded.erase(line)) { folded.insert(line); foldReq++; }
  foldVer++;
  return true;
}
void TextDoc::foldAll(bool on) { folded.clear(); if (on) { for (auto& f : folds) folded.insert(f.a); foldReq++; } foldVer++; }
void TextDoc::unfoldAt(int line) {
  bool ch = false;
  for (auto& f : folds) if (line > f.a && line <= f.b && folded.erase(f.a)) ch = true;
  if (ch) foldVer++;
}
// Bare linjene som er ulike, byttes. Da følger merkene med, angrehistorikken blir liten, og «gjenta» setter markøren der endringen er
void TextDoc::replaceAll(const std::vector<std::string>& ls, Pos cur) {
  const int n = (int)lines.size(), m = (int)ls.size();
  int a = 0, z = 0;  // like linjer først og sist
  while (a < n && a < m && lines[(size_t)a] == ls[(size_t)a]) a++;
  if (a == n && a == m) return;
  while (z < n - a && z < m - a && lines[(size_t)(n - 1 - z)] == ls[(size_t)(m - 1 - z)]) z++;
  if (a == n - z || a == m - z) { if (z) z--; else if (a) a--; }  // bare linjer til eller fra: ta med en nabo, så det er hele linjer på begge sider
  std::string t;
  for (int i = a; i < m - z; i++) { if (i > a) t += '\n'; t += ls[(size_t)i]; }
  replace({a, 0}, {n - z - 1, (int)lines[(size_t)(n - z - 1)].size()}, t, cur);
}
bool TextDoc::undo(Pos& cur) {
  if (undoS.empty()) return false;
  Edit e = undoS.back(); undoS.pop_back();
  // Et merke på en linje som ble fjernet, flyttet seg til naboen. Er merkene der som de var etter endringen, skal de tilbake
  // der de sto. Er noe satt eller fjernet siden, følger de linjene som ellers
  const Pos z = endOf(e.a, e.inserted);
  std::set<int>* m[2] = {&marks, &stops};
  bool same[2];
  for (int k = 0; k < 2; k++) same[k] = part(*m[k], e.a.line, z.line) == e.is[k];
  const Pos r = rawReplace(e.a, z, e.removed);
  for (int k = 0; k < 2; k++) if (same[k]) {
    m[k]->erase(m[k]->lower_bound(e.a.line), m[k]->upper_bound(r.line));
    for (int l : e.was[k]) m[k]->insert(e.a.line + l);
  }
  cur = e.beforeCur;
  e.merge = false;
  redoS.push_back(e);
  return true;
}
bool TextDoc::redo(Pos& cur) {
  if (redoS.empty()) return false;
  Edit e = redoS.back(); redoS.pop_back();
  apply(e);
  cur = e.afterCur;
  undoS.push_back(e);
  return true;
}
