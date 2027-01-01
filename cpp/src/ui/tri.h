// Emnet som stråler i tre retninger (tri-dexel)
//
// Stråler langs X, Y og Z går gjennom punktene i et jevnt rutenett. Hver stråle har intervaller med
// materiale, og hver ende har nøyaktig posisjon, flatens normal og fargen til verktøyet som skar.
// Overflaten hentes ut med «dual contouring»: ett punkt per rute, plassert der de målte planene
// møtes. Det gir plane flater, runde hull og skarpe kanter uten trappetrinn.
#pragma once
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

using D3 = std::array<double, 3>;

// Overflate til visning: fire hjørner per rute, posisjon (3 float) og normal (3 x int8 + farge)
struct SolidMesh {
  std::vector<float> pos;
  std::vector<int8_t> nrm;  // 4 per hjørne: normal og verktøyfarge (eller avvik)
  std::vector<uint32_t> idx;
  double r = 0, z0 = 0, z1 = 0;
};

struct Solid {
  struct End { float p; uint32_t nt; };            // posisjon, normal (12 + 12 bit) og farge (8 bit)
  struct Ray { uint32_t off; uint16_t n, cap; };   // antall intervaller og plass i lageret
  struct Tile { int dir = 0, a0 = 0, a1 = 0, nb = 0; std::vector<Ray> ray; std::vector<End> pool; };
  bool ok = false;
  bool cropped = false;        // utsnitt: bare strålene rundt ett punkt
  double h = 1;                // rutestørrelse
  int n[3] = {0, 0, 0};        // punkter i X, Y, Z
  double o[3] = {0, 0, 0};     // første punkt
  double rmax = 0, zlo = 0, zhi = 0;  // utstrekning av råemnet
  std::vector<std::shared_ptr<Tile>> tiles;  // deles mellom kopier til de endres.
  // retning 0: a = z, b = y. 1: a = z, b = x. 2: a = y, b = x
  // ruter som er endret siden nettet sist ble laget (fra og med, til og med)
  std::vector<std::array<int, 6>> dirty;
  bool dirtyAll = true;
  std::array<std::vector<int>, 3> tileOf;  // a -> flis

  void initCyl(double zFront, double len, double dOut, double dIn, bool fine = false);
  void initBox(double x0, double x1, double y0, double y1, double zb, double zt, bool fine = false);
  const Ray* ray(int dir, int a, int b, const End** e) const;
  bool has(double x, double y, double z) const;     // er punktet i materialet?
  bool hasZ(double x, double y, double z) const {  // raskere: bare den nærmeste Z-strålen
    const End* e = nullptr;
    const Ray* r = ray(2, (int)std::lround((y - o[1]) / h), (int)std::lround((x - o[0]) / h), &e);
    if (r) for (int k = 0; k < r->n; k++) if (z >= e[2 * k].p && z <= e[2 * k + 1].p) return true;
    return false;
  }
  // avstand fra punktet til den nærmeste flaten med omtrent samme normal (positiv utenfor)
  bool surfDist(const float p[3], const float n[3], double maxD, float& d, float sn[3]) const;
  double volume() const;
  Solid crop(const D3& p, int r) const;  // de nærmeste r strålene på hver side av punktet
  size_t bytes() const;
 private:
  void grid(double x0, double x1, double y0, double y1, double z0, double z1, bool fine);
};

// Roterende profil: kjeglestubber (a0, r0)-(a1, r1) langs aksen fra spissen, og eventuelt en kule
struct RevTool {
  struct Seg { double a0, r0, a1, r1; };
  std::vector<Seg> seg;
  bool ball = false; double R = 0, A = 0, top = 0;  // kule: radius, senter, øvre grense
  bool convex = true;                               // én sammenhengende stråle gjennom verktøyet
  double rmax = 0, len = 0;
  void done();
};
// Dreid område: per z-plan radier som er tatt bort, og per radius z-verdier som er tatt bort
struct TurnRegion {
  struct Iv { float a, b; float n0z, n0r, n1z, n1r; };  // normal ut av materialet i hver ende
  double h = 1, z0 = 0, dr = 1, rmax = 0, zl = 1e30, zh = -1e30, rl = 1e30, rh = 0;
  std::vector<std::vector<Iv>> byZ, byR;
  struct Part { float r0, r1; std::vector<std::array<double, 2>> p; };
  std::vector<Part> parts;  // alle mangekantene, for stråler midt i en overgang
  void exactR(double r, std::vector<Iv>& out) const;
  void init(const Solid& s);
  // legg til konveks mangekant (z, r), mot klokken. Returnerer nytt volum når occ er lest inn.
  double add(const std::vector<std::array<double, 2>>& hull);
  // materialet i emnet per (plan, radius) som andel av omkretsen, til volum og kollisjon
  std::vector<float> occ; int nr = 0; double od = 1;
  void load(const Solid& s);
  // største radielle inntrengning (mm) og areal (mm2) av mangekanten i materialet som er igjen
  bool touch(const std::vector<std::array<double, 2>>& hull, double depth, double area) const;
};
struct ThreadCut {  // platen eller tannen følger en skruelinje rundt aksen
  D3 o{}, v{0, 0, 1}, u{1, 0, 0}, w{0, 1, 0};
  std::vector<std::array<double, 2>> poly;  // (langs aksen, radius) i forhold til spissen
  double za = 0, ra = 0, zb = 0, rb = 0, lead = 1;
  bool left = false;
};

struct Prim {
  enum Type : uint8_t { STAMP, PRISM, CAPSULE, OBLIQUE, TURN, THREAD };
  Type type = STAMP;
  uint8_t tag = 0;
  bool test = false;         // bare kontroll: tell stråler som treffer materiale
  int stride = 1, slot = 0;  // kontroll: bruk hver n-te stråle; hvilken teller som brukes
  int step = 0;
  float lo[3], hi[3];
  D3 p{}, q{}, v{0, 0, 1};   // start, slutt og akse
  D3 dir{}; double s0 = 0, s1 = 0;  // bevegelsens retning, og hvor på steget formen ligger (mm)
  D3 nq{}; double top = 1e30;  // kapsel: øvre grense mot halsen
  double R = 0;
  double lim = 1e30, rm = 0;  // så langt opp verktøyet kan nå materiale, og største radius der
  std::shared_ptr<const RevTool> tool;
  void clip(const Solid& s);  // begrens til den delen av verktøyet som kan nå emnet
  std::shared_ptr<const TurnRegion> turn;
  std::shared_ptr<const ThreadCut> thread;
  static Prim stamp(std::shared_ptr<const RevTool> t, const D3& p, const D3& v);
  static Prim prism(std::shared_ptr<const RevTool> t, const D3& a, const D3& b, const D3& v);
  static Prim capsule(const D3& a, const D3& b, double R);
  static Prim turned(std::shared_ptr<const TurnRegion> t);
  static Prim threaded(std::shared_ptr<const ThreadCut> t);
  static Prim oblique(std::shared_ptr<const RevTool> t, const D3& a, const D3& b, const D3& v);
};
// vol per steg fra step0. hit og reach per teller: antall stråler, og hvor høyt langs verktøyaksen materialet står
// m0, m1 og m2: fjernet lengde, og den samme ganget med høyden langs verktøyaksen og høyden i andre
// cut: så langt av bevegelsen det faktisk ble skåret (mm)
struct ApplyStat { std::vector<double> vol, m0, m1, m2, cut; std::vector<int> hit; std::vector<float> reach; int step0 = 0; };
// Utfør en liste i rekkefølge, fordelt på kjernene
void applyPrims(Solid& s, const std::vector<Prim>& p, ApplyStat* st = nullptr, const std::atomic<bool>* cancel = nullptr);
// Fjern biter som henger løst og er mindre enn maxShare av volumet. keep: behold delen som er stukket av fra en lengre stang.
// bar: fjern stangen den er stukket av fra, også når den er stor
int dropLoose(Solid& s, double maxShare, bool keep = true, bool bar = false);
void meshSolid(const Solid& s, SolidMesh& out);
// Nettet i blokker på 32 ruter, så avspillingen bare lager det som er endret på nytt
class SolidMesher {
 public:
  static constexpr int BS = 32;
  std::vector<SolidMesh> blocks;
  // Oppdater etter det som er endret i s, og nullstill endringslisten. Fyller changed med blokknumrene.
  void update(Solid& s, std::vector<int>& changed);
  void full(const Solid& s);
 private:
  int nb[3] = {0, 0, 0}, n[3] = {0, 0, 0}, W = 0;
  std::vector<uint64_t> bits;  // punkter i materialet
  void setBits(const Solid& s, int x0, int x1, int y0, int y1);
  struct Scratch;
  void block(const Solid& s, int b, Scratch& c);
};
// Ender innenfor r av p: posisjon, normal ut av materialet og farge
struct SurfEnd { D3 p, n; uint8_t tag; int dir, a, b; };
void nearEnds(const Solid& s, const D3& p, double r, std::vector<SurfEnd>& out, size_t cap = 20000);
unsigned simThreads();
extern double simCells;  // omtrent antall ruter i emnet (fin oppløsning: fire ganger så mange)
