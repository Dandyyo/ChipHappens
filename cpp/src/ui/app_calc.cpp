// Kalkulator for turtall, mating, sponlykkelse, overflate og sidesteg
#include <cmath>

#include "app.h"
#include "calc.h"
#include "imgui_stdlib.h"
#include "theme.h"
#include "../engine/i18n.h"

using namespace nc;

namespace {
struct St {
  int tab = 0, want = -1, mat = 0;
  std::string from;
  // fresing
  double D = 10, z = 4, vc = 150, fz = 0.05, ap = 5, ae = 2, kr = 90, r = 0, eta = 80, hx = 0.05, Dw = 40;
  // dreiing
  double tD = 50, tvc = 200, f = 0.2, tap = 2, re = 0.8, tkr = 95, tRa = 1.6, len = 50;
  // sidesteg
  double bR = 5, bRa = 1.6, bae = 0.3, bap = 0.3, bfz = 0.1, bvc = 200, bz = 2;
  // boring
  double dD = 8, dvc = 80, dfn = 0.15, dang = 140, dl = 25, P = 1.25, gD = 8, gvc = 12;
} C;

float W = 150;
void label(const char* l, const char* tip) {
  ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l);
  if (tip) ImGui::SetItemTooltip("%s", tip);
  ImGui::SameLine(W); ImGui::SetNextItemWidth(110 * ImGui::GetFontSize() / 14);
}
// felt: sant når verdien er endret. Komma og punktum virker likt.
bool num(const char* l, const char* unit, double& v, double lo, double hi, int dec = 3, const char* tip = nullptr) {
  ImGui::PushID(l);
  label(l, tip);
  std::string s = fmt(v, dec);
  bool ch = ImGui::InputText("##v", &s, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
  if (ch || ImGui::IsItemDeactivatedAfterEdit()) {
    for (char& c : s) if (c == ',') c = '.';
    double x = parseNum(trim(s));
    ch = !isNil(x) && x >= lo && x <= hi && std::fabs(x - v) > 1e-9;
    if (ch) v = x;
  }
  ImGui::SameLine(0, 6); ImGui::TextDisabled("%s", unit);
  ImGui::PopID();
  return ch;
}
void out(const char* l, const std::string& v, const char* tip = nullptr) {
  ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l);
  if (tip) ImGui::SetItemTooltip("%s", tip);
  ImGui::SameLine(W); ImGui::TextUnformatted(v.c_str());
}
void head(const char* t) { ImGui::Spacing(); ImGui::SeparatorText(t); }
void matCombo() {
  int n; const calc::Mat* M = calc::mats(n);
  label(tr("Materiale"), tr("Typisk skjærekraft for materialgruppen. Den varierer med legering, hardhet og skjær, så effekten er et anslag."));
  ImGui::SetNextItemWidth(-1);
  if (ImGui::BeginCombo("##mat", tr(M[C.mat].name))) { for (int i = 0; i < n; i++) if (ImGui::Selectable(tr(M[i].name), i == C.mat)) C.mat = i; ImGui::EndCombo(); }
}
const calc::Mat& mat() { int n; return calc::mats(n)[C.mat]; }
}  // namespace

// Hent mål, S og F fra verktøyet på linjen ved markøren
void App::calcFetch() {
  if (!sim || !sim->m || sim->m->steps.empty()) return;
  const auto& S = sim->m->steps;
  const int doc = cur()->id, line = ed().cur.line;
  int k = -1;
  for (int i = 0; i < (int)S.size(); i++) if (S[(size_t)i].doc == doc && S[(size_t)i].line <= line && S[(size_t)i].ti >= 0 && (k < 0 || S[(size_t)i].line >= S[(size_t)k].line)) k = i;
  if (k < 0) { msg(tr("Fant ikke noe verktøy ved markøren")); return; }
  const Step* s = &S[(size_t)k];
  auto feed = [&](int i) { return S[(size_t)i].t > 0 && S[(size_t)i].rate > 0; };
  if (!feed(k)) {  // ilgang, som returen i en borsyklus: bruk matingen på linjen, ellers den neste og så den forrige med samme verktøy
    int f = -1;
    for (int i = k; i >= 0 && f < 0 && S[(size_t)i].doc == s->doc && S[(size_t)i].line == s->line && S[(size_t)i].ti == s->ti; i--) if (feed(i)) f = i;
    for (int i = k; i < (int)S.size() && f < 0 && S[(size_t)i].ti == s->ti; i++) if (feed(i)) f = i;
    for (int i = k; i >= 0 && f < 0 && S[(size_t)i].ti == s->ti; i--) if (feed(i)) f = i;
    if (f >= 0) s = &S[(size_t)f];
  }
  if (s->ti >= (int)tdefs.size()) return;
  const ToolDef& d = tdefs[(size_t)s->ti];
  C.from = tnames[(size_t)s->ti] + " " + toolKindName(d.kind) + "  " + toolSummary(d);
  if (s->rpm <= 0 || s->rate <= 0) C.from += tr(". Fant ingen mating, så S og F er ikke hentet");
  const double n = s->rpm, vf = s->rate, D = 2 * d.R;  // S kan være skjærehastigheten (G96)
  if (d.kind == ToolDef::DRILL || d.kind == ToolDef::SPOT || d.kind == ToolDef::REAM) {
    C.want = 3; C.dD = D; C.dang = d.kind == ToolDef::REAM ? 180 : d.ang;
    if (n > 0) { C.dvc = calc::speed(n, D); if (vf > 0) C.dfn = vf / n; }
  } else if (d.kind == ToolDef::TAP) { C.want = 3; C.gD = D; if (n > 0) { C.gvc = calc::speed(n, D); if (vf > 0) C.P = vf / n; } }
  else if (d.round()) {
    bool est; const int z = toolTeeth(d, est);
    const bool ball = d.kind == ToolDef::BALL || d.kind == ToolDef::LOLLI;
    C.want = 0; C.D = D; C.z = z; C.kr = d.kind == ToolDef::FACE && d.kr > 0 ? d.kr : 90; C.r = ball ? d.R : d.cr;
    if (est) C.from += tr(". Tannantallet er anslått");
    if (n > 0) { C.vc = calc::speed(n, D); if (vf > 0) C.fz = vf / n / z; }
    if (ball || d.cr > 0) { C.bR = C.r; C.bz = z; if (n > 0) { C.bvc = calc::speed(n, D); if (vf > 0) C.bfz = vf / n / z; } }
  } else if (d.turning()) {
    const double* p = &sim->m->pts[(size_t)s->a * 3], *q = &sim->m->pts[(size_t)s->b * 3];
    const double Dm = 2 * std::max(std::hypot(p[0], p[1]), std::hypot(q[0], q[1]));
    C.want = 1; C.re = d.R; if (d.kr > 0) C.tkr = d.kr;
    if (d.sa >= 0 && solidRun && solidFresh()) { const size_t k = (size_t)(s - S.data()); if (k < solidRun->shapeOf.size() && solidRun->shapeOf[k] >= 0 && solidRun->shapes[(size_t)solidRun->shapeOf[k]].kr >= 5) C.tkr = std::min(120.0, solidRun->shapes[(size_t)solidRun->shapeOf[k]].kr); }
    if (Dm > 0.1) C.tD = Dm;
    // med G96 er turtallet i steget regnet for X i sluttpunktet. Kalkulatoren viser den største diameteren
    const double nD = n != s->S && Dm > 0.1 ? std::min(n, calc::rpm(s->S, Dm)) : n;
    if (n > 0 && Dm > 0.1) { C.tvc = calc::speed(nD, Dm); if (vf > 0) C.f = vf / n; }
  }
}

void App::calcWindow() {
  if (!calcWin) return;
  ImGui::SetNextWindowSize(ImVec2(440 * scale, 690 * scale), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowPos(ImVec2(60 * scale, 150 * scale), ImGuiCond_FirstUseEver);
  if (!ImGui::Begin(tr("Kalkulator for skjæredata"), &calcWin, ImGuiWindowFlags_NoCollapse)) { ImGui::End(); return; }
  W = 190 * scale;
  if (ImGui::Button(tr("Hent fra verktøyet ved markøren"))) calcFetch();
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Diameter, radius, S og F hentes fra programmet og verktøylisten"));
  if (!C.from.empty()) { ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", C.from.c_str()); ImGui::PopTextWrapPos(); }
  auto insert = [&](double n, double f, bool perRev) {
    ImGui::Spacing();
    std::string t = "S" + fmt(std::round(n), 0) + " F" + fmt(f, perRev ? 3 : 0);
    if (t.find('.') == std::string::npos) t += ".";
    ImGui::PushID("ins");
    if (ImGui::Button((tr("Sett inn «") + t + tr("»")).c_str()) && n > 0 && f > 0) ed().insert(t);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", perRev ? tr("Settes inn ved markøren. F er i mm per omdreining (G95/G99).") : tr("Settes inn ved markøren. F er i mm/min (G94/G98)."));
    ImGui::PopID();
  };
  if (ImGui::BeginTabBar("t")) {
    auto tab = [&](const char* n, int i) { bool r = ImGui::BeginTabItem(n, nullptr, C.want == i ? ImGuiTabItemFlags_SetSelected : 0); if (r) C.tab = i; return r; };
    if (tab(tr("Fresing"), 0)) {
      num(tr("Diameter D"), "mm", C.D, 0.05, 1000);
      num(tr("Antall tenner"), "", C.z, 1, 200, 0);
      num(tr("Hjørneradius"), "mm", C.r, 0, 500, 3, tr("0 for skarpt hjørne. Radiusfres: halve diameteren."));
      num(tr("Innstillingsvinkel κ"), "°", C.kr, 5, 90, 1, tr("90° for pinnefres, 45° for mange planfreser"));
      num(tr("Skjæredybde ap"), "mm", C.ap, 0.001, 500);
      num(tr("Sidesteg ae"), "mm", C.ae, 0.001, 1000);
      const double r = std::min(C.r, C.D / 2), De = calc::effDia(C.D, r, C.ap), kr = r > 0 && C.ap < r ? calc::krRadius(C.ap, r) : C.kr, ae = std::min(C.ae, De);
      head(tr("Turtall og mating"));
      num(tr("Skjærehastighet vc"), "m/min", C.vc, 0.1, 10000, 1);
      double n = calc::rpm(C.vc, De);
      if (num(tr("Turtall n"), tr("o/min"), n, 1, 200000, 0)) C.vc = calc::speed(n, De);
      num(tr("Mating per tann fz"), "mm", C.fz, 0.0001, 10, 4);
      double vf = n * C.fz * C.z;
      if (num(tr("Mating vf"), "mm/min", vf, 0.01, 200000, 1)) C.fz = vf / n / C.z;
      if (De < C.D - 1e-6) out(tr("Diameter i inngrep"), fmt(De, 3) + " mm", tr("Radien skjærer bare opp til ap. Turtallet er regnet for denne diameteren."));
      head(tr("Sponlykkelse"));
      const double hx = calc::hex(C.fz, ae, De, kr), hmv = calc::hm(C.fz, ae, De, kr);
      out(tr("Største hex"), fmt(hx, 4) + " mm", tr("Tykkeste spon tannen tar. Er sidesteget mindre enn halve diameteren, er den tynnere enn fz."));
      out(tr("Middel hm"), fmt(hmv, 4) + " mm");
      num(tr("Ønsket hex"), "mm", C.hx, 0.0001, 5, 4);
      const double fzh = calc::fzForHex(C.hx, ae, De, kr);
      out(tr("gir fz"), fmt(fzh, 4) + tr(" mm, F") + fmt(n * fzh * C.z, 0));
      ImGui::SameLine(0, 12); if (ImGui::SmallButton(tr("Bruk"))) C.fz = fzh;
      head(tr("Avvirkning og effekt"));
      matCombo();
      const double Q = calc::mrr(C.ap, ae, vf), kW = calc::power(Q, calc::kc(mat(), hmv)) / (C.eta / 100);
      num(tr("Virkningsgrad"), "%", C.eta, 10, 100, 0);
      out(tr("Avvirkning"), fmt(Q, 1) + " cm³/min");
      out(tr("Effekt, anslått"), fmt(kW, 2) + " kW, " + fmt(calc::torque(kW * C.eta / 100, n), 1) + " Nm");
      head(tr("Bue og hull"));
      num(tr("Diameter på bue"), "mm", C.Dw, 0.01, 10000, 3, tr("Diameteren på veggen. Senteret av fresen går kortere enn skjæret innvendig, og lengre utvendig."));
      const double fi = calc::feedInside(vf, C.Dw, C.D);
      out(tr("F innvendig"), fi > 0 ? fmt(fi, 0) + " mm/min" : tr("fresen er større enn hullet"));
      out(tr("F utvendig"), fmt(calc::feedOutside(vf, C.Dw, C.D), 0) + " mm/min");
      out(tr("Ra på veggen"), fmt(calc::ra(C.D / 2, C.fz), 3) + tr(" til ") + fmt(calc::ra(C.D / 2, C.fz * C.z), 3) + " µm", tr("Teoretisk: lavest når alle tennene skjærer likt, høyest når én tann stikker lengst ut.\nUtbøyning og vibrasjon kommer i tillegg."));
      insert(n, vf, false);
      ImGui::EndTabItem();
    }
    if (tab(tr("Dreiing"), 1)) {
      num(tr("Diameter"), "mm", C.tD, 0.1, 5000);
      num(tr("Skjærehastighet vc"), "m/min", C.tvc, 0.1, 10000, 1);
      double n = calc::rpm(C.tvc, C.tD);
      if (num(tr("Turtall n"), tr("o/min"), n, 1, 100000, 0)) C.tvc = calc::speed(n, C.tD);
      num(tr("Mating f"), tr("mm/omdr"), C.f, 0.001, 10, 4);
      double vf = n * C.f;
      if (num(tr("Mating vf"), "mm/min", vf, 0.01, 100000, 1)) C.f = vf / n;
      num(tr("Neseradius rε"), "mm", C.re, 0.01, 50);
      num(tr("Skjæredybde ap"), "mm", C.tap, 0.001, 100);
      num(tr("Innstillingsvinkel κ"), "°", C.tkr, 5, 120, 1);
      head(tr("Overflate"));
      out(tr("Ra med denne matingen"), fmt(calc::ra(C.re, C.f), 3) + " µm", tr("Teoretisk, fra mating og neseradius. Wiper-skjær gir finere, slitasje og løsegg gir grovere."));
      out("Rt", fmt(calc::rt(C.re, C.f), 2) + " µm");
      num(tr("Ønsket Ra"), "µm", C.tRa, 0.01, 100);
      const double fr = calc::stepForRa(C.re, C.tRa);
      out(tr("gir høyst f"), fmt(fr, 4) + tr(" mm/omdr"));
      ImGui::SameLine(0, 12); if (ImGui::SmallButton(tr("Bruk"))) C.f = fr;
      if (fr > C.re) ImGui::TextDisabled("%s", tr("Matingen er større enn neseradien. Hold den under halve radien."));
      head(tr("Spon, avvirkning og effekt"));
      const double kr = C.tkr > 90 ? 180 - C.tkr : C.tkr, he = C.f * std::sin((C.tap < C.re ? std::min(kr, calc::krRadius(C.tap, C.re)) : kr) * calc::RAD);
      out(tr("Sponlykkelse hex"), fmt(he, 4) + " mm");
      matCombo();
      const double Q = C.tvc * C.tap * C.f, kW = calc::power(Q, calc::kc(mat(), he)) / (C.eta / 100);
      out(tr("Avvirkning"), fmt(Q, 1) + " cm³/min");
      out(tr("Effekt, anslått"), fmt(kW, 2) + " kW");
      num(tr("Lengde"), "mm", C.len, 0.01, 10000);
      out(tr("Tid"), dur(C.len / std::max(1e-9, vf)));
      insert(n, C.f, true);
      ImGui::EndTabItem();
    }
    if (tab(tr("Sidesteg"), 2)) {
      ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", tr("Radiusfres, eller hjørneradien på en torusfres, på plan eller svakt buet flate.")); ImGui::PopTextWrapPos();
      num(tr("Radius på skjæret"), "mm", C.bR, 0.01, 500);
      head(tr("Sidesteg for Ra"));
      num(tr("Ønsket Ra"), "µm", C.bRa, 0.001, 200);
      const double s = calc::stepForRa(C.bR, C.bRa);
      out(tr("gir høyst ae"), fmt(s, 4) + " mm", tr("Målt på tvers av banen, langs flaten"));
      ImGui::SameLine(0, 12); if (ImGui::SmallButton(tr("Bruk"))) C.bae = s;
      num(tr("Sidesteg ae"), "mm", C.bae, 0.0001, 1000, 4);
      out(tr("Ra på tvers"), fmt(calc::ra(C.bR, C.bae), 3) + " µm");
      out(tr("Rygghøyde Rt"), fmt(calc::rt(C.bR, C.bae), 3) + " µm");
      head(tr("Langs banen"));
      num(tr("Antall tenner"), "", C.bz, 1, 100, 0);
      num(tr("Mating per tann fz"), "mm", C.bfz, 0.0001, 10, 4);
      out(tr("Ra langs banen"), fmt(calc::ra(C.bR, C.bfz), 3) + " µm", tr("Lik ruhet begge veier får du når mating per tann er lik sidesteget"));
      head(tr("Turtall"));
      num(tr("Skjæredybde ap"), "mm", C.bap, 0.001, 500);
      num(tr("Skjærehastighet vc"), "m/min", C.bvc, 0.1, 10000, 1);
      const double De = calc::effDia(2 * C.bR, C.bR, C.bap), n = calc::rpm(C.bvc, De);
      out(tr("Diameter i inngrep"), fmt(De, 3) + " mm", tr("Radiusfres med akse vinkelrett på flaten. Med torusfres er diameteren større."));
      out(tr("Turtall n"), fmt(n, 0) + tr(" o/min"));
      out(tr("Mating vf"), fmt(n * C.bfz * C.bz, 0) + " mm/min");
      insert(n, n * C.bfz * C.bz, false);
      ImGui::EndTabItem();
    }
    if (tab(tr("Boring og gjenger"), 3)) {
      head(tr("Boring"));
      num(tr("Diameter"), "mm", C.dD, 0.05, 500);
      num(tr("Skjærehastighet vc"), "m/min", C.dvc, 0.1, 2000, 1);
      double n = calc::rpm(C.dvc, C.dD);
      if (num(tr("Turtall n"), tr("o/min"), n, 1, 200000, 0)) C.dvc = calc::speed(n, C.dD);
      num(tr("Mating fn"), tr("mm/omdr"), C.dfn, 0.0001, 10, 4);
      double vf = n * C.dfn;
      if (num(tr("Mating vf"), "mm/min", vf, 0.01, 100000, 1)) C.dfn = vf / n;
      num(tr("Spissvinkel"), "°", C.dang, 30, 180, 1);
      num(tr("Dybde til full diameter"), "mm", C.dl, 0.01, 5000);
      const double tip = calc::drillTip(C.dD, C.dang);
      out(tr("Spissen er"), fmt(tip, 3) + tr(" mm, bor til ") + fmt(C.dl + tip, 3));
      out(tr("Avvirkning"), fmt(calc::drillMrr(C.dD, vf), 1) + " cm³/min");
      out(tr("Tid"), dur((C.dl + tip) / std::max(1e-9, vf)));
      insert(n, vf, false);
      head(tr("Gjenging"));
      num(tr("Gjengediameter"), "mm", C.gD, 0.5, 500);
      num(tr("Stigning P"), "mm", C.P, 0.05, 50);
      num(tr("Skjærehastighet"), "m/min", C.gvc, 0.1, 500, 1);
      const double gn = calc::rpm(C.gvc, C.gD);
      out(tr("Turtall n"), fmt(gn, 0) + tr(" o/min"));
      out(tr("Mating vf"), fmt(gn * C.P, 1) + " mm/min");
      out(tr("Hull for skjærende tapp"), "ø" + fmt(C.gD - C.P, 2), tr("D minus stigningen"));
      out(tr("Hull for formende tapp"), "ø" + fmt(C.gD - C.P / 2, 2) + tr(" omtrent"), tr("Kontroller mot tabellen fra leverandøren"));
      ImGui::EndTabItem();
    }
    C.want = -1;
    ImGui::EndTabBar();
  }
  ImGui::End();
}
void App::calcTab(int i) { C.want = i; calcWin = true; }
// Det som er hentet, til skriptet GUI: skjærehastighet og mating (fz, f, fn eller stigning)
std::string App::calcText() {
  const double v[4][2] = {{C.vc, C.fz}, {C.tvc, C.f}, {0, 0}, {C.dvc, C.dfn}};
  const int i = std::max(0, std::min(3, C.tab));
  return "vc " + fmt(v[i][0], 1) + " f " + fmt(v[i][1], 4) + "; " + C.from;
}
