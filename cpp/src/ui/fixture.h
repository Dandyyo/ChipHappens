// Kjoks og bakker: typiske mål, plassering, treffkontroll og 3D-modell
#pragma once
#include <array>
#include <cmath>
#include <limits>
#include <vector>

#include "../engine/machine.h"
#include "tri.h"

// Slik brukeren velger oppspenningen på én spindel. NAN i z og d betyr at det finnes fra programmet og emnet.
struct Chuck {
  bool on = false;
  int size = 12;                          // tommer: 8, 10, 12 eller 15 (0 = egne mål)
  int jaw = 0;                            // 0 myke, 1 harde med trinn, 2 høye myke, 3 egne mål
  double od = 304, h = 110, bore = 91;    // kjoks: diameter, høyde og gjennomløp
  double jl = 130, jw = 50, jh = 50;      // bakke: lengde langs radien, bredde og høyde
  int n = 3; double ang = 0;              // antall bakker og vinkelen til den første
  double grip = 20;                       // hvor langt emnet står inn i bakkene
  double z = std::numeric_limits<double>::quiet_NaN();  // fronten av bakkene, i spindelens egne koordinater
  double d = std::numeric_limits<double>::quiet_NaN();  // spenndiameter
  void setSize(int s); void setJaw(int j);
  bool operator==(const Chuck& o) const;
};

struct Stock {  // emne: sylinder langs Z eller blokk
  bool on = true;
  bool cyl = true;
  double d = 0, id = 0, l = 0, z = 0;
  double x0 = 0, x1 = 0, y0 = 0, y1 = 0, z0 = 0, z1 = 0;
  // andre spindel: Z0 der ligger subL bak Z0 på hovedspindelen
  bool sub = true; double subL = 0, subC = 0; bool subMir = false;
  Chuck ch[2]; bool chSet = false;  // oppspenning: hovedspindel og andre spindel
};

// Ferdig plassert, i hovedspindelens koordinater. w er dybden bak fronten av bakkene, r avstanden fra aksen.
struct FixGeo {
  bool on = false;
  int dir = -1;                           // veien kjoksen ligger: -1 hovedspindel, +1 andre spindel
  double zf = 0, rg = 0, ri = 0, ro = 0;  // front, spennradius, radius under hyllen og ytre ende av bakken
  double grip = 0, jw = 0, jh = 0, od = 0, h = 0, bore = 0, ang = 0;
  int n = 3;
  double depth(double z) const { return (z - zf) * dir; }
  bool inside(const D3& p, double tol) const;   // punktet minst tol inne i kjoks eller bakke
  // treff mellom et konvekst område (z, r) som dreies rundt aksen, og kjoksen. Returnerer inntrengningen i mm (0 = fri)
  double turned(const std::vector<std::array<double, 2>>& poly) const;
  double rmax() const { return std::max(od / 2, std::hypot(ro, jw / 2)); }
};
// cur: emnet når spindelen tas i bruk. shift: legges til Z i programmet for å få hovedspindelens Z
FixGeo placeChuck(const Chuck& c, const nc::Machine& m, const Solid& cur, int sp, double shift);

struct ToolMesh;
void chuckMesh(const FixGeo& g, ToolMesh& out);  // part 4 kjoks, 5 bakker, 3 skruer
