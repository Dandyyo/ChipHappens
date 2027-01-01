// Kodeeditor for NC-programmer: tekstdokument med angre/gjenta og visning med syntaksfarger
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "imgui.h"
#include "textdoc.h"

// Pynt per linje som appen fyller ut
struct LineDeco {
  ImU32 bg = 0;          // bakgrunn (avspilling, differanse)
  int mark = 0;          // 0 ingen, 1 advarsel, 2 feil
  int markN = 0;         // antall meldinger
  bool bp = false;       // stoppunkt
  bool bm = false;       // bokmerke
  int padAbove = 0;      // tomme rader over linjen (sammenligning)
  bool curDiff = false;
};
struct CharDeco { int line, c0, c1; ImU32 col; };

class EditorView {
 public:
  TextDoc* doc = nullptr;
  Pos cur, anchor;
  float scrollX = 0, scrollY = 0;
  float fontSize = 14;
  ImFont* font = nullptr;
  bool focused = false;
  int id = 0;
  // pynt
  std::function<void(int line, LineDeco&)> deco;
  std::vector<CharDeco> chars;     // tegnmarkering (differanse)
  std::vector<int> pads;           // tomme rader over hver linje (sammenligning)
  long long padsVer = 0;
  std::string findText; bool findCase = false, findRe = false;
  // hendelser
  std::function<void(int line)> onGutter;               // klikk i margen
  std::function<bool(Pos p, bool click)> onCtrlClick;    // gå til definisjon
  std::function<void(Pos p, ImVec2 screen)> onHover;     // musen hviler over tegn
  std::function<void()> onFocus;
  std::function<void()> onChange;                        // tekst endret
  std::function<bool(int key, bool ctrl, bool shift, bool alt)> onKey;  // true = håndtert
  std::function<void()> onCursor;
  std::function<void()> onContext;              // høyreklikk
  bool readOnly = false;
  float scrollLock = -1;  // synkron rulling i sammenligning (y i rader)

  // Vis et annet dokument. Plassen i det forrige huskes, og kommer tilbake når det vises igjen. key: nummeret til dokumentet
  void setDoc(TextDoc* d, int key);
  void draw(const char* label, ImVec2 size);
  // minikart ved siden av teksten: hele programmet i smått, med merker (linje, farge)
  std::vector<std::pair<int, ImU32>> mapMarks;
  void drawMap(const char* label, ImVec2 size);
  void setCursor(Pos p, bool select = false);
  void center(int line);
  void selectRange(Pos a, Pos b);
  bool hasSel() const { return cur != anchor; }
  Pos selA() const { return cur < anchor ? cur : anchor; }
  Pos selB() const { return cur < anchor ? anchor : cur; }
  std::string selText() const;
  void insert(const std::string& t, bool merge = false);
  void indent(bool back);  // rykk de merkede linjene inn eller ut
  void undo(); void redo();
  void selectAll();
  int rowOf(int line) const;      // visuell rad (med utfylling)
  int lineOfRow(int row) const;
  void buildRows();               // kalles av draw, og før rowOf når teksten eller utfyllingen nettopp er endret
  bool hidden(int line) const { return line >= 0 && line < (int)hid.size() && hid[line]; }
  float lineH() const { return fontSize * 1.45f; }
  bool wantScrollTo = false; int scrollToLine = -1; float scrollFrac = 0.33f;
  int visibleRows = 30;
  int top() const { return topLine; }  // øverste synlige linje
  ImVec2 caretScreen{0, 0};  // skjermposisjon under markøren (for menyer)
  float lastW = 0;

 private:
  struct MapRow { ImU32 c = 0; float a = 0, b = 0; };
  std::vector<MapRow> mapRows; std::string mapKey; bool mapDrag = false;
  float viewTop = 0; int totRows = 0;
  float charW = 8;
  std::vector<int> rows;  // radstart per linje (med utfylling)
  std::vector<char> hid;  // skjult av bretting
  long long rowsVer = -1, rowsPadVer = -1, rowsFoldVer = -1;
  long long wVer = -1; int wCells = 0;  // lengste linje
  struct Place { Pos cur, anchor; int top = 0; float x = 0; };
  std::map<int, Place> places;  // markør og utsnitt i dokumentene som har vært vist
  int docKey = -1, topLine = 0; float wantX = -1;
  long long foldSeen = 0;
  int prefCell = -1;
  bool dragging = false;
  double hoverT = 0; ImVec2 hoverM; bool hoverSent = false;
  Pos hit(ImVec2 local) const;
  void handleKeys(); bool commandKeys(ImGuiKey key);  // false: tasten flyttet tastene et annet sted
  void leaveFold();
  void moveV(int d, bool sel);
  void ensureVisible();
};

void clipSet(std::string t);  // utklippstavlen, med linjeslutten systemet bruker
std::string clipGet();        // bare med \n. Tom når det ikke er tekst der
int cellOf(const std::string& s, int byteCol);
int byteOf(const std::string& s, int cell);
