// Verktøy til simuleringen: tolking av kommentarer, geometri og innebygd katalog
#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>

#include "../engine/analyze.h"
#include "../engine/machine.h"
#include "../../third_party/json/json.hpp"

struct ToolDef {
  enum Kind { TURN = 0, GROOVE, THREAD, DRILL, SPOT, CHAMFER, TAP, REAM, ENDMILL, BALL, LOLLI, FACE, TSLOT, TMILL, UNKNOWN };
  int kind = UNKNOWN;
  double R = 0;        // neseradius/hjørneradius (dreiing, stikk) eller verktøyradius (fres, bor)
  double ang = 80;     // platevinkel (dreiing), gjengevinkel eller spissvinkel (bor, fasfres)
  double w = 0;        // stikkbredde eller skivebredde (0 = finnes fra banen / standard)
  bool known = false;  // radius funnet i teksten
  bool bare = false;   // typen er gjettet: kommentaren har bare en diameter (lagres ikke)
  bool angText = false;  // vinkelen sto i verktøyets egen kommentar (lagres ikke)
  // dreieplate
  char shape = 0;      // ISO-form: C D V W T S R E K (0 = ukjent)
  double ic = 0;       // innskrevet sirkel (0 = ukjent størrelse)
  double kr = 0;       // innstillingsvinkel (0 = finnes fra banen); også planfres
  bool face = false;   // κ gjelder planing (målt fra X-matingen, DCKNR) i stedet for lengdedreiing
  // programmert punkt. Stikk: 0 midt, 1 venstre/ytre, 2 høyre/indre hjørne. Dreiing: 0 tuppen (tangentene til neseradien i X og Z),
  // CROSS krysningspunktet mellom linjene som tangerer hele skjæret i X og Z. Med κ under 90° er det ene ytterpunktet det andre hjørnet
  enum { CROSS = 3 };
  int ref = 0;
  int inferred = 0;    // funnet fra programmet (inferGrooves): 1 hjørnet, 2 hjørnet og bredden
  // Skjæret mot grunnholderen: vinkelen mellom holderaksen og retningen fra spissen inn i skjæret (platens midtlinje på
  // dreiestål). Følger holderen, så samme verktøy blir riktig ved alle B-vinkler. -1: finnes fra banen.
  double sa = -1;
  int saSide = 0;      // hvilken vei skjæret er vridd: 0 finnes fra banen, 1 samme vei som B+, 2 motsatt
  // fres og bor
  double cr = 0;       // hjørneradius på fres
  double lc = 0;       // skjærlengde, stikkdybde (0 = standard)
  double tip = 0;      // diameter på spissen (fasfres), eller styrediameter på trinnbor (lc er da lengden til forsenkeren)
  double neck = 0;     // halsdiameter over skjæret (0 = standard)
  // holder for kollisjonskontroll (0 = ikke oppgitt)
  int rot = 0;             // dreieretning: 0 automatisk, 3 med klokken (M3), 4 mot klokken (M4)
  int z = 0;               // antall skjær (0 = anslått, se toolTeeth)
  int comp = 0;            // G41/G42: 0 automatisk, 1 banen er konturen, 2 banen er verktøysenteret
  double dr = 0;           // radius i korreksjonsregisteret (0 = samme som verktøyet)
  double hd = 0, out = 0;  // holderdiameter og utstikk fra spiss til holder
  std::string name;    // betegnelse, f.eks. "CNMG 120408"
  int src = 0;         // 0 standard, 1 kommentar, 2 valgt av bruker
  bool round() const { return kind >= DRILL && kind < UNKNOWN; }
  bool turning() const { return kind >= TURN && kind <= THREAD; }
};

ToolDef toolDefFromText(const std::string& text);
// Bruk resten av kommentarene ved verktøyskiftet: fabrikantkode, trinnbor, spissvinkel og platetype
void refineTool(ToolDef& d, const std::string& more);
const char* toolKindName(int k);
// Kort beskrivelse av målene, f.eks. "CNMG 120408 · R0.8 · 80°"
std::string toolSummary(const ToolDef& d);

// Skjærlengde på en dreieplate ut fra form og innskrevet sirkel
double insertEdge(char shape, double ic);
double insertAngle(char shape);
// Vanlige dreieholdere: innstillingsvinkel, plate og hvilket hjørne av den som skjærer (75°-holdere bruker 100°-hjørnet på C-plater)
struct TurnHolder { const char* code; double kr; char shape; double ang; bool face, bar; };
const std::vector<TurnHolder>& turnHolders();
// Platens midtlinje mot holderaksen når holderen står rett (PCLNR 45, DCRNR 35, DCKNR 55, borestang PCKNR 55)
double holderAngle(const TurnHolder& h);
// rel: sett vinkelen mot holderaksen (B-akse på skrå), ellers innstillingsvinkelen
void applyHolder(ToolDef& d, const TurnHolder& h, bool rel);
// Holderen verktøyet er satt opp med (-1 = ingen i listen). bar: skaftet er en borestang
int holderOf(const ToolDef& d, bool bar);
// ISO-kode som "CNMG 120408", "DCMT 11T304" eller "CNMG 432"
bool parseInsert(const std::string& text, ToolDef& d);

// Roterende verktøy som omdreiningslegeme: skjærende del (profil i avstand fra spissen) og hals
struct ToolProfile {
  struct Seg { double a0, r0, a1, r1; };
  std::vector<Seg> cut;
  bool ball = false; double ballR = 0, ballA = 0;  // kule: radius, senter og øvre grense
  double ballTop = 0;
  double R = 0, len = 0;      // største radius og lengden på skjærende del
  double neckR = 0, neckTo = 0;  // hals fra len til neckTo
};
// radiusen G41/G42 flytter banen med
inline double compRadius(const ToolDef& d) { return d.dr > 0 ? d.dr : d.kind == ToolDef::CHAMFER && d.tip > 0 ? d.tip / 2 : d.R; }
ToolProfile toolProfile(const ToolDef& d);
// Kroppen bak skjæret: hals, skaft og holder som kjeglestubber fra spissen og oppover.
// Mål som ikke er oppgitt anslås: skaft etter DIN 6535, lengder etter DIN 6527, spennhylse ER på HSK/Capto.
struct ToolBody {
  enum Part { NECK = 1, SHANK, HOLDER };
  struct Seg { double a0, r0, a1, r1; int part; };
  std::vector<Seg> seg;
  double shank = 0, out = 0, holder = 0;  // skaftdiameter, utstikk fra spiss til holder, holderdiameter
  bool est = true;                        // holdermålene er anslått
};
ToolBody toolBody(const ToolDef& d);
// Antall skjær: oppgitt, ellers det som er vanlig for størrelsen (est)
int toolTeeth(const ToolDef& d, bool& est);
// Tykkelse på dreieplaten etter størrelsen (ISO 1832)
double insertThick(const ToolDef& d);

struct CatItem { std::string group, name; ToolDef def; };
const std::vector<CatItem>& toolCatalog();

nlohmann::json toolToJson(const ToolDef& d);
bool toolFromJson(const nlohmann::json& j, ToolDef& d);
// Verktøynøkkel for overstyring: navn og kommentar, så T0101 i to programmer ikke blandes
std::string toolKey(const std::string& name, const std::string& text);

using ToolOver = std::map<std::string, ToolDef>;
std::vector<ToolDef> toolDefs(const nc::Machine& m, const nc::Analysis* a, const std::map<std::string, double>& rOver, const ToolOver& over, std::vector<std::string>* names = nullptr, std::vector<std::string>* texts = nullptr);
