// Verktøyet som 3D-modell til plottet: skjær, skaft og holder med de målene simuleringen bruker
#pragma once
#include <cstdint>
#include <vector>

#include "solid.h"

struct ToolMesh {
  struct V { float p[3], n[3]; uint8_t part; };  // part: 0 skjær, 1 hals og skaft, 2 holder, 3 skrue
  std::vector<V> v;                              // trekanter
  double reach = 0;                              // største avstand fra spissen
};
// Roterende verktøy: spissen i origo, aksen langs +Z
ToolMesh millMesh(const ToolDef& d);
// Dreieverktøy: X = langs spindelen (Z), Y = radielt ut, Z = tangentielt; spissen i origo
ToolMesh turnMesh(const ToolDef& d, const TurnShape& sh);
