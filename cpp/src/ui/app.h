// ChipHappens: applikasjonstilstand og handlinger
#pragma once
#include <array>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "../engine/analyze.h"
#include "../engine/machine.h"
#include "../../third_party/json/json.hpp"
#include "cutsim.h"
#include "editor.h"
#include "loads.h"
#include "plot.h"

using json = nlohmann::json;

struct Dest {  // maskinmappe for overføring
  std::string name, dir, ext;
  int nameMode = 0;          // 0 samme navn, 1 O-nummer
  std::string eol = "crlf", enc = "keep";
  bool check = true;
};

struct LimSet {
  bool on = true; std::string sys = "w"; std::string x0, x1, y0, y1, z0, z1, b0, b1, c0, c1;
  bool ax[5] = {true, true, true, true, true};  // X Y Z B C: aksen kontrolleres
  std::string* lo(int i) { std::string* p[5] = {&x0, &y0, &z0, &b0, &c0}; return p[i]; }
  std::string* hi(int i) { std::string* p[5] = {&x1, &y1, &z1, &b1, &c1}; return p[i]; }
};

struct Settings {
  bool calc = true, skip = true;
  double hx = 0, hy = 0, hz = 200;
  std::string links, tail = "M21=frem, M22=tilbake";
  float fs = 14, ui = 1.0f;
  std::string eol = "crlf", mach = "auto", theme = "auto";
  std::map<std::string, std::string> start;     // startverdier: "500" -> "1.5"
  std::map<std::string, std::string> view{{"m", "4"}, {"d", "4"}};
  bool side = true, plot = true, split = false, rap = true, tcpT = false;
  std::string tab = "nav", flt = "alt";
  int col = 0;
  std::set<std::string> kinds{"tool"};
  std::map<std::string, LimSet> lim;
  std::map<std::string, nc::TimeCfg> time;
  float speed = 1.2f;
  float sideW = 300, plotW = 0.44f;
  std::vector<std::string> recent;
  // stoppbetingelser
  bool stopLim = true, stopTool = false, stopM0 = true, stopZ = false, stopStock = true;
  double stopZv = 0;
  std::vector<Dest> dests;
  // kontroller og dreiemodell
  bool matSim = true, showComp = true, spinCheck = true;
  double arcTol = 0.02;
  bool ckCss = true, ckComp = true, ckDir = true;  // G96 uten grense, H/D mot T, dreieretning mot verktøyet
  std::map<std::string, std::array<double, 3>> smax{{"maz", {12000, 3300, 4000}}};  // høyeste turtall per maskin: fres, hovedspindel, andre spindel. Integrex: datablad for i-450H S
  bool minimap = true;
  int loadVal = LOAD_AREA; double loadF = 1.6; bool ckLoad = false;  // belastning: verdien som vises, grensen for topper, og varsel i Kontroll
  std::map<std::string, double> toolR;          // skjærradius per verktøynavn (overstyrer kommentaren)
  ToolOver tools;                               // valgte verktøy per navn og kommentar (overstyrer kommentaren)
  std::vector<ToolDef> myTools;                 // egne verktøy i katalogen
  int solidCol = 0;   // farge på det solide emnet
  bool opPath = true; int holdMode = 0;  // bane bare for verktøyet som går; holder: 0 gjennomsiktig, 1 hel, 2 skjult
  bool section = true;                          // snitt gjennom emnet i plan-visningene
  bool solidFine = false;                       // finere oppløsning i solid emne
  json snippets;                                 // kodesnutter [{name, ctl, text}]
  std::vector<std::string> watches;              // makro-feilsøker
  std::string dbgCond;
  bool dbgCondOn = false;
  int histKeep = 60;
  std::string ribbon = "home";
  bool ribbonMin = false;
  int winW = 1500, winH = 920, winX = -1, winY = -1; bool winMax = false;
  nc::TimeCfg tm(const std::string& ctl) const { auto it = time.find(ctl); return it == time.end() ? nc::timeDefaults(ctl) : it->second; }
};

struct Document {
  int id = 0;
  std::string name, path, enc = "utf8", eol = "crlf";
  TextDoc text;
  std::string ctl = "maz";
  bool autoCtl = true;
  std::optional<Stock> stock;
  std::optional<ModelRef> model;  // CAD-modell å sammenligne med
  std::set<int> bps;
  int prog = -1;
  int64_t mtime = -1;
  std::string vk() const { return nc::isMT(ctl) ? "m" : "d"; }
};

struct SimResult {
  long long gen = 0;
  int docId = 0;
  std::vector<std::unique_ptr<nc::Doc>> snap;
  std::shared_ptr<nc::Machine> m;
  std::shared_ptr<nc::Analysis> ana;
  std::map<std::pair<int, int>, std::vector<int>> lineMap;  // (dok, linje) -> steg
  std::string key;
  std::string error;
  double ms = 0;
};

struct Pane { EditorView ed; Document* d = nullptr; };

struct App {
  App();
  ~App();
  Settings O;
  std::vector<std::unique_ptr<Document>> docs;
  Pane panes[2];
  int act = 0;
  int uid = 1;
  json data;   // oppslag, sykluser, eksempler
  ImFont *fUi = nullptr, *fUiB = nullptr, *fMono = nullptr, *fIcon = nullptr;
  Plot plot;
  std::string cfgDir;
  bool quit = false, wantClose = false;
  float scale = 1;
  void* window = nullptr;
  std::vector<std::string> testShots; int testStep = -1; std::string testScript; int frame = 0;

  // simulering
  std::shared_ptr<SimResult> sim;      // gjeldende
  std::shared_ptr<SimResult> pending;
  std::mutex mu;
  std::thread worker;
  std::atomic<long long> gen{0};
  long long wantGen = 0;
  double changedAt = -1;
  std::string simStatus;
  std::map<std::string, std::shared_ptr<SimResult>> simCache;
  std::vector<std::string> simOrder;
  int tpos = 0;
  bool playing = false; double playAcc = 0;
  std::vector<int> hlSteps;
  int fk = 0;

  // sammenligning
  std::vector<uint8_t> dk[2];   // differanse per linje: 1 endret, 2 slettet, 3 lagt til
  struct Cmp { std::vector<nc::DiffBlock> b; int i = -1; bool on = false, n = false, ws = false, cm = false, plotWas = true; } cmp;
  // søk
  bool findOn = false; std::string findQ, findR; bool findCase = false, findRe = false; std::string findInfo; bool findFocus = false;
  // meldinger
  std::string msgText; double msgUntil = 0;
  std::string hoverText; ImVec2 hoverPos; double hoverAt = -1; int hoverPane = -1;
  std::string plotPos;
  std::vector<std::pair<Document*, int>> hist;
  // sidepanel
  std::string nq, vq, vf = "alle", rq;
  std::set<std::string> refOpen;
  // dialoger
  std::string dlg;            // åpen dialog
  json dlgState;
  std::vector<Document*> closeQueue;  // dokumenter som skal lukkes etter spørsmål
  bool closingApp = false;

  void init(const std::vector<std::string>& args);
  void frameUI();
  void shutdown();
  // dokumenter
  Document* addDoc(const std::string& name, const std::string& text, const std::string& path = "", const std::string& enc = "utf8", const std::string& eol = "", const std::string& ctl = "", bool fresh = false);
  Document* cur() { return panes[act].d; }
  EditorView& ed() { return panes[act].ed; }
  void show(int pane, Document* d);
  void pick(int pane, Document* d);
  void closeDoc(Document* d, bool force = false);
  void removeDoc(Document* d);
  void openFiles(const std::vector<std::string>& paths);
  void openDialog();
  bool save(Document* d, bool as = false);
  void newDoc();
  void setCtl(Document* d, const std::string& c);
  nc::Doc engineDoc(const Document& d) const;
  void changed(Document* d);
  void addRecent(const std::string& p);
  // simulering
  void refresh(bool force = false);
  void pollSim();
  void ready();
  nc::Opt simOpt(const Document& d) const;
  std::optional<nc::Limits> limOpt(const std::string& ctl) const;
  void plotExtra();
  void setT(int t, bool jump = false);
  void play();
  void stop() { playing = false; }
  void stepBy(int n) { stop(); setT(tpos + n, true); }
  int toolAt();
  void setFlt(bool fit);
  std::vector<nc::Prob> allProbs();
  std::vector<nc::Prob> toolProbs;   // funnet med verktøymålene (dreieretning)
  struct PosMark { int t; int sev; std::string msg; };   // feilmerker på avspillingslinjen: blokk i sporet
  std::vector<PosMark> posMarks; std::string posKey; void posMarksUpdate();
  // navigasjon
  void gotoLine(int line, Document* d = nullptr, int col = 0, bool noHist = false);
  void back();
  void hopTool(int k);
  void toggleMark(); void hopMark(int dir);
  bool goDef(Pos p, bool click);
  std::string describe(Document* d, Pos p);
  double varVal(const nc::VK& n, Document* d, int line, bool& found);
  void cursorMoved();
  // søk
  struct Hit { int doc, line, col, len; };
  bool allFind = false, allFocus = false; std::string allQ, allInfo; bool allCase = false, allRe = false; std::vector<Hit> allHits;
  void searchAll(); void searchWindow();
  void findOpen(); void findClose(); void findGo(int dir); void findReplace(bool all);
  // sammenligning
  void startCmp(); void endCmp(); void doDiff(); void goDiff(int i); void copyDiff(int to);
  // tekstoperasjoner
  void applyLines(const std::vector<std::string>& ls, const std::string& msg);
  void partOp(const std::function<std::vector<std::string>(const std::vector<std::string>&)>& f);
  std::pair<int, int> selRange(bool& has);
  void toggleSkip(); void toggleComment();
  void waitCheck();
  void syncWait(const std::string& m, int line);
  // innstillinger og økt
  void loadSettings(); void saveSettings(); void loadSession(); void saveSession();
  void msg(const std::string& t, double sec = 5);
  void applyTheme();
  void setSplit(bool on);
  // grensesnitt
  void ribbon(); void statusBar(); void editorMenu(); void machinesTab();
  bool stopHit(int t, std::string& why);
  bool selSim = false; void applySel();
  void reportDlg(); void assistDlg(); void sheetDlg(); void timelineDlg(); void destDlg();
  void sendTo(int dest, const std::string& dir = ""); void fetchFrom(int dest);
  bool writeSheet(const std::string& path, const std::string& png);
  std::string sheetPath, sheetPng; int sheetStage = 0;
  void openExternal(const std::string& path);
  // dreiemodell, kompensering og verktøyradius
  std::vector<ToolInfo> tinfo; std::string cutKey; std::set<int> matHits; double matMs = 0;
  std::shared_ptr<SolidRun> solidRun, solidPending;   // ferdig og under beregning
  std::vector<ToolDef> tdefs; std::vector<std::string> tnames, ttexts;
  std::set<int> bodyHits; const void* solidSim = nullptr;
  // avvirkning per verktøy (nøkkel som i verktøylisten)
  struct ToolLoad { double vol = 0, feed = 0, air = 0, peak = 0; int peakStep = -1; };
  std::map<std::string, ToolLoad> loads; void loadStats();
  // sammenligning med CAD-modell
  bool modelWin = false; std::shared_ptr<const StlModel> modelRaw; std::string modelPath, modelErr, modelKey;
  struct FitJob { const char* fail = nullptr; std::atomic<float> prog{0}; std::atomic<bool> done{false}; ModelRef r; double score = 0; int doc = 0; };
  struct GrvJob { const char* fail = nullptr; std::atomic<bool> done{false}; const void* sim = nullptr; std::map<std::string, ToolDef> res; std::string txt; int bad = 0; };
  struct LoadJob { const char* fail = nullptr;  /* satt når arbeidet stoppet */ std::atomic<bool> done{false}; std::string path, err; std::shared_ptr<StlModel> m; };
  bool idle();  // ingenting regnes i bakgrunnen (testene venter på dette)
  std::shared_ptr<LoadJob> loadJob; int loadFit = 0;  // modellen leses i bakgrunnen. loadFit: dokumentet som skal tilpasses etterpå
  std::shared_ptr<GrvJob> grvJob;  // stikkstål fra modellen
  std::shared_ptr<FitJob> fitJob; double fitScore = -1;
  void modelWindow(); void modelUpdate(); void openModel(const std::string& path); void exportStl(const std::string& path); void startFit(); void fitGrooves();
  void setSolidCol(int c);
  void cutUpdate(); void toolWindow(); bool toolWin = false, toolCat = false; int toolsRev = 0; std::string toolSel, toolFind, toolMyName;
  bool matActive() const { return O.matSim && solidRun && solidRun->start.ok; }
  std::string solidStatus() const;
  std::string solidErr;                 // hvorfor emnet ikke kunne regnes ut; tømmes når noe endres
  void solidFail(const char* why);
  // bretting
  void foldUpdate(Document* d);
  // makro-feilsøker
  bool dbgOn = false; std::string dbgMsg, calcQ, calcR, watchNew; bool dbgFocus = false;
  void debugger(); void dbgStep(int kind);
  // kodesnutter
  bool snipReq = false; void snipMenu(); void snipDlg(); void insertSnippet(const std::string& text); json defaultSnippets() const;
  // historikk og jobbinfo
  std::string histDir(const Document* d) const;
  void histSave(Document* d, const std::string& content, bool before);
  void histDlg();
  json jobs; bool jobsLoaded = false;
  void loadJobs(); void saveJobs(); std::string jobKey(const Document* d) const; void jobDlg();
  void toolbar(); void sidePanel(float w, float h); void plotPanel(float w, float h); void editors(float w, float h);
  void navTab(); void varTab(); void refTab(); void probTab();
  void dialogs();
  void openDlg(const std::string& name, json st = json::object());
  void cycleDlg(const std::string& g = "");
  void xformDlg();
  // måling og klikk på flate
  bool measWin = false; std::vector<Plot::Click> measP; std::vector<std::string> measOut;
  void measClear(); void measMode(int k); void measPick(const Plot::Click& c); void measWindow();
  struct SurfJob { const char* fail = nullptr; std::atomic<bool> done{false}; const void* sim = nullptr; int step = -2, sp = 1; D3 at{}; };
  std::shared_ptr<SurfJob> surfJob; int surfLast = -2; void surfClick(const Plot::Click& c); void surfPoll();
  bool chuckWin = false; void chuckWindow(); void chuckToggle(); std::vector<nc::Prob> fixProbs; void fixUpdate();
  bool loadWin = false; std::string loadTool; std::vector<CutLoad> cutL; std::vector<LoadPeak> loadPk; std::vector<double> loadUsual; std::vector<nc::Prob> loadProbs;
  void loadUpdate(); void loadPeaksUpdate(); void loadWindow();
  bool calcWin = false; void calcWindow(); void calcFetch(); void calcTab(int i);
  void timeReport();
  bool handleKey(int key, bool ctrl, bool shift, bool alt);
  void runTest();
};

std::string dur(double minutes);
