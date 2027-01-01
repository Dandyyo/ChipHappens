#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cfloat>
#include <fstream>

#include "../../third_party/pfd/portable-file-dialogs.h"
#include "app.h"
#include "files.h"
#include "imgui_stdlib.h"
#include "lang.h"
#include "theme.h"
#include "../engine/i18n.h"

using namespace nc;
std::string ctlName(const std::string& c);

void App::openDlg(const std::string& name, json st) { dlg = name; dlgState = std::move(st); dlgState["_open"] = true; dlgState["_o"] = true; }

namespace {
// Syklusveiviser: bygg kode av verdier, les verdier fra kode og finn syklus ved markøren
std::string numF(const std::string& v0, const json& f) {
  std::string s = trim(v0);
  for (auto& c : s) if (c == ',') c = '.';
  const json& o = f["o"];
  if (s.empty() || o.value("t", 0)) return s;
  char* e = nullptr;
  double d = std::strtod(s.c_str(), &e);
  if (e && *e == 0) { if (o.value("i", 0)) return std::to_string((long long)std::llround(d)); return s.find('.') != std::string::npos ? s : s + "."; }
  return s;
}
struct Built { std::string code; std::vector<std::string> err; };
Built buildCycle(const json& c, const std::map<std::string, std::string>& v) {
  Built r;
  std::vector<std::string> out;
  std::string g = c["g"];
  int li = 0;
  for (auto& ln : c["lines"]) {
    std::vector<std::string> parts;
    std::string pkA, pkS; int pkIdx = -1;
    bool fixG = false, nG = false;
    for (auto& f : ln) { auto& o = f["o"]; if (o.value("fix", 0) && f["def"].get<std::string>().rfind("G", 0) == 0) fixG = true; if (f["a"] == "G" && o.value("n", 0)) nG = true; }
    if (li == 0 && !fixG && !nG) parts.push_back(g);
    else if (li > 0 && g != "G130" && g != "G148") parts.push_back(g);
    if (g == "G130" && li == 1) parts.push_back("G130");
    if (g == "G148" && li == 0) parts.push_back("G148");
    for (auto& f : ln) {
      auto& o = f["o"];
      std::string id = std::to_string(li) + f["id"].get<std::string>();
      std::string raw = o.value("fix", 0) ? f["def"].get<std::string>() : (v.count(id) ? v.at(id) : "");
      if (o.value("r", 0) && trim(raw).empty()) r.err.push_back(tr(f["name"].get<std::string>()));
      if (trim(raw).empty()) continue;
      if (o.value("k", 0)) {
        if (pkIdx < 0) { pkA = f["a"]; parts.push_back(""); pkIdx = (int)parts.size() - 1; }
        std::string x = trim(raw);
        for (auto& ch : x) if (ch == ',') ch = '.';
        long long n = std::llround(std::strtod(x.c_str(), nullptr));
        std::string s2 = std::to_string(n);
        while (s2.size() < 2) s2 = "0" + s2;
        pkS += s2;
        continue;
      }
      if (o.value("glue", 0)) { parts.back() += numF(raw, f); continue; }
      if (o.value("br", 0)) { std::string u = upper(raw); u.erase(std::remove_if(u.begin(), u.end(), [](char ch) { return ch == '[' || ch == ']' || ch == '(' || ch == ')'; }), u.end()); parts.push_back("[" + u + "]"); continue; }
      parts.push_back(o.value("n", 0) ? raw : f["a"].get<std::string>() + numF(raw, f));
    }
    if (pkIdx >= 0) parts[pkIdx] = pkA + pkS;
    out.push_back(join(parts, " "));
    li++;
  }
  if (!c["body"].get<std::string>().empty()) out.push_back(c["body"]);
  std::string after = c["after"];
  if (!after.empty()) {
    auto p = after.find("{ax}");
    if (p != std::string::npos) { std::string ax = v.count("0ax") ? v.at("0ax") : "C"; after.replace(p, 4, ax.empty() ? "C" : ax); }
    out.push_back(after);
  }
  r.code = join(out, "\n");
  return r;
}
std::map<std::string, std::string> readCycle(const json& c, const std::vector<std::string>& lines) {
  std::map<std::string, std::string> v;
  int li = 0;
  for (auto& ln : c["lines"]) {
    if (li >= (int)lines.size()) break;
    const std::string& t = lines[li];
    auto bp = parse(t);
    std::set<int> used;
    for (auto& f : ln) {
      auto& o = f["o"];
      std::string id = std::to_string(li) + f["id"].get<std::string>();
      if (o.value("fix", 0) || o.value("k", 0) || o.value("glue", 0) || o.value("br", 0)) continue;
      if (o.value("n", 0)) {
        if (o.contains("s")) {
          std::string tt = upper(t); tt.erase(std::remove(tt.begin(), tt.end(), ' '), tt.end());
          for (auto& s : o["s"]) { std::string x = s[0]; std::string xx = x; xx.erase(std::remove(xx.begin(), xx.end(), ' '), xx.end()); if (!x.empty() && tt.find(xx) != std::string::npos) { v[id] = x; break; } }
        }
        continue;
      }
      std::string a = f["a"];
      for (int i = 0; i < (int)bp->st.words.size(); i++) {
        auto& w = bp->st.words[i];
        if (w.comma || a.empty() || w.L != a[0] || used.count(i)) continue;
        used.insert(i);
        v[id] = trim(t.substr(w.s + 1, w.e - w.s - 1));
        break;
      }
    }
    std::vector<const json*> pk;
    for (auto& f : ln) if (f["o"].value("k", 0)) pk.push_back(&f);
    if (!pk.empty()) {
      for (auto& w : bp->st.words) if (!w.comma && w.L == (*pk[0])["a"].get<std::string>()[0]) {
        std::string s = trim(t.substr(w.s + 1, w.e - w.s - 1));
        while (s.size() < pk.size() * 2) s = "0" + s;
        for (size_t k = 0; k < pk.size(); k++) v[std::to_string(li) + (*pk[k])["id"].get<std::string>()] = std::to_string(std::atoi(s.substr(k * 2, 2).c_str()));
        break;
      }
    }
    if (c["g"] == "G07.1") {
      std::string u = upper(t);
      auto p = u.find("G07.1"); if (p == std::string::npos) p = u.find("G7.1");
      if (p != std::string::npos) {
        size_t k = u.find('.', p) + 2;
        while (k < u.size() && u[k] == ' ') k++;
        if (k < u.size() && (u[k] == 'C' || u[k] == 'U')) { v["0ax"] = std::string(1, u[k]); size_t e = k + 1; while (e < u.size() && (isDig(u[e]) || u[e] == '.')) e++; v["0rr"] = u.substr(k + 1, e - k - 1); }
      }
    }
    if (c["g"] == "G140") { auto a = t.find('['), b = t.find(']'); if (a != std::string::npos && b != std::string::npos && b > a) v["0txt"] = t.substr(a + 1, b - a - 1); }
    li++;
  }
  return v;
}
struct AtHit { const json* c; int s, n; };
std::optional<AtHit> cycleAt(const json& C, const std::vector<std::string>& lines, int i) {
  auto has = [](const std::string& t, const std::string& g) { auto b = parse(t); double v = std::strtod(g.c_str() + 1, nullptr); return b->hasG(g10(v)); };
  for (auto& c : C) {
    int n = (int)c["lines"].size();
    if (!n) continue;
    std::string g = c["g"];
    for (int s = std::max(0, i - n + 1); s <= i; s++) {
      if (s + n > (int)lines.size()) continue;
      if (g == "G130") { if (has(lines[s + 1], "G130")) return AtHit{&c, s, n}; continue; }
      if (g == "G148") { if (has(lines[s], "G148")) return AtHit{&c, s, n}; continue; }
      if (g == "G12") { auto b = parse(lines[s]); if ((b->hasG(120) || b->hasG(130)) && upper(strip(lines[s]).code).find('I') != std::string::npos) return AtHit{&c, s, n}; continue; }
      bool all = true;
      for (int k = 0; k < n; k++) if (!has(lines[s + k], g)) all = false;
      if (all) {
        bool hp = n == 1;
        if (!hp) { auto b = parse(lines[s + n - 1]); hp = b->word('P') != nullptr; }
        if (hp) return AtHit{&c, s, n};
      }
    }
  }
  return std::nullopt;
}
bool field(const char* label, std::string& v, const char* hint = nullptr, float w = -1) {
  ImGui::TextUnformatted(label);
  ImGui::SetNextItemWidth(w);
  bool r = ImGui::InputText((std::string("##") + label).c_str(), &v);
  if (hint) { ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", hint); ImGui::PopTextWrapPos(); }
  return r;
}
bool numField(const char* label, double& v, const char* hint = nullptr, const char* fmtS = "%.3f") {
  ImGui::TextUnformatted(label);
  ImGui::SetNextItemWidth(-1);
  bool r = ImGui::InputDouble((std::string("##") + label).c_str(), &v, 0, 0, fmtS);
  if (hint) { ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", hint); ImGui::PopTextWrapPos(); }
  return r;
}
bool beginDlg(const char* title, bool& open, float w) {
  if (open) { ImGui::OpenPopup(title); open = false; }
  ImVec2 c = ImGui::GetMainViewport()->GetCenter();
  ImGui::SetNextWindowPos(c, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0), ImVec2(w, ImGui::GetIO().DisplaySize.y * 0.9f));
  return ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
}
bool priBtn(const char* l) {
  ImGui::PushStyleColor(ImGuiCol_Button, TH.ch); ImGui::PushStyleColor(ImGuiCol_Text, TH.chi); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, TH.chh);
  bool r = ImGui::Button(l);
  ImGui::PopStyleColor(3);
  return r;
}
}  // namespace

void App::cycleDlg(const std::string& g) {
  json st;
  auto& C = data["cycles"];
  int ci = 0, hs = -1;
  std::map<std::string, std::string> vals;
  if (g.empty()) {
    auto hit = cycleAt(C, cur()->text.lines, ed().cur.line);
    if (hit) {
      for (size_t i = 0; i < C.size(); i++) if (&C[i] == hit->c) ci = (int)i;
      hs = hit->s;
      std::vector<std::string> seg(cur()->text.lines.begin() + hit->s, cur()->text.lines.begin() + hit->s + hit->n);
      vals = readCycle(*hit->c, seg);
    }
  } else for (size_t i = 0; i < C.size(); i++) if (C[i]["g"] == g) ci = (int)i;
  // standardverdier
  int li = 0;
  for (auto& ln : C[ci]["lines"]) { for (auto& f : ln) { std::string id = std::to_string(li) + f["id"].get<std::string>(); if (!vals.count(id)) vals[id] = f["def"]; } li++; }
  st["ci"] = ci; st["hit"] = hs; st["hitCi"] = hs >= 0 ? ci : -1; st["v"] = vals;
  openDlg("cycle", st);
}

void App::dialogs() {
  if (dlg.empty()) return;
  bool open = dlgState.value("_open", false);
  dlgState["_open"] = false;
  auto close = [&] { ImGui::CloseCurrentPopup(); dlg.clear(); };
  float W = 520 * scale;
  auto& S = dlgState;
  if (dlg == "report") { reportDlg(); return; }
  if (dlg == "xform") { xformDlg(); return; }
  if (dlg == "toolr") { toolWin = true; dlg.clear(); ImGui::SetWindowFocus(tr("Verktøy i simuleringen")); return; }
  if (dlg == "snip") { snipDlg(); return; }
  if (dlg == "hist") { histDlg(); return; }
  if (dlg == "job") { jobDlg(); return; }
  if (dlg == "assist") { assistDlg(); return; }
  if (dlg == "sheet") { sheetDlg(); return; }
  if (dlg == "timeline") { timelineDlg(); return; }
  if (dlg == "dests") { destDlg(); return; }
  if (dlg == "send") { extern void sendDialog(App&); sendDialog(*this); return; }
  if (dlg == "save") {
    if (beginDlg(tr("Lagre endringer?"), open, W)) {
      Document* d = closeQueue.empty() ? nullptr : closeQueue.front();
      if (!d) { close(); ImGui::EndPopup(); return; }
      ImGui::TextWrapped(tr("%s har endringer som ikke er lagret."), d->name.c_str());
      ImGui::Spacing();
      bool next = false;
      if (priBtn(tr("Lagre"))) { if (save(d)) { if (!closingApp) removeDoc(d); next = true; } }
      ImGui::SameLine();
      if (ImGui::Button(tr("Ikke lagre"))) { if (closingApp) d->text.markClean(); else removeDoc(d); next = true; }  // ved avslutning: filen åpnes fra disken neste gang
      ImGui::SameLine();
      if (ImGui::Button(tr("Avbryt")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { stopClose(); close(); }
      if (next) {
        closeQueue.erase(closeQueue.begin());
        if (closeQueue.empty()) { close(); if (closingApp) quit = true; }
      }
      ImGui::EndPopup();
    }
  } else if (dlg == "conflict") {
    if (beginDlg(tr("Filen er endret"), open, W)) {
      Document* d = nullptr;
      for (auto& x : docs) if (x->id == S.value("doc", -1)) d = x.get();
      if (d) ImGui::TextWrapped(tr("%s er endret på disken av et annet program siden du åpnet den."), d->name.c_str());
      if (ImGui::Button(tr("Avbryt"))) { stopClose(); close(); }
      ImGui::SameLine();
      if (ImGui::Button(tr("Last inn fra disk")) && d) {
        std::string raw;
        if (files::read(d->path, raw)) { d->text.setText(decodeText(raw, d->enc)); d->mtime = files::mtime(d->path); changed(d); }
        close(); nextClose();
      }
      ImGui::SameLine();
      if (priBtn(tr("Overskriv")) && d) { d->mtime = -1; close(); if (save(d)) nextClose(); else stopClose(); }
      ImGui::EndPopup();
    }
  } else if (dlg == "rename") {
    if (beginDlg(tr("Gi nytt navn"), open, W)) {
      std::string n = S.value("n", "");
      if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
      bool ok = false;
      ImGui::SetNextItemWidth(-1);
      if (ImGui::InputText("##n", &n, ImGuiInputTextFlags_EnterReturnsTrue)) ok = true;
      S["n"] = n;
      if (ImGui::Button(tr("Avbryt"))) close();
      ImGui::SameLine();
      if ((priBtn(tr("Endre")) || ok) && !trim(n).empty()) {
        for (auto& x : docs) if (x->id == S.value("doc", -1)) { x->name = trim(n); x->path.clear(); x->text.setDirty(); }
        saveSession(); close();
      }
      ImGui::EndPopup();
    }
  } else if (dlg == "goto") {
    if (beginDlg(tr("Gå til"), open, W)) {
      std::string q = S.value("q", "");
      if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
      ImGui::SetNextItemWidth(-1);
      bool enter = ImGui::InputTextWithHint("##gq", tr("120, N100, T3, O9100 eller tekst"), &q, ImGuiInputTextFlags_EnterReturnsTrue);
      S["q"] = q;
      int sel = S.value("sel", 0);
      if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) sel++;
      if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) sel = std::max(0, sel - 1);
      std::string ql = lower(trim(q));
      std::vector<std::tuple<int, std::string, std::string>> L;
      bool num = !ql.empty() && std::all_of(ql.begin(), ql.end(), isDig);
      if (num) { int l = std::atoi(ql.c_str()) - 1; L.push_back({l, tr("Linje ") + ql, l >= 0 && l < (int)cur()->text.lines.size() ? cur()->text.lines[l] : ""}); }
      if (sim) {
        std::vector<std::pair<int, const Item*>> h;
        for (auto& i : sim->ana->items) {
          if (i.k == "wcs") continue;
          std::string t = lower(i.title);
          int r = t == ql ? 0 : startsWith(t, ql) ? 1 : containsI(t + " " + subText(i), ql) ? 2 : 9;
          if (r < 9 && (!ql.empty() || i.k == "tool" || i.k == "prog")) h.push_back({r, &i});
        }
        std::stable_sort(h.begin(), h.end(), [](auto& a, auto& b) { return a.first < b.first; });
        for (size_t k = 0; k < h.size() && k < 60; k++) L.push_back({h[k].second->line, h[k].second->title, h[k].second->sub});
      }
      sel = std::min(sel, std::max(0, (int)L.size() - 1));
      S["sel"] = sel;
      ImGui::BeginChild("gl", ImVec2(0, 340 * scale));
      int go = -1;
      for (int k = 0; k < (int)L.size(); k++) {
        auto& [l, t, s] = L[k];
        ImGui::PushID(k);
        if (ImGui::Selectable((tr("l. ") + std::to_string(l + 1) + "   " + t + "   " + s).c_str(), k == sel)) go = k;
        if (k == sel && ImGui::IsWindowAppearing()) ImGui::SetScrollHereY();
        ImGui::PopID();
      }
      if (L.empty()) ImGui::TextDisabled("%s", tr("Ingen treff"));
      ImGui::EndChild();
      if (enter && !L.empty()) go = sel;
      if (ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
      else if (go >= 0) { int l = std::get<0>(L[go]); close(); gotoLine(l); }
      ImGui::EndPopup();
    }
  } else if (dlg == "hint") {  // forslag ved markøren
    if (beginDlg(tr("Forslag"), open, W)) {
      const std::string& line = cur()->text.lines[ed().cur.line];
      int c = ed().cur.col, a = c;
      while (a > 0 && (isAlpha(line[a - 1]) || isDig(line[a - 1]) || line[a - 1] == '.' || line[a - 1] == '#')) a--;
      std::string q = upper(line.substr(a, c - a));
      std::vector<std::pair<std::string, std::string>> out;
      std::set<std::string> seen;
      if (sim && (q.empty() || q[0] == '#'))
        for (auto& [k, v] : sim->ana->vars) { std::string t = v.n.str ? "#<" + v.n.name + ">" : "#" + std::to_string(v.n.n); if (startsWith(t, q) && seen.insert(t).second) out.push_back({t, v.note.empty() ? varInfo(v.n, sim->m->ctl) : v.note}); }
      for (auto& g : data["ref"]) {
        if (!lang::fits(g["t"], cur()->ctl)) continue;
        for (auto& e : g["e"]) {
          std::string k = tr(e[0].get<std::string>());
          std::string k2 = k.size() > 2 && (k[0] == 'G' || k[0] == 'M') && k[1] == '0' ? k.substr(0, 1) + k.substr(2) : k;
          if (q.empty() || startsWith(upper(k2), q) || startsWith(upper(k), q)) { std::string ins = i18n::comments(e[3].get<std::string>()); if (seen.insert(ins + k).second) out.push_back({ins, k + " " + tr(e[1].get<std::string>())}); }
          if (out.size() > 80) break;
        }
      }
      int sel = S.value("sel", 0);
      if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) sel++;
      if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) sel = std::max(0, sel - 1);
      sel = std::min(sel, std::max(0, (int)out.size() - 1));
      S["sel"] = sel;
      ImGui::TextDisabled("%s", q.empty() ? tr("Alle koder") : (tr("Starter med ") + q).c_str());
      ImGui::BeginChild("hl", ImVec2(0, 320 * scale));
      int go = -1;
      for (int k = 0; k < (int)out.size(); k++) {
        ImGui::PushID(k);
        std::string first = out[k].first.substr(0, out[k].first.find('\n'));
        if (ImGui::Selectable((first + "   — " + out[k].second).c_str(), k == sel)) go = k;
        ImGui::PopID();
      }
      ImGui::EndChild();
      if (ImGui::IsKeyPressed(ImGuiKey_Enter) && !out.empty()) go = sel;
      if (ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
      else if (go >= 0) {
        close();
        ed().anchor = {ed().cur.line, a};
        ed().insert(out[go].first);
        changed(cur());
        ed().focused = true;
      }
      ImGui::EndPopup();
    }
  } else if (dlg == "settings") {
    static Settings T;
    static TimeCfg tc;
    static std::string tctl;
    if (open) { T = O; tctl = cur()->ctl; tc = O.tm(tctl); }
    if (beginDlg(tr("Innstillinger"), open, 640 * scale)) {
      ImGui::BeginChild("sc", ImVec2(0, std::min(620 * scale, ImGui::GetIO().DisplaySize.y * 0.72f)));
      if (ImGui::BeginTabBar("stb")) {
        if (ImGui::BeginTabItem(tr("Generelt"))) {
          ImGui::TextUnformatted("Språk / Language");  // likt på begge språk, så valget alltid kan finnes
          int lg = T.lang == "en" ? 1 : 0;
          ImGui::RadioButton("Norsk", &lg, 0); ImGui::SameLine(); ImGui::RadioButton("English", &lg, 1);
          T.lang = lg ? "en" : "nb";
          ImGui::TextUnformatted(tr("Maskin når programmet ikke avslører den"));
          ImGui::SetNextItemWidth(-1);
          std::string mn = T.mach == "auto" ? tr("Finn ut selv") : ctlName(T.mach);
          if (ImGui::BeginCombo("##mach", mn.c_str())) {
            if (ImGui::Selectable(tr("Finn ut selv"), T.mach == "auto")) T.mach = "auto";
            for (auto& c : machines()) if (ImGui::Selectable(tr(c.name), T.mach == c.id)) T.mach = c.id;
            ImGui::EndCombo();
          }
          ImGui::TextUnformatted(tr("Tall uten desimalpunkt"));
          int cv = T.calc ? 0 : 1;
          ImGui::RadioButton(tr("X100 = 100 mm"), &cv, 0); ImGui::SameLine(); ImGui::RadioButton(tr("X100 = 0,100 mm"), &cv, 1);
          T.calc = cv == 0;
          ImGui::TextDisabled("%s", tr("Velg det samme som maskinparameteren. Påvirker plottet, ikke koden."));
          ImGui::Checkbox(tr("Hopp over blokker med /"), &T.skip);
          ImGui::Checkbox(tr("G43.4 på Integrex: koordinatene følger delen"), &T.tcpT);
          ImGui::TextDisabled("%s", tr("Slå på hvis parameter F85 bit 2 er 0. Av betyr at C/U dreier delen under banen."));
          numField(tr("Referansepunkt X (radius)"), T.hx, tr("Maskinens nullpunkt sett fra delens nullpunkt. Brukes for G28, G30 og G53."));
          numField(tr("Referansepunkt Y"), T.hy);
          numField(tr("Referansepunkt Z"), T.hz);
          field(tr("Bakdokke på QuickTurn"), T.tail, tr("M-kode = frem eller tilbake. Kontroller mot maskinens M-kodeliste."));
          field(tr("Egne makrokoder"), T.links, tr("Koder som kaller makroer via parameter, f.eks. G100=9010, M6=9001."));
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Utseende"))) {
          ImGui::TextUnformatted(tr("Tema"));
          int th = T.theme == "light" ? 1 : T.theme == "dark" ? 2 : 0;
          ImGui::RadioButton(tr("Som systemet"), &th, 0); ImGui::SameLine(); ImGui::RadioButton(tr("Lyst"), &th, 1); ImGui::SameLine(); ImGui::RadioButton(tr("Mørkt"), &th, 2);
          T.theme = th == 1 ? "light" : th == 2 ? "dark" : "auto";
          ImGui::TextUnformatted(tr("Skriftstørrelse i koden"));
          ImGui::SetNextItemWidth(-1); ImGui::SliderFloat("##fs", &T.fs, 9, 32, "%.0f");
          ImGui::TextUnformatted(tr("Størrelse på hele vinduet"));
          ImGui::SetNextItemWidth(-1); ImGui::SliderFloat("##ui", &T.ui, 0.7f, 2.0f, "%.2f");
          ImGui::TextUnformatted(tr("Linjeskift i nye filer"));
          int e = T.eol == "lf" ? 1 : 0;
          ImGui::RadioButton(tr("CRLF (Windows, de fleste styringer)"), &e, 0); ImGui::SameLine(); ImGui::RadioButton("LF (Linux)", &e, 1);
          T.eol = e ? "lf" : "crlf";
          ImGui::TextDisabled(tr("Grafikk: %s"), plot.glInfo.c_str());
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Tidsberegning"))) {
          ImGui::TextUnformatted(tr("Maskin"));
          ImGui::SetNextItemWidth(-1);
          if (ImGui::BeginCombo("##tctl", ctlName(tctl).c_str())) {
            for (auto& c : machines()) if (ImGui::Selectable(tr(c.name), tctl == c.id)) { T.time[tctl] = tc; tctl = c.id; tc = T.tm(tctl); }
            ImGui::EndCombo();
          }
          ImGui::PushTextWrapPos(0);
          ImGui::TextDisabled(tr("Tiden regnes med akselerasjon, fart i hjørner, ilgang per akse og tid uten bevegelse. %s Still inn verdiene, eller bruk Kalibrer i Tidsrapport."), tr(machineDef(tctl).note));
          ImGui::PopTextWrapPos();
          if (ImGui::BeginTable("tt", 2, ImGuiTableFlags_SizingStretchSame)) {
            for (auto& f : TIME_FIELDS) {
              ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(tr(f.label));
              ImGui::TableNextColumn(); ImGui::SetNextItemWidth(-1); ImGui::InputDouble((std::string("##") + f.key).c_str(), &(tc.*f.p), 0, 0, f.fmt);
            }
            ImGui::EndTable();
          }
          if (ImGui::Button(tr("Tilbake til standardverdier"))) tc = timeDefaults(tctl);
          ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
      }
      ImGui::EndChild();
      ImGui::Separator();
      if (ImGui::Button(tr("Avbryt")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
      ImGui::SameLine();
      if (priBtn(tr("Lagre"))) {
        T.time[tctl] = tc;
        for (auto& t : T.time) t.second.fix();
        bool rel = T.mach != O.mach;
        auto keepRecent = O.recent;
        O = T;
        O.recent = keepRecent;
        if (O.lang != (i18n::en ? "en" : "nb")) setLang(O.lang);
        if (rel) for (auto& d : docs) if (d->autoCtl) setCtl(d.get(), detect(d->text.lines, O.mach));
        saveSettings(); applyTheme(); simCache.clear(); simOrder.clear(); refresh(true); close();
      }
      ImGui::EndPopup();
    }
  } else if (dlg == "lim") {
    static LimSet L; static std::string ctl, err;
    if (open) { ctl = cur()->ctl; L = O.lim.count(ctl) ? O.lim[ctl] : LimSet(); err.clear(); }
    if (beginDlg(tr("Endebegrensninger"), open, W)) {
      ImGui::TextUnformatted(tr("Maskin"));
      ImGui::SetNextItemWidth(-1);
      if (ImGui::BeginCombo("##lctl", ctlName(ctl).c_str())) {
        for (auto& c : machines()) if (ImGui::Selectable(tr(c.name), ctl == c.id)) { ctl = c.id; L = O.lim.count(ctl) ? O.lim[ctl] : LimSet(); }
        ImGui::EndCombo();
      }
      ImGui::TextDisabled(tr("Grensene lagres for hver maskin. Programmet som er åpent bruker %s."), ctlName(cur()->ctl).c_str());
      ImGui::Checkbox(tr("Kontroller endebegrensninger"), &L.on);
      int sys = L.sys == "m" ? 1 : 0;
      ImGui::RadioButton(tr("Arbeidskoordinater (som i programmet)"), &sys, 0); ImGui::RadioButton(tr("Maskinkoordinater (fra referansepunktet)"), &sys, 1);
      L.sys = sys ? "m" : "w";
      if (ImGui::BeginTable("lim", 3, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(tr("Akse"), 0, 1.3f); ImGui::TableSetupColumn(tr("Minimum")); ImGui::TableSetupColumn(tr("Maksimum"));
        ImGui::TableHeadersRow();
        const char* AN[5] = {tr("X (diameter)"), "Y", "Z", tr("B (grader)"), tr("C (grader)")};
        for (int k = 0; k < 5; k++) {
          ImGui::PushID(k);
          ImGui::TableNextRow(); ImGui::TableNextColumn();
          ImGui::Checkbox(AN[k], &L.ax[k]);
          ImGui::BeginDisabled(!L.ax[k]);
          ImGui::TableNextColumn(); ImGui::SetNextItemWidth(-1); ImGui::InputText("##lo", L.lo(k));
          ImGui::TableNextColumn(); ImGui::SetNextItemWidth(-1); ImGui::InputText("##hi", L.hi(k));
          ImGui::EndDisabled();
          ImGui::PopID();
        }
        ImGui::EndTable();
      }
      if (auto& q = machineDef(ctl).lim; !q.label.empty()) {
        if (ImGui::Button(tr(q.label))) { L.b0 = q.b0; L.b1 = q.b1; L.y0 = q.y0; L.y1 = q.y1; }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr(q.tip));
      }
      ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", tr("Hak av aksene som skal kontrolleres. Tomme felt har ingen grense. C regnes rundt: C370 er det samme som C10.")); ImGui::PopTextWrapPos();
      ImGui::PushTextWrapPos(0);
      ImGui::TextDisabled("%s", tr("Bevegelser utenfor grensene vises som feil i Kontroll og blir røde i plottet. I arbeidskoordinater hoppes G28, G30 og G53 over, fordi simulatoren ikke kjenner nullpunktet ditt."));
      if (!err.empty()) { ImGui::PushStyleColor(ImGuiCol_Text, TH.err); ImGui::TextUnformatted(err.c_str()); ImGui::PopStyleColor(); }
      ImGui::PopTextWrapPos();
      if (ImGui::Button(tr("Avbryt")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
      ImGui::SameLine();
      if (priBtn(tr("Lagre"))) {
        err.clear();
        auto norm = [&](std::string& s) {
          std::string t = trim(s);
          if (!t.empty() && std::string("XYZBCxyzbc").find(t[0]) != std::string::npos) t = trim(t.substr(1));
          if (t.size() > 2 && lower(t.substr(t.size() - 2)) == "mm") t = trim(t.substr(0, t.size() - 2));
          if (t.empty()) { s = ""; return true; }
          double v = parseNum(t);
          std::string chk = t; for (auto& c : chk) if (c == ',') c = '.';
          char* e = nullptr;
          std::string c2 = chk; size_t p; while ((p = c2.find("\xE2\x88\x92")) != std::string::npos) c2.replace(p, 3, "-"); while ((p = c2.find("\xE2\x80\x93")) != std::string::npos) c2.replace(p, 3, "-");
          std::strtod(c2.c_str(), &e);
          if (isNil(v) || (e && *e)) { err = tr("«") + s + tr("» er ikke et tall."); return false; }
          s = fmt(v, 6);
          return true;
        };
        bool ok = true, any = false;
        for (int k = 0; k < 5 && ok; k++) {
          ok = norm(*L.lo(k)) && norm(*L.hi(k));
          if (!ok || !L.ax[k]) continue;
          any = any || !L.lo(k)->empty() || !L.hi(k)->empty();
          if (!L.lo(k)->empty() && !L.hi(k)->empty() && parseNum(*L.lo(k)) >= parseNum(*L.hi(k))) { err = std::string(1, "XYZBC"[k]) + tr(": minimum må være mindre enn maksimum."); ok = false; }
        }
        if (ok) {
          O.lim[ctl] = L;
          saveSettings();
          msg(ctl != cur()->ctl ? tr("Grensene er lagret for ") + ctlName(ctl) + tr(". Programmet som er åpent bruker en annen maskin.") : !L.on || !any ? tr("Grensene er lagret, men ingen kontroll er slått på.") : tr("Grensene er lagret og brukes på programmet."), 9);
          refresh(); close();
        }
      }
      ImGui::EndPopup();
    }
  } else if (dlg == "stock") {
    static Stock s; static std::string err;
    if (open) {
      Document* d = cur();
      err.clear();
      if (d->stock) s = *d->stock;
      else if (sim && sim->m && guessStock(*sim->m, &tdefs).d > 0) {
        s = Stock();
        auto g = guessStock(*sim->m, &tdefs);
        s.d = g.d; s.l = g.l; s.z = g.z; s.sub = g.hasSub; s.subL = g.subL;
      } else {
        s = Stock();
        auto bb = sim ? sim->m->bounds() : std::nullopt;
        if (bb) {
          auto upc = [](double v) { return std::ceil(v - 1e-6); };
          s.d = upc(std::max({std::fabs(bb->lo[0]), bb->hi[0], std::fabs(bb->lo[1]), bb->hi[1]}) * 2) + 2;
          s.l = upc(std::max(0.0, -bb->lo[2])) + 5;
          s.z = bb->hi[2] > 0 && bb->hi[2] < 5 ? 1 : 0;
          s.x0 = std::floor(bb->lo[0]) - 2; s.x1 = upc(bb->hi[0]) + 2; s.y0 = std::floor(bb->lo[1]) - 2; s.y1 = upc(bb->hi[1]) + 2; s.z0 = std::floor(bb->lo[2]); s.z1 = 0;
        }
      }
    }
    if (beginDlg(tr("Emne i plottet"), open, W)) {
      ImGui::TextWrapped("%s", cur()->stock ? tr("Emnet vises i alle visninger. Med «Solid emne» på tas materialet bort etter hvert som verktøyene går.") : tr("Verdiene er foreslått ut fra banen. Rett dem til det virkelige emnet."));
      int t = s.cyl ? 0 : 1;
      ImGui::RadioButton(tr("Sylinder (rundt emne)"), &t, 0); ImGui::SameLine(); ImGui::RadioButton(tr("Blokk"), &t, 1);
      s.cyl = t == 0;
      ImGui::Checkbox(tr("Vis emnet"), &s.on);
      if (s.cyl) { numField(tr("Diameter"), s.d); numField(tr("Innerdiameter (rør)"), s.id, tr("0 for massivt emne.")); numField(tr("Lengde"), s.l); numField(tr("Z på forkanten"), s.z, tr("Emnet går fra denne Z og bakover (minus).")); }
      else { numField(tr("X fra"), s.x0); numField(tr("X til"), s.x1); numField(tr("Y fra"), s.y0); numField(tr("Y til"), s.y1); numField(tr("Z fra (bunn)"), s.z0); numField(tr("Z til (topp)"), s.z1); }
      bool hasSub = false;
      if (sim && sim->m) for (auto& st : sim->m->steps) if (st.sp == 2) { hasSub = true; break; }
      if (hasSub || s.subL != 0) {
        ImGui::Separator();
        ImGui::Checkbox(tr("Andre spindel jobber på samme emne"), &s.sub);
        if (s.sub) {
          numField(tr("Avstand mellom nullpunktene"), s.subL, tr("Z0 på andre spindel ligger så mange mm bak Z0 på hovedspindelen, målt langs delen. Er Z0 på andre spindel bakkanten av ferdig del, er dette delens lengde."));
          numField(tr("Vinkel ved overføring (C)"), s.subC, tr("Hvor mye delen er dreid når den står i andre spindel. Vanligvis 0."));
          ImGui::Checkbox(tr("Speil Y på andre spindel"), &s.subMir);
        }
      }
      if (sim && sim->m && ImGui::Button(tr("Foreslå fra programmet"))) {
        auto g = guessStock(*sim->m, &tdefs);
        if (g.d > 0) { s.cyl = true; s.d = g.d; s.l = g.l; s.z = g.z; s.sub = g.hasSub; s.subL = g.subL; s.id = 0; }
      }
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Diameter fra første planing, forkant fra ilgangene, og avstanden til andre spindel ut fra boringer og planing."));
      if (!err.empty()) { ImGui::PushStyleColor(ImGuiCol_Text, TH.err); ImGui::TextWrapped("%s", err.c_str()); ImGui::PopStyleColor(); }
      if (ImGui::Button(tr("Fjern emnet"))) { cur()->stock.reset(); plotExtra(); saveSession(); close(); }
      ImGui::SameLine();
      if (ImGui::Button(tr("Avbryt")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
      ImGui::SameLine();
      if (priBtn(tr("Lagre"))) {
        bool ok = s.cyl ? (s.d > 0 && s.l > 0 && s.id < s.d) : (s.x0 < s.x1 && s.y0 < s.y1 && s.z0 < s.z1);
        if (!ok) err = s.cyl ? tr("Diameter og lengde må være større enn 0, og innerdiameter mindre enn diameter.") : tr("Fyll inn alle mål, med «fra» mindre enn «til».");
        else { cur()->stock = s; plotExtra(); plot.fit(); saveSession(); close(); }
      }
      ImGui::EndPopup();
    }
  } else if (dlg == "renum") {
    if (beginDlg(tr("Omnummerer N-blokker"), open, W)) {
      int mode = S.value("mode", 0);
      ImGui::TextUnformatted(tr("Hvilke linjer"));
      ImGui::RadioButton(tr("Alle linjer"), &mode, 0); ImGui::RadioButton(tr("Bare linjer som har N"), &mode, 1); ImGui::RadioButton(tr("Bare verktøyskifter"), &mode, 2);
      S["mode"] = mode;
      std::string a = S.value("a", "10"), s = S.value("s", "10");
      field(tr("Start"), a); field(tr("Steg"), s);
      S["a"] = a; S["s"] = s;
      ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", tr("GOTO, M98 H/Q, M99 P og P/Q i G70–G73 og G270–G273 oppdateres. Beregnede hopp (GOTO#1) må du kontrollere selv.")); ImGui::PopTextWrapPos();
      if (ImGui::Button(tr("Avbryt"))) close();
      ImGui::SameLine();
      if (priBtn(tr("Omnummerer"))) {
        long long st = std::max(1LL, (long long)std::llround(N0(parseNum(a)) ? parseNum(a) : 10)), sp = std::max(1LL, (long long)std::llround(N0(parseNum(s)) ? parseNum(s) : 10));
        auto r = ops::renumber(cur()->text.lines, st, sp, mode == 0 ? "alle" : mode == 1 ? "fins" : "verktoy");
        if (r.last > 99999) { msg(tr("Ingenting er endret: N-numre har høyst fem sifre. Velg et mindre steg, eller bare linjer som har N."), 8); close(); }
        else applyLines(r.lines, tr("Omnummerert, ") + std::to_string(r.hop) + tr(" henvisninger oppdatert") + (r.dyn ? tr(". Programmet har beregnede hopp: kontroller dem.") : "") + (r.unsure.empty() ? "" : tr(". Linje ") + std::to_string(r.unsure[0] + 1) + tr(" viser til et N-nummer som finnes flere steder: rett den selv.")));
        close();
      }
      ImGui::EndPopup();
    }
  } else if (dlg == "values") {
    if (beginDlg(tr("Endre verdier"), open, W)) {
      const char* AD = "XYZFSUVWABCIJKRQHDT";
      int L = S.value("L", 2), op = S.value("op", 0), rng = S.value("rng", 0);
      ImGui::TextUnformatted(tr("Adresse"));
      ImGui::SetNextItemWidth(-1);
      std::string cl = std::string(1, AD[L]) + " – " + lang::adr(AD[L]);
      if (ImGui::BeginCombo("##L", cl.c_str())) { for (int i = 0; AD[i]; i++) if (ImGui::Selectable((std::string(1, AD[i]) + " – " + lang::adr(AD[i])).c_str(), i == L)) L = i; ImGui::EndCombo(); }
      ImGui::TextUnformatted(tr("Operasjon"));
      ImGui::RadioButton(tr("Legg til"), &op, 0); ImGui::SameLine(); ImGui::RadioButton(tr("Gang med"), &op, 1); ImGui::SameLine(); ImGui::RadioButton(tr("Sett til"), &op, 2);
      std::string v = S.value("v", "0");
      field(tr("Verdi"), v);
      bool has;
      auto sr = selRange(has);
      ImGui::TextUnformatted(tr("Område"));
      ImGui::RadioButton(tr("Hele programmet"), &rng, 0);
      if (has) { ImGui::SameLine(); ImGui::RadioButton((tr("Merkede linjer (") + std::to_string(sr.first + 1) + "–" + std::to_string(sr.second + 1) + ")").c_str(), &rng, 1); } else rng = 0;
      S["L"] = L; S["op"] = op; S["v"] = v; S["rng"] = rng;
      ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", tr("Linjer med variabler, G28, G53, G65, G10 og lignende røres ikke, og heller ikke F i gjenging. «Legg til» hopper også over G91.")); ImGui::PopTextWrapPos();
      if (ImGui::Button(tr("Avbryt"))) close();
      ImGui::SameLine();
      if (priBtn(tr("Endre"))) {
        double x = parseNum(v);
        if (isNil(x)) msg(tr("Verdien må være et tall"));
        else {
          auto r = ops::values(cur()->text.lines, AD[L], op == 0 ? '+' : op == 1 ? '*' : '=', x, O.calc, rng ? sr.first : 0, rng ? sr.second : 1 << 30, cur()->ctl);
          applyLines(r.lines, std::to_string(r.n) + tr(" verdier endret, ") + std::to_string(r.skip) + tr(" linjer hoppet over"));
          close();
        }
      }
      ImGui::EndPopup();
    }
  } else if (dlg == "prog") {
    if (beginDlg(tr("Startprogram for simulering"), open, W)) {
      if (sim) {
        auto& ix = *sim->ana->ix;
        for (auto& p : ix.progs) {
          bool on = cur()->prog == p.start || (cur()->prog < 0 && &p == &ix.progs[0]);
          if (ImGui::Selectable((progName(p, ix) + "  " + p.title).c_str(), on)) { cur()->prog = p.start; refresh(); close(); }
        }
      }
      if (ImGui::Button(tr("Lukk"))) close();
      ImGui::EndPopup();
    }
  } else if (dlg == "waits") {
    if (beginDlg(tr("Ventekoder"), open, 600 * scale)) {
      auto& rows = S["rows"];
      if (rows.empty()) ImGui::TextWrapped(tr("Alle %d ventekoder stemmer overens i rekkefølge."), S.value("n", 0));
      else {
        ImGui::TextWrapped("%s", tr("Kodene kommer ikke i samme rekkefølge i de to kanalene. Maskinen vil bli stående og vente her:"));
        for (auto& r : rows) { ImGui::Separator(); ImGui::TextWrapped("%s: %s", S["names"][0].get<std::string>().c_str(), r[0].get<std::string>().c_str()); ImGui::TextWrapped("%s: %s", S["names"][1].get<std::string>().c_str(), r[1].get<std::string>().c_str()); }
      }
      if (priBtn(tr("Lukk")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
      ImGui::EndPopup();
    }
  } else if (dlg == "keys") {
    if (beginDlg(tr("Hurtigtaster"), open, 620 * scale)) {
      const char* K[][2] = {{"Ctrl+O / Ctrl+S", tr("Åpne / lagre")}, {"Ctrl+Shift+S", tr("Lagre som")}, {"Ctrl+N", tr("Nytt program")}, {"Ctrl+F", tr("Åpne eller lukk søk")}, {"F3 / Shift+F3", tr("Neste / forrige treff")}, {"Ctrl+G", tr("Gå til linje, N, T, O eller tekst")},
                            {"Alt+↓ / Alt+↑", tr("Neste / forrige verktøyskifte")}, {tr("Ctrl+klikk eller F12"), tr("Gå til GOTO-mål, makro eller der variabelen settes")}, {"Alt+←", tr("Tilbake")}, {tr("Ctrl+mellomrom"), tr("Forslag")},
                            {"Ctrl+Z / Ctrl+Y", tr("Angre / gjenta")}, {"Ctrl+D", tr("Dupliser linjen")}, {"Ctrl+B", tr("Bokmerke av/på")}, {"F8 / Shift+F8", tr("Neste / forrige bokmerke")}, {"Ctrl+Shift+F", tr("Søk i alle åpne programmer")}, {"Ctrl+\\", tr("Delt vindu")}, {"F7 / Shift+F7", tr("Neste / forrige forskjell")}, {"F5", tr("Spill av / pause")},
                            {"F10 / Shift+F10", tr("Én blokk fram / tilbake")}, {"F9", tr("Syklusveiviser: fyll ut eller endre syklusen ved markøren")}, {"Ctrl+/", tr("Blokkhopp av/på")}, {tr("Klikk i margen"), tr("Stoppunkt for avspilling")}, {"Ctrl+J", tr("Sett inn kodesnutt")}, {"F11 / Shift+F11", tr("Makro-feilsøker: steg inn / steg ut")}, {tr("F10 / F5 i feilsøkeren"), tr("Steg over / fortsett til stopp")}, {tr("Klikk på trekanten i margen"), tr("Brett sammen eller fold ut en operasjon")},
                            {tr("Plott"), tr("Dra for å flytte eller rotere (3D), hjul for zoom, dobbeltklikk tilpasser, klikk på en bane går til linjen")}, {tr("Dra filer inn i vinduet"), tr("Åpner dem. En STEP- eller STL-fil blir modellen programmet sammenlignes med")}};
      if (ImGui::BeginTable("k", 2, ImGuiTableFlags_SizingStretchProp)) {
        for (auto& k : K) { ImGui::TableNextColumn(); ImGui::PushFont(fUiB, 0); ImGui::TextUnformatted(k[0]); ImGui::PopFont(); ImGui::TableNextColumn(); ImGui::TextWrapped("%s", k[1]); }
        ImGui::EndTable();
      }
      if (priBtn(tr("Lukk")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
      ImGui::EndPopup();
    }
  } else if (dlg == "about") {
    if (beginDlg(tr("Om ChipHappens"), open, W)) {
      ImGui::PushFont(fUiB, 0); ImGui::TextUnformatted("ChipHappens " NC_VERSJON); ImGui::PopFont();
      ImGui::TextWrapped("%s", tr("NC-editor med Macro B, simulering og tidsberegning for Mazak Integrex, DMG Mori NTX, Fanuc dreiebenk med C/Y og Mazak QuickTurn. Skrevet i C++ med Dear ImGui, GLFW og OpenGL."));
      ImGui::TextDisabled(tr("Innstillinger og økt: %s"), cfgDir.c_str());
      ImGui::TextDisabled(tr("Grafikk: %s"), plot.glInfo.c_str());
      ImGui::TextWrapped("%s", tr("Skrifter: Barlow og JetBrains Mono (SIL Open Font License). Biblioteker: Dear ImGui, GLFW (zlib/MIT), nlohmann/json (MIT), portable-file-dialogs (WTFPL)."));
      if (priBtn(tr("Lukk")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
      ImGui::EndPopup();
    }
  } else if (dlg == "png") {
    close();
    std::string p = pfd::save_file(tr("Lagre bilde av plottet"), cur()->name + ".png", {tr("PNG-bilde"), "*.png"}).result();
    if (!p.empty()) msg(plot.savePng(p) ? tr("Bildet er lagret") : tr("Bildet kunne ikke lagres"));
  } else if (dlg == "time") {
    timeReport();
  } else if (dlg == "cycle") {
    auto& C = data["cycles"];
    int ci = S.value("ci", 0), hitCi = S.value("hitCi", -1), hs = S.value("hit", -1);
    const json& c = C[ci];
    bool edit = hitCi == ci && hs >= 0;
    std::map<std::string, std::string> v = S["v"].get<std::map<std::string, std::string>>();
    if (beginDlg(tr("Syklusveiviser"), open, 700 * scale)) {
      ImGui::PushFont(fUiB, 0);
      ImGui::TextUnformatted(((edit ? tr("Endre ") : "") + c["g"].get<std::string>() + " " + tr(c["name"].get<std::string>())).c_str());
      ImGui::PopFont();
      if (cur()->ctl != "maz") ImGui::TextDisabled("%s", tr("Syklusene følger Mazak Integrex (SmoothAi). Kontroller formatet for denne maskinen."));
      ImGui::SetNextItemWidth(-1);
      if (ImGui::BeginCombo("##cy", (c["g"].get<std::string>() + "  " + tr(c["name"].get<std::string>())).c_str(), ImGuiComboFlags_HeightLarge)) {
        std::string grp;
        for (size_t i = 0; i < C.size(); i++) {
          if (C[i]["grp"] != grp) { grp = C[i]["grp"]; ImGui::SeparatorText(tr(grp)); }
          if (ImGui::Selectable((C[i]["g"].get<std::string>() + "  " + tr(C[i]["name"].get<std::string>())).c_str(), (int)i == ci)) {
            ci = (int)i; v.clear();
            int li = 0;
            for (auto& ln : C[i]["lines"]) { for (auto& f : ln) v[std::to_string(li) + f["id"].get<std::string>()] = f["def"]; li++; }
          }
        }
        ImGui::EndCombo();
      }
      ImGui::PushTextWrapPos(0);
      ImGui::TextDisabled("%s", tr(C[ci]["desc"].get<std::string>()));
      ImGui::PopTextWrapPos();
      ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, ImGui::GetIO().DisplaySize.y * 0.5f));
      ImGui::BeginChild("cyf", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
      int li = 0;
      const json& cc = C[ci];
      for (auto& ln : cc["lines"]) {
        if (cc["lines"].size() > 1) ImGui::SeparatorText((tr("Linje ") + std::to_string(li + 1)).c_str());
        if (ImGui::BeginTable(("cf" + std::to_string(li)).c_str(), 2, ImGuiTableFlags_SizingStretchProp)) {
          ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthStretch, 1.4f);
          ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthStretch, 1.0f);
          for (auto& f : ln) {
            auto& o = f["o"];
            if (o.value("fix", 0)) continue;
            std::string id = std::to_string(li) + f["id"].get<std::string>();
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            std::string nm = tr(f["name"].get<std::string>());
            if (!f["a"].get<std::string>().empty() && !o.value("n", 0)) nm += "  (" + f["a"].get<std::string>() + ")";
            if (o.value("r", 0)) ImGui::PushStyleColor(ImGuiCol_Text, TH.acc);
            ImGui::PushFont(fUiB, 0); ImGui::TextUnformatted(nm.c_str()); ImGui::PopFont();
            if (o.value("r", 0)) ImGui::PopStyleColor();
            if (!f["help"].get<std::string>().empty()) { ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", tr(f["help"].get<std::string>())); ImGui::PopTextWrapPos(); }
            ImGui::TableNextColumn();
            ImGui::PushID(id.c_str());
            ImGui::SetNextItemWidth(-1);
            std::string& val = v[id];
            if (o.contains("s")) {
              std::string shown = val;
              for (auto& s : o["s"]) if (s[0].get<std::string>() == val) shown = tr(s[1].get<std::string>());
              if (ImGui::BeginCombo("##s", shown.c_str())) { for (auto& s : o["s"]) if (ImGui::Selectable(tr(s[1].get<std::string>()), s[0] == val)) val = s[0]; ImGui::EndCombo(); }
            } else ImGui::InputTextWithHint("##v", o.value("r", 0) ? tr("påkrevd") : tr("tomt"), &val);
            ImGui::PopID();
          }
          ImGui::EndTable();
        }
        li++;
      }
      if (cc["lines"].empty()) ImGui::TextDisabled("%s", tr("Ingen verdier å fylle inn."));
      ImGui::EndChild();
      Built b = buildCycle(cc, v);
      ImGui::PushFont(fMono, 0);
      ImGui::PushStyleColor(ImGuiCol_ChildBg, TH.pn);
      ImGui::BeginChild("prev", ImVec2(0, ImGui::GetTextLineHeightWithSpacing() * std::min<size_t>(6, std::count(b.code.begin(), b.code.end(), '\n') + 1) + 12), ImGuiChildFlags_AlwaysUseWindowPadding);
      ImGui::TextUnformatted(b.code.c_str());
      ImGui::EndChild();
      ImGui::PopStyleColor();
      ImGui::PopFont();
      if (!b.err.empty()) { ImGui::PushStyleColor(ImGuiCol_Text, TH.err); ImGui::TextWrapped(tr("Mangler: %s"), join(b.err, ", ").c_str()); ImGui::PopStyleColor(); }
      if (ImGui::Button(tr("Avbryt")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
      ImGui::SameLine();
      bool editNow = hitCi == ci && hs >= 0;
      if (priBtn(editNow ? tr("Oppdater") : tr("Sett inn")) && b.err.empty()) {
        auto& e = ed();
        if (editNow) {
          int n = (int)cc["lines"].size();
          std::vector<std::string> ls = splitLines(b.code);
          ls.resize(std::min<size_t>(ls.size(), n));
          e.anchor = {hs, 0};
          e.cur = {hs + n - 1, (int)cur()->text.lines[hs + n - 1].size()};
          e.insert(join(ls, "\n"));
          msg(cc["g"].get<std::string>() + tr(" er oppdatert"));
        } else {
          int l = e.cur.line;
          bool empty = trim(cur()->text.lines[l]).empty();
          if (empty) { e.anchor = e.cur = {l, 0}; e.insert(b.code); }
          else { e.anchor = e.cur = {l, (int)cur()->text.lines[l].size()}; e.insert("\n" + b.code); }
          msg(cc["g"].get<std::string>() + tr(" er satt inn"));
        }
        changed(cur());
        e.focused = true;
        close();
      }
      ImGui::EndPopup();
    }
    if (!dlg.empty()) { S["ci"] = ci; S["v"] = v; }
  }
}

/* ---------- Tidsrapport og kalibrering ---------- */
void App::timeReport() {
  bool open = dlgState.value("_open2", true);
  dlgState["_open2"] = false;
  if (!beginDlg(tr("Tidsrapport"), open, 760 * scale)) return;
  auto close = [&] { ImGui::CloseCurrentPopup(); dlg.clear(); };
  if (!sim) { ImGui::TextUnformatted(tr("Simuleringen er ikke ferdig ennå.")); if (ImGui::Button(tr("Lukk"))) close(); ImGui::EndPopup(); return; }
  auto& m = *sim->m;
  Document* d = cur();
  ImGui::PushFont(fUiB, 0);
  ImGui::Text(tr("%s: ca. %s"), d->name.c_str(), dur(m.time).c_str());
  ImGui::PopFont();
  ImGui::TextDisabled(tr("Maskin: %s. Verdiene kan endres under Innstillinger → Tidsberegning."), ctlName(d->ctl).c_str());
  if (ImGui::BeginTable("sum", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
    ImGui::TableSetupColumn(tr("Del")); ImGui::TableSetupColumn(tr("Tid")); ImGui::TableSetupColumn(tr("Andel"));
    ImGui::TableHeadersRow();
    auto row = [&](const char* n, double t) { if (t <= 0) return; ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextUnformatted(n); ImGui::TableNextColumn(); ImGui::TextUnformatted(dur(t).c_str()); ImGui::TableNextColumn(); ImGui::Text("%.1f %%", m.time > 0 ? t / m.time * 100 : 0); };
    row(tr("Mating"), m.tsum.cut); row(tr("Ilgang"), m.tsum.rapid); row(tr("Gjenging"), m.tsum.thread);
    for (int k = 0; k < TK_N; k++) row(tr(TIME_KIND_NAMES[k]), m.tsum.kind[k]);
    ImGui::EndTable();
  }
  ImGui::SeparatorText(tr("Per verktøy"));
  ImGui::BeginChild("tl", ImVec2(0, 260 * scale));
  if (ImGui::BeginTable("tools", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Sortable)) {
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn(tr("Linje")); ImGui::TableSetupColumn(tr("Verktøy")); ImGui::TableSetupColumn(tr("Mating")); ImGui::TableSetupColumn(tr("Ilgang")); ImGui::TableSetupColumn(tr("Annet")); ImGui::TableSetupColumn(tr("Sum"));
    ImGui::TableHeadersRow();
    std::vector<int> idx;
    for (size_t i = 0; i < m.tools.size(); i++) if (m.tools[i].cut + m.tools[i].rap + m.tools[i].other > 0) idx.push_back((int)i);
    if (auto* ss = ImGui::TableGetSortSpecs()) if (ss->SpecsCount) {
      auto& sp = ss->Specs[0];
      auto key = [&](int i) { auto& t = m.tools[i]; switch (sp.ColumnIndex) { case 0: return (double)t.line; case 1: return t.T; case 2: return t.cut; case 3: return t.rap; case 4: return t.other; default: return t.cut + t.rap + t.other; } };
      std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return sp.SortDirection == ImGuiSortDirection_Ascending ? key(a) < key(b) : key(a) > key(b); });
    }
    for (int i : idx) {
      auto& t = m.tools[i];
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::PushID(i);
      if (ImGui::Selectable(std::to_string(t.line + 1).c_str(), false, ImGuiSelectableFlags_SpanAllColumns)) { Document* dd = nullptr; for (auto& x : docs) if (x->id == t.doc) dd = x.get(); close(); gotoLine(t.line, dd); }
      ImGui::PopID();
      ImGui::TableNextColumn(); ImGui::Text("T%s", fmt(t.T).c_str());
      ImGui::TableNextColumn(); ImGui::TextUnformatted(dur(t.cut).c_str());
      ImGui::TableNextColumn(); ImGui::TextUnformatted(dur(t.rap).c_str());
      ImGui::TableNextColumn(); ImGui::TextUnformatted(dur(t.other).c_str());
      ImGui::TableNextColumn(); ImGui::TextUnformatted(dur(t.cut + t.rap + t.other).c_str());
    }
    ImGui::EndTable();
  }
  ImGui::EndChild();
  ImGui::SeparatorText(tr("Kalibrer mot maskinen"));
  ImGui::PushTextWrapPos(0);
  ImGui::TextDisabled(tr("Skriv inn tiden programmet faktisk brukte på maskinen. Korreksjonen lagres for %s og brukes på alle programmer for den maskinen."), ctlName(d->ctl).c_str());
  ImGui::PopTextWrapPos();
  std::string real = dlgState.value("real", "");
  ImGui::SetNextItemWidth(200 * scale);
  ImGui::InputTextWithHint("##real", tr("f.eks. 1:18:00 eller 78"), &real);
  dlgState["real"] = real;
  ImGui::SameLine();
  // tolk t:mm:ss, mm:ss eller minutter
  double mins = NIL;
  {
    std::vector<double> parts;
    std::string cur2;
    bool ok = !trim(real).empty();
    for (char c : trim(real) + ":") { if (c == ':') { double v = parseNum(cur2); if (isNil(v)) ok = false; parts.push_back(v); cur2.clear(); } else cur2 += c; }
    if (ok) { if (parts.size() == 1) mins = parts[0]; else if (parts.size() == 2) mins = parts[0] + parts[1] / 60; else if (parts.size() == 3) mins = parts[0] * 60 + parts[1] + parts[2] / 60; }
  }
  TimeCfg tc = O.tm(d->ctl);
  if (ImGui::Button(tr("Kalibrer")) && !isNil(mins) && mins > 0 && m.time > 0) {
    double nf = tc.factor * mins / m.time;
    tc.factor = std::max(10.0, std::min(500.0, nf));
    O.time[d->ctl] = tc;
    saveSettings();
    simCache.clear(); simOrder.clear();
    refresh(true);
    msg(tr("Korreksjonen for ") + ctlName(d->ctl) + tr(" er nå ") + fmt(tc.factor, 1) + " %", 9);
  }
  ImGui::SameLine();
  ImGui::TextDisabled(tr("Korreksjon nå: %s %%"), fmt(tc.factor, 1).c_str());
  if (!isNil(mins) && m.time > 0) ImGui::TextDisabled(tr("Avvik: %+.1f %%"), (m.time / mins - 1) * 100);
  ImGui::Separator();
  if (ImGui::Button(tr("Lagre som CSV …"))) {
    std::string p = pfd::save_file(tr("Lagre tidsrapport"), d->name + tr("-tid.csv"), {"CSV", "*.csv"}).result();
    if (!p.empty()) {
      std::string o = tr("Linje;Verktøy;Mating (s);Ilgang (s);Annet (s);Sum (s)\r\n");
      for (auto& t : m.tools) { char b[256]; std::snprintf(b, sizeof b, "%d;T%s;%.1f;%.1f;%.1f;%.1f\r\n", t.line + 1, fmt(t.T).c_str(), t.cut * 60, t.rap * 60, t.other * 60, (t.cut + t.rap + t.other) * 60); o += b; }
      char b[128]; std::snprintf(b, sizeof b, tr(";Totalt;;;;%.1f\r\n"), m.time * 60); o += b;
      std::string err;
      msg(files::writeAtomic(p, "\xEF\xBB\xBF" + o, &err) ? tr("Tidsrapporten er lagret") : tr("Lagring feilet: ") + err);
    }
  }
  ImGui::SameLine();
  if (priBtn(tr("Lukk")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) close();
  ImGui::EndPopup();
}
