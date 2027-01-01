// Maskinene programmet kjenner. ALT som skiller én maskin fra en annen, står i tabellen i machines.cpp.
// Ny maskin: én oppføring der, eventuelt en regel i detect() i index.cpp, og en gruppe i data/data.json for oppslaget.
// Menyer, innstillinger, tidsmodell, kontroller, oppslag, kodesnutter og testene «maskiner» og «fuzz» følger tabellen.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "timing.h"

namespace nc {

struct MachineDef {
  std::string id;        // lagres i innstillinger og økt: skal aldri endres
  std::string name;      // vises til brukeren
  std::string ref;       // overskrifter i oppslaget med denne teksten gjelder bare denne maskinen
  std::string note;      // hva som er anslått eller ukjent

  // ---- Styring ----
  bool sysA = true;      // G-kodesystem A: U/V/W er inkrementelle, G90/G92/G94 er sykluser, G98/G99 er mating
  bool mazatrol = false; // Mazak EIA: IF/ELSE/ENDIF, DO1–DO127, L som antall i borsyklus, tall uten punkt i mm i sykluser
  bool g92S = false;     // turtallsgrensen settes med G92 S (ellers G50 S når sysA)
  bool g361 = false;     // verktøyskifte med G361/G362 B D, og G43 H som må stå alene
  bool peckFrac = false; // G83.5/G83.6 velger boremåte
  bool g75bore = false;  // G75, G77, G78 og G79 er borsykluser
  bool g109 = false;     // to revolvere i samme program: G109 L1/L2, og P alene som ventekode
  int waitLo = 0, waitHi = -1;  // M-koder som venter på den andre kanalen
  bool matrix = false;   // fra håndboken til Mazatrol Matrix (Integrex): G4 i omdreininger i G95, og speiling med M91/M92. Ikke kjent for andre
  std::string sysAx = "XYZABC";  // akserekkefølgen i #5001–, #5021–, #5041–, #5061–, #5201– og #7001–

  // ---- Akser ----
  bool mt = false;       // fresehode med B-akse
  double b0 = 0;         // vinkelen mellom verktøyet og spindelen når B står i 0
  bool uIsC = false;     // U dreier andre spindel (C2)
  bool tcpOpt = false;   // brukeren velger om G43.4 følger delen (parameter F85 bit 2)
  bool tail = false;     // bakdokke med egne M-koder

  // ---- Spindler ----
  // M-kode og spindelen den starter: 0 fres, 1 hoved, 2 andre, -1 fres når C-aksen er i bruk og ellers hoved.
  // Koden må ende på 3 (med klokken) eller 4 (mot klokken).
  std::vector<std::pair<int, int>> spin{{3, -1}, {4, -1}};
  std::vector<std::pair<int, int>> stop{{5, 0}, {5, 1}};  // M-kode og spindelen den stopper
  bool millKnown = true; // M-kodene for fresespindelen er kjent, så retningen kan kontrolleres
  int sub1 = 0, sub2 = 0;     // M-kodene som velger hovedspindel og andre spindel
  std::vector<int> cOff{3, 4};  // M-koder som slipper C-aksen

  // ---- Tall fra datablad eller anslag ----
  TimeCfg time;
  double smax[3] = {0, 0, 0};  // høyeste turtall: fres, hoved, andre (0 = ikke kontroller)
  struct { std::string label, tip, b0, b1, y0, y1; } lim;  // «Fyll inn for …» i endebegrensninger. Tom label = ingen knapp
  int chuck[2] = {12, 10};     // kjoks i tommer på hoved- og andre spindel

  std::vector<std::pair<std::string, std::string>> snippets;  // kodesnutter: navn og kode

  int spinOf(int m, bool cm) const { for (auto& s : spin) if (s.first == m) return s.second < 0 ? (cm ? 0 : 1) : s.second; return -1; }
  bool stops(int m, int k) const { for (auto& s : stop) if (s.first == m && s.second == k) return true; return false; }
  bool ownSpin() const { for (auto& s : spin) if (s.second == 0) return true; return false; }  // fresespindelen har egne M-koder
  bool isWait(double m) const { return m >= waitLo && m <= waitHi; }
  bool offC(int m) const { for (int x : cOff) if (x == m) return true; return false; }
};

const std::vector<MachineDef>& machines();
bool knownMachine(const std::string& id);
// Ukjent navn gir Fanuc dreiebenk. «mill» er en enkel fres som bare testene mot JavaScript bruker
const MachineDef& machineDef(const std::string& id);

}  // namespace nc
