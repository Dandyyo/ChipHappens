// Omforming av kode: flytte, speile, rotere og skalere, bytte og fjerne adresser, R <-> I/J/K og G90 <-> G91
#pragma once
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "util.h"

namespace nc {

struct Xform {
  enum Kind { MOVE = 0, MIRROR, ROTATE, SCALE, SWAP, REMOVE, TO_IJK, TO_R, TO_INC, TO_ABS };
  int kind = MOVE;
  std::array<double, 3> d{0, 0, 0};   // MOVE: X Y Z slik de skrives (X i diameter når programmet bruker diameter)
  int axis = 0;                       // MIRROR: 0 X, 1 Y, 2 Z
  std::array<double, 3> c{0, 0, 0};   // senter for speiling, rotasjon og skalering, som X Y Z skrives
  double ang = 0;                     // ROTATE: grader, positivt som G3 i planet
  int plane = 0;                      // ROTATE: 17, 18 eller 19. 0 = planet som gjelder i koden
  std::array<double, 3> k{1, 1, 1};   // SCALE: faktor per akse
  char from = 0, to = 0;              // SWAP og REMOVE: adresse
  double val = NIL;                   // REMOVE: bare denne verdien (NIL = alle)
  bool calc = true;                   // tall uten desimalpunkt er mm
  std::string ctl = "maz";
};
struct XformRes {
  std::vector<std::string> lines;
  int n = 0;                                     // antall ord som er endret
  bool ok = true;                                // false: ingenting er endret, se skipped
  std::vector<std::pair<int, std::string>> skipped;  // linje (fra 0) og hvorfor den ikke er endret
  std::vector<std::string> notes;
  bool warn = false;                             // notes[0] er en advarsel
  int ins = -1;                                  // G90 eller G91 er satt inn som en ny linje her
};
// Endrer linjene from <= i < to. Linjene foran leses for å finne posisjonen verktøyet kommer fra.
XformRes xform(const std::vector<std::string>& ls, int from, int to, const Xform& x);

}  // namespace nc
