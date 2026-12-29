#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>

#include "app.h"
#include "files.h"
#include "imgui_internal.h"
#include "imgui_stdlib.h"
#include "icons.h"
#include "lang.h"
#include "theme.h"

using namespace nc;

namespace {
// knapp i verktøylinjen
bool tbtn(const char* label, bool on = false, const char* tip = nullptr) {
  ImGui::PushStyleColor(ImGuiCol_Button, on ? TH.chon : TH.ch);
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, on ? TH.chon : TH.chh);
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, TH.chh);
  ImGui::PushStyleColor(ImGuiCol_Text, on ? TH.chont : TH.chi);
  ImGui::PushStyleColor(ImGuiCol_Border, 0);
  bool r = ImGui::Button(label);
  ImGui::PopStyleColor(5);
  if (tip && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tip);
  return r;
}
// pil-ikon for angre/gjenta
bool iconBtn(const char* id, bool redo, bool enabled, const char* tip) {
  ImVec2 sz(ImGui::GetFrameHeight() * 1.25f, ImGui::GetFrameHeight());
  ImGui::PushStyleColor(ImGuiCol_Button, TH.ch);
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, TH.chh);
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, TH.chh);
  ImGui::PushStyleColor(ImGuiCol_Border, 0);
  ImGui::BeginDisabled(!enabled);
  bool r = ImGui::Button(id, sz);
  ImGui::EndDisabled();
  ImGui::PopStyleColor(4);
  ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(), c((a.x + b.x) / 2, (a.y + b.y) / 2);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  float s = sz.y * 0.26f, dir = redo ? 1.f : -1.f;
  ImU32 col = enabled ? TH.chi : (TH.chi & 0x00ffffff) | 0x60000000;
  dl->PathArcTo(ImVec2(c.x, c.y + s * 0.2f), s, redo ? -PI * 0.95f : -PI * 0.05f, redo ? -PI * 0.05f + PI * 0.55f : -PI * 0.95f - PI * 0.55f, 16);
  dl->PathStroke(col, 0, 2.0f);
  ImVec2 tip0(c.x + dir * s * 0.98f, c.y + s * 0.15f);
  if (!redo) tip0 = ImVec2(c.x - s * 0.98f, c.y + s * 0.15f);
  ImVec2 p = redo ? ImVec2(c.x + s, c.y + s * 0.2f) : ImVec2(c.x - s, c.y + s * 0.2f);
  dl->AddTriangleFilled(ImVec2(p.x - s * 0.45f, p.y - s * 0.05f), ImVec2(p.x + s * 0.45f, p.y - s * 0.05f), ImVec2(p.x, p.y + s * 0.5f), col);
  (void)tip0;
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", tip);
  return r;
}
bool chip(const char* label, bool on) {
  ImGui::PushStyleColor(ImGuiCol_Button, on ? TH.ch : TH.bg);
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, on ? TH.chh : TH.pn);
  ImGui::PushStyleColor(ImGuiCol_Text, on ? TH.chi : TH.ink);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 12);
  bool r = ImGui::Button(label);
  ImGui::PopStyleVar();
  ImGui::PopStyleColor(3);
  return r;
}
// Plasser neste element på samme linje hvis det får plass, ellers ny linje
void fitNext(float w) {
  ImGui::SameLine();
  float right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
  if (ImGui::GetCursorScreenPos().x + w > right) ImGui::NewLine();
}
float bw(const char* t) { return ImGui::CalcTextSize(t, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2; }
float cw(const char* t) { return ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize(t, nullptr, true).x; }
const char* CTLS[4][2] = {{"maz", "Mazak Integrex"}, {"ntx", "DMG Mori NTX"}, {"fl", "Fanuc dreiebenk C/Y"}, {"qt", "Mazak QuickTurn C/Y"}};
}  // namespace

std::string ctlName(const std::string& c) { for (auto& x : CTLS) if (c == x[0]) return x[1]; return c; }

void App::toolbar() {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  ImVec2 p = ImGui::GetCursorScreenPos();
  float h = ImGui::GetFrameHeight() + 12 * scale;
  dl->AddRectFilled(ImVec2(0, p.y - ImGui::GetStyle().WindowPadding.y), ImVec2(ImGui::GetIO().DisplaySize.x, p.y + h - 6 * scale), TH.ch);
  ImGui::PushFont(fUiB, 0);
  ImGui::PushStyleColor(ImGuiCol_Text, TH.chi);
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted("ChipHappens");
  ImGui::PopStyleColor();
  ImGui::PopFont();
  ImGui::SameLine(0, 18 * scale);
  if (tbtn("Ny", false, "Nytt program (Ctrl+N)")) newDoc();
  ImGui::SameLine();
  if (tbtn("Åpne", false, "Åpne filer (Ctrl+O)")) openDialog();
  ImGui::SameLine(0, 0);
  if (tbtn("▾##rec", false, "Nylig åpnet")) ImGui::OpenPopup("recent");
  if (ImGui::BeginPopup("recent")) {
    if (O.recent.empty()) ImGui::TextDisabled("Ingen filer ennå");
    for (auto& r : O.recent) if (ImGui::MenuItem(files::baseName(r).c_str(), r.c_str())) { openFiles({r}); break; }
    ImGui::EndPopup();
  }
  ImGui::SameLine();
  if (tbtn("Lagre", false, "Lagre (Ctrl+S)")) save(cur());
  ImGui::SameLine();
  if (tbtn("Lagre som", false, "Lagre som (Ctrl+Shift+S)")) save(cur(), true);
  ImGui::SameLine();
  if (iconBtn("##undo", false, cur()->text.canUndo(), "Angre (Ctrl+Z)")) { ed().undo(); changed(cur()); }
  ImGui::SameLine(0, 2);
  if (iconBtn("##redo", true, cur()->text.canRedo(), "Gjenta (Ctrl+Y)")) { ed().redo(); changed(cur()); }
  ImGui::SameLine();
  if (tbtn("Søk", findOn, "Søk og erstatt (Ctrl+F)")) { if (findOn) findClose(); else findOpen(); }
  ImGui::SameLine();
  if (tbtn("Gå til", false, "Linje, N, T, O eller tekst (Ctrl+G)")) openDlg("goto");
  ImGui::SameLine();
  if (tbtn("Verktøy ▾")) ImGui::OpenPopup("tools");
  if (ImGui::BeginPopup("tools")) {
    if (ImGui::MenuItem("Syklusveiviser …", "F9")) cycleDlg();
    if (ImGui::MenuItem("Tidsrapport og kalibrering …")) openDlg("time");
    ImGui::Separator();
    if (ImGui::MenuItem("Omnummerer N …")) openDlg("renum", {{"mode", 0}, {"a", "10"}, {"s", "10"}});
    if (ImGui::MenuItem("Fjern N-numre")) {
      bool j = false;
      for (auto& t : cur()->text.lines) { auto b = parse(t); if (b->st.go.has) j = true; for (int g : b->G) if (g >= 700 && g <= 730) j = true; }
      if (j) msg("Programmet bruker N-numre i GOTO eller G70–G73. Bruk Omnummerer i stedet.", 8);
      else applyLines(ops::unnumber(cur()->text.lines), "");
    }
    if (ImGui::MenuItem("Endre verdier …")) openDlg("values", {{"L", 2}, {"op", 0}, {"v", "0"}, {"rng", ed().hasSel() ? 1 : 0}});
    ImGui::Separator();
    if (ImGui::MenuItem("Sett inn mellomrom")) partOp(ops::spaces);
    if (ImGui::MenuItem("Fjern mellomrom")) partOp(ops::nospaces);
    if (ImGui::MenuItem("Store bokstaver")) partOp(ops::upperAll);
    if (ImGui::MenuItem("Fjern kommentarer")) partOp(ops::nocomments);
    if (ImGui::MenuItem("Fjern tomme linjer")) partOp(ops::noblank);
    ImGui::Separator();
    if (ImGui::MenuItem("Blokkhopp / av/på", "Ctrl+/")) toggleSkip();
    if (ImGui::MenuItem("Kommenter av/på")) toggleComment();
    ImGui::Separator();
    if (ImGui::MenuItem("Startprogram for simulering …")) openDlg("prog");
    if (ImGui::MenuItem("Kontroller ventekoder mellom kanaler")) waitCheck();
    if (ImGui::MenuItem("Lagre bilde av plottet …")) openDlg("png");
    if (ImGui::MenuItem("Åpne eksemplene")) { Document* f = nullptr; for (auto& s : data["samples"]) { Document* d = addDoc(s["name"], s["text"], "", "utf8", "", "", true); if (!f) f = d; } pick(act, f); }
    if (ImGui::MenuItem("Hurtigtaster")) openDlg("keys");
    if (ImGui::MenuItem("Om ChipHappens")) openDlg("about");
    ImGui::EndPopup();
  }
  ImGui::SameLine();
  if (tbtn("Sidepanel", O.side)) { O.side = !O.side; saveSettings(); }
  ImGui::SameLine();
  if (tbtn("Delt vindu", O.split, "Ctrl+\\")) setSplit(!O.split);
  ImGui::SameLine();
  if (tbtn("Sammenlign", cmp.on)) { if (cmp.on) endCmp(); else startCmp(); }
  ImGui::SameLine();
  if (tbtn("Plott", O.plot)) { O.plot = !O.plot; saveSettings(); }
  ImGui::SameLine();
  if (tbtn("Innstillinger")) openDlg("settings");
  ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h - ImGui::GetStyle().WindowPadding.y + 2 * scale));
}

void App::statusBar() {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  ImVec2 p = ImGui::GetCursorScreenPos();
  float W = ImGui::GetIO().DisplaySize.x;
  dl->AddRectFilled(ImVec2(0, p.y - 3), ImVec2(W, p.y + ImGui::GetFrameHeight() + 8), TH.pn);
  dl->AddLine(ImVec2(0, p.y - 3), ImVec2(W, p.y - 3), TH.ln);
  ImGui::AlignTextToFramePadding();
  Document* d = cur();
  std::string pos;
  if (!plotPos.empty()) pos = plotPos;
  else {
    auto& e = ed();
    pos = "Linje " + std::to_string(e.cur.line + 1) + " av " + std::to_string(d->text.lines.size()) + ", kol. " + std::to_string(cellOf(d->text.lines[e.cur.line], e.cur.col) + 1);
    if (e.hasSel()) pos += ", " + std::to_string(e.selText().size()) + " merket";
  }
  ImGui::TextUnformatted(pos.c_str());
  ImGui::SameLine(330 * scale);
  ImGui::SetNextItemWidth(190 * scale);
  if (ImGui::BeginCombo("##ctl", ctlName(d->ctl).c_str())) {
    for (auto& c : CTLS) if (ImGui::Selectable(c[1], d->ctl == c[0])) { setCtl(d, c[0]); d->autoCtl = false; saveSession(); refresh(); }
    ImGui::EndCombo();
  }
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip(d->autoCtl ? "Maskinen er funnet ut fra koden" : "Maskinen er valgt");
  ImGui::SameLine();
  ImGui::SetNextItemWidth(80 * scale);
  if (ImGui::BeginCombo("##eol", d->eol == "crlf" ? "CRLF" : "LF")) {
    if (ImGui::Selectable("CRLF", d->eol == "crlf")) { d->eol = "crlf"; d->text.setDirty(); }
    if (ImGui::Selectable("LF", d->eol == "lf")) { d->eol = "lf"; d->text.setDirty(); }
    ImGui::EndCombo();
  }
  ImGui::SameLine();
  int f = 0, w = 0;
  if (sim) for (auto& x : allProbs()) { if (x.sev == "feil") f++; else if (x.sev == "advarsel") w++; }
  std::string pt = f || w ? std::to_string(f) + " feil, " + std::to_string(w) + (w == 1 ? " advarsel" : " advarsler") : "Ingen feil funnet";
  ImGui::PushStyleColor(ImGuiCol_Text, f ? TH.err : TH.ink);
  if (ImGui::Button(pt.c_str())) { O.tab = "prob"; O.side = true; }
  ImGui::PopStyleColor();
  ImGui::SameLine();
  ImGui::TextDisabled("%s", simStatus.c_str());
  if (!msgText.empty() && ImGui::GetTime() < msgUntil) {
    float tw = ImGui::CalcTextSize(msgText.c_str()).x;
    ImGui::SameLine(std::max(ImGui::GetCursorPosX() + 10, W - tw - 16 * scale));
    ImGui::TextUnformatted(msgText.c_str());
  }
}

void App::editors(float w, float h) {
  // søkelinje
  if (findOn) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, TH.pn);
    ImGui::BeginChild("find", ImVec2(w, 0), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetNextItemWidth(std::min(240 * scale, w * 0.45f));
    if (findFocus) { ImGui::SetKeyboardFocusHere(); findFocus = false; }
    if (ImGui::InputTextWithHint("##fq", "Søk", &findQ, ImGuiInputTextFlags_EnterReturnsTrue)) { findGo(ImGui::GetIO().KeyShift ? -1 : 1); ImGui::SetKeyboardFocusHere(-1); }
    if (ImGui::IsItemFocused() && ImGui::IsKeyPressed(ImGuiKey_Escape)) findClose();
    float rw = std::min(200 * scale, w * 0.4f);
    fitNext(rw); ImGui::SetNextItemWidth(rw);
    ImGui::InputTextWithHint("##fr", "Erstatt med", &findR);
    fitNext(cw("Store/små")); ImGui::Checkbox("Store/små", &findCase);
    fitNext(cw("Regex")); ImGui::Checkbox("Regex", &findRe);
    fitNext(bw("Forrige")); if (ImGui::Button("Forrige")) findGo(-1);
    fitNext(bw("Neste")); if (ImGui::Button("Neste")) findGo(1);
    fitNext(bw("Erstatt")); if (ImGui::Button("Erstatt")) findReplace(false);
    fitNext(bw("Erstatt alle")); if (ImGui::Button("Erstatt alle")) findReplace(true);
    fitNext(bw("×")); if (ImGui::Button("×##fx")) findClose();
    if (!findInfo.empty()) { fitNext(ImGui::CalcTextSize(findInfo.c_str()).x); ImGui::AlignTextToFramePadding(); ImGui::TextDisabled("%s", findInfo.c_str()); }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    h -= ImGui::GetItemRectSize().y + ImGui::GetStyle().ItemSpacing.y;
    for (auto& p : panes) { p.ed.findText = findQ; p.ed.findCase = findCase; p.ed.findRe = findRe; }
  }
  if (cmp.on) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, TH.pn);
    ImGui::BeginChild("cmpbar", ImVec2(w, 0), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollbar);
    std::string info = cmp.b.empty() ? "Programmene er like" : cmp.i >= 0 ? "Forskjell " + std::to_string(cmp.i + 1) + " av " + std::to_string(cmp.b.size()) : std::to_string(cmp.b.size()) + (cmp.b.size() == 1 ? " forskjell" : " forskjeller");
    if (panes[0].d == panes[1].d) info = "Velg to ulike programmer";
    ImGui::AlignTextToFramePadding(); ImGui::PushFont(fUiB, 0); ImGui::TextUnformatted(info.c_str()); ImGui::PopFont();
    fitNext(bw("Forrige")); if (ImGui::Button("Forrige")) goDiff(cmp.i < 0 ? -1 : cmp.i - 1);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("Shift+F7");
    fitNext(bw("Neste")); if (ImGui::Button("Neste")) goDiff(cmp.i + 1);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("F7");
    fitNext(bw("← Kopier til venstre")); if (ImGui::Button("← Kopier til venstre")) copyDiff(0);
    fitNext(bw("Kopier til høyre →")); if (ImGui::Button("Kopier til høyre →")) copyDiff(1);
    fitNext(cw("Ignorer N")); if (ImGui::Checkbox("Ignorer N", &cmp.n)) { cmp.i = -1; doDiff(); }
    fitNext(cw("Ignorer mellomrom")); if (ImGui::Checkbox("Ignorer mellomrom", &cmp.ws)) { cmp.i = -1; doDiff(); }
    fitNext(cw("Ignorer kommentarer")); if (ImGui::Checkbox("Ignorer kommentarer", &cmp.cm)) { cmp.i = -1; doDiff(); }
    fitNext(bw("Avslutt")); if (ImGui::Button("Avslutt")) endCmp();
    ImGui::EndChild();
    ImGui::PopStyleColor();
    h -= ImGui::GetItemRectSize().y + ImGui::GetStyle().ItemSpacing.y;
  }
  int n = O.split ? 2 : 1;
  float pw = (w - (n - 1) * 6 * scale) / n;
  auto probs = sim ? allProbs() : std::vector<Prob>{};
  for (int i = 0; i < n; i++) {
    if (i) ImGui::SameLine(0, 6 * scale);
    Pane& P = panes[i];
    ImGui::BeginGroup();
    ImGui::PushID(i);
    // faner
    ImGui::PushStyleColor(ImGuiCol_ChildBg, TH.pn);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(4 * scale, 3 * scale));
    float tabH = ImGui::GetFrameHeight() + 8 * scale;
    ImGui::BeginChild("tabs", ImVec2(pw, tabH), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    if (ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel != 0) ImGui::SetScrollX(ImGui::GetScrollX() - ImGui::GetIO().MouseWheel * 60);
    Document* closeMe = nullptr;
    for (auto& dp : docs) {
      Document* d = dp.get();
      bool on = P.d == d;
      ImGui::PushID(d->id);
      std::string lbl = (d->text.dirty() ? "● " : "") + d->name;
      ImGui::PushStyleColor(ImGuiCol_Button, on ? TH.bg : TH.pn);
      ImGui::PushStyleColor(ImGuiCol_Border, on ? TH.ln : 0);
      ImGui::PushFont(on ? fUiB : fUi, 0);
      if (ImGui::Button(lbl.c_str())) { if (!on) pick(i, d); else act = i; }
      ImGui::PopFont();
      if (on && P.ed.wantScrollTo) ImGui::SetScrollHereX();
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", d->path.empty() ? d->name.c_str() : d->path.c_str());
      if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) openDlg("rename", {{"doc", d->id}, {"n", d->name}});
      if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(2)) closeMe = d;
      ImGui::SameLine(0, 0);
      if (ImGui::Button("×")) closeMe = d;
      ImGui::PopStyleColor(2);
      ImGui::SameLine(0, 3 * scale);
      ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    if (closeMe) { closeDoc(closeMe); ImGui::PopID(); ImGui::EndGroup(); return; }
    // linjepynt
    std::map<int, std::pair<int, int>> mk;  // linje -> (alvor, antall)
    if (sim) for (auto& q : probs) if (q.doc == P.d->id && q.sev != "info") { auto& x = mk[q.line]; x.first = std::max(x.first, q.sev == "feil" ? 2 : 1); x.second++; }
    int execL = -1;
    if (sim && tpos > 0 && tpos < (int)sim->m->tl.size() && sim->m->td[tpos - 1] == P.d->id) execL = sim->m->tl[tpos - 1];
    bool hasCmp = cmp.on;
    int cd0 = -1, cd1 = -1;
    if (hasCmp && cmp.i >= 0 && cmp.i < (int)cmp.b.size()) { cd0 = cmp.b[cmp.i][i * 2]; cd1 = cmp.b[cmp.i][i * 2 + 1]; }
    Document* D = P.d;
    P.ed.deco = [&, D, execL, hasCmp, cd0, cd1, i](int l, LineDeco& o) {
      auto it = mk.find(l);
      if (it != mk.end()) { o.mark = it->second.first; o.markN = it->second.second; }
      o.bp = D->bps.count(l) > 0;
      o.bm = D->text.marks.count(l) > 0;
      if (l == execL) o.bg = TH.exe;
      if (hasCmp && l < (int)dk[i].size() && dk[i][l]) o.bg = dk[i][l] == 1 ? TH.dch : dk[i][l] == 2 ? TH.ddel : TH.dadd;
      if (l >= cd0 && l < cd1) o.curDiff = true;
    };
    P.ed.font = fMono; P.ed.fontSize = O.fs; P.ed.id = i;
    P.ed.onFocus = [this, i] { if (act != i) { act = i; refresh(); } };
    P.ed.onGutter = [this, D](int l) { if (D->bps.count(l)) D->bps.erase(l); else D->bps.insert(l); };
    P.ed.onChange = [this, D] { changed(D); };
    P.ed.onCursor = [this, i] { if (i == act) cursorMoved(); };
    P.ed.onCtrlClick = [this](Pos p, bool click) { return goDef(p, click); };
    P.ed.onHover = [this, i, D](Pos p, ImVec2 s) { std::string t = describe(D, p); if (!t.empty()) { hoverText = t; hoverPos = s; hoverAt = ImGui::GetTime(); hoverPane = i; } };
    P.ed.onKey = [this](int k, bool c, bool s, bool a) { return handleKey(k, c, s, a); };
    P.ed.onContext = [this, i] { act = i; ImGui::OpenPopup("edctx"); };
    float eh = h - tabH - ImGui::GetStyle().ItemSpacing.y;
    if (O.split && act == i) {
      ImVec2 a = ImGui::GetCursorScreenPos();
      ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(a.x, a.y - 3), ImVec2(a.x + pw, a.y - 1), TH.acc);
    }
    float prevY = P.ed.scrollY;
    (void)prevY;
    const float mapW = O.minimap && !cmp.on && pw > 380 * scale ? 74 * scale : 0;
    P.ed.draw("ed", ImVec2(pw - mapW, eh));
    editorMenu();
    if (mapW > 0) {
      P.ed.mapMarks.clear();
      for (auto& [l, x] : mk) P.ed.mapMarks.push_back({l, x.first == 2 ? TH.err : TH.warn});
      for (int l : D->bps) P.ed.mapMarks.push_back({l, TH.bp});
      for (int l : D->text.marks) P.ed.mapMarks.push_back({l, TH.acc});
      if (execL >= 0) P.ed.mapMarks.push_back({execL, TH.feed});
      ImGui::SameLine(0, 0);
      P.ed.drawMap("mk", ImVec2(mapW, eh));
    }
    // synkron rulling i sammenligning
    if (cmp.on && i == 1) {
      ImGuiWindow* w0 = ImGui::FindWindowByName((std::string("##main/0/ed_") ).c_str());
      (void)w0;
    }
    ImGui::PopID();
    ImGui::EndGroup();
  }
  // tooltip fra editoren
  if (hoverAt > 0 && ImGui::GetTime() - hoverAt < 30) {
    ImVec2 m = ImGui::GetIO().MousePos;
    if (std::fabs(m.x - hoverPos.x) > 6 || std::fabs(m.y - hoverPos.y) > 6) hoverAt = -1;
    else {
      ImGui::SetNextWindowPos(ImVec2(m.x + 12, m.y + 18));
      ImGui::BeginTooltip();
      ImGui::PushTextWrapPos(420 * scale);
      ImGui::TextUnformatted(hoverText.c_str());
      ImGui::PopTextWrapPos();
      ImGui::EndTooltip();
    }
  }
}

/* ---------- Sidepanel ---------- */
void App::sidePanel(float w, float h) {
  ImGui::BeginChild("side", ImVec2(w, h), ImGuiChildFlags_None);
  const char* T[5][2] = {{"nav", "Navigator"}, {"var", "Makro"}, {"ref", "Oppslag"}, {"prob", "Kontroll"}, {"mach", "Maskiner"}};
  static std::string shown;
  if (ImGui::BeginTabBar("st", ImGuiTabBarFlags_FittingPolicyShrink)) {
    for (auto& t : T) {
      ImGuiTabItemFlags f = O.tab == t[0] && shown != O.tab ? ImGuiTabItemFlags_SetSelected : 0;
      if (ImGui::BeginTabItem(t[1], nullptr, f)) {
        if (f) shown = O.tab;
        else if (O.tab != t[0] && shown == O.tab) { O.tab = shown = t[0]; saveSettings(); }
        ImGui::BeginChild("sb", ImVec2(0, 0));
        if (sim || O.tab == "mach") {
          if (O.tab == "nav") navTab(); else if (O.tab == "var") varTab(); else if (O.tab == "ref") refTab(); else if (O.tab == "mach") machinesTab(); else probTab();
        } else ImGui::TextDisabled("Regner …");
        ImGui::EndChild();
        ImGui::EndTabItem();
      }
    }
    ImGui::EndTabBar();
  }
  ImGui::EndChild();
}

static const char* KINDS[11][2] = {{"tool", "Verktøy"}, {"op", "Operasjoner"}, {"prog", "Programmer"}, {"call", "Kall"}, {"wcs", "Nullpunkt"}, {"stop", "Stopp"}, {"wait", "Ventekoder"}, {"tail", "Bakdokke"}, {"n", "N-numre"}, {"jump", "Løkker og hopp"}, {"cm", "Kommentarer"}};

void App::navTab() {
  auto& A = *sim->ana;
  auto& m = *sim->m;
  Document* d = cur();
  ImGui::SetNextItemWidth(-1);
  ImGui::InputTextWithHint("##nq", "Filtrer listen", &nq);
  std::map<std::string, int> cnt;
  for (auto& i : A.items) cnt[i.k]++;
  float avail = ImGui::GetContentRegionAvail().x;
  float x = 0;
  for (auto& k : KINDS) {
    std::string kk = k[0];
    if ((kk == "wait" && !isMT(d->ctl)) || (kk == "op" && !cnt["op"]) || (kk == "tail" && d->ctl != "qt")) continue;
    std::string lbl = std::string(k[1]) + " " + std::to_string(cnt[kk]);
    float bw = ImGui::CalcTextSize(lbl.c_str()).x + ImGui::GetStyle().FramePadding.x * 2;
    if (x > 0 && x + bw > avail) x = 0; else if (x > 0) ImGui::SameLine();
    if (chip(lbl.c_str(), O.kinds.count(kk))) {
      if (O.kinds.count(kk)) O.kinds.erase(kk); else O.kinds.insert(kk);
      if (O.kinds.empty()) O.kinds.insert(kk);
      saveSettings();
    }
    x += bw + ImGui::GetStyle().ItemSpacing.x;
  }
  std::vector<const Item*> it;
  for (auto& i : A.items) if (O.kinds.count(i.k) && (nq.empty() || containsI(i.title + " " + i.sub, nq))) it.push_back(&i);
  // verktøytider
  std::map<int, std::pair<double, double>> tt;  // linje -> (tid, zmin)
  for (auto& t : m.tools) if (t.doc == d->id) { auto& q = tt[t.line]; q.first += t.cut + t.rap + t.other; q.second = std::min(q.second == 0 ? 1e300 : q.second, t.zmin); }
  int curL = ed().cur.line, on = -1;
  for (int k = 0; k < (int)it.size(); k++) if (it[k]->line <= curL) on = k;
  ImGui::Spacing();
  ImGuiListClipper clip;
  clip.Begin((int)it.size());
  while (clip.Step()) for (int k = clip.DisplayStart; k < clip.DisplayEnd; k++) {
    const Item& i = *it[k];
    ImGui::PushID(k);
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    std::string val;
    auto h = i.title.find('#');
    if (h != std::string::npos && i.k != "tool") {
      size_t e = h + 1;
      while (e < i.title.size() && isDig(i.title[e])) e++;
      if (e > h + 1) { double v; if (m.valueAtFound(i.title.substr(h, e - h), 1 << 30, v)) val = " = " + fmt(v); else val = " (uten verdi)"; }
    }
    if (i.k == "tool" && h != std::string::npos) for (auto& t : m.tools) if (t.doc == d->id && t.line == i.line) { val = " = " + fmt(t.T); break; }
    std::string small = "linje " + std::to_string(i.line + 1);
    auto ti = tt.find(i.line);
    if (i.k == "tool" && ti != tt.end()) small = dur(ti->second.first) + ", " + small;
    float wrapW = ImGui::GetContentRegionAvail().x;
    ImGui::BeginGroup();
    ImGui::PushFont(fUiB, 0);
    ImGui::TextUnformatted((i.title + val).c_str());
    ImGui::PopFont();
    ImGui::SameLine(wrapW - ImGui::CalcTextSize(small.c_str()).x - 4);
    ImGui::TextDisabled("%s", small.c_str());
    std::string sub = i.sub.empty() && i.k == "tool" ? "Uten kommentar" : i.sub;
    if (!sub.empty()) { ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrapW - 8); ImGui::TextDisabled("%s", sub.c_str()); ImGui::PopTextWrapPos(); }
    if (i.k == "tool" && (!isNil(i.S) || !isNil(i.F))) {
      std::string sf = (!isNil(i.S) ? "S" + fmt(i.S) + " " : "") + (!isNil(i.F) ? "F" + fmt(i.F) : "");
      if (ti != tt.end() && ti->second.second < 1e299) sf += ", min Z " + fmt(ti->second.second, 3);
      ImGui::TextDisabled("%s", sf.c_str());
    }
    ImGui::EndGroup();
    ImVec2 p1(p0.x + wrapW, ImGui::GetItemRectMax().y + 3);
    bool hov = ImGui::IsMouseHoveringRect(p0, p1);
    if (k == on) ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p0.x - 4, p0.y - 2), ImVec2(p0.x - 1, p1.y), TH.acc);
    if (hov) ImGui::GetWindowDrawList()->AddRect(ImVec2(p0.x - 2, p0.y - 2), p1, TH.ln, 4);
    if (hov && ImGui::IsMouseClicked(0)) {
      gotoLine(i.line, d);
      if (i.k == "wait" && O.split && !cmp.on) syncWait(i.title, i.line);
    }
    ImGui::Dummy(ImVec2(1, 3));
    ImGui::PopID();
  }
  if (it.empty()) ImGui::TextDisabled("Ingen treff i dette programmet.");
  auto bb = m.bounds();
  if (bb) {
    ImGui::SeparatorText("Utstrekning (mating)");
    for (int k = 0; k < 3; k++) {
      if (k == 1 && std::fabs(bb->lo[1]) < 1e-9 && std::fabs(bb->hi[1]) < 1e-9) continue;
      double s = k == 0 ? 2 : 1;
      ImGui::Text("%s: %s til %s", k == 0 ? "X ø" : k == 1 ? "Y" : "Z", fmt(bb->lo[k] * s, 3).c_str(), fmt(bb->hi[k] * s, 3).c_str());
    }
  }
}

void App::varTab() {
  auto& A = *sim->ana;
  auto& m = *sim->m;
  ImGui::SetNextItemWidth(-1);
  ImGui::InputTextWithHint("##vq", "Søk nummer eller beskrivelse", &vq);
  for (auto [k, t] : {std::pair<const char*, const char*>{"alle", "Alle"}, {"fel", "Felles"}, {"lok", "Lokale"}, {"sys", "System"}}) {
    if (chip(t, vf == k)) vf = k;
    ImGui::SameLine();
  }
  ImGui::NewLine();
  bool end = tpos >= (int)m.tl.size();
  ImGui::PushTextWrapPos(0);
  ImGui::TextDisabled("%s", end ? "Verdier når programmet er ferdig. Bruk avspillingen for å se verdiene underveis." : ("Verdier etter linje " + std::to_string(tpos ? m.tl[tpos - 1] + 1 : 0) + ".").c_str());
  ImGui::PopTextWrapPos();
  // liste
  std::map<std::string, VarInfo> L(A.vars.begin(), A.vars.end());
  for (auto& [k, h] : m.hist) if (!L.count(k)) {
    VarInfo v; v.key = k; v.n = h.n;
    if (!h.n.str && h.n.n <= 33) v.prog = k.substr(0, k.rfind('#'));
    L[k] = v;
  }
  for (auto& [k, s] : O.start) {
    bool num = !k.empty() && std::all_of(k.begin(), k.end(), isDig);
    if (num && toLL(k) > 33 && !L.count("#" + k)) { VarInfo v; v.key = "#" + k; v.n = VK{false, toLL(k), ""}; L["#" + k] = v; }
  }
  std::vector<VarInfo*> vs;
  std::string q = lower(vq);
  if (!q.empty() && q[0] == '#') q = q.substr(1);
  bool qnum = !q.empty() && std::all_of(q.begin(), q.end(), isDig);
  for (auto& [k, v] : L) {
    if (!v.n.str && v.n.n == 0) continue;
    long long n = v.n.str ? -1 : v.n.n;
    bool ok = vf == "alle" || (vf == "lok" && !v.prog.empty()) || (vf == "fel" && n >= 100 && n < 1000) || (vf == "sys" && n >= 1000);
    if (!ok) continue;
    if (!q.empty()) {
      std::string ns = v.n.str ? lower(v.n.name) : std::to_string(n);
      if (qnum) { if (!startsWith(ns, q)) continue; }
      else if (!containsI(ns + " " + v.note + " " + varInfo(v.n), q)) continue;
    }
    vs.push_back(&v);
  }
  std::sort(vs.begin(), vs.end(), [](VarInfo* a, VarInfo* b) {
    if (a->prog.empty() != b->prog.empty()) return a->prog.empty();
    if (a->prog != b->prog) return a->prog < b->prog;
    if (a->n.str != b->n.str) return !a->n.str;
    return a->n.str ? a->n.name < b->n.name : a->n.n < b->n.n;
  });
  std::string pr = "\x01";
  int shown = 0;
  float W = ImGui::GetContentRegionAvail().x;
  ImGui::TextDisabled("Variabel"); ImGui::SameLine(W * 0.30f); ImGui::TextDisabled("Verdi"); ImGui::SameLine(W * 0.58f); ImGui::TextDisabled("Startverdi");
  ImGui::Separator();
  for (VarInfo* v : vs) {
    if (++shown > 400) { ImGui::TextDisabled("Viser 400 av %d. Søk for å finne resten.", (int)vs.size()); break; }
    if (v->prog != pr) {
      pr = v->prog;
      if (!pr.empty()) { ImGui::Spacing(); ImGui::PushFont(fUiB, 0); ImGui::TextUnformatted(("Lokale i " + pr).c_str()); ImGui::PopFont(); }
    }
    ImGui::PushID(v->key.c_str());
    ImGui::AlignTextToFramePadding();
    ImGui::PushFont(fMono, 0);
    ImGui::TextUnformatted(v->n.str ? v->n.name.c_str() : ("#" + std::to_string(v->n.n)).c_str());
    ImGui::PopFont();
    ImGui::SameLine(W * 0.30f);
    double val;
    bool f = m.valueAtFound(v->key, tpos, val);
    if (!f) ImGui::TextDisabled("ikke satt"); else if (isNil(val)) ImGui::TextDisabled("tom"); else ImGui::TextUnformatted(fmt(val).c_str());
    if (!v->n.str && v->prog.empty() && !(v->n.n >= 4001 && v->n.n < 5100)) {
      ImGui::SameLine(W * 0.58f);
      std::string k = std::to_string(v->n.n);
      std::string sv = O.start.count(k) ? O.start[k] : "";
      bool has = O.start.count(k) > 0;
      ImGui::SetNextItemWidth(has ? W * 0.42f - ImGui::GetFrameHeight() - 4 : W * 0.42f);
      ImGui::InputTextWithHint("##sv", "tom", &sv, ImGuiInputTextFlags_CharsScientific);
      if (ImGui::IsItemDeactivatedAfterEdit()) {
        if (trim(sv).empty()) O.start.erase(k);
        else if (isNil(parseNum(sv))) msg("Startverdien må være et tall");
        else O.start[k] = trim(sv);
        saveSettings(); refresh();
      }
      if (has) {
        ImGui::SameLine(0, 4);
        if (ImGui::Button("×", ImVec2(ImGui::GetFrameHeight(), 0))) { O.start.erase(k); saveSettings(); refresh(); msg("Startverdien for #" + k + " er fjernet"); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Fjern startverdien");
      }
    }
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("%s", (v->note.empty() ? varInfo(v->n) : v->note).c_str());
    std::vector<int> wr, rd;
    for (auto& u : v->uses) (u.w ? wr : rd).push_back(u.line);
    auto links = [&](const char* lbl, std::vector<int>& a) {
      ImGui::TextDisabled("%s", lbl);
      for (size_t j = 0; j < a.size() && j < 8; j++) {
        ImGui::SameLine(0, 4);
        ImGui::PushID((int)j + (lbl[0] == 'S' ? 0 : 100));
        ImGui::PushStyleColor(ImGuiCol_Text, TH.feed);
        ImGui::PushStyleColor(ImGuiCol_Button, 0);
        if (ImGui::SmallButton(std::to_string(a[j] + 1).c_str())) gotoLine(a[j]);
        ImGui::PopStyleColor(2);
        ImGui::PopID();
      }
      if (a.size() > 8) { ImGui::SameLine(); ImGui::TextDisabled("+%d", (int)a.size() - 8); }
    };
    if (!wr.empty()) links("Settes:", wr); else ImGui::TextDisabled("Settes ikke i programmet");
    if (!rd.empty()) links("Leses:", rd);
    auto h = m.hist.find(v->key);
    if (h != m.hist.end() && h->second.w > 1 && h->second.min < h->second.max) ImGui::TextDisabled("Område %s til %s, endret %d ganger", fmt(h->second.min).c_str(), fmt(h->second.max).c_str(), h->second.w);
    ImGui::PopTextWrapPos();
    ImGui::Separator();
    ImGui::PopID();
  }
  if (vs.empty()) ImGui::TextDisabled("Ingen variabler passer.");
  ImGui::SeparatorText("Legg til startverdi");
  ImGui::PushTextWrapPos(0);
  ImGui::TextDisabled("For variabler som maskinen eller et annet program har satt fra før.");
  ImGui::PopTextWrapPos();
  static std::string vn;
  ImGui::SetNextItemWidth(-90 * scale);
  bool go = ImGui::InputTextWithHint("##vn", "Variabelnummer, f.eks. 500", &vn, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CharsDecimal);
  ImGui::SameLine();
  if (ImGui::Button("Legg til") || go) {
    std::string s = vn;
    s.erase(std::remove(s.begin(), s.end(), '#'), s.end());
    double n = parseNum(s);
    if (isNil(n) || n < 100) msg("Skriv et variabelnummer fra 100 og oppover");
    else { std::string k = std::to_string((long long)n); if (!O.start.count(k)) O.start[k] = "0"; saveSettings(); vq.clear(); vn.clear(); refresh(); }
  }
  if (!m.out.empty()) {
    ImGui::SeparatorText("Utskrift fra DPRNT");
    for (size_t i = 0; i < m.out.size() && i < 200; i++) { ImGui::PushID((int)i); if (ImGui::Selectable(m.out[i].t.c_str())) gotoLine(m.out[i].line); ImGui::PopID(); }
  }
}

void App::refTab() {
  ImGui::SetNextItemWidth(-1);
  ImGui::InputTextWithHint("##rq", "Søk G-kode, funksjon, variabel", &rq);
  ImGui::TextDisabled("Klikk for å sette inn i koden ved markøren.");
  std::set<std::string> cyG;
  for (auto& c : data["cycles"]) cyG.insert(c["g"].get<std::string>());
  std::vector<const json*> groups;
  for (auto& g : data["ref"]) if (lang::fits(g["t"], cur()->ctl)) groups.push_back(&g);
  auto special = [](const std::string& t) { return t.find("NTX") != std::string::npos || t.find("Integrex") != std::string::npos || t.find("QuickTurn") != std::string::npos || t.find("Fanuc dreiebenk") != std::string::npos; };
  std::stable_sort(groups.begin(), groups.end(), [&](const json* a, const json* b) { return special((*a)["t"]) > special((*b)["t"]); });
  // Alt er lukket til brukeren åpner det. Søk viser alle treff uten å endre hva som er åpnet.
  auto header = [&](const std::string& key, const std::string& label) {
    ImGui::SetNextItemOpen(!rq.empty() || refOpen.count(key), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_Header, TH.pn); ImGui::PushStyleColor(ImGuiCol_HeaderHovered, TH.ln);
    bool o = ImGui::CollapsingHeader((label + "###" + key).c_str());
    ImGui::PopStyleColor(2);
    if (rq.empty()) { if (o) refOpen.insert(key); else refOpen.erase(key); }
    return o;
  };
  // Kategoriene «Integrex: …» samles under én overskrift.
  const std::string IG = "Integrex", IP = IG + ": ";
  bool any = false, igSeen = false, igOpen = false;
  for (auto gp : groups) {
    const json& g = *gp;
    std::string t = g["t"];
    bool sub = startsWith(t, IP);
    if (sub && igSeen && !igOpen) continue;
    std::vector<const json*> es;
    for (auto& e : g["e"]) {
      std::string c = e[0], c2 = c;
      if (c2.size() > 2 && (c2[0] == 'G' || c2[0] == 'M') && c2[1] == '0') c2 = c2.substr(0, 1) + c2.substr(2);
      if (rq.empty() || containsI(c + " " + c2 + " " + e[1].get<std::string>() + " " + e[2].get<std::string>(), rq)) es.push_back(&e);
    }
    if (es.empty()) continue;
    any = true;
    std::string label = t;
    if (sub) {
      if (!igSeen) { igSeen = true; igOpen = header(IG, IG); }
      if (!igOpen) continue;
      label = t.substr(IP.size());
      label[0] = (char)std::toupper((unsigned char)label[0]);
      ImGui::Indent(14 * scale);
    }
    if (header(t, label)) {
      for (auto ep : es) {
        const json& e = *ep;
        ImGui::PushID(ep);
        std::string code = e[0];
        float wrapW = ImGui::GetContentRegionAvail().x;
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImGui::BeginGroup();
        ImGui::PushFont(fUiB, 0); ImGui::TextUnformatted(code.c_str()); ImGui::PopFont();
        ImGui::SameLine(); ImGui::TextUnformatted(e[1].get<std::string>().c_str());
        if (!e[2].get<std::string>().empty()) { ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrapW - 6); ImGui::TextDisabled("%s", e[2].get<std::string>().c_str()); ImGui::PopTextWrapPos(); }
        ImGui::EndGroup();
        ImVec2 p1(p0.x + wrapW, ImGui::GetItemRectMax().y);
        bool cy = cyG.count(code) > 0;
        bool hov = ImGui::IsMouseHoveringRect(p0, p1);
        if (cy) {
          ImGui::SetCursorScreenPos(ImVec2(p1.x - 70 * scale, p0.y));
          if (ImGui::SmallButton("Fyll ut")) { cycleDlg(code); ImGui::PopID(); return; }
          hov = hov && !ImGui::IsItemHovered();
          ImGui::SetCursorScreenPos(ImVec2(p0.x, p1.y + 4));
        }
        if (hov) ImGui::GetWindowDrawList()->AddRect(ImVec2(p0.x - 2, p0.y - 2), ImVec2(p1.x, p1.y + 2), TH.ln, 4);
        if (hov && ImGui::IsMouseClicked(0)) { ed().insert(e[3].get<std::string>()); changed(cur()); ed().focused = true; }
        ImGui::Dummy(ImVec2(1, 2));
        ImGui::PopID();
      }
    }
    if (sub) ImGui::Unindent(14 * scale);
  }
  if (!any) ImGui::TextDisabled("Ingen treff.");
}

void App::probTab() {
  auto p = allProbs();
  if (p.empty()) { ImGui::PushTextWrapPos(0); ImGui::TextDisabled("Ingen feil funnet. Kontrollen dekker syntaks, hopp, løkker, buer og makrokall, men erstatter ikke innkjøring på maskinen."); ImGui::PopTextWrapPos(); return; }
  ImGuiListClipper clip;
  clip.Begin((int)std::min<size_t>(p.size(), 2000));
  while (clip.Step()) for (int i = clip.DisplayStart; i < clip.DisplayEnd; i++) {
    auto& x = p[i];
    ImGui::PushID(i);
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    float wrapW = ImGui::GetContentRegionAvail().x;
    ImGui::BeginGroup();
    std::string dn;
    if (x.doc != cur()->id) for (auto& d : docs) if (d->id == x.doc) dn = d->name + " ";
    ImGui::PushStyleColor(ImGuiCol_Text, x.sev == "feil" ? TH.err : x.sev == "advarsel" ? TH.warn : TH.mut);
    ImGui::PushFont(fUiB, 0);
    ImGui::TextUnformatted((std::string(x.sev == "feil" ? "Feil" : x.sev == "advarsel" ? "Advarsel" : "Merk") + (x.run ? " i simulering" : "")).c_str());
    ImGui::PopFont();
    ImGui::PopStyleColor();
    ImGui::SameLine(); ImGui::TextDisabled("%sl. %d", dn.c_str(), x.line + 1);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrapW - 6);
    ImGui::TextUnformatted(x.msg.c_str());
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();
    ImVec2 p1(p0.x + wrapW, ImGui::GetItemRectMax().y + 2);
    if (ImGui::IsMouseHoveringRect(p0, p1)) {
      ImGui::GetWindowDrawList()->AddRect(ImVec2(p0.x - 2, p0.y - 2), p1, TH.ln, 4);
      if (ImGui::IsMouseClicked(0)) { Document* d = nullptr; for (auto& q : docs) if (q->id == x.doc) d = q.get(); gotoLine(x.line, d, std::max(0, x.s)); }
    }
    ImGui::Dummy(ImVec2(1, 3));
    ImGui::PopID();
  }
}

/* ---------- Plott ---------- */
void App::plotPanel(float w, float h) {
  ImGui::BeginChild("plotp", ImVec2(w, h), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  Document* d = cur();
  auto ib = [&](const char* icon, const char* tip, bool on = false, bool en = true) {
    ImGui::PushFont(fIcon, 16);
    ImGui::PushStyleColor(ImGuiCol_Button, on ? TH.chon : TH.bg);
    ImGui::PushStyleColor(ImGuiCol_Text, en ? TH.ch : TH.mut);
    ImGui::BeginDisabled(!en);
    bool r = ImGui::Button(icon, ImVec2(ImGui::GetFrameHeight() * 1.15f, ImGui::GetFrameHeight()));
    ImGui::EndDisabled();
    ImGui::PopStyleColor(2);
    ImGui::PopFont();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", tip);
    ImGui::SameLine(0, 2);
    return r;
  };
  const char* V[5][2] = {{"XY", "XY"}, {"ZX", "ZX"}, {"YZ", "YZ"}, {"3D", "3D"}, {"4", "Alle"}};
  for (auto& v : V) {
    bool on = plot.mode == v[0];
    ImGui::PushStyleColor(ImGuiCol_Button, on ? TH.chon : TH.bg);
    ImGui::PushStyleColor(ImGuiCol_Text, on ? TH.chont : TH.ink);
    if (ImGui::Button(v[1])) { O.view[d->vk()] = v[0]; saveSettings(); plot.layout(v[0]); plot.refresh(); }
    ImGui::PopStyleColor(2);
    ImGui::SameLine(0, 2);
  }
  ImGui::SameLine(0, 8);
  if (ib(IC_MAXIMIZE_2, "Tilpass")) plot.fit();
  if (ib(IC_BOX, "Emne", d->stock.has_value())) openDlg("stock");
  if (ib(IC_LAYERS, "Solid emne: ta bort materialet underveis", O.matSim)) {
    O.matSim = !O.matSim;
    if (O.matSim && !d->stock && sim && sim->m) {
      auto g = guessStock(*sim->m, &tdefs);
      if (g.d > 0) { Stock k; k.d = g.d; k.l = g.l; k.z = g.z; k.sub = g.hasSub; k.subL = g.subL; d->stock = k; plotExtra(); saveSession(); msg("Emnet er foreslått ut fra banen. Kontroller målene under Emne."); }
    }
    saveSettings(); cutUpdate();
  }
  if (ib(IC_COLUMNS_2, "Snitt gjennom emnet", O.section, O.matSim)) { O.section = !O.section; plot.section = O.section; for (auto& v : plot.vs) v.dirty = true; saveSettings(); }
  if (ib(IC_ROUTE, "Vis bare banen til verktøyet som går", O.opPath, O.matSim)) { O.opPath = !O.opPath; plot.opPath = O.opPath; for (auto& v : plot.vs) v.dirty = true; saveSettings(); }
  {
    static const char* HN[3] = {"Holderen er gjennomsiktig. Klikk for hel holder", "Holderen er hel. Klikk for å skjule den", "Holderen er skjult. Klikk for å vise den"};
    if (ib(IC_WRENCH, HN[O.holdMode], O.holdMode < 2)) { O.holdMode = (O.holdMode + 1) % 3; plot.holdMode = O.holdMode; for (auto& v : plot.vs) v.dirty = true; saveSettings(); }
  }
  bool limOn = limOpt(d->ctl).has_value();
  if (ib(IC_SCAN, "Endebegrensninger", limOn)) openDlg("lim");
  if (ib(IC_ZAP, "Vis ilgang", O.rap)) { O.rap = !O.rap; plot.rap = O.rap; plot.refresh(); saveSettings(); }
  if (ib(IC_RULER_DIMENSION_LINE, "Mål avstand, diameter, vinkel og dybde", plot.meas > 0)) measMode(plot.meas ? 0 : 1);
  if (ib(IC_TEXT_SELECT, "Simuler merket kode", selSim)) { selSim = !selSim; applySel(); }
  if (ib(IC_FILE_WARNING, "Simuleringsrapport", false, sim != nullptr)) openDlg("report");
  ImGui::NewLine();
  ImGui::SetNextItemWidth(190 * scale);
  const char* FL[4][2] = {{"alt", "Vis alt"}, {"t", "Verktøyet ved markøren"}, {"1", "Spindel 1"}, {"2", "Spindel 2"}};
  const char* cf = "Vis alt";
  for (auto& f : FL) if (O.flt == f[0]) cf = f[1];
  if (ImGui::BeginCombo("##flt", cf)) {
    for (auto& f : FL) if (ImGui::Selectable(f[1], O.flt == f[0])) { O.flt = f[0]; selSim = false; saveSettings(); setFlt(true); }
    ImGui::EndCombo();
  }
  ImGui::SameLine();
  ImGui::SetNextItemWidth(200 * scale);
  const char* CN[5] = {"Farge: bevegelse", "Farge: verktøy", "Farge: programmert mating", "Farge: faktisk fart", "Farge: avvirkning"};
  if (ImGui::BeginCombo("##col", CN[std::max(0, std::min(4, O.col))])) {
    for (int k = 0; k < 5; k++) if (ImGui::Selectable(CN[k], O.col == k)) { O.col = k; plot.col = k; plot.refresh(); saveSettings(); }
    ImGui::EndCombo();
  }
  if (O.matSim) {
    ImGui::SameLine();
    ImGui::SetNextItemWidth(std::max(90.f * scale, std::min(190 * scale, ImGui::GetContentRegionAvail().x)));
    const char* SN[3] = {"Emne: grått", "Emne: etter verktøy", "Emne: avvik fra modell"};
    if (ImGui::BeginCombo("##scol", SN[O.solidCol])) { for (int k = 0; k < 3; k++) if (ImGui::Selectable(SN[k], O.solidCol == k)) setSolidCol(k); ImGui::EndCombo(); }
  }
  { std::string st = solidStatus(); if (!st.empty()) { if (ImGui::GetContentRegionAvail().x > 0) ImGui::SameLine(); if (ImGui::GetContentRegionAvail().x < ImGui::CalcTextSize(st.c_str()).x) ImGui::NewLine(); ImGui::AlignTextToFramePadding(); ImGui::TextDisabled("%s", st.c_str()); } }
  // DRO og avspilling under plottet
  float droH = (ImGui::GetTextLineHeightWithSpacing() * 4 + ImGui::GetFrameHeightWithSpacing() * 2 + 20 * scale);
  float keyH = ImGui::GetTextLineHeightWithSpacing() + 4;
  float ph = ImGui::GetContentRegionAvail().y - droH - keyH;
  if (sim) {
    plot.onPick = [this](int si) {
      auto& s = sim->m->steps[si];
      Document* dd = nullptr;
      for (auto& x : docs) if (x->id == s.doc) dd = x.get();
      gotoLine(s.line, dd);
      plot.hl = {si};
    };
    plot.onSurface = [this](const Plot::Click& c) { surfClick(c); };
    plot.onMeasure = [this](const Plot::Click& c) { measPick(c); };
    plot.onHover = [this](const std::string& t) { plotPos = t; };
    plotPos.clear();
    plot.draw(ImVec2(ImGui::GetContentRegionAvail().x, std::max(80.f, ph)));
  } else ImGui::Dummy(ImVec2(10, std::max(80.f, ph)));
  // tegnforklaring
  ImDrawList* dl = ImGui::GetWindowDrawList();
  auto key = [&](ImU32 c, const char* t, bool dash) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    float y = p.y + ImGui::GetTextLineHeight() / 2;
    if (dash) { dl->AddLine(ImVec2(p.x, y), ImVec2(p.x + 6, y), c, 2); dl->AddLine(ImVec2(p.x + 10, y), ImVec2(p.x + 16, y), c, 2); }
    else dl->AddLine(ImVec2(p.x, y), ImVec2(p.x + 16, y), c, 2.5f);
    ImGui::Dummy(ImVec2(20, 1)); ImGui::SameLine(0, 2); ImGui::TextUnformatted(t); ImGui::SameLine(0, 14);
  };
  key(TH.rap, "G0 ilgang", true);
  if (O.col >= 2) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = 160 * scale, hgt = ImGui::GetTextLineHeight() * 0.7f, y = p.y + ImGui::GetTextLineHeight() * 0.15f;
    ImGui::TextUnformatted(fmt(plot.colMin, 0).c_str()); ImGui::SameLine(0, 4);
    p = ImGui::GetCursorScreenPos();
    for (int i = 0; i < 32; i++) dl->AddRectFilled(ImVec2(p.x + w * i / 32, y), ImVec2(p.x + w * (i + 1) / 32 + 1, y + hgt), Plot::ramp(i / 31.0));
    ImGui::Dummy(ImVec2(w, 1)); ImGui::SameLine(0, 4);
    ImGui::TextUnformatted((fmt(plot.colMax, O.col == 4 ? 1 : 0) + (O.col == 4 ? " cm³/min" : " mm/min")).c_str()); ImGui::SameLine(0, 14);
  } else if (O.col == 1 && sim) {
    std::vector<double> ts;
    for (auto& s : sim->m->steps) if (std::find(ts.begin(), ts.end(), s.T) == ts.end()) { ts.push_back(s.T); if (ts.size() >= 10) break; }
    for (double t : ts) key(toolColor(t), ("T" + fmt(t)).c_str(), false);
  } else { key(TH.feed, "G1 mating", false); key(TH.arc, "G2/G3 bue", false); key(TH.thr, "Gjenging", false); }
  if (O.col == 4) key(TH.mut, "Luft", false);
  if (limOn) key(TH.lim, "Utenfor grensene", false);
  ImGui::NewLine();
  // posisjon
  if (sim) {
    auto& m = *sim->m;
    int n = m.stepEnd(tpos);
    const Step* s = n > 0 ? &m.steps[n - 1] : nullptr;
    double T = 0;
    if (n > 0) T = m.steps[n - 1].t1;
    if (tpos >= (int)m.tl.size()) T = m.time;
    auto P = [&](int i) { return s ? fmt(m.pts[s->b * 3 + i] * (i == 0 ? 2 : 1), 3) : std::string("–"); };
    std::vector<std::array<std::string, 3>> a = {{"X ø", P(0), "x"}, {"Y", P(1), "y"}, {"Z", P(2), ""}};
    if (d->ctl == "qt") { a.push_back({"C", s ? fmt(s->C, 3) : "–", ""}); a.push_back({"Bakdokke", s && s->tin ? "frem" : "tilbake", ""}); }
    if (isMT(d->ctl)) { a.push_back({"B", s && !isNil(s->B) ? fmt(s->B, 3) : "–", ""}); a.push_back({"C", s ? fmt(s->C, 3) : "–", ""}); a.push_back({"Spindel", s ? std::to_string(s->sp) : "–", ""}); }
    a.push_back({"T", s ? fmt(s->T) : "–", ""}); a.push_back({"S", s ? fmt(s->S) : "–", ""}); a.push_back({"F", s ? fmt(s->F) : "–", ""});
    a.push_back({"Linje", tpos > 0 ? std::to_string(m.tl[tpos - 1] + 1) : "–", ""}); a.push_back({"Nivå", tpos > 0 ? std::to_string(m.tf[tpos - 1]) : "0", ""}); a.push_back({"Tid", dur(T), ""});
    if (ImGui::BeginTable("dro", 6, ImGuiTableFlags_SizingStretchSame)) {
      for (size_t i = 0; i < a.size(); i++) {
        if (i % 3 == 0) ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextDisabled("%s", a[i][0].c_str());
        ImGui::TableNextColumn();
        bool bad = s && ((a[i][2] == "x" && (s->lim & 1)) || (a[i][2] == "y" && (s->lim & 2)) || (a[i][0] == "Z" && (s->lim & 4)) || (a[i][0] == "B" && (s->lim & 8)) || (a[i][0] == "C" && (s->lim & 16)));
        ImGui::PushFont(fMono, 0);
        if (bad) ImGui::PushStyleColor(ImGuiCol_Text, TH.lim);
        float tw = ImGui::CalcTextSize(a[i][1].c_str()).x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - tw);
        ImGui::TextUnformatted(a[i][1].c_str());
        if (bad) { ImGui::PopStyleColor(); if (ImGui::IsItemHovered()) ImGui::SetTooltip("Utenfor endebegrensningen"); }
        ImGui::PopFont();
      }
      ImGui::EndTable();
    }
    if (ib(IC_SKIP_BACK, "Til start")) { stop(); setT(0); }
    if (ib(IC_STEP_BACK, "Én blokk tilbake (Shift+F10)")) stepBy(-1);
    ImGui::PushFont(fIcon, 16);
    ImGui::PushStyleColor(ImGuiCol_Button, TH.ch); ImGui::PushStyleColor(ImGuiCol_Text, TH.chi); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, TH.chh);
    if (ImGui::Button(playing ? IC_PAUSE "##pl" : IC_PLAY "##pl", ImVec2(ImGui::GetFrameHeight() * 2, ImGui::GetFrameHeight()))) play();
    ImGui::PopStyleColor(3);
    ImGui::PopFont();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ImGui::SetTooltip(playing ? "Pause (F5)" : "Spill av (F5)");
    ImGui::SameLine(0, 2);
    if (ib(IC_STEP_FORWARD, "Én blokk fram (F10)")) stepBy(1);
    if (ib(IC_SKIP_FORWARD, "Til slutten")) { stop(); setT(1 << 30); }
    if (ib(IC_CROSSHAIR, "Spill av til markøren")) {
      int l = ed().cur.line, id = cur()->id, i = -1;
      for (int k = tpos; k < (int)m.tl.size(); k++) if (m.tl[k] == l && m.td[k] == id) { i = k; break; }
      if (i < 0) for (int k = 0; k < (int)m.tl.size(); k++) if (m.tl[k] == l && m.td[k] == id) { i = k; break; }
      if (i < 0) msg("Linjen ble ikke kjørt i simuleringen"); else { stop(); setT(i + 1, true); }
    }
    if (ib(IC_OCTAGON_PAUSE, "Stoppbetingelser")) ImGui::OpenPopup("stopc2");
    if (ImGui::BeginPopup("stopc2")) {
      ImGui::TextDisabled("Avspillingen stopper ved");
      bool ch = false;
      ch |= ImGui::Checkbox("Brudd på endebegrensningene", &O.stopLim);
      ch |= ImGui::Checkbox("Verktøyskifte", &O.stopTool);
      ch |= ImGui::Checkbox("M0 og M1", &O.stopM0);
      ch |= ImGui::Checkbox("Ilgang gjennom emnet", &O.stopStock);
      ch |= ImGui::Checkbox("Ilgang under Z", &O.stopZ);
      ImGui::SameLine(); ImGui::SetNextItemWidth(90 * scale); ch |= ImGui::InputDouble("##sz", &O.stopZv, 0, 0, "%.3f");
      ImGui::TextDisabled("Stoppunkter (klikk i margen) stopper alltid.");
      if (ch) saveSettings();
      ImGui::EndPopup();
    }
    ImGui::NewLine();
    int t = tpos;
    const float barW = ImGui::GetContentRegionAvail().x * 0.7f;
    ImGui::SetNextItemWidth(barW);
    if (ImGui::SliderInt("##pos", &t, 0, (int)m.tl.size(), "")) { stop(); setT(t, true); }
    {  // feilmerker på avspillingslinjen
      posMarksUpdate();
      ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
      ImDrawList* bl = ImGui::GetWindowDrawList();
      const float g0 = a.x + ImGui::GetStyle().GrabMinSize * 0.5f + 2, g1 = b.x - ImGui::GetStyle().GrabMinSize * 0.5f - 2, n = (float)std::max<size_t>(1, m.tl.size());
      const float mx = ImGui::GetIO().MousePos.x; const bool hov = ImGui::IsItemHovered();
      const PosMark* near = nullptr; float nd = 6 * scale; int cnt = 0;
      float last[2] = {-1e9f, -1e9f};
      for (int pass = 1; pass >= 0; pass--) for (auto& q : posMarks) {  // advarsler først, feil øverst
        if (q.sev != pass) continue;
        float x = g0 + (g1 - g0) * (float)q.t / n;
        if (hov && std::fabs(x - mx) < 6 * scale) cnt++;
        if (hov && (std::fabs(x - mx) < nd || (near && near->sev > q.sev && std::fabs(x - mx) < 6 * scale))) { nd = std::fabs(x - mx); near = &q; }
        if (x - last[pass] < 1.5f) continue;
        last[pass] = x;
        bl->AddRectFilled(ImVec2(x - 1, a.y + (pass ? (b.y - a.y) * 0.55f : 1)), ImVec2(x + 1, b.y - 1), pass ? TH.warn : TH.err);
      }
      if (near) {
        ImGui::SetTooltip("%s\nlinje %d%s\nHøyreklikk for å gå dit", near->msg.c_str(), m.tl[(size_t)std::max(0, near->t - 1)] + 1, cnt > 1 ? (", og " + std::to_string(cnt - 1) + " til like ved").c_str() : "");
        if (ImGui::IsMouseClicked(1)) { stop(); setT(near->t, true); }
      }
    }
    ImGui::SameLine(); ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##spd", &O.speed, 0, 4.5f, "Fart")) saveSettings();
  }
  ImGui::EndChild();
}

bool App::handleKey(int key, bool c, bool s, bool a) {
  ImGuiKey k = (ImGuiKey)key;
  if (a && k == ImGuiKey_DownArrow) { hopTool(1); return true; }
  if (a && k == ImGuiKey_UpArrow) { hopTool(-1); return true; }
  if (a && k == ImGuiKey_LeftArrow) { back(); return true; }
  if (c && k == ImGuiKey_Space) { openDlg("hint"); return true; }
  if (k == ImGuiKey_F2) { openDlg("assist", {{"line", ed().cur.line}}); return true; }
  if (c && k == ImGuiKey_Slash) { toggleSkip(); return true; }
  if (k == ImGuiKey_F12) { goDef(ed().cur, false); return true; }
  return false;
}
