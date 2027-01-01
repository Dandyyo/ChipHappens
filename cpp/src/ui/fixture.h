// Kjoks og bakker: typiske mål, plassering, treffkontroll og 3D-modell
#pragma once
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <vector>

#include "../engine/machine.h"
#include "tri.h"

// Slik brukeren velger oppspenningen på én spindel. NAN i z og d betyr at det finnes fra programmet og emnet.
struct Chuck {
  static constexpr int MAX = 12;          // bakker
  enum { OWN = 3, SEG = 4 };              // typer av bakker med egne regler
  bool on = false;
  int size = 12;                          // tommer: 8, 10, 12 eller 15 (0 = egne mål)
  int jaw = 0;                            // 0 myke, 1 harde med trinn, 2 høye myke, 3 egne mål, 4 segmentbakker
  double od = 304, h = 110, bore = 91;    // kjoks: diameter, høyde og gjennomløp
  double jl = 130, jw = 50, jh = 50;      // bakke: lengde langs radien, bredde og høyde
  int n = 3; double ang = 0;              // antall bakker og vinkelen til den første
  double sod = 304, gap = 3;              // segmentbakker: ytre diameter og spalten mellom dem
  double top = 0;                         // radius på ytterkantene av toppen, den enden som vender mot verktøyet
  double grip = 20;                       // hvor langt emnet står inn i bakkene
  double z = std::numeric_limits<double>::quiet_NaN();  // fronten av bakkene, i spindelens egne koordinater
  double d = std::numeric_limits<double>::quiet_NaN();  // spenndiameter
  double r = std::numeric_limits<double>::quiet_NaN();  // fra senter til innerste ende av bakkene
  bool each = false;                      // hver bakke har sin egen plass. NAN: som de andre
  std::array<double, MAX> ja = none(), jr = none();     // vinkel fra X+, og avstand fra senter til innerste ende
  static std::array<double, MAX> none() { std::array<double, MAX> a; a.fill(std::numeric_limits<double>::quiet_NaN()); return a; }
  double jawAng(int i) const { return each && !std::isnan(ja[(size_t)i]) ? ja[(size_t)i] : ang + 360.0 * i / n; }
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
  struct Jaw {
    double c = 1, s = 0;                  // retningen fra senter
    double rg = 0, ri = 0, ro = 0;        // spennradius, radius under hyllen og ytre ende
    double hl = 0, hr = 0;                // halve sektoren på hver side (radianer): grensen for segmentet, 0 = ingen grense
    double top = 0;                       // radius på toppen, begrenset til det det er plass til
    double inset(double w) const { return w >= top ? 0 : top - std::sqrt(std::max(0.0, top * top - (top - w) * (top - w))); }
  };
  bool on = false, seg = false;
  int dir = -1;                           // veien kjoksen ligger: -1 hovedspindel, +1 andre spindel
  double zf = 0, rg = 0, ri = 0;          // front, og spennradius og innerste ende når bakkene står likt
  double rs = 0;                          // radius på emnet mellom bakkene
  double grip = 0, jw = 0, jh = 0, od = 0, h = 0, bore = 0, gap = 0;
  std::vector<Jaw> jaws;
  std::vector<std::vector<std::array<double, 2>>> prof;  // det oppspenningen dekker når den går rundt: konvekse områder (z, r)
  double depth(double z) const { return (z - zf) * dir; }
  bool inside(const D3& p, double tol) const;   // punktet minst tol inne i kjoks eller bakke
  // treff mellom et konvekst område (z, r) som dreies rundt aksen, og kjoksen. Returnerer inntrengningen i mm (0 = fri)
  double turned(const std::vector<std::array<double, 2>>& poly) const;
};
// cur: emnet når spindelen tas i bruk. shift: legges til Z i programmet for å få hovedspindelens Z
// inner: sant for steg med borestang. De sier ikke noe om hvor langt inn det dreies utvendig
FixGeo placeChuck(const Chuck& c, const nc::Machine& m, const Solid& cur, int sp, double shift, const std::function<bool(int)>& inner = {});

struct ToolMesh;
void chuckMesh(const FixGeo& g, ToolMesh& out);  // part 4 kjoks, 5 bakker, 3 skruer
