// NC Editor 2.2: dreiemodell, verktøyradius, bretting, makro-feilsøker, kodesnutter, historikk og jobbinfo
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <regex>

#include "../engine/analyze.h"
#include "app.h"
#include "files.h"
#include "icons.h"
#include "imgui_stdlib.h"
#include "theme.h"

using namespace nc;
namespace fs = std::filesystem;

bool chip(const char* label, bool on);

namespace {
fs::path u8p(const std::string& s) {
#if defined(__cpp_char8_t)
  return fs::path(std::u8string(s.begin(), s.end()));
#else
  return fs::u8path(s);
#endif
}
std::string p8(const fs::path& p) {
#if defined(__cpp_char8_t)
  auto u = p.u8string(); return std::string(u.begin(), u.end());
#else
  return p.u8string();
#endif
}
double msNow() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
bool commentOnly(const std::string& l) {
  std::string t = trim(l);
  if (t.empty()) return false;
  return t[0] == '(' || t[0] == ';';
}
bool setupOnly(const std::string& l) {  // bare G-koder og N, ingen akser eller verktøy
  std::string t = upper(trim(l));
  if (t.empty()) return false;
  for (size_t i = 0; i < t.size(); i++) {
    char c = t[i];
    if (c == '(') break;
    if (isAlpha(c) && c != 'G' && c != 'N') return false;
  }
  return true;
}
}  // namespace

/* ---------- Dreiemodell og kompensert bane ---------- */
void App::cutUpdate() {
  Document* d = nullptr;
  if (sim && sim->m) for (auto& x : docs) if (x->id == sim->docId) d = x.get();
  if (!sim || !sim->m || !d) {
    if (!cutKey.empty()) { cutKey.clear(); tinfo.clear(); matRun.reset(); matHits.clear(); plot.comp.clear(); plot.setMaterial(nullptr); }
    return;
  }
  json k = {(uintptr_t)sim.get(), O.matSim, O.showComp, O.toolR};
  if (d->stock) { auto& s = *d->stock; k.push_back({s.on, s.cyl, s.d, s.id, s.l, s.z}); }
  std::string key = k.dump();
  if (key == cutKey) return;
  cutKey = key;
  tinfo = toolInfos(*sim->m, sim->ana.get(), O.toolR);
  plot.comp = O.showComp ? compensate(*sim->m, tinfo) : std::vector<CompPath>{};
  plot.showComp = O.showComp;
  matRun.reset(); matHits.clear(); matMs = 0;
  if (O.matSim && d->stock && d->stock->on && d->stock->cyl && d->stock->d > 0 && d->stock->l > 0) {
    Material st;
    st.init(d->stock->z, d->stock->l, d->stock->d, d->stock->id);
    double t0 = msNow();
    matRun = runMaterial(*sim->m, st, tinfo);
    matMs = msNow() - t0;
    matHits.insert(matRun->hits.begin(), matRun->hits.end());
  }
  plot.setMaterial(matActive() ? matRun : nullptr);
}

void App::toolRDlg() {
  bool open = dlgState.value("_o", true);
  dlgState["_o"] = false;
  if (open) ImGui::OpenPopup("Verktøyradius");
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSize(ImVec2(760 * scale, 560 * scale), ImGuiCond_Appearing);
  if (!ImGui::BeginPopupModal("Verktøyradius", nullptr, ImGuiWindowFlags_NoSavedSettings)) return;
  ImGui::PushTextWrapPos(0);
  ImGui::TextUnformatted("Skjærradius (dreiing) og verktøyradius (fres og bor) brukes til kompensert bane (G41/G42) og til restmaterialet. Radiusen leses fra verktøykommentaren, f.eks. «0.8 RAD.», «R0.4» eller «25. DIA. DRILL». Skriv inn en verdi for å overstyre.");
  ImGui::PopTextWrapPos();
  ImGui::Spacing();
  static const char* KIND[5] = {"Utvendig", "Innvendig", "Stikk/spor", "Bor", "Fres"};
  if (!sim) ImGui::TextDisabled("Ingen simulering ennå.");
  bool ch = false;
  if (sim && ImGui::BeginTable("tr", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH, ImVec2(0, ImGui::GetContentRegionAvail().y - 44 * scale))) {
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Verktøy", ImGuiTableColumnFlags_WidthFixed, 90 * scale);
    ImGui::TableSetupColumn("Kommentar", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 90 * scale);
    ImGui::TableSetupColumn("Radius", ImGuiTableColumnFlags_WidthFixed, 110 * scale);
    ImGui::TableSetupColumn("Kilde", ImGuiTableColumnFlags_WidthFixed, 90 * scale);
    ImGui::TableHeadersRow();
    std::set<std::string> seen;
    for (auto& t : tinfo) {
      if (!seen.insert(t.name).second) continue;
      ImGui::TableNextRow();
      ImGui::PushID(t.name.c_str());
      ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(t.name.c_str());
      ImGui::TableNextColumn(); ImGui::TextUnformatted(t.text.empty() ? "–" : t.text.c_str());
      ImGui::TableNextColumn(); ImGui::TextUnformatted(KIND[std::max(0, std::min(4, t.geo.kind))]);
      ImGui::TableNextColumn();
      auto it = O.toolR.find(t.name);
      std::string v = it != O.toolR.end() ? fmt(it->second, 3) : "";
      ImGui::SetNextItemWidth(-1);
      if (ImGui::InputTextWithHint("##r", fmt(t.geo.r, 3).c_str(), &v, ImGuiInputTextFlags_EnterReturnsTrue) || ImGui::IsItemDeactivatedAfterEdit()) {
        double x = parseNum(v);
        if (trim(v).empty() || isNil(x) || x <= 0) O.toolR.erase(t.name); else O.toolR[t.name] = x;
        ch = true;
      }
      ImGui::TableNextColumn();
      ImGui::TextDisabled("%s", t.geo.src.c_str());
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  if (ch) { saveSettings(); cutUpdate(); }
  if (ImGui::Button("Nullstill alle")) { O.toolR.clear(); saveSettings(); cutUpdate(); }
  ImGui::SameLine(ImGui::GetContentRegionAvail().x - 60 * scale);
  if (ImGui::Button("Lukk", ImVec2(70 * scale, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { ImGui::CloseCurrentPopup(); dlg.clear(); }
  ImGui::EndPopup();
}

/* ---------- Bretting per verktøy og program ---------- */
void App::foldUpdate(Document* d) {
  if (!d || !sim || !sim->ana || !sim->ana->ix || sim->ana->ix->docId != d->id) return;
  const nc::Doc* snap = nullptr;
  for (auto& s : sim->snap) if (s->id == d->id) snap = s.get();
  if (!snap || snap->ver != d->text.ver) return;
  static std::map<int, std::pair<const void*, long long>> done;
  auto key = std::make_pair((const void*)sim.get(), d->text.ver);
  if (done[d->id] == key) return;
  done[d->id] = key;
  const auto& L = d->text.lines;
  const Index& ix = *sim->ana->ix;
  int n = (int)L.size();
  std::vector<TextDoc::Fold> f;
  // programmer (bare når filen har flere)
  if (ix.progs.size() > 1)
    for (auto& p : ix.progs) if (p.end > p.start + 1 && p.end < n) f.push_back({p.start, std::min(p.end, n - 1), progName(p, ix)});
  // operasjoner: fra kommentarblokken foran verktøyskiftet til neste
  std::vector<std::pair<int, std::string>> heads;
  for (auto& it : sim->ana->items) {
    if (it.k != "tool" || it.line >= n) continue;
    const Prog* p = progOf(ix, it.line);
    int start = p ? p->start + 1 : 0;
    int h = it.line;
    while (h - 1 >= start) {
      if (commentOnly(L[h - 1])) { h--; continue; }
      if (setupOnly(L[h - 1]) && h - 2 >= start && commentOnly(L[h - 2])) { h--; continue; }
      break;
    }
    if (!heads.empty() && h <= heads.back().first) h = it.line;
    heads.push_back({h, it.title});
  }
  for (size_t i = 0; i < heads.size(); i++) {
    int a = heads[i].first;
    const Prog* p = progOf(ix, a);
    int end = p ? std::min(p->end, n - 1) : n - 1;
    int b = i + 1 < heads.size() ? std::min(end, heads[i + 1].first - 1) : end;
    if (p && i + 1 < heads.size()) { const Prog* q = progOf(ix, heads[i + 1].first); if (q != p) b = end; }
    while (b > a && trim(L[b]).empty()) b--;
    // la programslutt (M30, M99, %) stå synlig
    while (b > a && (trim(L[b]) == "%" || std::regex_search(upper(L[b]), std::regex("\\bM(30|99|02|2)\\b")))) b--;
    if (b > a + 1) f.push_back({a, b, heads[i].second});
  }
  std::sort(f.begin(), f.end(), [](auto& x, auto& y) { return x.a < y.a || (x.a == y.a && x.b > y.b); });
  // samme overskrift: behold det største
  std::vector<TextDoc::Fold> u;
  for (auto& x : f) if (u.empty() || u.back().a != x.a) u.push_back(x);
  d->text.setFolds(std::move(u));
}

/* ---------- Makro-feilsøker ---------- */
namespace {
struct DCtx : Ctx {
  const Machine& m; int t; std::string prog;
  DCtx(const Machine& mm, int tt, std::string p) : m(mm), t(tt), prog(std::move(p)) {}
  double get(const VK& k) override {
    std::string key = k.str ? "#<" + k.name + ">" : (k.n >= 1 && k.n <= 33) ? prog + "#" + std::to_string(k.n) : "#" + std::to_string(k.n);
    if (!k.str && k.n == 0) return NIL;
    return m.valueAt(key, t);
  }
};
std::string progAt(const Machine& m, int blk) {
  if (blk < 0 || blk >= (int)m.tl.size()) return "";
  for (auto& ix : m.all) if (ix->docId == m.td[blk]) { const Prog* p = progOf(*ix, m.tl[blk]); return p ? progName(*p, *ix) : ""; }
  return "";
}
struct Expr { BlockP b; std::string err; };
Expr compile(const std::string& e) {
  Expr r;
  std::string t = trim(e);
  if (t.empty()) { r.err = "tomt"; return r; }
  r.b = parse("IF[" + t + "]GOTO1");
  if (!r.b || r.b->ifE < 0 || r.b->err()) { r.err = r.b && r.b->err() ? r.b->err()->msg : "ugyldig uttrykk"; r.b.reset(); }
  return r;
}
bool evalAt(const Expr& x, const Machine& m, int t, double& out) {
  if (!x.b) return false;
  DCtx c(m, t, progAt(m, std::max(0, t - 1)));
  try { out = x.b->eval(x.b->ifE, c); return true; } catch (...) { return false; }
}
std::string showV(bool ok, double v) { return !ok ? "feil" : isNil(v) ? "tom" : fmt(v, 4); }
}  // namespace

// kind: 0 steg inn, 1 steg over, 2 steg ut, 3 tilbake, 4 til markøren, 5 fortsett, 6 til start
void App::dbgStep(int kind) {
  if (!sim || !sim->m) return;
  auto& m = *sim->m;
  int N = (int)m.tl.size();
  if (!N) return;
  stop();
  dbgMsg.clear();
  int t = tpos;  // antall utførte blokker; gjeldende blokk er t-1
  int lvl = t > 0 ? m.tf[t - 1] : 0;
  auto go = [&](int blk, const std::string& why) { setT(blk + 1, true); dbgMsg = why; };
  switch (kind) {
    case 0: if (t < N) go(t, ""); else dbgMsg = "Programmet er ferdig."; return;
    case 3: if (t > 1) go(t - 2, ""); else { setT(0, true); } return;
    case 6: setT(0, true); dbgMsg = "Ved start."; return;
    case 1: for (int j = t; j < N; j++) if (m.tf[j] <= lvl) { go(j, ""); return; } break;
    case 2: for (int j = t; j < N; j++) if (m.tf[j] < lvl) { go(j, "Tilbake i " + progAt(m, j)); return; } break;
    case 4: {
      Document* d = cur();
      int line = ed().cur.line;
      for (int j = t; j < N; j++) if (m.tl[j] == line && m.td[j] == d->id) { go(j, "Ved markøren"); return; }
      dbgMsg = "Linje " + std::to_string(line + 1) + " blir ikke utført etter dette punktet.";
      return;
    }
    case 5: {
      std::vector<Expr> W;
      for (auto& w : O.watches) W.push_back(compile(w));
      Expr cond = O.dbgCondOn ? compile(O.dbgCond) : Expr{};
      std::vector<double> prev(W.size());
      std::vector<bool> pok(W.size());
      for (size_t i = 0; i < W.size(); i++) pok[i] = evalAt(W[i], m, t, prev[i]);
      std::map<int, const std::set<int>*> bps;
      for (auto& d : docs) if (!d->bps.empty()) bps[d->id] = &d->bps;
      for (int j = t; j < N; j++) {
        auto b = bps.find(m.td[j]);
        if (b != bps.end() && b->second->count(m.tl[j]) && j > t - 1) { go(j, "Stoppunkt på linje " + std::to_string(m.tl[j] + 1)); return; }
        for (size_t i = 0; i < W.size(); i++) {
          if (!W[i].b) continue;
          double v; bool ok = evalAt(W[i], m, j + 1, v);
          bool same = ok == pok[i] && (!ok || (isNil(v) && isNil(prev[i])) || v == prev[i]);
          if (!same) { go(j, O.watches[i] + " endret seg: " + showV(pok[i], prev[i]) + " → " + showV(ok, v)); return; }
        }
        if (cond.b) { double v; if (evalAt(cond, m, j + 1, v) && !isNil(v) && v != 0) { go(j, "Vilkåret er sant: " + O.dbgCond); return; } }
      }
      setT(N, true);
      dbgMsg = "Kom til slutten uten å stoppe.";
      return;
    }
  }
  setT(N, true);
  dbgMsg = "Kom til slutten av programmet.";
}

void App::debugger() {
  if (!dbgOn) return;
  ImGui::SetNextWindowSize(ImVec2(440 * scale, 600 * scale), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowPos(ImVec2(8 * scale, 150 * scale), ImGuiCond_FirstUseEver);
  if (dbgFocus) { ImGui::SetNextWindowFocus(); dbgFocus = false; }
  if (!ImGui::Begin("Makro-feilsøker", &dbgOn, ImGuiWindowFlags_NoCollapse)) { ImGui::End(); return; }
  if (!sim || !sim->m) { ImGui::TextDisabled("Venter på simuleringen …"); ImGui::End(); return; }
  auto& m = *sim->m;
  int N = (int)m.tl.size();
  // knapper
  ImGui::PushFont(fIcon, 17);
  auto ib = [&](const char* ic, const char* tip, int kind) {
    ImGui::PushID(kind);
    bool c = ImGui::Button(ic, ImVec2(34 * scale, 30 * scale));
    ImGui::PopID();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) { ImGui::PushFont(fUi, 0); ImGui::SetTooltip("%s", tip); ImGui::PopFont(); }
    if (c) dbgStep(kind);
    ImGui::SameLine();
  };
  ib(IC_SKIP_BACK, "Til start", 6);
  ib(IC_STEP_BACK, "Én blokk tilbake (Shift+F10)", 3);
  ib(IC_ARROW_DOWN_TO_DOT, "Steg inn: neste blokk, også inn i underprogram (F11)", 0);
  ib(IC_REDO_DOT, "Steg over: neste blokk på samme nivå (F10)", 1);
  ib(IC_ARROW_UP_FROM_DOT, "Steg ut: tilbake til programmet som kalte (Shift+F11)", 2);
  ib(IC_TEXT_CURSOR_INPUT, "Kjør til linjen ved markøren", 4);
  ib(IC_FAST_FORWARD, "Fortsett til stoppunkt, endret overvåket verdi eller sant vilkår (F5)", 5);
  ImGui::PopFont();
  ImGui::NewLine();
  // posisjon og kallstakk
  int t = tpos;
  if (t <= 0) ImGui::TextDisabled("Ved start. Trykk F11 for første blokk.");
  else {
    int b = t - 1;
    std::string pn = progAt(m, b);
    ImGui::PushFont(fUiB, 0);
    ImGui::Text("Linje %d  ·  %s", m.tl[b] + 1, pn.c_str());
    ImGui::PopFont();
    ImGui::TextDisabled("Blokk %s av %s, nivå %d%s", thousands(t).c_str(), thousands(N).c_str(), m.tf[b], t >= N ? " (ferdig)" : "");
    // tekst på linjen
    for (auto& d : docs) if (d->id == m.td[b] && m.tl[b] < (int)d->text.lines.size()) {
      ImGui::PushFont(fMono, 0);
      ImGui::PushStyleColor(ImGuiCol_ChildBg, TH.curLine);
      ImGui::BeginChild("ln", ImVec2(0, ImGui::GetTextLineHeightWithSpacing() + 8 * scale), ImGuiChildFlags_Borders);
      ImGui::TextUnformatted(d->text.lines[m.tl[b]].c_str());
      ImGui::EndChild();
      ImGui::PopStyleColor();
      ImGui::PopFont();
    }
    if (m.tf[b] > 0) {
      ImGui::TextDisabled("Kallstakk");
      int lv = m.tf[b];
      for (int j = b - 1; j >= 0 && lv > 0; j--) {
        if (m.tf[j] < lv) {
          lv = m.tf[j];
          std::string s = "  " + progAt(m, j) + ", linje " + std::to_string(m.tl[j] + 1);
          ImGui::PushID(j);
          if (ImGui::Selectable(s.c_str())) { for (auto& d : docs) if (d->id == m.td[j]) gotoLine(m.tl[j], d.get()); }
          ImGui::PopID();
        }
      }
    }
  }
  if (!dbgMsg.empty()) { ImGui::PushStyleColor(ImGuiCol_Text, TH.acc); ImGui::TextWrapped("%s", dbgMsg.c_str()); ImGui::PopStyleColor(); }
  ImGui::Separator();
  // overvåking
  ImGui::PushFont(fUiB, 0); ImGui::TextUnformatted("Overvåk"); ImGui::PopFont();
  ImGui::SameLine(); ImGui::TextDisabled("(variabel eller uttrykk, f.eks. #100 eller #1*2+#2)");
  int del = -1;
  if (ImGui::BeginTable("w", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
    ImGui::TableSetupColumn("Uttrykk", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Verdi", ImGuiTableColumnFlags_WidthFixed, 100 * scale);
    ImGui::TableSetupColumn("Før", ImGuiTableColumnFlags_WidthFixed, 80 * scale);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 26 * scale);
    ImGui::TableHeadersRow();
    for (size_t i = 0; i < O.watches.size(); i++) {
      Expr x = compile(O.watches[i]);
      double v = NIL, p = NIL;
      bool ok = evalAt(x, m, t, v), pk = t > 0 && evalAt(x, m, t - 1, p);
      bool changed = t > 0 && (ok != pk || (ok && !(isNil(v) && isNil(p)) && v != p));
      ImGui::TableNextRow();
      ImGui::PushID((int)i);
      ImGui::TableNextColumn(); ImGui::PushFont(fMono, 0); ImGui::TextUnformatted(O.watches[i].c_str()); ImGui::PopFont();
      ImGui::TableNextColumn();
      if (!x.b) ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(TH.err), "%s", x.err.c_str());
      else if (changed) ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(TH.acc), "%s", showV(ok, v).c_str());
      else ImGui::TextUnformatted(showV(ok, v).c_str());
      ImGui::TableNextColumn(); ImGui::TextDisabled("%s", t > 0 ? showV(pk, p).c_str() : "");
      ImGui::TableNextColumn();
      ImGui::PushFont(fIcon, 14);
      if (ImGui::SmallButton(IC_X)) del = (int)i;
      ImGui::PopFont();
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  if (del >= 0) { O.watches.erase(O.watches.begin() + del); saveSettings(); }
  ImGui::SetNextItemWidth(-70 * scale);
  bool add = ImGui::InputTextWithHint("##wn", "#100", &watchNew, ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::SameLine();
  if ((ImGui::Button("Legg til") || add) && !trim(watchNew).empty()) { O.watches.push_back(trim(watchNew)); watchNew.clear(); saveSettings(); }
  ImGui::TextDisabled("Fortsett (F5) stopper når en overvåket verdi endrer seg.");
  ImGui::Separator();
  // vilkår
  if (ImGui::Checkbox("Stopp når", &O.dbgCondOn)) saveSettings();
  ImGui::SameLine();
  ImGui::SetNextItemWidth(-1);
  if (ImGui::InputTextWithHint("##cond", "#1 GT 10 AND #100 EQ 0", &O.dbgCond)) {}
  if (ImGui::IsItemDeactivatedAfterEdit()) saveSettings();
  if (O.dbgCondOn && !trim(O.dbgCond).empty()) { Expr c = compile(O.dbgCond); if (!c.b) ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(TH.err), "%s", c.err.c_str()); }
  ImGui::Separator();
  // kalkulator
  ImGui::PushFont(fUiB, 0); ImGui::TextUnformatted("Regn ut"); ImGui::PopFont();
  ImGui::SetNextItemWidth(-70 * scale);
  bool go = ImGui::InputTextWithHint("##calc", "SQRT[#1*#1+#2*#2]", &calcQ, ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::SameLine();
  if (ImGui::Button("=") || go) {
    Expr x = compile(calcQ);
    double v;
    calcR = !x.b ? x.err : evalAt(x, m, t, v) ? (isNil(v) ? "tom (#0)" : fmt(v, 6)) : "kan ikke regnes ut";
  }
  if (!calcR.empty()) { ImGui::PushFont(fMono, 0); ImGui::TextUnformatted(("= " + calcR).c_str()); ImGui::PopFont(); }
  ImGui::TextDisabled("Verdiene gjelder etter linjen over. Lokale #1–#33 hører til programmet\nsom kjører.");
  ImGui::End();
}

/* ---------- Kodesnutter ---------- */
json App::defaultSnippets() const {
  return json::array({
      {{"name", "Sikker start"}, {"ctl", "maz"}, {"text", "G21G90G40G80G49\nG69G18\nG0G53X0.Y0.\nG53Z0."}},
      {{"name", "Dreieverktøy"}, {"ctl", "maz"}, {"text", "( OPERASJON: DREIING )\nG90G40G80\nT001.01M6\nG0B0.\nG54\nM202\nG97S500M203\nG18\nG0X100.Z5."}},
      {{"name", "Freseverktøy"}, {"ctl", "maz"}, {"text", "( OPERASJON: FRESING )\nG90G40G80\nT001.01M6\nG54\nM200\nG97S3000M3\nG17\nG0X0.Y0.Z50."}},
      {{"name", "Parker og avslutt"}, {"ctl", "maz"}, {"text", "M5\nM205\nG0G53X0.Y0.\nG53Z0.\nM30"}},
      {{"name", "Sikker start"}, {"ctl", "ntx"}, {"text", "G21 G90 G40 G80 G49\nG18\nG53 X0. Y0.\nG53 Z0."}},
      {{"name", "Parker og avslutt"}, {"ctl", "ntx"}, {"text", "M5\nG53 X0. Y0.\nG53 Z0.\nM30"}},
      {{"name", "Sikker start"}, {"ctl", "fl"}, {"text", "G21 G40 G80 G97 G99\nG28 U0.\nG28 W0."}},
      {{"name", "Programslutt"}, {"ctl", "fl"}, {"text", "M5\nM9\nG28 U0.\nG28 W0.\nM30"}},
      {{"name", "Operasjonskommentar"}, {"ctl", ""}, {"text", "( ------------------------------ )\n( OPERASJON: )\n( ------------------------------ )"}},
      {{"name", "Valgfri stopp"}, {"ctl", ""}, {"text", "M1"}},
  });
}
void App::insertSnippet(const std::string& text) {
  Document* d = cur();
  if (!d) return;
  auto& e = ed();
  int line = e.cur.line;
  std::string t = text;
  t.erase(std::remove(t.begin(), t.end(), '\r'), t.end());
  bool emptyLine = trim(d->text.lines[line]).empty();
  if (emptyLine) { e.selectRange({line, 0}, {line, (int)d->text.lines[line].size()}); e.insert(t); }
  else { e.setCursor({line, 0}); e.insert(t + "\n"); }
  changed(d);
  msg("Satt inn kodesnutt");
}
void App::snipMenu() {
  if (!O.snippets.is_array() || O.snippets.empty()) O.snippets = defaultSnippets();
  Document* d = cur();
  std::string c = d ? d->ctl : "";
  bool any = false;
  for (auto& s : O.snippets) {
    std::string sc = s.value("ctl", "");
    if (!sc.empty() && sc != c) continue;
    any = true;
    std::string nm = s.value("name", "?");
    if (ImGui::MenuItem(nm.c_str(), sc.empty() ? "alle" : nullptr)) insertSnippet(s.value("text", ""));
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) { ImGui::BeginTooltip(); ImGui::PushFont(fMono, 0); ImGui::TextUnformatted(s.value("text", "").c_str()); ImGui::PopFont(); ImGui::EndTooltip(); }
  }
  if (!any) ImGui::TextDisabled("Ingen snutter for denne maskinen");
  ImGui::Separator();
  if (ImGui::MenuItem("Lagre merket kode som snutt …", nullptr, false, ed().hasSel())) openDlg("snip", {{"new", ed().selText()}});
  if (ImGui::MenuItem("Rediger snutter …")) openDlg("snip");
}
void App::snipDlg() {
  bool open = dlgState.value("_o", true);
  dlgState["_o"] = false;
  if (!O.snippets.is_array() || O.snippets.empty()) O.snippets = defaultSnippets();
  static int sel = 0;
  static std::string nm, ctl, txt;
  auto loadSel = [&] {
    if (sel >= 0 && sel < (int)O.snippets.size()) { nm = O.snippets[sel].value("name", ""); ctl = O.snippets[sel].value("ctl", ""); txt = O.snippets[sel].value("text", ""); }
  };
  if (open) {
    ImGui::OpenPopup("Kodesnutter");
    if (dlgState.contains("new")) {
      O.snippets.push_back({{"name", "Ny snutt"}, {"ctl", cur() ? cur()->ctl : ""}, {"text", dlgState["new"].get<std::string>()}});
      sel = (int)O.snippets.size() - 1; saveSettings();
    }
    sel = std::max(0, std::min(sel, (int)O.snippets.size() - 1));
    loadSel();
  }
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSize(ImVec2(780 * scale, 520 * scale), ImGuiCond_Appearing);
  if (!ImGui::BeginPopupModal("Kodesnutter", nullptr, ImGuiWindowFlags_NoSavedSettings)) return;
  float H = ImGui::GetContentRegionAvail().y - 44 * scale;
  ImGui::BeginChild("l", ImVec2(250 * scale, H), ImGuiChildFlags_Borders);
  static const char* CN[5][2] = {{"", "Alle maskiner"}, {"maz", "Mazak Integrex"}, {"ntx", "DMG Mori NTX"}, {"fl", "Fanuc dreiebenk"}, {"qt", "Mazak QuickTurn"}};
  for (int i = 0; i < (int)O.snippets.size(); i++) {
    std::string c = O.snippets[i].value("ctl", "");
    std::string lb = O.snippets[i].value("name", "?");
    for (auto& x : CN) if (c == x[0] && !c.empty()) lb += std::string("  ·  ") + x[1];
    ImGui::PushID(i);
    if (ImGui::Selectable(lb.c_str(), sel == i)) { sel = i; loadSel(); }
    ImGui::PopID();
  }
  ImGui::EndChild();
  ImGui::SameLine();
  ImGui::BeginChild("r", ImVec2(0, H));
  bool ch = false;
  if (sel >= 0 && sel < (int)O.snippets.size()) {
    ImGui::TextDisabled("Navn"); ImGui::SetNextItemWidth(-1); ch |= ImGui::InputText("##nm", &nm);
    ImGui::TextDisabled("Maskin");
    std::string cl = "Alle maskiner";
    for (auto& x : CN) if (ctl == x[0]) cl = x[1];
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##c", cl.c_str())) { for (auto& x : CN) if (ImGui::Selectable(x[1], ctl == x[0])) { ctl = x[0]; ch = true; } ImGui::EndCombo(); }
    ImGui::TextDisabled("Kode");
    ImGui::PushFont(fMono, 0);
    ch |= ImGui::InputTextMultiline("##t", &txt, ImVec2(-1, ImGui::GetContentRegionAvail().y), ImGuiInputTextFlags_AllowTabInput);
    ImGui::PopFont();
    if (ch) { O.snippets[sel] = {{"name", nm}, {"ctl", ctl}, {"text", txt}}; }
    if (ImGui::IsItemDeactivatedAfterEdit()) saveSettings();
  }
  ImGui::EndChild();
  if (ImGui::Button("Ny")) { O.snippets.push_back({{"name", "Ny snutt"}, {"ctl", cur() ? cur()->ctl : ""}, {"text", ""}}); sel = (int)O.snippets.size() - 1; loadSel(); saveSettings(); }
  ImGui::SameLine();
  if (ImGui::Button("Slett") && sel >= 0 && sel < (int)O.snippets.size()) { O.snippets.erase(O.snippets.begin() + sel); sel = std::max(0, sel - 1); loadSel(); saveSettings(); }
  ImGui::SameLine();
  if (ImGui::Button("Sett inn") && sel >= 0 && sel < (int)O.snippets.size()) { saveSettings(); ImGui::CloseCurrentPopup(); dlg.clear(); insertSnippet(txt); ImGui::EndPopup(); return; }
  ImGui::SameLine();
  if (ImGui::Button("Gjenopprett standard")) { O.snippets = defaultSnippets(); sel = 0; loadSel(); saveSettings(); }
  ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - 70 * scale);
  if (ImGui::Button("Lukk", ImVec2(70 * scale, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { saveSettings(); ImGui::CloseCurrentPopup(); dlg.clear(); }
  ImGui::EndPopup();
}

/* ---------- Historikk ---------- */
std::string App::histDir(const Document* d) const {
  if (!d || d->path.empty()) return "";
  uint32_t h = 2166136261u;
  for (unsigned char c : d->path) { h ^= c; h *= 16777619u; }
  std::string base = files::baseName(d->path), s;
  for (char c : base) s += (isAlpha(c) || isDig(c) || c == '-' || c == '_' || c == '.' || (unsigned char)c >= 0x80) ? c : '_';
  char hx[12]; std::snprintf(hx, sizeof hx, "%08x", h);
  return cfgDir + "/historikk/" + s + "-" + hx;
}
namespace {
std::vector<fs::path> versions(const std::string& dir) {
  std::vector<fs::path> v;
  std::error_code ec;
  if (dir.empty() || !fs::is_directory(u8p(dir), ec)) return v;
  for (auto& e : fs::directory_iterator(u8p(dir), ec)) if (e.is_regular_file(ec) && e.path().extension() == ".nc") v.push_back(e.path());
  std::sort(v.begin(), v.end());
  return v;
}
}  // namespace
void App::histSave(Document* d, const std::string& content, bool before) {
  std::string dir = histDir(d);
  if (dir.empty()) return;
  auto v = versions(dir);
  if (!v.empty()) { std::string last; if (files::read(p8(v.back()), last) && last == content) return; }
  std::error_code ec;
  fs::create_directories(u8p(dir), ec);
  std::time_t now = std::time(nullptr);
  if (before) { int64_t mt = files::mtime(d->path); if (mt > 0) now = (std::time_t)mt; }
  char b[40];
  std::strftime(b, sizeof b, "%Y%m%d-%H%M%S", std::localtime(&now));
  std::string name = std::string(b) + (before ? "-0" : "-1");
  std::string path = dir + "/" + name + ".nc";
  for (int k = 2; files::exists(path); k++) path = dir + "/" + name + "-" + std::to_string(k) + ".nc";
  files::writeAtomic(path, content);
  v = versions(dir);
  for (int i = 0; i + O.histKeep < (int)v.size(); i++) fs::remove(v[i], ec);
}
void App::histDlg() {
  bool open = dlgState.value("_o", true);
  dlgState["_o"] = false;
  Document* d = cur();
  if (open) ImGui::OpenPopup("Historikk");
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSize(ImVec2(720 * scale, 520 * scale), ImGuiCond_Appearing);
  if (!ImGui::BeginPopupModal("Historikk", nullptr, ImGuiWindowFlags_NoSavedSettings)) return;
  auto close = [&] { ImGui::CloseCurrentPopup(); dlg.clear(); };
  std::string dir = histDir(d);
  ImGui::PushTextWrapPos(0);
  if (dir.empty()) ImGui::TextUnformatted("Programmet er ikke lagret ennå. Historikken starter første gang du lagrer.");
  else ImGui::TextUnformatted(("Hver lagring av " + d->name + " tas vare på (de siste " + std::to_string(O.histKeep) + "). Er filen endret utenfor editoren, tas den versjonen også vare på før lagring.").c_str());
  ImGui::PopTextWrapPos();
  static std::string cacheDir; static long long cacheVer = -1; static size_t cacheN = 0;
  struct V { fs::path p; std::string when; int lines = 0; long long bytes = 0; int ch = 0; bool orig = false; };
  static std::vector<V> rows;
  auto vs = versions(dir);
  if (cacheDir != dir || cacheVer != d->text.ver || cacheN != vs.size() || open) {
    cacheDir = dir; cacheVer = d->text.ver; cacheN = vs.size();
    rows.clear();
    for (auto it = vs.rbegin(); it != vs.rend(); ++it) {
      V r; r.p = *it;
      std::string n = p8(it->stem());
      if (n.size() >= 15) r.when = n.substr(6, 2) + "." + n.substr(4, 2) + "." + n.substr(0, 4) + " " + n.substr(9, 2) + ":" + n.substr(11, 2) + ":" + n.substr(13, 2);
      r.orig = n.size() >= 17 && n.substr(15, 2) == "-0";
      std::string t;
      if (files::read(p8(*it), t)) {
        if (!validUtf8(t)) t = latin1ToUtf8(t);
        auto ls = splitLines(t);
        r.lines = (int)ls.size(); r.bytes = (long long)t.size();
        auto df = diff(ls, d->text.lines);
        for (auto& b : df) r.ch += std::max(b[1] - b[0], b[3] - b[2]);
      }
      rows.push_back(r);
    }
  }
  int act2 = -1, what = 0;
  if (ImGui::BeginTable("h", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH, ImVec2(0, ImGui::GetContentRegionAvail().y - 44 * scale))) {
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Lagret", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Linjer", ImGuiTableColumnFlags_WidthFixed, 70 * scale);
    ImGui::TableSetupColumn("Ulikt nå", ImGuiTableColumnFlags_WidthFixed, 90 * scale);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 110 * scale);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 110 * scale);
    ImGui::TableHeadersRow();
    for (int i = 0; i < (int)rows.size(); i++) {
      auto& r = rows[i];
      ImGui::TableNextRow();
      ImGui::PushID(i);
      ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted((r.when + (r.orig ? "  (filen før lagring)" : "")).c_str());
      ImGui::TableNextColumn(); ImGui::Text("%s", thousands(r.lines).c_str());
      ImGui::TableNextColumn(); if (r.ch) ImGui::Text("%d %s", r.ch, r.ch == 1 ? "linje" : "linjer"); else ImGui::TextDisabled("lik");
      ImGui::TableNextColumn(); if (ImGui::Button("Sammenlign", ImVec2(-1, 0))) { act2 = i; what = 1; }
      ImGui::TableNextColumn(); if (ImGui::Button("Gjenopprett", ImVec2(-1, 0))) { act2 = i; what = 2; }
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  if (rows.empty() && !dir.empty()) ImGui::TextDisabled("Ingen lagrede versjoner ennå.");
  if (act2 >= 0) {
    std::string t;
    if (files::read(p8(rows[act2].p), t)) {
      if (!validUtf8(t)) t = latin1ToUtf8(t);
      if (what == 1) {
        Document* src = d;
        Document* v = addDoc(d->name + " (" + rows[act2].when + ")", t, "", "utf8", "", d->ctl);
        if (v) {
          v->text.markClean();
          setSplit(true);
          show(0, src); show(1, v); act = 0;
          close(); ImGui::EndPopup();
          startCmp();
          return;
        }
      } else {
        auto ls = splitLines(t);
        d->text.replaceAll(ls, ed().cur);
        changed(d);
        msg("Gjenopprettet versjonen fra " + rows[act2].when + ". Angre med Ctrl+Z.");
        close();
      }
    }
  }
  if (!dir.empty() && ImGui::Button("Åpne mappen")) { std::error_code ec; fs::create_directories(u8p(dir), ec); openExternal(dir); }
  ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - 70 * scale);
  if (ImGui::Button("Lukk", ImVec2(70 * scale, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
  ImGui::EndPopup();
}

/* ---------- Jobbinfo ---------- */
namespace {
const char* JF[8][2] = {{"kunde", "Kunde"}, {"tegning", "Tegningsnummer"}, {"rev", "Revisjon"}, {"ordre", "Ordre / jobb"}, {"antall", "Antall"}, {"materiale", "Materiale"}, {"programmerer", "Programmerer"}, {"merknad", "Merknad"}};
}
void App::loadJobs() {
  if (jobsLoaded) return;
  jobsLoaded = true;
  std::string t;
  if (files::read(cfgDir + "/jobbinfo.json", t)) { jobs = json::parse(t, nullptr, false); if (!jobs.is_object()) jobs = json::object(); }
  else jobs = json::object();
}
void App::saveJobs() { files::writeAtomic(cfgDir + "/jobbinfo.json", jobs.dump(1)); }
std::string App::jobKey(const Document* d) const { return d->path.empty() ? "navn:" + d->name : d->path; }
void App::jobDlg() {
  bool open = dlgState.value("_o", true);
  dlgState["_o"] = false;
  loadJobs();
  Document* d = cur();
  static json J;
  if (open) {
    ImGui::OpenPopup("Jobbinfo");
    J = jobs.contains(jobKey(d)) && jobs[jobKey(d)].is_object() ? jobs[jobKey(d)] : json::object();
  }
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSize(ImVec2(560 * scale, 0), ImGuiCond_Appearing);
  if (!ImGui::BeginPopupModal("Jobbinfo", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize)) return;
  ImGui::TextDisabled("%s", d->name.c_str());
  ImGui::TextDisabled("Vises på oppsettarket. Lagres i innstillingene, ikke i NC-filen.");
  ImGui::Spacing();
  for (auto& f : JF) {
    std::string v = J.contains(f[0]) && J[f[0]].is_string() ? J[f[0]].get<std::string>() : "";
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(f[1]);
    ImGui::SameLine(150 * scale);
    ImGui::SetNextItemWidth(380 * scale);
    bool c = std::strcmp(f[0], "merknad") == 0 ? ImGui::InputTextMultiline((std::string("##") + f[0]).c_str(), &v, ImVec2(380 * scale, 70 * scale)) : ImGui::InputText((std::string("##") + f[0]).c_str(), &v);
    if (c) J[f[0]] = v;
  }
  if (ImGui::Button("Hent fra programmet")) {
    // tittel (kommentar på O-linjen) som tegningsnummer, og REV
    if (sim && sim->ana && sim->ana->ix && !sim->ana->ix->progs.empty()) {
      std::string t = trim(sim->ana->ix->progs[0].title);
      std::smatch m;
      static const std::regex rev("\\bREV\\.?\\s*([A-Z0-9-]+)", std::regex::icase);
      if (std::regex_search(t, m, rev)) { J["rev"] = m[1].str(); t = trim(t.substr(0, m.position(0))); }
      static const std::regex ext("\\.(EIA|NC|TXT|MIN)$", std::regex::icase);
      t = trim(std::regex_replace(t, ext, ""));
      if (!t.empty()) J["tegning"] = t;
    }
  }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Tegningsnummer og revisjon fra kommentaren på O-linjen");
  ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - 160 * scale);
  if (ImGui::Button("Avbryt", ImVec2(75 * scale, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { ImGui::CloseCurrentPopup(); dlg.clear(); }
  ImGui::SameLine();
  if (ImGui::Button("Lagre", ImVec2(75 * scale, 0))) {
    json clean = json::object();
    for (auto& [k, v] : J.items()) if (v.is_string() && !trim(v.get<std::string>()).empty()) clean[k] = v;
    if (clean.empty()) jobs.erase(jobKey(d)); else jobs[jobKey(d)] = clean;
    saveJobs();
    ImGui::CloseCurrentPopup(); dlg.clear();
    msg("Jobbinfo lagret");
  }
  ImGui::EndPopup();
}
