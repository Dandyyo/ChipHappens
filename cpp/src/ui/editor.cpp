#include "editor.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <regex>

#include "imgui_internal.h"
#include "syntax.h"
#include "theme.h"

/* ---------- UTF-8-hjelp ---------- */
int cellOf(const std::string& s, int b) {
  int c = 0;
  for (int i = 0; i < b && i < (int)s.size(); i++) if (((unsigned char)s[i] & 0xC0) != 0x80) c++;
  return c;
}
int byteOf(const std::string& s, int cell) {
  int c = 0, i = 0;
  for (; i < (int)s.size(); i++) {
    if (((unsigned char)s[i] & 0xC0) != 0x80) { if (c == cell) return i; c++; }
  }
  return (int)s.size();
}
static int nextChar(const std::string& s, int b) { if (b >= (int)s.size()) return b; b++; while (b < (int)s.size() && ((unsigned char)s[b] & 0xC0) == 0x80) b++; return b; }
static int prevChar(const std::string& s, int b) { if (b <= 0) return 0; b--; while (b > 0 && ((unsigned char)s[b] & 0xC0) == 0x80) b--; return b; }
static bool wordCh(char c) { return std::isalnum((unsigned char)c) || c == '_' || c == '.' || c == '#' || c == '-' || ((unsigned char)c & 0x80); }

/* ---------- TextDoc ---------- */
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
  undoS.clear(); redoS.clear(); cleanId = 0; forcedDirty = false; ver++;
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
  if (delta != 0 && !marks.empty()) {  // bokmerkene følger linjene
    std::set<int> nm;
    const int e = a.line + (int)ins.size() - 1;
    for (int l : marks) nm.insert(l <= a.line ? l : l > b.line ? l + delta : std::min(l, e));
    marks.swap(nm);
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
  if (undoS.size() > 5000) undoS.erase(undoS.begin(), undoS.begin() + 1000);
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
  if (!folded.erase(line)) folded.insert(line);
  foldVer++;
  return true;
}
void TextDoc::foldAll(bool on) { folded.clear(); if (on) for (auto& f : folds) folded.insert(f.a); foldVer++; }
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

/* ---------- EditorView ---------- */
void EditorView::buildRows() {
  if (rowsVer == doc->ver && rowsPadVer == padsVer && rowsFoldVer == doc->foldVer && rows.size() == doc->lines.size() + 1) return;
  size_t n = doc->lines.size();
  rows.resize(n + 1);
  hid.assign(n, 0);
  bool hp = !pads.empty();
  if (!hp) for (auto& f : doc->folds) if (doc->folded.count(f.a)) for (int l = f.a + 1; l <= f.b && l < (int)n; l++) hid[l] = 1;
  int r = 0;
  for (size_t i = 0; i < n; i++) {
    if (hp && i < pads.size()) r += pads[i];
    rows[i] = r;
    if (!hid[i]) r++;
  }
  rows[n] = r;
  rowsVer = doc->ver; rowsPadVer = padsVer; rowsFoldVer = doc->foldVer;
}
int EditorView::rowOf(int line) const {
  if (rows.empty()) return line;
  line = std::max(0, std::min(line, (int)rows.size() - 1));
  return rows[line];
}
int EditorView::lineOfRow(int row) const {
  if (rows.empty()) return row;
  auto it = std::upper_bound(rows.begin(), rows.end() - 1, row);
  int l = (int)(it - rows.begin()) - 1;
  return std::max(0, std::min(l, (int)doc->lines.size() - 1));
}
void EditorView::setCursor(Pos p, bool select) {
  cur = doc->clamp(p);
  if (!select) anchor = cur;
  prefCell = -1;
  wantScrollTo = true; scrollToLine = -1;
  if (onCursor) onCursor();
}
void EditorView::selectRange(Pos a, Pos b) { anchor = doc->clamp(a); cur = doc->clamp(b); wantScrollTo = true; scrollToLine = -1; if (onCursor) onCursor(); }
void EditorView::center(int line) { scrollToLine = line; scrollFrac = 0.33f; wantScrollTo = true; }
std::string EditorView::selText() const { return doc->get(selA(), selB()); }
void EditorView::selectAll() { anchor = {0, 0}; cur = doc->endPos(); }
void EditorView::insert(const std::string& t, bool merge) {
  if (readOnly) return;
  Pos before = cur;
  Pos e = doc->replace(selA(), selB(), t, before, merge && !hasSel());
  cur = anchor = e;
  prefCell = -1;
  wantScrollTo = true; scrollToLine = -1;
  if (onChange) onChange();
  if (onCursor) onCursor();
}
void EditorView::undo() { Pos p; if (doc->undo(p)) { cur = anchor = doc->clamp(p); wantScrollTo = true; scrollToLine = -1; if (onChange) onChange(); } }
void EditorView::redo() { Pos p; if (doc->redo(p)) { cur = anchor = doc->clamp(p); wantScrollTo = true; scrollToLine = -1; if (onChange) onChange(); } }

void EditorView::moveV(int d, bool sel) {
  if (prefCell < 0) prefCell = cellOf(doc->lines[cur.line], cur.col);
  int n = (int)doc->lines.size(), l = cur.line;
  for (int k = 0, st = d > 0 ? 1 : -1; k < std::abs(d); k++) {
    int t = l + st;
    while (t >= 0 && t < n && hidden(t)) t += st;
    if (t < 0 || t >= n) break;
    l = t;
  }
  int pc = prefCell;
  cur = {l, byteOf(doc->lines[l], pc)};
  prefCell = pc;
  if (!sel) anchor = cur;
  wantScrollTo = true; scrollToLine = -1;
  if (onCursor) onCursor();
}

Pos EditorView::hit(ImVec2 local) const {
  int row = (int)std::floor(local.y / lineH());
  int line = lineOfRow(std::max(0, row));
  const std::string& s = doc->lines[line];
  int cell = std::max(0, (int)std::floor(local.x / charW + 0.5f));
  return {line, byteOf(s, cell)};
}

void EditorView::handleKeys() {
  ImGuiIO& io = ImGui::GetIO();
  bool ctrl = io.KeyCtrl || io.KeySuper, shift = io.KeyShift, alt = io.KeyAlt;
  auto P = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, true); };
  // appens egne snarveier først
  static const ImGuiKey watch[] = {ImGuiKey_F1, ImGuiKey_F2, ImGuiKey_F3, ImGuiKey_F4, ImGuiKey_F5, ImGuiKey_F6, ImGuiKey_F7, ImGuiKey_F8, ImGuiKey_F9, ImGuiKey_F10, ImGuiKey_F11, ImGuiKey_F12,
                                   ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_Space, ImGuiKey_Slash, ImGuiKey_D, ImGuiKey_F, ImGuiKey_G, ImGuiKey_H, ImGuiKey_O, ImGuiKey_S, ImGuiKey_N, ImGuiKey_Backslash, ImGuiKey_Escape, ImGuiKey_Enter, ImGuiKey_W, ImGuiKey_P, ImGuiKey_R, ImGuiKey_T, ImGuiKey_E, ImGuiKey_Q};
  if (onKey) for (ImGuiKey k : watch) if (ImGui::IsKeyPressed(k, true) && onKey((int)k, ctrl, shift, alt)) return;
  const std::string& L = doc->lines[cur.line];
  bool moved = false;
  if (P(ImGuiKey_LeftArrow)) {
    if (hasSel() && !shift) cur = selA();
    else if (ctrl) { int c = cur.col; while (c > 0 && !wordCh(L[c - 1])) c--; while (c > 0 && wordCh(L[c - 1])) c--; cur.col = c; if (cur.col == 0 && c == 0 && cur.line > 0 && L.empty()) { cur.line--; cur.col = (int)doc->lines[cur.line].size(); } }
    else if (cur.col > 0) cur.col = prevChar(L, cur.col);
    else if (cur.line > 0) { cur.line--; cur.col = (int)doc->lines[cur.line].size(); }
    moved = true;
  } else if (P(ImGuiKey_RightArrow)) {
    if (hasSel() && !shift) cur = selB();
    else if (ctrl) { int c = cur.col, n = (int)L.size(); while (c < n && !wordCh(L[c])) c++; while (c < n && wordCh(L[c])) c++; cur.col = c; }
    else if (cur.col < (int)L.size()) cur.col = nextChar(L, cur.col);
    else if (cur.line + 1 < (int)doc->lines.size()) { cur.line++; cur.col = 0; }
    moved = true;
  } else if (P(ImGuiKey_UpArrow)) { if (ctrl) { scrollY -= lineH(); } else moveV(-1, shift); return; }
  else if (P(ImGuiKey_DownArrow)) { if (ctrl) { scrollY += lineH(); } else moveV(1, shift); return; }
  else if (P(ImGuiKey_PageUp)) { moveV(-std::max(1, visibleRows - 2), shift); return; }
  else if (P(ImGuiKey_PageDown)) { moveV(std::max(1, visibleRows - 2), shift); return; }
  else if (P(ImGuiKey_Home)) {
    if (ctrl) cur = {0, 0};
    else { int f = 0; while (f < (int)L.size() && (L[f] == ' ' || L[f] == '\t')) f++; cur.col = cur.col == f ? 0 : f; }
    moved = true;
  } else if (P(ImGuiKey_End)) { if (ctrl) cur = doc->endPos(); else cur.col = (int)L.size(); moved = true; }
  if (moved) { if (!shift) anchor = cur; prefCell = -1; wantScrollTo = true; scrollToLine = -1; if (onCursor) onCursor(); return; }
  if (ctrl && P(ImGuiKey_A)) { selectAll(); if (onCursor) onCursor(); return; }
  if (ctrl && P(ImGuiKey_C)) { if (hasSel()) ImGui::SetClipboardText(selText().c_str()); else ImGui::SetClipboardText((L + "\n").c_str()); return; }
  if (readOnly) return;
  if (ctrl && P(ImGuiKey_X)) {
    if (hasSel()) { ImGui::SetClipboardText(selText().c_str()); insert(""); }
    else { ImGui::SetClipboardText((L + "\n").c_str()); Pos a{cur.line, 0}, b = cur.line + 1 < (int)doc->lines.size() ? Pos{cur.line + 1, 0} : Pos{cur.line, (int)L.size()}; anchor = a; cur = b; insert(""); }
    return;
  }
  if (ctrl && P(ImGuiKey_V)) { const char* c = ImGui::GetClipboardText(); if (c) { std::string t = c; t.erase(std::remove(t.begin(), t.end(), '\r'), t.end()); insert(t); } return; }
  if (ctrl && !shift && P(ImGuiKey_Z)) { undo(); return; }
  if ((ctrl && P(ImGuiKey_Y)) || (ctrl && shift && P(ImGuiKey_Z))) { redo(); return; }
  if (ctrl && P(ImGuiKey_D)) { std::string t = L; Pos c = cur; anchor = cur = {cur.line, 0}; insert(t + "\n"); cur = anchor = {c.line + 1, c.col}; return; }
  if (P(ImGuiKey_Enter) || P(ImGuiKey_KeypadEnter)) { doc->breakMerge(); insert("\n"); return; }
  if (P(ImGuiKey_Tab)) { insert("  "); return; }
  if (P(ImGuiKey_Backspace)) {
    if (!hasSel()) {
      if (cur.col > 0) anchor = {cur.line, ctrl ? [&] { int c = cur.col; while (c > 0 && !wordCh(L[c - 1])) c--; while (c > 0 && wordCh(L[c - 1])) c--; return c; }() : prevChar(L, cur.col)};
      else if (cur.line > 0) anchor = {cur.line - 1, (int)doc->lines[cur.line - 1].size()};
      else return;
    }
    insert("", true);
    return;
  }
  if (P(ImGuiKey_Delete)) {
    if (!hasSel()) {
      if (cur.col < (int)L.size()) anchor = {cur.line, nextChar(L, cur.col)};
      else if (cur.line + 1 < (int)doc->lines.size()) anchor = {cur.line + 1, 0};
      else return;
    }
    insert("");
    return;
  }
  if (!ctrl || alt) {  // tegn (AltGr gir ctrl+alt på Windows)
    std::string t;
    for (ImWchar c : io.InputQueueCharacters) {
      if (c < 32 || c == 127) continue;
      unsigned cp = c;
      if (cp < 0x80) t += char(cp);
      else if (cp < 0x800) { t += char(0xC0 | (cp >> 6)); t += char(0x80 | (cp & 63)); }
      else { t += char(0xE0 | (cp >> 12)); t += char(0x80 | ((cp >> 6) & 63)); t += char(0x80 | (cp & 63)); }
    }
    if (!t.empty()) insert(t, true);
  }
}

void EditorView::draw(const char* label, ImVec2 size) {
  ImGuiIO& io = ImGui::GetIO();
  float baseFs = fontSize;
  cur = doc->clamp(cur); anchor = doc->clamp(anchor);
  doc->unfoldAt(cur.line);
  if (font) ImGui::PushFont(font, fontSize);
  fontSize = ImGui::GetFontSize();
  charW = ImGui::GetFontBaked()->GetCharAdvance('0');
  buildRows();
  const float lh = lineH();
  int nLines = (int)doc->lines.size();
  int digits = std::max(3, (int)std::to_string(nLines).size());
  const float foldW = doc->folds.empty() || !pads.empty() ? 0.f : fontSize * 1.1f;
  const float gutW = charW * (digits + 1) + fontSize * 1.5f + foldW;
  // innholdsbredde
  if (wVer != doc->ver) {
    int mc = 0;
    for (auto& l : doc->lines) mc = std::max(mc, (int)l.size());
    wCache = mc * charW; wVer = doc->ver;
  }
  float maxW = wCache;
  ImGui::PushStyleColor(ImGuiCol_ChildBg, TH.bg);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::BeginChild(label, size, ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoNav);
  ImGui::PopStyleVar();
  ImVec2 wp = ImGui::GetWindowPos();
  ImVec2 ws = ImGui::GetWindowSize();
  float sbw = ImGui::GetStyle().ScrollbarSize;
  float textW = ws.x - gutW - sbw;
  lastW = textW;
  int totalRows = rows.empty() ? nLines : rows.back();
  ImGui::SetCursorPos(ImVec2(0, 0));
  ImGui::Dummy(ImVec2(gutW + maxW + charW * 8, totalRows * lh + lh * 3));
  visibleRows = std::max(1, (int)(ws.y / lh)); totRows = totalRows;
  // rulling til markøren
  if (scrollLock >= 0) { ImGui::SetScrollY(scrollLock * lh); scrollLock = -1; }
  if (wantScrollTo) {
    wantScrollTo = false;
    float sy = ImGui::GetScrollY();
    if (scrollToLine >= 0) { ImGui::SetScrollY(std::max(0.f, rowOf(scrollToLine) * lh - ws.y * scrollFrac)); scrollToLine = -1; }
    else {
      float y = rowOf(cur.line) * lh;
      if (y < sy + lh) ImGui::SetScrollY(std::max(0.f, y - lh * 3));
      else if (y + lh > sy + ws.y - lh * 2) ImGui::SetScrollY(y + lh * 4 - ws.y);
      float x = cellOf(doc->lines[cur.line], cur.col) * charW, sx = ImGui::GetScrollX();
      if (x < sx) ImGui::SetScrollX(std::max(0.f, x - charW * 4));
      else if (x > sx + textW - charW * 2) ImGui::SetScrollX(x - textW + charW * 8);
    }
  }
  if (scrollY != 0) { ImGui::SetScrollY(ImGui::GetScrollY() + scrollY); scrollY = 0; }
  float sy = ImGui::GetScrollY(), sx = ImGui::GetScrollX();
  scrollX = sx; viewTop = sy / lh;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  ImVec2 org(wp.x + gutW - sx, wp.y - sy);  // tekstens origo (rad 0, kolonne 0)
  ImRect textClip(ImVec2(wp.x + gutW, wp.y), ImVec2(wp.x + ws.x, wp.y + ws.y));
  // mus
  bool hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_None);
  ImVec2 mp = io.MousePos;
  bool inText = hovered && mp.x >= wp.x + gutW && mp.x < wp.x + ws.x - sbw && mp.y < wp.y + ws.y - sbw;
  bool inGut = hovered && mp.x < wp.x + gutW;
  if (hovered && ImGui::IsMouseClicked(0)) {
    if (!focused && onFocus) onFocus();
    focused = true;
    if (inGut) {
      Pos p = hit(ImVec2(0, mp.y - org.y));
      bool fz = foldW > 0 && mp.x >= wp.x + gutW - foldW;
      if (fz && doc->toggleFold(p.line)) {}
      else if (onGutter) onGutter(p.line);
    } else if (inText) {
      Pos p = hit(ImVec2(mp.x - org.x, mp.y - org.y));
      if ((io.KeyCtrl || io.KeySuper) && onCtrlClick && onCtrlClick(p, true)) {}
      else {
        if (ImGui::IsMouseDoubleClicked(0)) {
          const std::string& s = doc->lines[p.line];
          int a = p.col, b = p.col;
          while (a > 0 && wordCh(s[a - 1])) a--;
          while (b < (int)s.size() && wordCh(s[b])) b++;
          anchor = {p.line, a}; cur = {p.line, b};
          dragging = false;
        } else {
          cur = p;
          if (!io.KeyShift) anchor = p;
          dragging = true;
        }
        prefCell = -1;
        doc->breakMerge();
        if (onCursor) onCursor();
      }
    }
  }
  if (hovered && inText && ImGui::IsMouseClicked(1)) {
    Pos p = hit(ImVec2(mp.x - org.x, mp.y - org.y));
    if (!hasSel() || p < selA() || selB() < p) { cur = anchor = p; if (onCursor) onCursor(); }
    if (!focused && onFocus) onFocus();
    focused = true;
    if (onContext) onContext();
  }
  if (dragging) {
    if (ImGui::IsMouseDown(0)) {
      Pos p = hit(ImVec2(mp.x - org.x, mp.y - org.y));
      if (p != cur) { cur = p; if (onCursor) onCursor(); }
      if (mp.y < wp.y) ImGui::SetScrollY(sy - lh);
      else if (mp.y > wp.y + ws.y) ImGui::SetScrollY(sy + lh);
    } else dragging = false;
  }
  if (!hovered && ImGui::IsMouseClicked(0) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) focused = false;
  // pekeren hviler
  if (inText && !ImGui::IsMouseDown(0)) {
    if (std::fabs(mp.x - hoverM.x) > 2 || std::fabs(mp.y - hoverM.y) > 2) { hoverM = mp; hoverT = ImGui::GetTime(); hoverSent = false; }
    else if (!hoverSent && ImGui::GetTime() - hoverT > 0.35 && onHover) {
      hoverSent = true;
      ImVec2 l(mp.x - org.x, mp.y - org.y);
      int row = (int)std::floor(l.y / lh);
      int line = lineOfRow(row);
      if (row == rowOf(line)) {
        int cell = (int)std::floor(l.x / charW);
        const std::string& s = doc->lines[line];
        if (cell < cellOf(s, (int)s.size())) onHover({line, byteOf(s, cell)}, mp);
      }
    }
    if (hoverSent && onHover) {}  // appen viser verktøytips
    ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
  } else hoverSent = false;
  if (focused && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive()) {
    ImGui::SetNextFrameWantCaptureKeyboard(true);
    io.WantTextInput = true;
    handleKeys();
  }
  if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(0)) ImGui::SetWindowFocus();
  // regex for søk
  static std::string reKey; static std::regex reC; static bool reOk = false;
  std::string rk = findText + (findCase ? "1" : "0") + (findRe ? "1" : "0");
  if (rk != reKey) {
    reKey = rk; reOk = false;
    if (!findText.empty()) {
      try {
        std::string pat = findText;
        if (!findRe) { std::string q; for (char c : pat) { if (std::strchr(".^$|()[]{}*+?\\", c)) q += '\\'; q += c; } pat = q; }
        reC = std::regex(pat, findCase ? std::regex::ECMAScript : std::regex::ECMAScript | std::regex::icase);
        reOk = true;
      } catch (...) {}
    }
  }
  // tegning
  int r0 = std::max(0, (int)(sy / lh)), r1 = (int)((sy + ws.y) / lh) + 1;
  int l0 = lineOfRow(r0), l1 = std::min(nLines - 1, lineOfRow(r1) + 1);
  Pos sa = selA(), sb = selB();
  std::vector<Span> spans;
  dl->PushClipRect(textClip.Min, textClip.Max, true);
  for (int l = l0; l <= l1; l++) {
    if (hidden(l)) continue;
    LineDeco d;
    if (deco) deco(l, d);
    float y = org.y + rowOf(l) * lh;
    int padN = l < (int)pads.size() ? pads[l] : 0;
    for (int k = 1; k <= padN; k++) {  // utfylling i sammenligning
      float py = y - k * lh;
      dl->AddRectFilled(ImVec2(wp.x + gutW, py), ImVec2(wp.x + ws.x, py + lh), TH.dpad);
    }
    ImVec2 a(wp.x + gutW, y), b(wp.x + ws.x, y + lh);
    if (d.bg) dl->AddRectFilled(a, b, d.bg);
    else if (l == cur.line && !hasSel()) dl->AddRectFilled(a, b, TH.curLine);
    if (d.curDiff) dl->AddRect(ImVec2(a.x + 1, a.y), ImVec2(b.x - 2, b.y), TH.acc, 0, 0, 1.5f);
    const std::string& s = doc->lines[l];
    // søketreff
    if (reOk) {
      for (std::sregex_iterator it(s.begin(), s.end(), reC), e; it != e; ++it) {
        if (it->length(0) == 0) break;
        int c0 = cellOf(s, (int)it->position(0)), c1 = cellOf(s, (int)(it->position(0) + it->length(0)));
        bool curHit = hasSel() && sa.line == l && sb.line == l && sa.col == (int)it->position(0) && sb.col == (int)(it->position(0) + it->length(0));
        dl->AddRectFilled(ImVec2(org.x + c0 * charW, y + 1), ImVec2(org.x + c1 * charW, y + lh - 1), curHit ? TH.findCur : TH.find, 2);
      }
    }
    for (auto& c : chars) if (c.line == l) {
      int c0 = cellOf(s, c.c0), c1 = cellOf(s, c.c1);
      dl->AddRectFilled(ImVec2(org.x + c0 * charW, y + 1), ImVec2(org.x + std::max(c1, c0 + 1) * charW, y + lh - 1), c.col, 2);
    }
    // markering
    if (hasSel() && l >= sa.line && l <= sb.line) {
      int c0 = l == sa.line ? cellOf(s, sa.col) : 0;
      int c1 = l == sb.line ? cellOf(s, sb.col) : cellOf(s, (int)s.size()) + 1;
      ImU32 sc = focused ? TH.sel : (TH.sel & 0x00ffffff) | 0x90000000;
      dl->AddRectFilled(ImVec2(org.x + c0 * charW, y), ImVec2(org.x + c1 * charW, y + lh), sc);
    }
    // tekst
    tokenize(s, spans);
    float ty = y + (lh - fontSize) * 0.5f;
    int prev = 0;
    auto drawSeg = [&](int s0, int s1, ImU32 col) {
      if (s1 <= s0) return;
      float x = org.x + cellOf(s, s0) * charW;
      if (x > wp.x + ws.x) return;
      dl->AddText(ImVec2(x, ty), col, s.data() + s0, s.data() + s1);
    };
    for (auto& sp : spans) {
      drawSeg(prev, sp.s, TH.ink);
      ImU32 c = TH.ink;
      switch (sp.t) {
        case T_CMT: c = TH.cm; break; case T_ERR: c = TH.err; break; case T_NN: c = TH.no; break; case T_VAR: c = TH.var; break;
        case T_KW: c = TH.kw; break; case T_PROG: c = TH.prog; break; case T_G: c = TH.g; break; case T_M: c = TH.m; break;
        case T_T: c = TH.acc; break; case T_FS: c = TH.fsx; break; case T_IJK: c = TH.ijk; break; case T_AX: c = TH.ax; break; default: break;
      }
      drawSeg(sp.s, sp.e, c);
      prev = sp.e;
    }
    drawSeg(prev, (int)s.size(), TH.ink);
    if (foldW > 0 && doc->folded.count(l)) {  // sammenbrettet: vis antall linjer
      const TextDoc::Fold* f = doc->foldAt(l);
      if (f) {
        std::string t = " \xE2\x80\xA6 " + std::to_string(f->b - f->a) + " linjer ";
        float x = org.x + (cellOf(s, (int)s.size()) + 1) * charW;
        ImVec2 tsz = ImGui::CalcTextSize(t.c_str());
        dl->AddRectFilled(ImVec2(x, y + 2), ImVec2(x + tsz.x, y + lh - 2), TH.curLine, 4);
        dl->AddRect(ImVec2(x, y + 2), ImVec2(x + tsz.x, y + lh - 2), TH.ln, 4);
        dl->AddText(ImVec2(x, ty), TH.gutterTxt, t.c_str());
      }
    }
    if (l == cur.line) caretScreen = ImVec2(org.x + cellOf(s, cur.col) * charW, y + lh);
    // markør
    if (l == cur.line && focused && !readOnly) {
      bool on = std::fmod(ImGui::GetTime() - io.MouseClickedTime[0], 1.1) < 0.65 || ImGui::IsAnyMouseDown();
      if (on || true) {
        float cx = org.x + cellOf(s, cur.col) * charW;
        if (on) dl->AddRectFilled(ImVec2(cx, y + 2), ImVec2(cx + std::max(1.5f, fontSize / 9), y + lh - 2), TH.ink);
      }
    }
  }
  dl->PopClipRect();
  // marg
  dl->PushClipRect(wp, ImVec2(wp.x + gutW, wp.y + ws.y), true);
  dl->AddRectFilled(wp, ImVec2(wp.x + gutW, wp.y + ws.y), TH.gutter);
  dl->AddLine(ImVec2(wp.x + gutW - 1, wp.y), ImVec2(wp.x + gutW - 1, wp.y + ws.y), TH.ln);
  for (int l = l0; l <= l1; l++) {
    if (hidden(l)) continue;
    LineDeco d;
    if (deco) deco(l, d);
    float y = org.y + rowOf(l) * lh;
    std::string n = std::to_string(l + 1);
    float tw = n.size() * charW;
    ImU32 nc = l == cur.line ? TH.ink : TH.gutterTxt;
    dl->AddText(ImVec2(wp.x + gutW - foldW - tw - charW * 0.6f, y + (lh - fontSize) * 0.5f), nc, n.c_str());
    if (foldW > 0 && doc->foldAt(l)) {  // brettemerke: trekant
      float cx = wp.x + gutW - foldW * 0.5f, cy = y + lh * 0.5f, k = fontSize * 0.26f;
      bool fo = doc->folded.count(l) > 0;
      ImU32 fc = fo ? TH.acc : TH.gutterTxt;
      if (fo) dl->AddTriangleFilled(ImVec2(cx - k * 0.6f, cy - k), ImVec2(cx - k * 0.6f, cy + k), ImVec2(cx + k * 0.8f, cy), fc);
      else dl->AddTriangleFilled(ImVec2(cx - k, cy - k * 0.6f), ImVec2(cx + k, cy - k * 0.6f), ImVec2(cx, cy + k * 0.8f), fc);
    }
    if (d.bm) {  // bokmerke: vimpel til venstre
      float x0 = wp.x + 2, w = fontSize * 0.42f;
      dl->AddRectFilled(ImVec2(x0, y + 2), ImVec2(x0 + w, y + lh - 2), TH.acc);
      dl->AddTriangleFilled(ImVec2(x0, y + lh - 1.5f), ImVec2(x0 + w, y + lh - 1.5f), ImVec2(x0 + w / 2, y + lh - 2 - w * 0.6f), TH.gutter);
    }
    float mx = wp.x + fontSize * 0.75f + (d.bm ? fontSize * 0.25f : 0), my = y + lh * 0.5f, r = fontSize * 0.36f;
    if (d.bp) dl->AddCircleFilled(ImVec2(mx, my), r, TH.bp);
    else if (d.mark) {
      ImU32 c = d.mark == 2 ? TH.err : TH.warn;
      dl->AddCircleFilled(ImVec2(mx, my), r, c);
      std::string ts = d.markN > 1 ? std::to_string(std::min(9, d.markN)) : (d.mark == 2 ? "×" : "!");
      ImVec2 tsz = ImGui::CalcTextSize(ts.c_str());
      float k = 0.8f;
      dl->AddText(nullptr, fontSize * k, ImVec2(mx - tsz.x * k / 2, my - tsz.y * k / 2), IM_COL32_WHITE, ts.c_str());
    }
  }
  dl->PopClipRect();
  ImGui::EndChild();
  ImGui::PopStyleColor();
  if (font) ImGui::PopFont();
  fontSize = baseFs;
}

/* ---------- Minikart ---------- */
void EditorView::drawMap(const char* label, ImVec2 size) {
  ImGui::PushID(label);
  ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + size.x, a.y + size.y);
  ImGui::InvisibleButton("map", size);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(a, b, TH.gutter);
  dl->AddLine(a, ImVec2(a.x, b.y), TH.ln);
  const int rowsN = std::max(1, totRows), H = std::max(1, (int)size.y);
  const float px = std::min(3.f, (float)H / rowsN);  // høyde per rad
  const int n = std::max(1, (int)(std::min((float)H, rowsN * px) / 2));  // en strek per to bildepunkter
  std::string key = std::to_string(doc->ver) + ":" + std::to_string(doc->foldVer) + ":" + std::to_string(padsVer) + ":" + std::to_string(n) + ":" + std::to_string(rowsN) + ":" + std::to_string(TH.bg) + ":" + std::to_string((size_t)doc);
  if (key != mapKey) {
    mapKey = key;
    mapRows.assign((size_t)n, MapRow());
    std::vector<int> best((size_t)n, -1);
    std::vector<Span> sp;
    for (int l = 0; l < (int)doc->lines.size(); l++) {
      if (hidden(l)) continue;
      const std::string& s = doc->lines[(size_t)l];
      size_t f = s.find_first_not_of(" \t");
      if (f == std::string::npos) continue;
      const int k = std::min(n - 1, (int)((double)rowOf(l) * n / rowsN));
      // viktigst i bunken: verktøyskifte, kommentar, stopp, så vanlig kode
      const bool cm = s[f] == '(';
      bool tool = false;
      if (!cm) for (size_t i = f; i + 1 < s.size() && s[i] != '('; i++) if ((s[i] == 'T' || s[i] == 't') && s[i + 1] >= '0' && s[i + 1] <= '9' && (i == 0 || s[i - 1] < 'A')) { tool = true; break; }
      const int w = tool ? 3 : cm ? 2 : 1;
      if (w <= best[(size_t)k]) continue;
      best[(size_t)k] = w;
      MapRow& m = mapRows[(size_t)k];
      m.a = std::min(0.7f, (float)f / 60); m.b = std::min(1.f, (float)s.size() / 60);
      m.c = tool ? TH.acc : cm ? TH.cm : (TH.ink & 0x00ffffff) | 0x70000000;
    }
  }
  const float W = size.x - 10, yk = std::min((float)H, rowsN * px);
  for (int k = 0; k < (int)mapRows.size(); k++) if (mapRows[(size_t)k].c) { const MapRow& m = mapRows[(size_t)k]; float y = a.y + yk * k / n; dl->AddRectFilled(ImVec2(a.x + 4 + m.a * W, y), ImVec2(a.x + 4 + std::max(m.a + 0.03f, m.b) * W, y + 1.3f), m.c); }
  auto yOf = [&](float row) { return a.y + yk * std::max(0.f, std::min(1.f, row / rowsN)); };
  for (auto& [l, c] : mapMarks) { float y = yOf((float)rowOf(l)); dl->AddRectFilled(ImVec2(b.x - 7, y - 1), ImVec2(b.x - 1, y + 2), c); }
  float v0 = yOf(viewTop), v1 = std::max(v0 + 6, yOf(viewTop + visibleRows));
  bool hov = ImGui::IsItemHovered();
  dl->AddRectFilled(ImVec2(a.x + 1, v0), ImVec2(b.x, v1), (TH.ch & 0x00ffffff) | (hov || mapDrag ? 0x40000000 : 0x28000000));
  dl->AddRect(ImVec2(a.x + 1, v0), ImVec2(b.x, v1), (TH.ch & 0x00ffffff) | 0x70000000);
  if (ImGui::IsItemActivated()) mapDrag = true;
  if (mapDrag) {
    if (ImGui::IsMouseDown(0)) { float r = (ImGui::GetIO().MousePos.y - a.y) / yk * rowsN - visibleRows * 0.5f; scrollLock = std::max(0.f, std::min(r, (float)rowsN)); }
    else mapDrag = false;
  }
  if (hov && ImGui::GetIO().MouseWheel != 0) scrollY -= ImGui::GetIO().MouseWheel * lineH() * 5;
  ImGui::PopID();
}
