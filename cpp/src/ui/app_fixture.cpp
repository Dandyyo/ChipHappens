// Kjoks og bakker: vindu for oppspenningen, og meldinger om treff
#include <cmath>

#include "app.h"
#include "imgui_stdlib.h"
#include "theme.h"

using namespace nc;

void App::fixUpdate() {
  fixProbs.clear();
  if (!solidRun || !sim || !sim->m) return;
  const auto& S = sim->m->steps;
  std::set<std::pair<int, int>> seen;
  auto add = [&](int i, const char* sev, const std::string& t) {
    if (i < 0 || i >= (int)S.size() || !seen.insert({S[(size_t)i].doc, S[(size_t)i].line}).second || fixProbs.size() >= 500) return;
    Prob p; p.doc = S[(size_t)i].doc; p.line = S[(size_t)i].line; p.sev = sev; p.msg = "T" + fmt(S[(size_t)i].T) + t; p.run = true;
    fixProbs.push_back(p);
  };
  for (int i : solidRun->fixHits) add(i, "feil", " går inn i kjoksen eller bakkene på " + std::string(S[(size_t)i].sp == 2 ? "andre spindel" : "hovedspindelen"));
  for (int i : solidRun->fixEst) add(i, "info", " kan gå inn i kjoksen eller bakkene. Holderen eller platestillingen er anslått, så oppgi målene under Verktøy for en sikker kontroll");
}

// Standard for maskinen: Integrex i-450H S har 12 tommer hovedkjoks og 10 tommer på andre spindel
static Chuck chuckFor(int k) { Chuck c; c.setSize(k ? 10 : 12); c.setJaw(0); return c; }
void App::chuckToggle() {
  Document* d = cur();
  if (!d->stock) { chuckWin = true; msg("Legg inn emnet først (Plott → Emne)."); return; }
  auto& s = *d->stock;
  const bool any = s.ch[0].on || s.ch[1].on;
  if (any) { s.ch[0].on = s.ch[1].on = false; }
  else {
    bool has2 = false;
    if (sim && sim->m) for (auto& q : sim->m->steps) if (q.sp == 2) { has2 = true; break; }
    for (int k = 0; k < (has2 && s.sub ? 2 : 1); k++) { if (!s.chSet) s.ch[k] = chuckFor(k); s.ch[k].on = true; }
    s.chSet = true; chuckWin = true;
  }
  saveSession(); cutUpdate();
}

void App::chuckWindow() {
  if (!chuckWin) return;
  ImGui::SetNextWindowSize(ImVec2(430 * scale, 640 * scale), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowPos(ImVec2(40 * scale, 150 * scale), ImGuiCond_FirstUseEver);
  if (!ImGui::Begin("Kjoks og bakker", &chuckWin, ImGuiWindowFlags_NoCollapse)) { ImGui::End(); return; }
  Document* d = cur();
  if (!d->stock) { ImGui::TextWrapped("Legg inn emnet først."); if (ImGui::Button("Emne …")) openDlg("stock"); ImGui::End(); return; }
  Stock& st = *d->stock;
  if (!st.chSet) { for (int k = 0; k < 2; k++) st.ch[k] = chuckFor(k); st.chSet = true; }
  bool ch = false;
  static int tab = 0;
  ImGui::RadioButton("Hovedspindel", &tab, 0); ImGui::SameLine(); ImGui::RadioButton("Andre spindel", &tab, 1);
  Chuck& c = st.ch[tab];
  ImGui::PushID(tab);
  ch |= ImGui::Checkbox("Vis og kontroller kjoksen", &c.on);
  const float lw = 200 * scale;
  auto label = [&](const char* l, const char* tip) { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l); if (tip) ImGui::SetItemTooltip("%s", tip); ImGui::SameLine(lw); ImGui::SetNextItemWidth(-1); };
  auto num = [&](const char* l, const char* hint, double& v, double lo, double hi, const char* tip, bool opt = false) {
    ImGui::PushID(l);
    label(l, tip);
    std::string s = std::isnan(v) ? "" : fmt(v, 3);
    bool r = false;
    bool e = ImGui::InputTextWithHint("##v", hint, &s, ImGuiInputTextFlags_EnterReturnsTrue);
    if (e || ImGui::IsItemDeactivatedAfterEdit()) {
      std::string t = trim(s);
      for (char& q : t) if (q == ',') q = '.';
      if (t.empty() && opt) { r = !std::isnan(v); v = NIL; }
      else { const double x = parseNum(t); if (!isNil(x) && x >= lo && x <= hi && !(x == v)) { v = x; r = true; } }
    }
    ImGui::PopID();
    ch |= r;
    return r;
  };
  const FixGeo* g = solidRun && solidSim == sim.get() && solidRun->fix[tab].on ? &solidRun->fix[tab] : nullptr;
  const double L = tab && solidRun && solidRun->xf.on ? solidRun->xf.L : 0;
  label("Kjoks", nullptr);
  static const int SZ[5] = {8, 10, 12, 15, 0};
  auto name = [](int s) { return s ? std::to_string(s) + "\"" : std::string("Egne mål"); };
  if (ImGui::BeginCombo("##k", name(c.size).c_str())) { for (int s : SZ) if (ImGui::Selectable(name(s).c_str(), s == c.size)) { c.setSize(s); ch = true; } ImGui::EndCombo(); }
  label("Bakker", nullptr);
  static const char* JN[4] = {"Myke, standard høyde", "Harde med trinn", "Myke, høye", "Egne mål"};
  int j = c.jaw;
  if (ImGui::Combo("##j", &j, JN, 4)) { c.setJaw(j); ch = true; }
  ImGui::SeparatorText("Oppspenning");
  num("Emnet står inn i bakkene", "", c.grip, 0.5, 500, "Dybden på trinnet i bakkene. Er dette lengre enn bakken er høy, brukes høyden.");
  num("Z på fronten av bakkene", g && std::isnan(c.z) ? ("automatisk " + fmt(g->zf + L, 2)).c_str() : "automatisk", c.z, -5000, 5000, "I koordinatene til denne spindelen. Automatisk er enden av emnet og dybden over, men aldri foran det programmet dreier utvendig.\nMål avstanden på maskinen for en sikker kontroll.", true);
  num("Spenndiameter", g && std::isnan(c.d) ? ("automatisk " + fmt(2 * g->rg, 2)).c_str() : "automatisk", c.d, 1, 2000, "Automatisk er diameteren emnet har mellom bakkene", true);
  { double n = c.n; if (num("Antall bakker", "", n, 1, 12, nullptr)) c.n = (int)std::lround(n); }
  num("Vinkel til første bakke", "", c.ang, -360, 360, "I grader fra X+ når C står i 0");
  ImGui::SeparatorText("Mål");
  bool own = num("Kjoks, diameter", "", c.od, 20, 2000, nullptr);
  own |= num("Kjoks, høyde", "", c.h, 5, 1000, nullptr);
  own |= num("Gjennomløp", "", c.bore, 0, 1000, nullptr);
  if (own) c.size = 0;
  own = num("Bakke, lengde", "", c.jl, 5, 1000, "Langs radien");
  own |= num("Bakke, bredde", "", c.jw, 2, 1000, nullptr);
  own |= num("Bakke, høyde", "", c.jh, 2, 1000, "Fra kjoksen til fronten");
  if (own) c.jaw = 3;
  ImGui::Spacing();
  ImGui::PushTextWrapPos(0);
  if (!O.matSim) ImGui::TextDisabled("Slå på «Solid emne» for å se kjoksen og kontrollere treff.");
  else if (c.on && solidRun) {
    int a = 0, b = 0;
    for (int i : solidRun->fixHits) a += (sim->m->steps[(size_t)i].sp == 2) == (tab == 1);
    for (int i : solidRun->fixEst) b += (sim->m->steps[(size_t)i].sp == 2) == (tab == 1);
    if (solidPending) ImGui::TextDisabled("Regner …");
    else if (a) { ImGui::PushStyleColor(ImGuiCol_Text, TH.err); ImGui::Text("%d bevegelser går inn i kjoks eller bakker. Se Kontroll.", a); ImGui::PopStyleColor(); }
    else if (b) { ImGui::PushStyleColor(ImGuiCol_Text, TH.warn); ImGui::Text("%d bevegelser kan treffe med anslåtte holdermål. Se Kontroll.", b); ImGui::PopStyleColor(); }
    else ImGui::TextUnformatted("Ingen treff mellom verktøy og oppspenning.");
  }
  ImGui::TextDisabled("Målene er typiske for kraftkjoks med gjennomløp (Kitagawa B-200) og standard bakker. Rett dem etter din egen kjoks. Fresehodet og revolveren er ikke med i kontrollen.");
  ImGui::PopTextWrapPos();
  ImGui::PopID();
  ImGui::End();
  if (ch) { saveSession(); cutUpdate(); }
}
