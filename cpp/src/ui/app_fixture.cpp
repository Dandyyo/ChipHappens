// Kjoks og bakker: vindu for oppspenningen, og meldinger om treff
#include <cmath>

#include "app.h"
#include "imgui_stdlib.h"
#include "theme.h"
#include "../engine/i18n.h"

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
  for (int i : solidRun->fixHits) add(i, "feil", tr(" går inn i kjoksen eller bakkene på ") + std::string(S[(size_t)i].sp == 2 ? tr("andre spindel") : tr("hovedspindelen")));
  for (int i : solidRun->fixEst) add(i, "info", tr(" kan gå inn i kjoksen eller bakkene. Holderen eller platestillingen er anslått, så oppgi målene under Verktøy for en sikker kontroll"));
}

static Chuck chuckFor(const std::string& ctl, int k) { Chuck c; c.setSize(machineDef(ctl).chuck[k]); c.setJaw(0); return c; }
void App::chuckToggle() {
  Document* d = cur();
  if (!d->stock) { chuckWin = true; msg(tr("Legg inn emnet først (Plott → Emne).")); return; }
  auto& s = *d->stock;
  const bool any = s.ch[0].on || s.ch[1].on;
  if (any) { s.ch[0].on = s.ch[1].on = false; }
  else {
    bool has2 = false;
    if (sim && sim->m) for (auto& q : sim->m->steps) if (q.sp == 2) { has2 = true; break; }
    for (int k = 0; k < (has2 && s.sub ? 2 : 1); k++) { if (!s.chSet) s.ch[k] = chuckFor(d->ctl, k); s.ch[k].on = true; }
    s.chSet = true; chuckWin = true;
  }
  saveSession(); cutUpdate();
}

void App::chuckWindow() {
  if (!chuckWin) return;
  ImGui::SetNextWindowSize(ImVec2(440 * scale, 760 * scale), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowPos(ImVec2(40 * scale, 150 * scale), ImGuiCond_FirstUseEver);
  if (!ImGui::Begin(tr("Kjoks og bakker"), &chuckWin, ImGuiWindowFlags_NoCollapse)) { ImGui::End(); return; }
  Document* d = cur();
  if (!d->stock) { ImGui::TextWrapped("%s", tr("Legg inn emnet først.")); if (ImGui::Button(tr("Emne …"))) openDlg("stock"); ImGui::End(); return; }
  Stock& st = *d->stock;
  if (!st.chSet) { for (int k = 0; k < 2; k++) st.ch[k] = chuckFor(d->ctl, k); st.chSet = true; }
  bool ch = false;
  static int tab = 0;
  ImGui::RadioButton(tr("Hovedspindel"), &tab, 0); ImGui::SameLine(); ImGui::RadioButton(tr("Andre spindel"), &tab, 1);
  Chuck& c = st.ch[tab];
  ImGui::PushID(tab);
  ch |= ImGui::Checkbox(tr("Vis og kontroller kjoksen"), &c.on);
  const float lw = 200 * scale;
  auto label = [&](const char* l, const char* tip) { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l); if (tip) ImGui::SetItemTooltip("%s", tip); ImGui::SameLine(lw); ImGui::SetNextItemWidth(-1); };
  auto field = [&](const char* id, const char* hint, double& v, double lo, double hi, bool opt) {
    ImGui::PushID(id);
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
  auto num = [&](const char* l, const char* hint, double& v, double lo, double hi, const char* tip, bool opt = false) { label(l, tip); return field(l, hint, v, lo, hi, opt); };
  const FixGeo* g = solidRun && solidFresh() && solidRun->fix[tab].on ? &solidRun->fix[tab] : nullptr;
  const double L = tab && solidRun && solidRun->xf.on ? solidRun->xf.L : 0;
  label(tr("Kjoks"), nullptr);
  static const int SZ[5] = {8, 10, 12, 15, 0};
  auto name = [](int s) { return s ? std::to_string(s) + "\"" : std::string(tr("Egne mål")); };
  if (ImGui::BeginCombo("##k", name(c.size).c_str())) { for (int s : SZ) if (ImGui::Selectable(name(s).c_str(), s == c.size)) { c.setSize(s); ch = true; } ImGui::EndCombo(); }
  label(tr("Bakker"), nullptr);
  const char* JN[5] = {tr("Myke, standard høyde"), tr("Harde med trinn"), tr("Myke, høye"), tr("Egne mål"), tr("Segmentbakker")};
  int j = c.jaw;
  if (ImGui::Combo("##j", &j, JN, 5)) { c.setJaw(j); ch = true; }
  ImGui::SeparatorText(tr("Oppspenning"));
  num(tr("Emnet står inn i bakkene"), "", c.grip, 0.5, 500, tr("Dybden på trinnet i bakkene. Er dette lengre enn bakken er høy, brukes høyden."));
  num(tr("Z på fronten av bakkene"), g && std::isnan(c.z) ? (tr("automatisk ") + fmt(g->zf + L, 2)).c_str() : tr("automatisk"), c.z, -5000, 5000, tr("I koordinatene til denne spindelen. Automatisk er enden av emnet og dybden over, men aldri foran det programmet dreier utvendig.\nMål avstanden på maskinen for en sikker kontroll."), true);
  num(tr("Spenndiameter"), g && std::isnan(c.d) ? (tr("automatisk ") + fmt(2 * g->rg, 2)).c_str() : tr("automatisk"), c.d, 1, 2000, tr("Automatisk er diameteren emnet har mellom bakkene"), true);
  ImGui::SeparatorText(tr("Plassering av bakkene"));
  ImGui::BeginDisabled(!g && std::isnan(c.r));
  {  // flytt alle bakkene, 1 mm for hvert klikk
    const double r0 = std::isnan(c.r) ? (g ? g->ri : 0) : c.r;
    const float w = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
    if (ImGui::Button(tr("Nærmere senter"), ImVec2(w, 0))) { c.r = std::max(0.0, std::round((r0 - 1) * 100) / 100); ch = true; }
    ImGui::SetItemTooltip("%s", tr("Flytter bakkene 1 mm"));
    ImGui::SameLine();
    if (ImGui::Button(tr("Lenger ut"), ImVec2(w, 0))) { c.r = std::min(1000.0, std::round((r0 + 1) * 100) / 100); ch = true; }
    ImGui::SetItemTooltip("%s", tr("Flytter bakkene 1 mm"));
  }
  ImGui::EndDisabled();
  num(tr("Fra senter til bakkene"), g && std::isnan(c.r) ? (tr("automatisk ") + fmt(g->ri, 2)).c_str() : tr("automatisk"), c.r, 0, 1000, tr("Radius fra senter av kjoksen til innerste ende av bakkene. Trinnet som holder emnet, følger spenndiameteren.\nAutomatisk er litt innenfor spenndiameteren."), true);
  { double n = c.n; if (num(tr("Antall bakker"), "", n, 1, 12, nullptr)) c.n = (int)std::lround(n); }
  num(tr("Vinkel til første bakke"), "", c.ang, -360, 360, tr("I grader fra X+ når C står i 0"));
  ch |= ImGui::Checkbox(tr("Plasser hver bakke for seg"), &c.each);
  ImGui::SetItemTooltip("%s", tr("Tomme felt følger feltene over"));
  if (c.each && ImGui::BeginTable("##each", 3, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchSame)) {
    ImGui::TableSetupColumn(tr("Bakke"), ImGuiTableColumnFlags_WidthFixed, 60 * scale); ImGui::TableSetupColumn(tr("Fra senter")); ImGui::TableSetupColumn(tr("Vinkel"));
    ImGui::TableHeadersRow();
    for (int i = 0; i < c.n && i < Chuck::MAX; i++) {
      const size_t k = (size_t)i;
      ImGui::PushID(i); ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); ImGui::Text("%d", i + 1);
      ImGui::TableNextColumn(); ImGui::SetNextItemWidth(-1); field("r", std::isnan(c.r) ? (g ? fmt(g->ri, 2) : std::string(tr("automatisk"))).c_str() : fmt(c.r, 2).c_str(), c.jr[k], 0, 1000, true);
      ImGui::TableNextColumn(); ImGui::SetNextItemWidth(-1); field("a", fmt(c.ang + 360.0 * i / c.n, 2).c_str(), c.ja[k], -360, 360, true);
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  if (g && g->rs > 0 && !g->jaws.empty()) {  // når bakkene er flyttet: står de inntil emnet?
    double lo = 1e30, hi = 0;
    for (auto& q : g->jaws) { lo = std::min(lo, q.rg); hi = std::max(hi, q.rg); }
    ImGui::PushTextWrapPos(0); ImGui::PushStyleColor(ImGuiCol_Text, TH.warn);
    if (st.cyl && g->rs - lo > 0.5) ImGui::Text(tr("Bakkene går %s mm inn i emnet."), fmt(g->rs - lo, 1).c_str());
    if (hi - g->rs > 0.5) ImGui::Text(tr("Det er %s mm luft mellom bakke og emne."), fmt(hi - g->rs, 1).c_str());
    ImGui::PopStyleColor(); ImGui::PopTextWrapPos();
  }
  ImGui::SeparatorText(trc("Mål|kolonne", "Mål"));
  bool own = num(tr("Kjoks, diameter"), "", c.od, 20, 2000, nullptr);
  own |= num(tr("Kjoks, høyde"), "", c.h, 5, 1000, nullptr);
  own |= num(tr("Gjennomløp"), "", c.bore, 0, 1000, nullptr);
  if (own) c.size = 0;
  own = false;
  const bool seg = c.jaw == Chuck::SEG;
  if (seg) {
    num(tr("Segmentbakker, diameter"), "", c.sod, 20, 2000, tr("Ytre diameter på alle segmentene samlet"));
    num(tr("Spalte mellom segmentene"), "", c.gap, 0, 100, nullptr);
  } else {
    own |= num(tr("Bakke, lengde"), "", c.jl, 5, 1000, tr("Langs radien"));
    own |= num(tr("Bakke, bredde"), "", c.jw, 2, 1000, nullptr);
  }
  own |= num(tr("Bakke, høyde"), "", c.jh, 2, 1000, tr("Fra kjoksen til fronten"));
  if (own && !seg) c.jaw = Chuck::OWN;
  num(tr("Radius på toppen"), "", c.top, 0, 200, tr("Avrunding av ytterkantene på den enden av bakkene som vender mot verktøyet. 0 er skarp kant."));
  ImGui::Spacing();
  ImGui::PushTextWrapPos(0);
  if (!O.matSim) ImGui::TextDisabled("%s", tr("Slå på «Solid emne» for å se kjoksen og kontrollere treff."));
  else if (c.on && solidRun) {
    int a = 0, b = 0;
    for (int i : solidRun->fixHits) a += (sim->m->steps[(size_t)i].sp == 2) == (tab == 1);
    for (int i : solidRun->fixEst) b += (sim->m->steps[(size_t)i].sp == 2) == (tab == 1);
    if (solidPending) ImGui::TextDisabled("%s", tr("Regner …"));
    else if (a) { ImGui::PushStyleColor(ImGuiCol_Text, TH.err); ImGui::Text(tr("%d bevegelser går inn i kjoks eller bakker. Se Kontroll."), a); ImGui::PopStyleColor(); }
    else if (b) { ImGui::PushStyleColor(ImGuiCol_Text, TH.warn); ImGui::Text(tr("%d bevegelser kan treffe med anslåtte holdermål. Se Kontroll."), b); ImGui::PopStyleColor(); }
    else ImGui::TextUnformatted(tr("Ingen treff mellom verktøy og oppspenning."));
  }
  ImGui::TextDisabled("%s", tr("Målene er typiske for kraftkjoks med gjennomløp (Kitagawa B-200) og standard bakker. Rett dem etter din egen kjoks. Fresehodet og revolveren er ikke med i kontrollen."));
  ImGui::PopTextWrapPos();
  ImGui::PopID();
  ImGui::End();
  if (ch) { saveSession(); cutUpdate(); }
}
