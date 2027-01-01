// Farger (lyst og mørkt tema), samme palett som nettversjonen
#pragma once
#include "imgui.h"

struct Theme {
  bool dark = false;
  ImU32 bg, pn, ln, ink, mut, acc, feed, arc, thr, rap, comp, sel, act, exe;
  ImU32 g, m, ax, ijk, fsx, var, kw, cm, no, prog;
  ImU32 stock, stockE, lim, dch, dchx, ddel, dadd, dpad;
  ImU32 ch, chi, chh, chon, chont;  // verktøylinje
  ImU32 err, warn, bp, find, findCur, gutter, gutterTxt, curLine, plotTop;
  void set(bool dark);
  void apply(float scale) const;  // ImGui-stil
};
extern Theme TH;
ImU32 toolColor(double T);   // farge per verktøy
ImVec4 col4(ImU32 c);
