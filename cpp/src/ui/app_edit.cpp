// ChipHappens: omforming av kode, bokmerker, søk i alle filer og feilmerker på avspillingslinjen
#include <algorithm>
#include <cmath>

#include "../engine/xform.h"
#include "app.h"
#include "icons.h"
#include "imgui_stdlib.h"
#include "theme.h"
#include "../engine/i18n.h"

using namespace nc;
bool findAll(const std::vector<std::string>& L, const std::string& q, bool cs, bool re, std::vector<std::array<int, 3>>& out, std::string& err);

/* ---------- Bokmerker ---------- */
void App::toggleMark() {
  auto& M = cur()->text.marks;
  int l = ed().cur.line;
  if (!M.erase(l)) M.insert(l);
  saveSession();
}
void App::hopMark(int dir) {
  auto& M = cur()->text.marks;
  if (M.empty()) { msg(tr("Ingen bokmerker i programmet. Ctrl+B setter ett på linjen.")); return; }
  int l = ed().cur.line, to = -1;
  if (dir > 0) { auto it = M.upper_bound(l); to = it == M.end() ? *M.begin() : *it; }
  else { auto it = M.lower_bound(l); to = it == M.begin() ? *M.rbegin() : *std::prev(it); }
  gotoLine(to);
}

/* ---------- Søk i alle åpne programmer ---------- */
void App::searchAll() {
  allHits.clear(); allInfo.clear();
  if (allQ.empty()) return;
  int files = 0;
  std::string note;
  for (auto& d : docs) {
    std::vector<std::array<int, 3>> h;
    std::string err;
    if (!findAll(d->text.lines, allQ, allCase, allRe, h, err)) { allInfo = err; return; }
    if (!err.empty()) note = ". " + err;
    if (!h.empty()) files++;
    for (auto& x : h) if (allHits.size() < 5000) allHits.push_back({d->id, x[0], x[1], x[2]});
  }
  allInfo = allHits.empty() ? tr("Ingen treff") : std::to_string(allHits.size()) + (allHits.size() >= 5000 ? tr(" treff (viser de første)") : tr(" treff")) + tr(" i ") + std::to_string(files) + (files == 1 ? tr(" program") : tr(" programmer"));
  allInfo += note;
}
void App::searchWindow() {
  if (!allFind) return;
  ImGui::SetNextWindowSize(ImVec2(620 * scale, 420 * scale), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowPos(ImVec2(320 * scale, 220 * scale), ImGuiCond_FirstUseEver);
  if (!ImGui::Begin(tr("Søk i alle programmer"), &allFind, ImGuiWindowFlags_NoCollapse)) { ImGui::End(); return; }
  if (allFocus) { ImGui::SetKeyboardFocusHere(); allFocus = false; }
  ImGui::SetNextItemWidth(std::max(120.f, ImGui::GetContentRegionAvail().x - 330 * scale));
  bool go = ImGui::InputTextWithHint("##q", tr("Søk i alle åpne programmer"), &allQ, ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::SameLine(); if (ImGui::Button(tr("Søk"))) go = true;
  ImGui::SameLine(); if (ImGui::Checkbox("Aa", &allCase)) go = true;
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Skill mellom store og små bokstaver"));
  ImGui::SameLine(); if (ImGui::Checkbox(tr("Uttrykk"), &allRe)) go = true;
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Regulært uttrykk, f.eks. T\\d+ M6"));
  if (go) searchAll();
  ImGui::TextDisabled("%s", allInfo.c_str());
  ImGui::BeginChild("hits", ImVec2(0, 0), ImGuiChildFlags_Borders);
  ImGuiListClipper clip;
  clip.Begin((int)allHits.size());
  while (clip.Step()) for (int i = clip.DisplayStart; i < clip.DisplayEnd; i++) {
    const Hit h = allHits[(size_t)i];
    Document* d = nullptr;
    for (auto& x : docs) if (x->id == h.doc) d = x.get();
    ImGui::PushID(i);
    std::string t = d && h.line < (int)d->text.lines.size() ? d->text.lines[(size_t)h.line] : std::string();
    bool c = ImGui::Selectable("##h", false, ImGuiSelectableFlags_SpanAllColumns);
    ImGui::SameLine(4); ImGui::TextDisabled("%s : %d", d ? d->name.c_str() : tr("lukket"), h.line + 1);
    ImGui::SameLine(220 * scale);
    ImGui::PushFont(fMono, 0); ImGui::TextUnformatted(trim(t).c_str()); ImGui::PopFont();
    if (c && d) {
      gotoLine(h.line, d, h.col);
      if (h.line < (int)d->text.lines.size() && h.col + h.len <= (int)d->text.lines[(size_t)h.line].size()) { ed().selectRange({h.line, h.col}, {h.line, h.col + h.len}); ed().center(h.line); }
    }
    ImGui::PopID();
  }
  ImGui::EndChild();
  ImGui::End();
}

/* ---------- Feilmerker på avspillingslinjen ---------- */
void App::posMarksUpdate() {
  if (!sim || !sim->m) { posMarks.clear(); posKey.clear(); return; }
  auto& m = *sim->m;
  auto& P = allProbs();
  std::string key = std::to_string(sim->gen) + ":" + std::to_string(P.size()) + ":" + std::to_string(matHits.size()) + ":" + std::to_string(bodyHits.size()) + ":" + std::to_string(toolProbs.size()) + ":" + std::to_string(solidRun ? solidRun->gen : 0);
  if (key == posKey) return;
  posKey = key;
  posMarks.clear();
  std::map<std::pair<int, int>, int> first;  // (dok, linje) -> blokk i sporet
  for (int i = 0; i < (int)m.tl.size(); i++) first.emplace(std::make_pair(m.td[(size_t)i], m.tl[(size_t)i]), i + 1);
  for (auto& p : P) if (p.sev != "info") { auto it = first.find({p.doc, p.line}); if (it != first.end()) posMarks.push_back({it->second, p.sev == "feil" ? 0 : 1, p.msg}); }
  // treff i emnet: steget gir blokken
  auto at = [&](int step) { return (int)(std::upper_bound(m.ts.begin(), m.ts.end(), step) - m.ts.begin()); };  // første blokk der ts > step
  auto add = [&](int step, int sev, const char* t) { int k = std::min((int)m.tl.size(), at(step) + 1); if (posMarks.empty() || posMarks.back().t != k || posMarks.back().msg != t) posMarks.push_back({k, sev, t}); };
  for (int s : matHits) add(s, 0, tr("Ilgang gjennom materialet"));
  for (int s : bodyHits) add(s, 0, tr("Hals eller holder i materialet"));
  if (solidRun && solidFresh()) for (int s : solidRun->fixHits) add(s, 0, tr("Verktøyet går inn i kjoks eller bakker"));
  int prev = 0;
  for (int i = 0; i < (int)m.steps.size(); i++) { int l = m.steps[(size_t)i].lim; if (l && !prev) add(i, 0, tr("Utenfor endebegrensningen")); prev = l; }
  std::stable_sort(posMarks.begin(), posMarks.end(), [](const PosMark& a, const PosMark& b) { return a.t < b.t; });
}

/* ---------- Flytt, speil, roter, skaler og regn om ---------- */
void App::xformDlg() {
  static int kind = 0, rng = 0, plane = 0;
  static Xform X;
  static double ks = 1; static bool uni = true; static int from = 0, to = 1; static std::string only;
  static XformRes prev; static std::string pkey;
  bool open = dlgState.value("_o", false);
  dlgState["_o"] = false;
  bool has;
  auto sr = selRange(has);
  if (open) { ImGui::OpenPopup(tr("Flytt, speil og roter kode")); rng = has ? 1 : 0; pkey.clear(); }
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSize(ImVec2(760 * scale, std::min(660 * scale, ImGui::GetIO().DisplaySize.y * 0.92f)), ImGuiCond_Appearing);
  if (!ImGui::BeginPopupModal(tr("Flytt, speil og roter kode"), nullptr, ImGuiWindowFlags_NoSavedSettings)) return;
  auto close = [&] { ImGui::CloseCurrentPopup(); dlg.clear(); };
  const char* KN[10] = {tr("Flytt"), tr("Speil"), tr("Roter"), tr("Skaler"), tr("Bytt adresse"), tr("Fjern adresse"), "R → I/J/K", "I/J/K → R", tr("Absolutt → inkrementelt"), tr("Inkrementelt → absolutt")};
  for (int i = 0; i < 10; i++) {
    float w = ImGui::CalcTextSize(KN[i]).x + 30 * scale;
    if (i && ImGui::GetItemRectMax().x + w < ImGui::GetWindowPos().x + ImGui::GetContentRegionMax().x) ImGui::SameLine();
    ImGui::RadioButton(KN[i], &kind, i);
  }
  ImGui::Separator();
  const std::string ctl = cur()->ctl;
  const bool la = machineDef(ctl).sysA;
  auto nf = [&](const char* id, double& v) { ImGui::SetNextItemWidth(120 * scale); ImGui::InputDouble(id, &v, 0, 0, "%.4f"); };
  switch (kind) {
    case Xform::MOVE:
      nf("X##d", X.d[0]); ImGui::SameLine(0, 16); nf("Y##d", X.d[1]); ImGui::SameLine(0, 16); nf("Z##d", X.d[2]);
      ImGui::TextDisabled("%s", tr("X legges til slik den er skrevet, altså i diameter når programmet bruker diameter."));
      break;
    case Xform::MIRROR:
      ImGui::RadioButton("X", &X.axis, 0); ImGui::SameLine(); ImGui::RadioButton("Y", &X.axis, 1); ImGui::SameLine(); ImGui::RadioButton("Z", &X.axis, 2);
      ImGui::SameLine(0, 16); nf(tr("speiles om verdien"), X.c[(size_t)X.axis]);
      ImGui::TextDisabled("%s", tr("G2/G3 og G41/G42 byttes når speilingen ligger i arbeidsplanet."));
      break;
    case Xform::ROTATE:
      nf(tr("grader"), X.ang); ImGui::SameLine(0, 16);
      ImGui::SetNextItemWidth(170 * scale);
      ImGui::Combo("plan", &plane, trList("Som i koden\0G17 (XY)\0G18 (ZX)\0G19 (YZ)\0"));
      ImGui::TextUnformatted(tr("Senter")); ImGui::SameLine(); nf("X##c", X.c[0]); ImGui::SameLine(0, 16); nf("Y##c", X.c[1]); ImGui::SameLine(0, 16); nf("Z##c", X.c[2]);
      ImGui::TextDisabled("%s", tr("Positiv vinkel går samme vei som G3 i planet."));
      break;
    case Xform::SCALE:
      ImGui::Checkbox(tr("Lik faktor på alle akser"), &uni); ImGui::SameLine(0, 16);
      if (uni) { nf(tr("faktor"), ks); X.k = {ks, ks, ks}; }
      else { ImGui::NewLine(); nf("X##k", X.k[0]); ImGui::SameLine(0, 16); nf("Y##k", X.k[1]); ImGui::SameLine(0, 16); nf("Z##k", X.k[2]); }
      ImGui::TextUnformatted(tr("Senter")); ImGui::SameLine(); nf("X##c", X.c[0]); ImGui::SameLine(0, 16); nf("Y##c", X.c[1]); ImGui::SameLine(0, 16); nf("Z##c", X.c[2]);
      ImGui::TextDisabled("%s", tr("Mating og turtall endres ikke."));
      break;
    case Xform::SWAP: case Xform::REMOVE: {
      static const char* AD = "XYZABCUVWIJKRQFSTHDPLM";  // ikke N: «Fjern N» og «Omnummerer» passer på henvisningene
      auto combo = [&](const char* id, int& v) { ImGui::SetNextItemWidth(70 * scale); char s[2] = {AD[v], 0}; if (ImGui::BeginCombo(id, s)) { for (int i = 0; AD[i]; i++) { char q[2] = {AD[i], 0}; if (ImGui::Selectable(q, i == v)) v = i; } ImGui::EndCombo(); } };
      if (kind == Xform::SWAP) { combo(tr("byttes til"), from); ImGui::SameLine(); combo("##to", to); X.to = AD[to]; }
      else {
        combo(tr("fjernes"), from); ImGui::SameLine(0, 16); ImGui::SetNextItemWidth(100 * scale); ImGui::InputText(tr("bare med denne verdien (tomt = alle)"), &only);
        X.val = trim(only).empty() ? NIL : parseNum(only);
      }
      X.from = kind == Xform::REMOVE && !trim(only).empty() && isNil(X.val) ? 0 : AD[from];  // en verdi som ikke er et tall, skal ikke bety alle
      ImGui::TextDisabled("%s", tr("Adresser i kommentarer og makrouttrykk røres ikke."));
      break;
    }
    case Xform::TO_IJK: ImGui::TextDisabled("%s", tr("G2/G3 med R får senteret som I, J eller K i stedet.")); break;
    case Xform::TO_R: ImGui::TextDisabled("%s", tr("Buer over 180° får negativ R. Hele sirkler kan ikke skrives med R og blir stående.")); break;
    case Xform::TO_INC: ImGui::TextWrapped("%s", la ? tr("X, Y og Z blir til U, V og W.") : tr("Koordinatene regnes om til G91, og G90 settes inn igjen etterpå. Kan én linje ikke regnes om, endres ingenting.")); break;
    case Xform::TO_ABS: ImGui::TextWrapped("%s", la ? tr("U, V og W blir til X, Y og Z.") : tr("G91 regnes om til G90. Kan én linje ikke regnes om, endres ingenting.")); break;
  }
  ImGui::Separator();
  ImGui::RadioButton(tr("Hele programmet"), &rng, 0);
  if (has) { ImGui::SameLine(); ImGui::RadioButton((tr("Merkede linjer (") + std::to_string(sr.first + 1) + "–" + std::to_string(sr.second + 1) + ")").c_str(), &rng, 1); }
  else { ImGui::SameLine(); ImGui::TextDisabled("%s", tr("Merk linjer i editoren først for å endre bare dem.")); rng = 0; }
  X.kind = kind; X.plane = plane == 0 ? 0 : 16 + plane; X.ctl = ctl; X.calc = O.calc;
  auto& L = cur()->text.lines;
  const int a = rng ? sr.first : 0, b = rng ? sr.second + 1 : (int)L.size();
  // forhåndsvisning
  std::string key = json{cur()->id, cur()->text.ver, kind, X.d, X.c, X.k, X.ang, X.axis, X.plane, std::string(1, X.from ? X.from : ' '), std::string(1, X.to ? X.to : ' '), isNil(X.val) ? 1e99 : X.val, a, b, ctl, O.calc}.dump();
  if (key != pkey && !ImGui::IsAnyItemActive()) { pkey = key; prev = xform(L, a, b, X); }
  ImGui::BeginChild("pv", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * 1 - ImGui::GetTextLineHeightWithSpacing() * 2), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
  if (prev.lines.size() >= L.size()) {
    int shown = 0;
    ImGui::PushFont(fMono, 0);
    for (auto& s : prev.skipped) { if (++shown > 40) break; ImGui::PushStyleColor(ImGuiCol_Text, TH.warn); ImGui::Text("%5d  %s", s.first + 1, s.second.c_str()); ImGui::PopStyleColor(); }
    shown = 0;
    for (int i = a; i < b && i < (int)L.size() && shown < 200; i++) {
      if (i == prev.ins) ImGui::Text("       %s", prev.lines[(size_t)i].c_str());
      const std::string& q = prev.lines[(size_t)(prev.ins >= 0 && i >= prev.ins ? i + 1 : i)];
      if (q == L[(size_t)i]) continue;
      shown++;
      ImGui::TextDisabled("%5d  %s", i + 1, L[(size_t)i].c_str());
      ImGui::Text("       %s", q.c_str());
    }
    if (prev.ins >= 0 && prev.ins == std::min(b, (int)L.size())) ImGui::Text("       %s", prev.lines[(size_t)prev.ins].c_str());
    ImGui::PopFont();
    if (!shown && prev.skipped.empty()) ImGui::TextDisabled("%s", tr("Ingen linjer endres."));
  }
  ImGui::EndChild();
  if (!prev.ok && !prev.skipped.empty()) { ImGui::PushStyleColor(ImGuiCol_Text, TH.err); ImGui::Text(tr("Ingenting endres, fordi %d linjer ikke kan regnes om."), (int)prev.skipped.size()); ImGui::PopStyleColor(); }
  else ImGui::Text(tr("%d ord endres. %d linjer hoppes over."), prev.n, (int)prev.skipped.size());
  ImGui::PushStyleColor(ImGuiCol_Text, prev.warn ? TH.warn : ImGui::GetColorU32(ImGuiCol_TextDisabled));
  ImGui::TextUnformatted(prev.notes.empty() ? tr("Kontroller resultatet i plottet før du kjører det. Ctrl+Z angrer.") : prev.notes[0].c_str());
  ImGui::PopStyleColor();
  if (ImGui::Button(tr("Avbryt")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
  ImGui::SameLine();
  ImGui::BeginDisabled(prev.n == 0 || key != pkey);
  ImGui::PushStyleColor(ImGuiCol_Button, TH.ch); ImGui::PushStyleColor(ImGuiCol_Text, TH.chi); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, TH.chh);
  if (ImGui::Button(tr("Endre"))) { applyLines(prev.lines, std::to_string(prev.n) + tr(" ord endret") + (prev.skipped.empty() ? "" : ", " + std::to_string(prev.skipped.size()) + tr(" linjer hoppet over"))); close(); }
  ImGui::PopStyleColor(3);
  ImGui::EndDisabled();
  ImGui::EndPopup();
}
