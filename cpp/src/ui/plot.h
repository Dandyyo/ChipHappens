// Baneplott: XY, ZX, YZ, 3D eller alle fire. Banene tegnes med grafikkortet (OpenGL).
#pragma once
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../engine/machine.h"
#include "cutsim.h"
#include "model.h"
#include "solid.h"
#include "toolmesh.h"
#include "imgui.h"

struct Stock {  // emne: sylinder langs Z eller blokk
  bool on = true;
  bool cyl = true;
  double d = 0, id = 0, l = 0, z = 0;
  double x0 = 0, x1 = 0, y0 = 0, y1 = 0, z0 = 0, z1 = 0;
  // andre spindel: Z0 der ligger subL bak Z0 på hovedspindelen
  bool sub = true; double subL = 0, subC = 0; bool subMir = false;
};
struct PlotLim { bool x = false, y = false, m = false; double x0, x1, y0, y1; double xs = 2; double hm[3] = {0, 0, 0}; };

class Plot {
 public:
  struct View { std::string ax; float s = 1, x = 0, y = 0; bool fit = true; float lw = 0, lh = 0; int w = 0, h = 0; unsigned fbo = 0, tex = 0, msFbo = 0, msRb = 0, msDepth = 0; bool dirty = true; ImVec2 org; };
  std::shared_ptr<nc::Machine> m;
  bool lathe = true;
  std::string mode = "4";
  std::vector<View> vs;
  float yaw = -0.6f, pitch = 0.95f;
  int pos = 0;                  // antall steg som er utført (avspilling)
  std::vector<int> hl;          // markerte steg (linjen ved markøren)
  int fltMode = 0; double fltV = 0;   // 0 alle, 1 verktøyindeks, 2 spindel
  bool rap = true;
  int col = 0;                  // 0 bevegelsestype, 1 verktøy, 2 programmert mating, 3 faktisk fart
  double colMin = 0, colMax = 0; // skala for mating/fart (mm/min)
  int selA = 0, selB = 0;       // filter 3: steg [selA, selB)
  static ImU32 ramp(double t);  // fargeskala 0..1
  std::optional<Stock> stock;
  std::vector<CompPath> comp;           // kompensert bane (G41/G42)
  bool showComp = true;
  // solid emne (3D-modell av restmaterialet)
  std::shared_ptr<SolidRun> solid;
  bool showSolid = true, section = true;
  void setSolid(std::shared_ptr<SolidRun> r);
  bool solidReady() const { return solid && sCount > 0; }
  std::vector<ToolDef> tools;           // geometrien til verktøyene (tegnes i gjeldende posisjon)
  bool showTool = true;
  int holdMode = 0;             // holder: 0 gjennomsiktig, 1 hel, 2 skjult
  bool opPath = true;           // med solid emne: vis bare banen til verktøyet som går
  void zoomTool(float k);       // forstørr rundt verktøyspissen
  bool fitPart = true;                            // tilpass visningen til emnet, ikke til ilgangsbanene
  int solidCol = 0;                     // farge på emnet: 0 grått, 1 verktøy, 2 avvik fra modellen
  void setModel(std::shared_ptr<const StlModel> s, const ModelRef& r);
  void setSolidCol(int c);
  const char* meshErr = nullptr;        // hvorfor nettet av emnet ikke kunne lages
  DevStats dev;                         // avviket for nettet som vises
  bool devBusy() const;
  bool copyMesh(SolidMesh& o) const;    // emnet slik det vises nå
  int solidPos = -1;                    // posisjonen nettet gjelder for
  std::optional<PlotLim> lim;
  std::function<void(int step)> onPick;
  std::function<void(const std::string& txt)> onHover;
  bool glOk = false;
  std::string glInfo;

  void init();                  // etter at GL er klar
  void setMachine(std::shared_ptr<nc::Machine> mm, bool la);
  void layout(const std::string& md);
  void draw(ImVec2 size);
  void fit();                   // neste trykk veksler mellom emnet og hele banen
  void refresh() { for (auto& v : vs) v.dirty = true; colorsDirty = true; }
  void setPos(int p) { if (p != pos) { pos = p; for (auto& v : vs) v.dirty = true; } }
  void setFilter(int fm, double fv, int a = 0, int b = 0);
  bool savePng(const std::string& path);  // bilde av første visning

 private:
  unsigned prog = 0, vao = 0, vbo = 0;
  int nSeg = 0;
  bool colorsDirty = true;
  std::optional<nc::Machine::BB> bb;
  int dragView = -1; ImVec2 dragStart; bool dragMoved = false; int dragBtn = 0;
  void build();
  void fitV(View& v);
  void mat(const View& v, float M[2][3]) const;
  void render(View& v);
  void overlay(View& v, ImDrawList* dl, ImVec2 o);
  void grid(View& v, ImDrawList* dl, ImVec2 o);
  void drawStock(View& v, ImDrawList* dl, ImVec2 o);
  // solid: GL og bakgrunnsjobb
  struct MeshJob;
  std::shared_ptr<MeshJob> job;
  unsigned sProg = 0;
  struct GlBlock { unsigned vao = 0, vbo = 0, nbo = 0, ebo = 0; int n = 0; };
  std::vector<GlBlock> sBlk;
  void upload(GlBlock& b, const SolidMesh& m);
  int meshCol = 0;  // fargen nettet på skjermen er laget med
  int sCount = 0; double sR = 0, sZ0 = 0, sZ1 = 0;
  void pollMesh();
  std::shared_ptr<const StlModel> model; ModelRef modelRef;
  void pushJob();
  void drawSolid(View& v);
  int solidSp() const;
  // verktøyet i 3D
  unsigned tProg = 0, tVao = 0, tVbo = 0;
  std::string toolKeyGl; int tCount = 0, tGl = 0; double tReach = 0;
  double depthExt() const;      // dybdeområdet som emne, bane og verktøy deler
  bool toolAt(int si, float M[4][3], bool& hit) const;  // plassering: tre akser og origo
  void prepTool();
  void opRange(int& a, int& b) const;
  void drawTool3D(View& v, bool holder);
  float tA[4][3] = {}; int tHit = 0;
  void drawLim(View& v, ImDrawList* dl, ImVec2 o);
  bool pass(const nc::Step& s) const;
  void ensureFbo(View& v);
  std::optional<nc::Machine::BB> stockBB() const;
  void stockPts(std::vector<std::vector<std::array<double, 3>>>& o, std::vector<std::vector<std::array<double, 3>>>& in, std::vector<std::array<std::array<double, 3>, 2>>& lines) const;
};
