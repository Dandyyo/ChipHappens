#include "textdoc.h"

#include <algorithm>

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
Pos TextDoc::rawReplace(Pos a, Pos b, const std::string& t, std::string* removed) {
  a = clamp(a); b = clamp(b);
  if (b < a) std::swap(a, b);
  if (removed) *removed = get(a, b);
  std::string head = lines[a.line].substr(0, a.col), tail = lines[b.line].substr(b.col);
  std::vector<std::string> ins;
  std::string cur = head;
  for (char c : t) { if (c == '\n') { ins.push_back(cur); cur.clear(); } else if (c != '\r') cur += c; }
  int endCol = (int)cur.size();
  cur += tail;
  ins.push_back(cur);
  lines.erase(lines.begin() + a.line, lines.begin() + b.line + 1);
  lines.insert(lines.begin() + a.line, ins.begin(), ins.end());
  ver++;
  // flytt brettede områder etter endringen
  int removedN = b.line - a.line, delta = (int)ins.size() - 1 - removedN;
  if (delta != 0) for (auto* m : {&marks, &stops}) {  // bokmerker og stoppunkter følger linjene
    if (m->empty()) continue;
    std::set<int> nm;
    const int e = a.line + (int)ins.size() - 1;
    for (int l : *m) nm.insert(l <= a.line ? l : l > b.line ? l + delta : std::min(l, e));
    m->swap(nm);
  }
  if (delta != 0 && (!folds.empty() || !folded.empty())) {
    auto mv = [&](int l, bool& keep) { keep = true; if (l <= a.line) return l; if (l <= b.line) { keep = false; return l; } return l + delta; };
    std::set<int> nf;
    for (int h : folded) { bool k; int n = mv(h, k); if (k) nf.insert(n); }
    folded.swap(nf);
    std::vector<Fold> nfo;
    for (auto f : folds) { bool k1, k2; f.a = mv(f.a, k1); int e = f.b > b.line ? f.b + delta : f.b > a.line ? std::max(a.line, f.b + std::min(0, delta)) : f.b; f.b = std::min(e, (int)lines.size() - 1); if (k1 && f.b > f.a) nfo.push_back(f); (void)k2; }
    folds.swap(nfo);
    foldVer++;
  }
  return {a.line + (int)ins.size() - 1, endCol};
}
Pos TextDoc::replace(Pos a, Pos b, const std::string& t, Pos curBefore, bool merge) {
  if (b < a) std::swap(a, b);
  std::string rem;
  Pos e = rawReplace(a, b, t, &rem);
  redoS.clear();
  if (merge && !undoS.empty() && undoS.back().merge && rem.empty() && t.find('\n') == std::string::npos) {
    Edit& l = undoS.back();
    Pos le = endOf(l.a, l.inserted);
    if (le == a && l.inserted.size() < 200) { l.inserted += t; l.afterCur = e; ver++; return e; }
  }
  undoS.push_back({a, rem, t, curBefore, e, nextId++, merge});
  if (undoS.size() > 5000) { baseId = undoS[999].id; undoS.erase(undoS.begin(), undoS.begin() + 1000); }
  return e;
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
void TextDoc::replaceAll(const std::vector<std::string>& ls, Pos cur) {
  std::string t;
  for (size_t i = 0; i < ls.size(); i++) { if (i) t += '\n'; t += ls[i]; }
  replace({0, 0}, endPos(), t, cur);
}
bool TextDoc::undo(Pos& cur) {
  if (undoS.empty()) return false;
  Edit e = undoS.back(); undoS.pop_back();
  rawReplace(e.a, endOf(e.a, e.inserted), e.removed, nullptr);
  cur = e.beforeCur;
  e.merge = false;
  redoS.push_back(e);
  return true;
}
bool TextDoc::redo(Pos& cur) {
  if (redoS.empty()) return false;
  Edit e = redoS.back(); redoS.pop_back();
  rawReplace(e.a, endOf(e.a, e.removed), e.inserted, nullptr);
  cur = e.afterCur;
  undoS.push_back(e);
  return true;
}
