// Belastningen på verktøyet langs programmet: graf og liste over topper
#include <cmath>

#include "app.h"
#include "theme.h"
#include "../engine/i18n.h"

using namespace nc;

void App::loadUpdate() {
  cutL.clear(); loadPk.clear(); loadUsual.clear(); loadProbs.clear();
  if (!solidRun || !sim || !sim->m || solidRun->defs.size() != sim->m->tools.size()) return;
  cutL = cutLoads(*sim->m, *solidRun);
  loadPeaksUpdate();
}
static const char* VN[LOAD_N] = {N_("Sponlykkelse hex"), N_("Spontverrsnitt"), N_("Avvirkning"), N_("Sidesteg ae"), N_("Skjæredybde ap")};
static const char* VU[LOAD_N] = {"mm", "mm²", "cm³/min", "mm", "mm"};
// små tall trenger flere desimaler for å si noe
static std::string num(double v, int d) { while (d < 5 && v > 0 && v * std::pow(10.0, d) < 10) d++; return fmt(v, d); }
static int dec(int k) { return k == LOAD_HEX ? 4 : k == LOAD_AREA ? 3 : k == LOAD_Q ? 1 : 2; }

void App::loadPeaksUpdate() {
  loadPk.clear(); loadProbs.clear();
  if (cutL.empty() || !sim || !sim->m) return;
  loadPk = loadPeaks(*sim->m, cutL, O.loadVal, O.loadF, loadUsual);
  if (O.ckLoad) for (auto& p : loadPk) {
    if (loadProbs.size() >= 200) break;
    const Step& s = sim->m->steps[(size_t)p.step];
    Prob q; q.doc = s.doc; q.line = s.line; q.sev = "advarsel"; q.run = true;
    q.msg = tr("Topp i belastningen på T") + fmt(s.T) + ": " + tr(VN[O.loadVal]) + " " + num(p.val, dec(O.loadVal)) + " " + VU[O.loadVal] + tr(", vanlig ") + num(p.usual, dec(O.loadVal));
    loadProbs.push_back(q);
  }
}

void App::loadWindow() {
  if (!loadWin) return;
  ImGui::SetNextWindowSize(ImVec2(820 * scale, 520 * scale), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowPos(ImVec2(120 * scale, 180 * scale), ImGuiCond_FirstUseEver);
  if (!ImGui::Begin(tr("Belastning på verktøyet"), &loadWin, ImGuiWindowFlags_NoCollapse)) { ImGui::End(); return; }
  if (!sim || !sim->m || cutL.size() != sim->m->steps.size() || !solidFresh()) {
    ImGui::TextWrapped("%s", solidPending ? tr("Regner ut emnet …") : tr("Belastningen regnes ut fra det solide emnet. Slå på «Solid emne» og legg inn emnet."));
    ImGui::End(); return;
  }
  const auto& S = sim->m->steps;
  bool ch = false;
  ImGui::SetNextItemWidth(170 * scale);
  const char* vn[LOAD_N]; for (int k = 0; k < LOAD_N; k++) vn[k] = tr(VN[k]);
  if (ImGui::Combo("##v", &O.loadVal, vn, LOAD_N)) ch = true;
  ImGui::SameLine();
  // verktøy: hele programmet, eller bare ett
  std::vector<int> used; std::set<std::string> seen;
  for (size_t i = 0; i < tnames.size(); i++) { bool cut = false; for (auto u : {i}) cut = u < loadUsual.size() && loadUsual[u] > 0; if (cut && seen.insert(toolKey(tnames[i], ttexts[i])).second) used.push_back((int)i); }
  ImGui::SetNextItemWidth(260 * scale);
  auto tn = [&](int i) { return tnames[(size_t)i] + "  " + toolKindName(tdefs[(size_t)i].kind) + "  " + toolSummary(tdefs[(size_t)i]); };
  if (!loadTool.empty() && !seen.count(loadTool)) loadTool.clear();
  std::string cn = tr("Alle verktøy");
  for (int i : used) if (toolKey(tnames[(size_t)i], ttexts[(size_t)i]) == loadTool) cn = tn(i);
  if (ImGui::BeginCombo("##t", cn.c_str())) {
    if (ImGui::Selectable(tr("Alle verktøy"), loadTool.empty())) loadTool.clear();
    for (int i : used) { ImGui::PushID(i); const std::string k = toolKey(tnames[(size_t)i], ttexts[(size_t)i]); if (ImGui::Selectable(tn(i).c_str(), k == loadTool)) loadTool = k; ImGui::PopID(); }
    ImGui::EndCombo();
  }
  ImGui::SameLine(); ImGui::SetNextItemWidth(130 * scale);
  float pc = (float)(O.loadF * 100);
  if (ImGui::SliderFloat("##f", &pc, 110, 400, tr("topp over %.0f %%"), ImGuiSliderFlags_AlwaysClamp)) { O.loadF = std::round(pc / 5) * 5 / 100; ch = true; }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Prosent av det vanlige nivået for samme verktøy: medianen over tiden det skjærer"));
  ImGui::SameLine();
  if (ImGui::Checkbox(tr("Varsle i Kontroll"), &O.ckLoad)) ch = true;
  if (ch) { loadPeaksUpdate(); saveSettings(); }
  // stegene som vises, i tid
  std::vector<uint8_t> shown(tnames.size());  // per verktøy, så nøkkelen ikke lages på nytt for hvert steg
  for (size_t k = 0; k < shown.size(); k++) shown[k] = toolKey(tnames[k], ttexts[k]) == loadTool;
  auto mine = [&](int i) { const int k = S[(size_t)i].ti; return loadTool.empty() || (k >= 0 && k < (int)shown.size() && shown[(size_t)k]); };
  double T = 0, mx = 0;
  for (int i = 0; i < (int)S.size(); i++) if (mine(i)) { T += S[(size_t)i].dt; if (cutL[(size_t)i].in) mx = std::max(mx, (double)loadVal(cutL[(size_t)i], O.loadVal)); }
  const float H = std::max(120.f * scale, ImGui::GetContentRegionAvail().y * 0.45f), W = ImGui::GetContentRegionAvail().x, lx = 54 * scale;
  ImVec2 o = ImGui::GetCursorScreenPos();
  ImGui::InvisibleButton("g", ImVec2(W, H));
  const bool hov = ImGui::IsItemHovered(), clk = ImGui::IsItemClicked();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(o, ImVec2(o.x + W, o.y + H), TH.bg);
  const int px = std::max(1, (int)(W - lx));
  std::vector<float> top((size_t)px, 0), us((size_t)px, 0); std::vector<int> st((size_t)px, -1); std::vector<uint8_t> hot((size_t)px, 0);
  std::vector<uint8_t> pk(S.size(), 0);
  for (auto& p : loadPk) for (int i = p.step; i <= p.end; i++) pk[(size_t)i] = 1;
  for (auto& p : loadPk) pk[(size_t)p.step] = 1;
  double t = 0; int cx = -1; const int now = tpos > 0 && tpos <= (int)sim->m->ts.size() ? sim->m->ts[(size_t)tpos - 1] : -1;
  if (T > 0) for (int i = 0; i < (int)S.size(); i++) {
    if (!mine(i)) continue;
    const int a = std::max(0, std::min(px - 1, (int)(t / T * px))); t += S[(size_t)i].dt; const int b = std::max(a, std::min(px - 1, (int)(t / T * px)));
    if (i <= now) cx = b;
    const float v = cutL[(size_t)i].in ? loadVal(cutL[(size_t)i], O.loadVal) : 0;
    for (int x = a; x <= b; x++) { auto X = (size_t)x; if (st[X] < 0 || v > top[X]) { top[X] = v; st[X] = i; } hot[X] |= pk[(size_t)i]; if (S[(size_t)i].ti >= 0 && S[(size_t)i].ti < (int)loadUsual.size()) us[X] = (float)loadUsual[(size_t)S[(size_t)i].ti]; }
  }
  const float y0 = o.y + H - 4 * scale, hh = H - 14 * scale;
  auto Y = [&](double v) { return y0 - (float)(v / std::max(1e-9, mx) * hh); };
  for (int k = 0; k <= 2; k++) { const double v = mx * k / 2; dl->AddLine(ImVec2(o.x + lx, Y(v)), ImVec2(o.x + W, Y(v)), TH.ln); dl->AddText(ImVec2(o.x + 2, std::min(Y(v) - 7 * scale, y0 - 14 * scale)), TH.mut, fmt(v, dec(O.loadVal)).c_str()); }
  for (int x = 0; x < px; x++) if (top[(size_t)x] > 0) dl->AddLine(ImVec2(o.x + lx + (float)x + 0.5f, y0), ImVec2(o.x + lx + (float)x + 0.5f, Y(top[(size_t)x])), hot[(size_t)x] ? TH.err : TH.ch);
  for (int x = 1; x < px; x++) if (us[(size_t)x] > 0 && us[(size_t)x] == us[(size_t)x - 1]) dl->AddLine(ImVec2(o.x + lx + (float)x - 1, Y(us[(size_t)x])), ImVec2(o.x + lx + (float)x, Y(us[(size_t)x])), TH.ink, 1.5f * scale);
  if (cx >= 0) dl->AddLine(ImVec2(o.x + lx + (float)cx, o.y), ImVec2(o.x + lx + (float)cx, y0), TH.acc, 2 * scale);
  auto go = [&](int i) {
    Document* dd = nullptr;
    for (auto& x : docs) if (x->id == S[(size_t)i].doc) dd = x.get();
    gotoLine(S[(size_t)i].line, dd);
    setT((int)(std::upper_bound(sim->m->ts.begin(), sim->m->ts.end(), i) - sim->m->ts.begin()) + 1, true);
    plot.hl = {i};
  };
  if (hov) {
    const int x = (int)(ImGui::GetMousePos().x - o.x - lx);
    if (x >= 0 && x < px && st[(size_t)x] >= 0) {
      const int i = st[(size_t)x]; const CutLoad& c = cutL[(size_t)i]; const Step& s = S[(size_t)i];
      if (c.in) ImGui::SetTooltip(tr("Linje %d, T%s\nhex %s mm, %s %s mm\nap %s, ae %s mm\nSpontverrsnitt %s mm²\n%s cm³/min"), s.line + 1, fmt(s.T).c_str(), fmt(c.hex, 4).c_str(), s.mill || tdefs[(size_t)s.ti].round() ? "fz" : "f", fmt(c.fz, 4).c_str(), fmt(c.ap, 2).c_str(), fmt(c.ae, 2).c_str(), fmt(c.a, 3).c_str(), fmt(c.q, 1).c_str());
      else ImGui::SetTooltip(tr("Linje %d, T%s\nIkke i inngrep"), s.line + 1, fmt(s.T).c_str());
      if (clk) go(i);
    }
  }
  // listen over topper, høyest over det vanlige først
  std::vector<const LoadPeak*> R;
  for (auto& p : loadPk) if (mine(p.step)) R.push_back(&p);
  std::sort(R.begin(), R.end(), [](auto* a, auto* b) { return a->val / a->usual > b->val / b->usual; });
  bool est = false;
  for (int i : used) if ((loadTool.empty() || toolKey(tnames[(size_t)i], ttexts[(size_t)i]) == loadTool) && tdefs[(size_t)i].round()) { bool e; toolTeeth(tdefs[(size_t)i], e); est |= e; }
  ImGui::Text(tr("%d %s. Den svarte linjen er det vanlige nivået for verktøyet."), (int)R.size(), R.size() == 1 ? tr("topp") : tr("topper"));
  if (est && O.loadVal < LOAD_Q) { ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", tr("Antall skjær er anslått på noen verktøy. Sammenligningen holder, men verdiene i mm gjelder først når antallet er oppgitt under Verktøy.")); ImGui::PopTextWrapPos(); }
  if (ImGui::BeginTable("t", 6, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH, ImVec2(0, ImGui::GetContentRegionAvail().y))) {
    ImGui::TableSetupScrollFreeze(0, 1);
    for (const char* h : {tr("Linje"), tr("Verktøy"), tr("Verdi"), tr("Vanlig"), tr("Av vanlig"), tr("ap x ae")}) ImGui::TableSetupColumn(h);
    ImGui::TableHeadersRow();
    ImGuiListClipper cl; cl.Begin((int)R.size());
    while (cl.Step()) for (int q = cl.DisplayStart; q < cl.DisplayEnd; q++) {
      const LoadPeak& p = *R[(size_t)q]; const Step& s = S[(size_t)p.step]; const CutLoad& c = cutL[(size_t)p.step];
      ImGui::TableNextRow(); ImGui::TableNextColumn();
      if (ImGui::Selectable(std::to_string(s.line + 1).c_str(), false, ImGuiSelectableFlags_SpanAllColumns)) go(p.step);
      ImGui::TableNextColumn(); ImGui::TextUnformatted(("T" + fmt(s.T)).c_str());
      ImGui::TableNextColumn(); ImGui::Text("%s %s", num(p.val, dec(O.loadVal)).c_str(), VU[O.loadVal]);
      ImGui::TableNextColumn(); ImGui::TextUnformatted(num(p.usual, dec(O.loadVal)).c_str());
      ImGui::TableNextColumn(); ImGui::Text("%d %%", (int)std::lround(p.val / p.usual * 100));
      ImGui::TableNextColumn(); ImGui::Text("%s x %s", fmt(c.ap, 2).c_str(), fmt(c.ae, 2).c_str());
    }
    ImGui::EndTable();
  }
  ImGui::End();
}
