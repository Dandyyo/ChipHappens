#include "machines.h"
#include "i18n.h"

namespace nc {

static std::vector<MachineDef> table() {
  std::vector<MachineDef> r;
  {
    MachineDef d;
    d.id = "maz"; d.name = N_("Mazak Integrex"); d.ref = "Integrex";
    d.note = N_("Tidsmodellen er stilt inn etter et virkelig program (1 t 18 min).");
    d.sysA = false; d.mazatrol = true; d.g92S = true; d.g75bore = true; d.g109 = true; d.matrix = true; d.waitLo = 950; d.waitHi = 997;
    d.mt = true; d.uIsC = true; d.tcpOpt = true;
    d.spin = {{3, 0}, {4, 0}, {203, 1}, {204, 1}, {303, 2}, {304, 2}}; d.stop = {{5, 0}, {205, 1}, {305, 2}};
    d.sub1 = 901; d.sub2 = 902; d.cOff = {202, 302, 203, 204, 303, 304};
    d.smax[0] = 12000; d.smax[1] = 3300; d.smax[2] = 4000;  // datablad for i-450H S
    d.lim = {N_("Fyll inn for Integrex i-450H S"), N_("B −30 til 210 og Y ±150, fra Mazaks datablad.\nX og Z avhenger av nullpunktet og verktøylengden, og må settes selv."), "-30", "210", "-150", "150"};
    d.snippets = {
        {N_("Sikker start"), "G21G90G40G80G49\nG69G18\nG0G53X0.Y0.\nG53Z0."},
        {N_("Dreieverktøy"), "( OPERASJON: DREIING )\nG90G40G80\nT001.01M6\nG0B0.\nG54\nM202\nG97S500M203\nG18\nG0X100.Z5."},
        {N_("Freseverktøy"), "( OPERASJON: FRESING )\nG90G40G80\nT001.01M6\nG54\nM200\nG97S3000M3\nG17\nG0X0.Y0.Z50."},
        {N_("Parker og avslutt"), "M5\nM205\nG0G53X0.Y0.\nG53Z0.\nM30"}};
    r.push_back(d);  // verdiene i TimeCfg gjelder Integrex
  }
  {
    MachineDef d;
    d.id = "ntx"; d.name = N_("DMG Mori NTX"); d.ref = "NTX";
    d.note = N_("Tidene er anslått for NTX 1000/2000. M-kodene for fresespindelen er ikke bekreftet.");
    d.g361 = true; d.peckFrac = true; d.waitLo = 100; d.waitHi = 197;
    d.mt = true; d.b0 = 90;
    d.spin = {{3, 1}, {4, 1}, {13, 0}, {14, 0}, {203, 2}, {204, 2}}; d.stop = {{5, 0}, {5, 1}, {205, 2}}; d.millKnown = false;
    d.sub1 = 303; d.sub2 = 304; d.cOff = {3, 4, 46, 246, 203, 204};
    auto& c = d.time;
    c.rapX = 50000; c.rapY = 40000; c.rapZ = 50000; c.rapB = 10800; c.rapC = 36000; c.toolChange = 6; c.turret = 1;
    d.snippets = {{N_("Sikker start"), "G21 G40 G80 G49 G99\nG18\nG53 X0. Y0.\nG53 Z0."}, {N_("Parker og avslutt"), "M5\nG53 X0. Y0.\nG53 Z0.\nM30"}};
    r.push_back(d);
  }
  {
    MachineDef d;
    d.id = "fl"; d.name = N_("Fanuc dreiebenk C/Y"); d.ref = "Fanuc dreiebenk";
    d.note = N_("Tidene er anslått.");
    d.sysAx = "XZCY";
    auto& c = d.time;
    c.rapX = 24000; c.rapY = 10000; c.rapZ = 30000; c.rapC = 36000; c.turret = 1.0; c.toolChange = 1.0; c.spAccTurn = 1000; c.spAccMill = 5000;
    d.snippets = {{N_("Sikker start"), "G21 G40 G80 G97 G99\nG28 U0.\nG28 W0."}, {N_("Programslutt"), "M5\nM9\nG28 U0.\nG28 W0.\nM30"}};
    r.push_back(d);
  }
  {
    MachineDef d;
    d.id = "qt"; d.name = N_("Mazak QuickTurn C/Y"); d.ref = "QuickTurn";
    d.note = N_("Tidene er anslått for QuickTurn 250MY.");
    d.mazatrol = true; d.tail = true; d.cOff = {3, 4, 202};
    d.spin = {{3, 1}, {4, 1}, {203, 0}, {204, 0}}; d.stop = {{5, 0}, {5, 1}, {205, 0}};
    auto& c = d.time;
    c.rapX = 30000; c.rapY = 10000; c.rapZ = 33000; c.rapC = 36000; c.turret = 0.6; c.toolChange = 0.6; c.spAccTurn = 1500; c.spAccMill = 6000;
    d.snippets = {{N_("Sikker start"), "G21 G40 G80 G97 G99\nG28 U0.\nG28 W0."}, {N_("Programslutt"), "M5\nM9\nG28 U0.\nG28 W0.\nM30"}};
    r.push_back(d);
  }
  return r;
}
const std::vector<MachineDef>& machines() { static const auto t = table(); return t; }
bool knownMachine(const std::string& id) { for (auto& m : machines()) if (m.id == id) return true; return false; }
const MachineDef& machineDef(const std::string& id) {
  for (auto& m : machines()) if (m.id == id) return m;
  static const MachineDef mill = [] { MachineDef d; d.id = "mill"; d.name = N_("Fres"); d.sysA = false; d.cOff.clear(); return d; }();
  return id == "mill" ? mill : *[] { for (auto& m : machines()) if (m.id == "fl") return &m; return &machines()[0]; }();
}

}  // namespace nc
