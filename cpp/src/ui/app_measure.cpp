// Måling i plottet og på emnet, og klikk på en flate som går til linjen som laget den
#include <cmath>

#include "app.h"
#include "background.h"
#include "theme.h"
#include "../engine/i18n.h"

using namespace nc;

namespace {
D3 sub(const D3& a, const D3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
double dot(const D3& a, const D3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
double len(const D3& a) { return std::sqrt(dot(a, a)); }
bool surf(const SurfPick& p) { return p.kind == SurfPick::FACE || p.kind == SurfPick::EDGE; }
D3 onAxis(const D3& p, const D3& c, const D3& a, double off) { const double t = dot(sub(p, c), a) + off; return {c[0] + a[0] * t, c[1] + a[1] * t, c[2] + a[2] * t}; }
std::vector<D3> circle(const D3& c, const D3& a, double R) {
  D3 e = std::fabs(a[0]) < 0.9 ? D3{1, 0, 0} : D3{0, 1, 0};
  const double k = dot(e, a);
  for (int i = 0; i < 3; i++) e[(size_t)i] -= k * a[(size_t)i];
  const double l = len(e);
  for (double& x : e) x /= l;
  const D3 w = {a[1] * e[2] - a[2] * e[1], a[2] * e[0] - a[0] * e[2], a[0] * e[1] - a[1] * e[0]};
  std::vector<D3> r;
  for (int i = 0; i < 96; i++) { const double t = i * PI / 48; r.push_back({c[0] + (e[0] * std::cos(t) + w[0] * std::sin(t)) * R, c[1] + (e[1] * std::cos(t) + w[1] * std::sin(t)) * R, c[2] + (e[2] * std::cos(t) + w[2] * std::sin(t)) * R}); }
  return r;
}
const char* KIND[6] = {"", N_("flate"), N_("kant"), N_("hjørne"), N_("snittflate"), N_("bane")};  // oversettes der de vises
}  // namespace

void App::measClear() { measP.clear(); measOut.clear(); plot.measDraw = {}; plot.measN = 0; }
// Punkter fra et annet program kan ikke måles sammen med dette
void App::measCheck() { if (sim && sim->docId != measDoc) { measClear(); measDoc = sim->docId; } }
void App::measMode(int k) { plot.meas = k; measWin = k > 0; measClear(); }

void App::measPick(const Plot::Click& c) {
  const int mode = plot.meas;
  const bool la = sim && cur() && plot.lathe;
  measCheck();
  auto pos3 = [&](const D3& p) { return std::string("X") + (la ? "ø" : "") + fmt(la ? 2 * p[0] : p[0], 3) + "  Y" + fmt(p[1], 3) + "  Z" + fmt(p[2], 3); };
  auto axisName = [](const D3& a) { for (int k = 0; k < 3; k++) if (std::fabs(a[(size_t)k]) > 0.99995) return std::string(tr("langs ")) + "XYZ"[k]; return tr("mot Z: ") + fmt(std::acos(std::min(1.0, std::fabs(a[2]))) * 180 / PI, 2) + "°"; };
  if (measP.size() >= 2 || (measP.size() == 1 && measP[0].sp != c.sp) || mode == 2) measClear();
  auto& D = plot.measDraw;
  D.sp = c.sp;
  if (mode == 2) {
    if (c.p.kind == SurfPick::PATH) {  // bue i banen
      const Step& s = sim->m->steps[(size_t)c.p.step];
      auto P = [&](int i) { return D3{sim->m->pts[(size_t)i * 3], sim->m->pts[(size_t)i * 3 + 1], sim->m->pts[(size_t)i * 3 + 2]}; };
      if ((s.t != 2 && s.t != 3) || s.b - s.a < 2) { measOut = {tr("Dette er ikke en bue i banen. Klikk på en rund flate eller en G2/G3.")}; return; }
      const int j = std::min((s.b - s.a) / 3, 24);  // høyst 120° mellom punktene. En skruelinje med flere omdreininger (P) ga ellers punkter over hverandre
      const D3 a = P(s.a), b = P(s.a + j), d = P(s.a + 2 * j), e = P(s.a + 3 * j);
      auto cross = [](const D3& x, const D3& y) { return D3{x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0]}; };
      D3 u = sub(b, a), v = sub(d, a);
      // stiger buen (heliks), måles den sett langs aksen. Annendifferansene av jevnt fordelte punkter står på tvers av den
      const D3 h = cross(sub(sub(d, b), u), sub(sub(e, d), sub(d, b)));
      const double hh = dot(h, h);
      if (hh > 1e-18) { const double ku = dot(u, h) / hh, kv = dot(v, h) / hh; for (size_t k = 0; k < 3; k++) { u[k] -= ku * h[k]; v[k] -= kv * h[k]; } }
      const D3 n = cross(u, v);
      const double n2 = dot(n, n), uu = dot(u, u), vv = dot(v, v);
      if (n2 < 1e-12) { measOut = {tr("Buen er for kort til å måles")}; return; }
      D3 o;  // senter = a + ((v²)(n x u)·(-1) + ...) / 2n²
      const D3 nu = {n[1] * u[2] - n[2] * u[1], n[2] * u[0] - n[0] * u[2], n[0] * u[1] - n[1] * u[0]}, vn = {v[1] * n[2] - v[2] * n[1], v[2] * n[0] - v[0] * n[2], v[0] * n[1] - v[1] * n[0]};
      for (size_t k = 0; k < 3; k++) o[k] = a[k] + (vv * nu[k] + uu * vn[k]) / (2 * n2);
      const double R = len(sub(o, a)), l = std::sqrt(n2);
      D.ring = circle(o, {n[0] / l, n[1] / l, n[2] / l}, R); D.at = c.p.p; D.label = "Ø" + fmt(2 * R, 3);
      measOut = {tr("Diameter ") + fmt(2 * R, 3) + tr("   (radius ") + fmt(R, 3) + ")", tr("Bue i banen, linje ") + std::to_string(s.line + 1), tr("Senter ") + pos3(o)};
      return;
    }
    if (!surf(c.main) || !c.s) { measOut = {tr("Klikk på en rund flate på emnet")}; return; }
    const CylFit f = fitCylinder(*c.s, c.main.p, c.main.n);
    D.pts = {c.p.p}; D.at = c.p.p;
    const D3 ax = plot.fromMain(f.ok ? f.axis : D3{0, 0, 1}, c.sp, true);
    // kjegler og svært smale flater: diameteren rundt spindelen
    const double r = std::hypot(c.main.p[0], c.main.p[1]), tang = r > 1e-6 ? std::fabs(-c.main.n[0] * c.main.p[1] + c.main.n[1] * c.main.p[0]) / r : 1, rad = r > 1e-6 ? std::fabs(c.main.n[0] * c.main.p[0] + c.main.n[1] * c.main.p[1]) / r : 0;
    if (f.ok) {
      const D3 q = onAxis(c.p.p, plot.fromMain(f.c, c.sp), ax, 0);
      D.ring = circle(q, ax, f.R); D.label = "Ø" + fmt(2 * f.R, 3);
      measOut = {tr("Diameter ") + fmt(2 * f.R, 3) + tr("   (radius ") + fmt(f.R, 3) + ")", std::string(f.inside ? tr("Innvendig") : tr("Utvendig")) + tr(", akse ") + axisName(ax), tr("Senter ") + pos3(q), tr("Målt over ") + fmt(f.arc, 0) + tr("° av omkretsen, spredning ") + fmt(f.rms, 4) + " mm"};
      if (f.arc < 60) measOut.push_back(tr("Kort bue: diameteren er mindre sikker"));
    } else if (!f.plane && r > 0.2 && tang < 0.02 && rad > 0.02) {
      const D3 q = plot.fromMain({0, 0, c.main.p[2]}, c.sp);
      D.ring = circle(q, {0, 0, 1}, r); D.label = "Ø" + fmt(2 * r, 3);
      const double nz = std::fabs(c.main.n[2]);
      measOut = {tr("Diameter ") + fmt(2 * r, 3) + tr(" ved Z") + fmt(q[2], 3), nz < 0.001 ? std::string(tr("Dreid flate rundt spindelen")) : tr("Kjegle eller radius rundt spindelen, flaten står ") + fmt(std::asin(std::min(1.0, nz)) * 180 / PI, 2) + tr("° mot Z")};
    } else { D.label.clear(); measOut = {f.plane ? tr("Flaten er plan") : f.cone ? tr("Flaten er en kjegle. Diameteren kan bare måles når den går rundt spindelen.") : tr("Fant ingen sylinder her. Klikk midt på den runde flaten.")}; }
    return;
  }
  if (c.p.kind == SurfPick::SECTION && mode != 1) { measOut = {tr("Klikk på kanten av snittet, ikke på snittflaten")}; return; }
  if (mode == 4 && measP.empty() && !surf(c.p)) { measOut = {tr("Klikk først på flaten dybden skal måles fra")}; return; }
  if (mode == 3 && c.p.kind == SurfPick::PATH && len(c.p.n) < 1e-9) { measOut = {tr("Klikk midt på en strek i banen, ikke på enden")}; return; }
  measP.push_back(c); plot.measN = (int)measP.size();
  D.pts.push_back(c.p.p); D.at = c.p.p;
  auto dirOf = [](const Plot::Click& q) { D3 n = q.p.n; const double l = len(n); if (l > 0) for (double& x : n) x /= l; return n; };
  if (measP.size() == 1) {
    measOut = {std::string(tr("Punkt 1 (")) + tr(KIND[c.p.kind]) + ")  " + pos3(c.p.p)};
    if (la) measOut.push_back(tr("Avstand fra aksen ") + fmt(std::hypot(c.p.p[0], c.p.p[1]), 3) + ", ø" + fmt(2 * std::hypot(c.p.p[0], c.p.p[1]), 3));
    if (mode == 3) { const D3 n = dirOf(c); const double a = std::acos(std::min(1.0, std::fabs(n[2]))) * 180 / PI; measOut.push_back(std::string(c.p.kind == SurfPick::PATH ? tr("Streken") : tr("Flaten")) + tr(" står ") + fmt(c.p.kind == SurfPick::PATH ? a : 90 - a, 2) + tr("° mot Z-aksen")); }
    measOut.push_back(mode == 1 ? tr("Klikk på punkt 2") : mode == 3 ? tr("Klikk på flate eller strek 2") : tr("Klikk på bunnen eller et punkt på den andre flaten"));
    return;
  }
  const Plot::Click &A = measP[0], &B = measP[1];
  const D3 d = sub(B.p.p, A.p.p);
  D.at = {(A.p.p[0] + B.p.p[0]) / 2, (A.p.p[1] + B.p.p[1]) / 2, (A.p.p[2] + B.p.p[2]) / 2};
  const double nn = angleBetween(A.p.n, B.p.n);
  const bool faces = surf(A.p) && surf(B.p);
  if (mode == 1) {
    D.lines.push_back({A.p.p, B.p.p}); D.label = fmt(len(d), 3);
    measOut = {tr("Avstand ") + fmt(len(d), 3), "ΔX " + fmt(std::fabs(d[0]), 3) + (la ? " (ø" + fmt(2 * std::fabs(d[0]), 3) + ")" : "") + "   ΔY " + fmt(std::fabs(d[1]), 3) + "   ΔZ " + fmt(std::fabs(d[2]), 3)};
    if (A.p.kind == SurfPick::FACE && B.p.kind == SurfPick::FACE && (nn < 0.5 || nn > 179.5)) measOut.push_back(tr("Mellom de parallelle flatene ") + fmt(std::fabs(dot(d, A.p.n)), 3));
    measOut.push_back(std::string("1 (") + tr(KIND[A.p.kind]) + ")  " + pos3(A.p.p)); measOut.push_back(std::string("2 (") + tr(KIND[B.p.kind]) + ")  " + pos3(B.p.p));
  } else if (mode == 3) {
    // flater: vinkelen mellom planene. Strek mot flate: mot planet
    double a = nn;
    if (faces || (A.p.kind == SurfPick::PATH && B.p.kind == SurfPick::PATH)) a = std::min(nn, 180 - nn); else a = std::fabs(90 - nn);
    D.label = fmt(a, 2) + "°";
    measOut = {tr("Vinkel ") + fmt(a, 2) + "°", tr("Utvendig ") + fmt(180 - a, 2) + "°"};
  } else {
    const double h = dot(d, A.p.n);
    D3 q; for (size_t k = 0; k < 3; k++) q[k] = B.p.p[k] - A.p.n[k] * h;
    D.lines.push_back({q, B.p.p}); D.lines.push_back({A.p.p, q}); D.label = fmt(std::fabs(h), 3); D.at = B.p.p;
    measOut = {(h < 0 ? tr("Dybde ") : tr("Høyde ")) + fmt(std::fabs(h), 3), tr("Vinkelrett på den første flaten")};
  }
}

// Klikk på emnet: finn steget som laget flaten
void App::surfClick(const Plot::Click& c) {
  if (c.main.kind == SurfPick::SECTION) { msg(tr("Snittflaten er ikke laget av et verktøy. Klikk på kanten av snittet, eller bruk 3D.")); return; }
  if (!solidRun || !sim || !sim->m || !c.s) return;
  auto j = std::make_shared<SurfJob>();
  j->sim = sim->gen; j->at = c.p.p; j->sp = c.sp;
  surfJob = j;
  auto run = solidRun; auto m = sim->m; auto s = c.s; const D3 p = c.main.p, n = c.main.n; const int pos = std::min(c.pos, (int)m->steps.size());
  msg(tr("Finner linjen som laget flaten …"));
  bg::start("flate", [j, run, m, s, p, n, pos] { j->step = stepOfSurface(*run, *m, *s, p, n, pos); j->done = true; }, [j](const char* why) { j->fail = why; j->done = true; });
}
void App::surfPoll() {
  if (!surfJob || !surfJob->done) return;
  auto j = surfJob; surfJob.reset();
  surfLast = -2;
  if (j->fail) { msg(std::string(tr("Fant ikke linjen: ")) + j->fail); return; }
  if (!sim || j->sim != sim->gen || !sim->m) return;
  surfLast = j->step;
  if (j->step == -1) { msg(tr("Flaten er råemnet. Den er ikke bearbeidet.")); return; }
  if (j->step < 0 || j->step >= (int)sim->m->steps.size()) { msg(tr("Fant ikke linjen som laget flaten. Prøv midt på flaten.")); return; }
  const Step& s = sim->m->steps[(size_t)j->step];
  Document* dd = nullptr;
  for (auto& x : docs) if (x->id == s.doc) dd = x.get();
  gotoLine(s.line, dd);
  plot.hl = {j->step};
  std::string t = s.ti >= 0 && s.ti < (int)tnames.size() ? tnames[(size_t)s.ti] : "T" + fmt(s.T);
  if (s.ti >= 0 && s.ti < (int)tdefs.size()) t += " " + std::string(toolKindName(tdefs[(size_t)s.ti].kind)) + " " + toolSummary(tdefs[(size_t)s.ti]);
  msg(tr("Flaten er laget av ") + t + tr(", linje ") + std::to_string(s.line + 1), 10);
}

void App::measWindow() {
  surfPoll(); measCheck();
  if (!measWin) { if (plot.meas) { plot.meas = 0; measClear(); } return; }
  ImGui::SetNextWindowSize(ImVec2(360 * scale, 0), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - 380 * scale, 520 * scale), ImGuiCond_FirstUseEver);
  if (ImGui::Begin(tr("Måling"), &measWin, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
    const char* N[4] = {tr("Avstand"), tr("Diameter"), tr("Vinkel"), tr("Dybde")};
    for (int k = 0; k < 4; k++) { if (k) ImGui::SameLine(); if (ImGui::RadioButton(N[k], plot.meas == k + 1)) measMode(k + 1); }
    if (plot.meas == 1 || plot.meas == 2 || plot.meas == 3) ImGui::Checkbox(tr("Fest også til banen"), &plot.measPath);
    ImGui::Separator();
    const char* H[4] = {tr("Klikk på to punkter. Markøren fester seg til kanter (trekant), hjørner (firkant) og endene av banen (ring)."), tr("Klikk på et hull, en tapp, en radius eller en dreid flate."), tr("Klikk på to flater eller to streker i banen."), tr("Klikk på flaten det måles fra, og så på bunnen.")};
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 330 * scale);
    if (measOut.empty()) ImGui::TextDisabled("%s", H[std::max(1, plot.meas) - 1]);
    for (size_t i = 0; i < measOut.size(); i++) { if (!i) ImGui::PushFont(fUiB, 0); ImGui::TextUnformatted(measOut[i].c_str()); if (!i) ImGui::PopFont(); }
    ImGui::PopTextWrapPos();
    if (!measOut.empty()) {
      if (ImGui::Button(tr("Tøm"))) measClear();
      ImGui::SameLine();
      if (ImGui::Button(tr("Kopier"))) { std::string t; for (auto& x : measOut) t += x + "\n"; ImGui::SetClipboardText(t.c_str()); }
    }
    if (!plot.solidReady()) { ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 330 * scale); ImGui::TextDisabled("%s", tr("Slå på «Solid emne» for å måle på flater. Uten det måles bare banen.")); ImGui::PopTextWrapPos(); }
  }
  ImGui::End();
  if (ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::GetIO().WantTextInput && dlg.empty()) { if (measOut.empty()) measMode(0); else measClear(); }
}
