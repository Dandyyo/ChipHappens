// Måling og oppslag på det solide emnet: treff med siktlinje, festing til kanter, sylindre og hvilket steg som laget flaten
#pragma once
#include <string>
#include <vector>

#include "solid.h"

struct SurfPick {
  enum Kind { NONE, FACE, EDGE, CORNER, SECTION, PATH };  // SECTION: snittflaten, PATH: et punkt eller en strek i banen
  int kind = NONE;
  D3 p{}, n{};       // punkt og normal ut av materialet. PATH: n er retningen på streken
  int step = -1;     // PATH: steget
  bool ok() const { return kind != NONE; }
};
// Siktlinje gjennom et punkt på skjermen. sec: emnet er snittet i planet gjennom o på tvers av dir
struct Eye { D3 o, ex, ey, dir; double px = 0.1; bool sec = false; };  // px: mm per bildepunkt
SurfPick pickSurface(const Solid& s, const Eye& e, double snapPx);

struct CylFit { bool ok = false, plane = false, inside = false, cone = false; D3 axis{}, c{}; double R = 0, rms = 0, arc = 0, skew = 0, same = 0; };  // arc: målt bue i grader. skew: hvor mange grader normalene står feil mot aksen. same: andelen som peker samme vei
// Sylinderen flaten i p er en del av. plane: flaten er plan. cone: den er en kjegle
CylFit fitCylinder(const Solid& s, const D3& p, const D3& n);

// Steget som laget flaten i punktet: -1 råemnet, -2 ikke funnet
int stepOfSurface(const SolidRun& run, const nc::Machine& m, const Solid& shown, const D3& p, const D3& n, int pos);

double angleBetween(const D3& a, const D3& b);  // grader, 0–180
