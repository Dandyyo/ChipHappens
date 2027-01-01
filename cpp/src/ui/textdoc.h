// Tekstdokument med angre og gjenta, bretting og bokmerker. Uten ImGui, så det kan prøves alene
#pragma once
#include <set>
#include <string>
#include <vector>

struct Pos {
  int line = 0, col = 0;  // col i byte
  bool operator==(const Pos& o) const { return line == o.line && col == o.col; }
  bool operator!=(const Pos& o) const { return !(*this == o); }
  bool operator<(const Pos& o) const { return line < o.line || (line == o.line && col < o.col); }
};

// Tekst med angrehistorikk. Kan vises i to ruter samtidig.
class TextDoc {
 public:
  std::vector<std::string> lines{""};
  long long ver = 1;   // øker ved hver endring
  // bretting: område fra overskriftslinje a til og med b
  struct Fold { int a, b; std::string label; };
  std::vector<Fold> folds;
  std::set<int> folded;       // overskriftslinjer som er brettet sammen
  std::set<int> marks, stops;  // bokmerker og stoppunkter. Følger linjene når teksten endres
  long long foldVer = 0;
  long long foldReq = 0;      // øker når noe brettes sammen med vilje: da flyttes markøren ut av det som skjules
  void setFolds(std::vector<Fold> f);
  bool toggleFold(int line);  // false hvis linjen ikke er en overskrift
  void foldAll(bool on);
  void unfoldAt(int line);    // åpne alle områder som skjuler linjen
  const Fold* foldAt(int line) const;
  struct Edit {
    Pos a; std::string removed, inserted; Pos beforeCur, afterCur; long long id; bool merge;
    std::set<int> was[2], is[2];  // bokmerker og stoppunkter i linjene som ble byttet ut, før og etter, regnet fra linjen til a
  };
  void setText(const std::string& t);       // nullstiller historikk
  std::string text(const char* eol = "\n") const;
  std::string get(Pos a, Pos b) const;
  Pos replace(Pos a, Pos b, const std::string& t, Pos curBefore, bool merge = false);  // gir slutt-posisjon
  bool undo(Pos& cur);
  bool redo(Pos& cur);
  bool canUndo() const { return !undoS.empty(); }
  bool canRedo() const { return !redoS.empty(); }
  // Etter lagring starter en ny endring: ellers ville det som skrives rett etterpå, gått inn i den lagrede og ikke syntes som ulagret
  void markClean() { cleanId = undoS.empty() ? baseId : undoS.back().id; forcedDirty = false; breakMerge(); }
  bool dirty() const { return forcedDirty || (undoS.empty() ? baseId : undoS.back().id) != cleanId; }
  void setDirty() { forcedDirty = true; }
  void breakMerge() { if (!undoS.empty()) undoS.back().merge = false; }
  Pos clamp(Pos p) const;
  Pos endPos() const { return {(int)lines.size() - 1, (int)lines.back().size()}; }
  void replaceAll(const std::vector<std::string>& ls, Pos cur);  // som én angrebar endring. Er alt likt, skjer ingenting

 private:
  std::vector<Edit> undoS, redoS;
  long long nextId = 1, cleanId = 0, baseId = 0;  // baseId: tilstanden før den eldste endringen som huskes
  bool forcedDirty = false;
  Pos rawReplace(Pos a, Pos b, const std::string& t);
  void apply(Edit& e);  // gjør endringen, og husk merkene i den
};
