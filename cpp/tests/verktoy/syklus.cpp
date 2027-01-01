// Syklusveiviseren: «Oppdater» skal bare endre det som er endret i skjemaet. Ventet resultat er skrevet for hånd.
#include <cstdio>

#include "engine/util.h"
#include "ui/cycles.h"
#include "ui/files.h"
using namespace nc;
using json = nlohmann::json;

static int nFeil = 0, nProvd = 0;
static void lik(const std::string& hva, const std::string& fikk, const std::string& ventet) {
  nProvd++;
  if (fikk == ventet) return;
  nFeil++;
  std::printf("FEIL %s\n  fikk   «%s»\n  ventet «%s»\n", hva.c_str(), fikk.c_str(), ventet.c_str());
}
static json C;
struct Endr { const char *id, *v; };
// Finn syklusen på linje i, endre feltene og gi de nye linjene. err: feltene som mangler
static std::string oppdater(const std::string& kode, int i, std::initializer_list<Endr> e, const char* g, const char* ctl = "maz", std::string* err = nullptr) {
  const auto L = splitLines(kode);
  auto h = cyc::cycleAt(C, L, i, ctl);
  if (!h) return "ingen syklus";
  if ((*h->c)["g"] != g) return "fant " + (*h->c)["g"].get<std::string>();
  const std::vector<std::string> seg(L.begin() + h->s, L.begin() + h->s + h->n);
  auto v = cyc::readCycle(*h->c, seg).v;
  for (auto& x : e) v[x.id] = x.v;
  auto b = cyc::updateCycle(*h->c, seg, v);
  if (err) *err = join(b.err, ", ");
  return b.code;
}

int main() {
  std::string t;
  if (!files::read("data/data.json", t)) { std::printf("finner ikke data/data.json\n"); return 1; }
  C = json::parse(t)["cycles"];

  // ---- Uten endring skal linjene være nøyaktig like ----
  for (auto& [g, k] : std::initializer_list<std::pair<const char*, const char*>>{
           {"G83", "N100 G99 G83 X20. Z-30. R2. Q5. F0.1 K3 M8 (HULL 1)"},  // Y gjelder fra linjen før
           {"G83", "N20 G83 Z-15. R2. Q4. F250 M8 (4 HULL D6)"},
           {"G82", "N30 G82 Z-5. R2. F100"},
           {"G283", "/N40 G283 Z-12. R-3. Q3. F0.1"},
           {"G271", "N20 G271 U2. R0.5 M8\nN21 G271 P30 Q40 F0.3 S180 (GROV)"},
           {"G276", "G276 P010060 R0.04\nG276 X27.546 Z-27. P1.227 Q0.35 F2."},
           {"G274", "G274 R0.5\nG274 Z-20. Q5. F0.1"},
           {"G81", "G81X#101Y-[#5+2.]Z-5.R2.F200"},
           {"G130", "N5 G19\nG130 R2. Z-10. D20. T10. F100 K1 Q0 M1\nX0. Y10. M9"},
           {"G140", "G140 X[#1+2.] Y0. D0.2 H5. [OLE F2] F100 (TEKST)"},
           {"G07.1", "G19 G07.1 C25."}, {"G68", "G68 X0 Y0 Z0 I0. J1. K0. R45."}, {"G12", "G13 I20. D5 F300"}})
    lik(std::string("uendret ") + k, oppdater(k, 0, {}, g), k);

  // ---- En endring rører bare sitt eget ord ----
  const std::string h = "N100 G99 G83 X20. Z-30. R2. Q5. F0.1 K3 M8 (HULL 1)";
  lik("dybden", oppdater(h, 0, {{"0z", "-32,5"}}, "G83"), "N100 G99 G83 X20. Z-32.5 R2. Q5. F0.1 K3 M8 (HULL 1)");
  lik("Y settes inn etter X", oppdater(h, 0, {{"0y", "15"}}, "G83"), "N100 G99 G83 X20. Y15. Z-30. R2. Q5. F0.1 K3 M8 (HULL 1)");
  lik("X fjernes og Y settes inn", oppdater(h, 0, {{"0x", ""}, {"0y", "15"}}, "G83"), "N100 G99 G83 Y15. Z-30. R2. Q5. F0.1 K3 M8 (HULL 1)");
  lik("G99 til G98", oppdater(h, 0, {{"0ret", "G98"}}, "G83"), "N100 G98 G83 X20. Z-30. R2. Q5. F0.1 K3 M8 (HULL 1)");
  lik("G99 bort", oppdater(h, 0, {{"0ret", ""}}, "G83"), "N100 G83 X20. Z-30. R2. Q5. F0.1 K3 M8 (HULL 1)");
  lik("M8 er ikke hullaksen i G130", oppdater("N5 G19\nG130 R2. Z-10. D20. T10. F100 K1 Q0 M8\nX0. Y10.", 1, {{"1m", "1"}}, "G130"), "N5 G19\nG130 R2. Z-10. D20. T10. F100 K1 Q0 M1 M8\nX0. Y10.");
  {  // et antall eller en tid i ms må være et helt tall: P0.5 er ikke et halvt sekund
    auto galt = [&](const char* g, const char* id, const char* v) {
      for (auto& c : C) if (c["g"] == g) { auto a = cyc::defaults(c); a[id] = v; return std::to_string(cyc::buildCycle(c, a).bad.size()); }
      return std::string("?");
    };
    lik("P0.5", galt("G82", "0p", "0,5"), "1"); lik("P500", galt("G82", "0p", "500"), "0"); lik("P500.", galt("G82", "0p", "500."), "0"); lik("P#1", galt("G82", "0p", "#1"), "0");
    lik("P i G276", galt("G276", "0m", "#1") + galt("G276", "0m", "100") + galt("G276", "0m", "2"), "110");
  }
  lik("G98 til", oppdater("N1 G83 Z-15. R2. Q4. F250 M8", 0, {{"0ret", "G98"}}, "G83"), "N1 G98 G83 Z-15. R2. Q4. F250 M8");
  lik("F uten punktum forblir uten", oppdater("G81 Z-5. R2. F250 M8", 0, {{"0f", "300"}}, "G81"), "G81 Z-5. R2. F300 M8");
  lik("gjentakelser sist", oppdater("G81 Z-5. R2. F250 (A)", 0, {{"0l", "4"}}, "G81"), "G81 Z-5. R2. F250 L4 (A)");
  lik("andre linje", oppdater("N20 G271 U2. R0.5 M8\nN21 G271 P30 Q40 F0.3 S180 (GROV)", 1, {{"1u", "0.4"}}, "G271"), "N20 G271 U2. R0.5 M8\nN21 G271 P30 Q40 U0.4 F0.3 S180 (GROV)");
  lik("gjengevinkel", oppdater("G276 P010060 R0.04\nG276 X27.546 Z-27. P1.227 Q0.35 F2.", 0, {{"0a", "55"}}, "G276"), "G276 P010055 R0.04\nG276 X27.546 Z-27. P1.227 Q0.35 F2.");
  lik("sylinder, radius", oppdater("N7 G19 G07.1 C25. M8", 0, {{"0rr", "30"}}, "G07.1"), "N7 G19 G07.1 C30. M8");
  lik("sylinder, akse", oppdater("N7 G19 G07.1 C25. M8", 0, {{"0ax", "U"}}, "G07.1"), "N7 G19 G07.1 U25. M8");
  lik("dreieakse i G68", oppdater("G68 X0 Y0 Z0 I0. J1. K0. R45. (B)", 0, {{"0ax", "I1 J0 K0"}}, "G68"), "G68 X0 Y0 Z0 I1 J0 K0 R45. (B)");
  lik("G12 til G13", oppdater("N1 G12 I20. D5 F300 M8", 0, {{"0gg", "G13"}}, "G12"), "N1 G13 I20. D5 F300 M8");
  lik("tekst i G140", oppdater("G140 X0. Y0. H5. [OLE F2] F100 (T)", 0, {{"0txt", "kari"}}, "G140"), "G140 X0. Y0. H5. [KARI] F100 (T)");

  for (auto& c : C) if (c["g"] == "G08.5") lik("ny G08.5", cyc::buildCycle(c, {{"0ox", "X0"}, {"0i", "1.5"}, {"0k", "1"}}).code, "G08.5 P2 X0 I1.5 K1.\n(DREIING)\nG08.5 P0");  // som i håndboken

  // ---- Påkrevde felt: bare det som tømmes, mangler ----
  std::string err;
  oppdater("N30 G83 X10.", 0, {}, "G83", "maz", &err); lik("gjelder fra før", err, "");
  oppdater(h, 0, {{"0z", ""}}, "G83", "maz", &err); lik("tømt dybde", err, "Z bunn av hullet");

  // ---- G-kodesystem A: dreiesyklusene skal ikke tolkes som fresesykluser ----
  for (const char* ctl : {"fl", "ntx", "qt"})
    for (const char* k : {"G76 X27.546 Z-27. P1227 Q350 F2.", "G74 Z-20. Q5000 F0.1", "G73 P10 Q20 U0.4 W0.1 F0.2", "G83 X0. C90. Z-30. Q5000 F0.1 M31", "G84 Z-20. F1.5", "G87 X20. R-4. Q3000 F0.08"})
      lik(std::string(ctl) + " " + k, oppdater(k, 0, {}, "", ctl), "ingen syklus");

  // ---- Alle syklusene i veiviseren: bygg, pakk inn i N, M8 og kommentar, og endre ett felt om gangen ----
  for (auto& c : C) {
    const std::string g = c["g"];
    const int n = (int)c["lines"].size();
    if (!n) continue;
    auto v = cyc::defaults(c);
    int li = 0, k = 2;
    for (auto& ln : c["lines"]) { for (auto& f : ln) if (auto& x = v[cyc::key(li, f)]; x.empty() && !f["o"].contains("s")) x = f["o"].value("br", 0) ? "TEKST" : std::to_string(k++); li++; }
    auto L = splitLines(cyc::buildCycle(c, v).code);
    L.resize((size_t)n);
    std::string kode;
    for (int i = 0; i < n; i++) kode += (i ? "\n" : "") + ("N" + std::to_string(i + 1) + " ") + L[(size_t)i] + " M8 (A)";
    lik(g + " uendret", oppdater(kode, n - 1, {}, g.c_str()), kode);
    li = 0;
    for (auto& ln : c["lines"]) { for (auto& f : ln) {
      if (f["o"].value("fix", 0) || f["o"].value("k", 0)) continue;
      const std::string id = cyc::key(li, f), gml = v[id];
      std::string ny = f["o"].value("br", 0) ? "NY" : "77";
      if (f["o"].contains("s")) for (auto& s : f["o"]["s"]) if (s[0] != gml && s[0] != "") ny = s[0];
      auto v2 = v; v2[id] = ny;
      auto M = splitLines(cyc::buildCycle(c, v2).code);
      M.resize((size_t)n);
      std::string vent;
      for (int i = 0; i < n; i++) vent += (i ? "\n" : "") + ("N" + std::to_string(i + 1) + " ") + M[(size_t)i] + " M8 (A)";
      lik(g + " felt " + id, oppdater(kode, n - 1, {{id.c_str(), ny.c_str()}}, g.c_str()), vent);
    } li++; }
  }
  std::printf("%d av %d prøver av syklusveiviseren stemmer\n", nProvd - nFeil, nProvd);
  return nFeil ? 1 : 0;
}
