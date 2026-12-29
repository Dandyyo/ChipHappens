// Tidsmodell: akselerasjon, hjørnefart, ilgang per akse og tid uten bevegelse
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace nc {

struct TimeCfg {
  // Ilgang per akse (mm/min, grader/min)
  double rapX = 50000, rapY = 40000, rapZ = 40000, rapB = 10800, rapC = 36000;
  double accRap = 4.9;      // m/s², ilgang
  double accFeed = 2.0;     // m/s², mating
  double jdev = 0.02;       // mm, avvik i hjørner (styrer hjørnefart)
  double minBlock = 1.0;    // ms per blokk (behandlingstid)
  double rotFeed = 18000;   // grader/min, største fart på B/C under mating
  double toolChange = 8.0;  // s, verktøyskifte med M6 / G361 (spon til spon)
  double turret = 1.0;      // s, revolverindeksering
  double spAccMill = 8000;  // o/min per s, fresespindel
  double spAccTurn = 1200;  // o/min per s, dreiespindel
  double modeChange = 1.5;  // s, M200/M202 og lignende
  double mCode = 0.25;      // s, andre M-funksjoner
  double bIndex = 0.8;      // s, klemming/løsning ved B-indeksering
  double extCall = 15;      // s, kall til program som ikke er åpnet (f.eks. probing)
  double factor = 100;      // %, korreksjon på hele tiden (kalibrering)
  void fix();               // hold verdiene innenfor det modellen tåler (0 i ilgang ville gitt uendelig tid)
};
// Alle feltene i TimeCfg. Innstillingene, dialogen og nccli --set følger denne listen
struct TimeField { const char* key; double TimeCfg::*p; const char* label; const char* fmt; double lo, hi; };
extern const std::vector<TimeField> TIME_FIELDS;

enum TimeKind : unsigned char { TK_TOOL, TK_SPINDLE, TK_DWELL, TK_MODE, TK_MCODE, TK_BINDEX, TK_CALL, TK_N };
extern const char* const TIME_KIND_NAMES[TK_N];

// Standardverdier per maskin (Integrex kalibrert mot et virkelig program: 1 t 18 min)
TimeCfg timeDefaults(const std::string& ctl);

struct TimeEvent { int step; double sec; unsigned char kind; int line, doc, head; };
struct WaitMark { int step; int head; std::string code; int line, doc; };

// Tidslinje for to kanaler (G109 L1/L2 i samme program, eller to programmer på NTX)
struct TLSeg { double t0, t1; int kind; double T; int line, doc; std::string code; };  // kind: 0 arbeid, 1 venter, 2 ventekode
struct TLLane { std::string name; std::vector<TLSeg> segs; double busy = 0, idle = 0, end = 0; };
struct Timeline { TLLane lane[2]; double total = 0; std::vector<std::string> warn; bool ok = false; };
struct TimeState { double rpm[3] = {0, 0, 0}; };
struct TimeSum {
  double cut = 0, rapid = 0, thread = 0;     // minutter
  double kind[TK_N] = {0, 0, 0, 0, 0, 0, 0};    // minutter
  double total = 0;
};

}  // namespace nc
