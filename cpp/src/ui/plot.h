// Baneplott: XY, ZX, YZ, 3D eller alle fire. Banene tegnes med grafikkortet (OpenGL).
#pragma once
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../engine/machine.h"
#include "cutsim.h"
#include "measure.h"
#include "model.h"
#include "solid.h"
#include "toolmesh.h"
#include "imgui.h"

struct PlotLim { bool x = false, y = false, m = false; double x0, x1, y0, y1; bool z = false; double z0 = 0, z1 = 0; double xs = 2; double hm[3] = {0, 0, 0}; };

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
  std::vector<CompPath> comp;           // kompensert bane (G41/G42). Endres med setComp
  void setComp(std::vector<CompPath> c);
  // solid emne (3D-modell av restmaterialet)
  std::shared_ptr<SolidRun> solid;
  bool showSolid = true, section = true;
  void setSolid(std::shared_ptr<SolidRun> r);
  bool solidReady() const { return solid && sCount > 0; }
  int meshSize() const { return sCount; }  // hjørner i nettet av emnet på skjermen (prøver)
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
  // Steget som skar dypest. Linjen hentes fra simuleringen som vises: emnet beholdes når linjene over flyttes
  const nc::Step* devStep() const { return dev.stepLess >= 0 && m && dev.stepLess < (int)m->steps.size() ? &m->steps[(size_t)dev.stepLess] : nullptr; }
  bool devBusy() const;
  bool busy() const;
  void pollMesh();                      // be om emnet i stillingen som vises, og hent nettet når det er klart
  bool waiting() const { return pend.on; }  // et klikk som venter på emnet  // regnes det på visningen av emnet?
  bool copyMesh(SolidMesh& o) const;    // emnet slik det vises nå
  int solidPos = -1;                    // posisjonen nettet gjelder for
  std::optional<PlotLim> lim;
  std::function<void(int step)> onPick;
  // måling og klikk på emnet. Punktene er i programmets koordinater på spindelen som vises.
  int meas = 0;                 // 0 av, 1 avstand, 2 diameter, 3 vinkel, 4 dybde
  int measN = 0;                // antall punkter som er valgt
  bool measPath = true;         // fest også til banen
  struct Click { SurfPick p; SurfPick main; int sp = 1; std::shared_ptr<const Solid> s; int pos = 0; };  // main: i hovedspindelens koordinater
  std::function<void(const Click& c)> onSurface, onMeasure;
  struct MeasDraw { std::vector<D3> pts, ring; std::vector<std::array<D3, 2>> lines; std::string label; D3 at{}; int sp = 0; } measDraw;
  void clickAt(const std::string& ax, double a, double b);  // klikk på et punkt i en visning (prøver)
  bool clickBusy() const { return pend.on; }
  int solidSp() const;
  D3 fromMain(const D3& p, int sp, bool dir = false) const;
  D3 intoMain(const D3& p, int sp, bool dir = false) const;
  std::function<void(const std::string& txt)> onHover;
  bool glOk = false;
  std::string glInfo;

  void init();                  // etter at GL er klar
  void setMachine(std::shared_ptr<nc::Machine> mm, bool la, bool keepSolid = false);
  void layout(const std::string& md);
  void draw(ImVec2 size);
  void fit();                   // neste trykk veksler mellom emnet og hele banen
  void refresh() { for (auto& v : vs) v.dirty = true; colorsDirty = true; }
  void setPos(int p) { if (p != pos) { pos = p; for (auto& v : vs) v.dirty = true; } }
  void setFilter(int fm, double fv, int a = 0, int b = 0);
  void savePng(const std::string& path, std::function<void(bool)> done);  // bilde av plottet, tatt når vinduet er tegnet. done får svaret

 private:
  unsigned prog = 0, vao = 0, vbo = 0, cVao = 0, cVbo = 0;
  int nSeg = 0, nComp = 0;
  bool colorsDirty = true, compDirty = true;
  std::optional<nc::Machine::BB> bb;
  int dragView = -1; ImVec2 dragStart; bool dragMoved = false; int dragBtn = 0;
  void build(); void buildComp();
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
  std::shared_ptr<const StlModel> model; ModelRef modelRef;
  void pushJob();
  void drawSolid(View& v);
  std::shared_ptr<const Solid> snapshot();  // emnet slik det vises, tomt til det er klart
  Click pickAt(const View& v, ImVec2 mp, const std::shared_ptr<const Solid>& s, double snapPx, double pathPx) const;
  int pathAt(const View& v, ImVec2 mp, double px, D3& p, D3& dir, bool verts) const;
  struct Pend { bool on = false; int view = 0; ImVec2 mp; double at = 0; } pend;
  Click hov; int hovView = -1; ImVec2 hovMp{-1, -1}; float hovKey[6] = {}; std::weak_ptr<const Solid> hovSnap;
  void drawMeas(View& v, ImDrawList* dl, ImVec2 o, int i);
  void click(int i, ImVec2 mp); void runClick(); void hoverMeas(int i, ImVec2 mp, bool on); double snapFor(const View& v) const;
  // verktøyet i 3D
  unsigned tProg = 0, tVao = 0, tVbo = 0;
  std::string toolKeyGl; int tCount = 0, tGl = 0; double tReach = 0;
  double depthExt() const;      // dybdeområdet som emne, bane og verktøy deler
  bool toolAt(int si, float M[4][3], bool& hit) const;  // plassering: tre akser og origo
  void prepTool();
  void opRange(int& a, int& b) const;
  void drawTool3D(View& v, bool holder);
  unsigned fVao[2] = {}, fVbo[2] = {}; int fCount[2] = {}; double fReach = 0; const void* fKey = nullptr;
  void prepFixture(); void drawFixture(View& v);
  float tA[4][3] = {}; int tHit = 0;
  void drawLim(View& v, ImDrawList* dl, ImVec2 o);
  bool pass(const nc::Step& s) const;
  void ensureFbo(View& v);
  std::optional<nc::Machine::BB> stockBB() const;
  void stockPts(std::vector<std::vector<std::array<double, 3>>>& o, std::vector<std::vector<std::array<double, 3>>>& in, std::vector<std::array<std::array<double, 3>, 2>>& lines) const;
};
