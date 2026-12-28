// minnefeil PROGRAM STYRING STEP: lar minnet ta slutt på mange ulike steder og kontrollerer at feilen kan fanges.
// Et unntak som slipper ut av en tråd, stopper programmet, og da feiler testen.
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <new>
#include <sstream>
#include "ui/background.h"
#include "ui/model.h"

static std::atomic<long long> left{-1};  // tildelinger igjen, -1: ingen grense
static void* take(size_t n) {
  if (left.load(std::memory_order_relaxed) >= 0 && left.fetch_sub(1) <= 0) { left = 0; throw std::bad_alloc(); }
  if (void* p = std::malloc(n ? n : 1)) return p;
  throw std::bad_alloc();
}
void* operator new(size_t n) { return take(n); }
void* operator new[](size_t n) { return take(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
void operator delete[](void* p, size_t) noexcept { std::free(p); }

using namespace nc;
static std::string slurp(const char* p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static int fails = 0, runs = 0;
// Kjør f med stadig flere tildelinger før det er slutt, til den går bra
template <class F> void sweep(const char* name, F f) {
  int caught = 0;
  bool ok = false;
  for (double n = 0; !ok && n < 1e8; n = n < 6 ? n + 1 : n * 1.35) {
    left = (long long)n;
    try { f(); ok = left > 0; } catch (const std::bad_alloc&) { caught++; }
    left = -1; runs++;
  }
  std::printf("  %s: fanget %d\n", name, caught);
  if (!ok || !caught) { std::printf("AVVIK %s\n", name); fails++; }
}

int main(int c, char** v) {
  if (c < 4) return 1;
  simCells = 4e5;
  Doc d; d.id = 1; d.name = "t"; d.lines = splitLines(slurp(v[1])); d.ctl = v[2]; d.lathe = true;
  Opt o; o.tm = timeDefaults(d.ctl);
  Machine m({&d}, 1, o); m.run(); m.finish();
  Analysis an = analyze(d, {&d});
  auto prep = [&](SolidRun& r) { r.defs = toolDefs(m, &an, {}, {}); SolidGuess g = guessStock(m, &r.defs); r.xf.L = g.subL > 0 ? g.subL : 50; r.start.initCyl(g.z, g.l, g.d, 0); };
  SolidRun run; prep(run); runSolid(run, m);
  const int N = (int)m.steps.size();
  Solid S = solidAt(run, m, N);
  SolidMesh M; meshSolid(S, M);
  StlModel mo; std::string err; mo.load(stlFromMesh(M), err); mo.build();
  const std::string step = slurp(v[3]);
  sweep("emnet", [&] { SolidRun r; prep(r); runSolid(r, m); });
  sweep("en stilling", [&] { solidAt(run, m, N / 2); });
  sweep("nettet", [&] { SolidMesh x; meshSolid(S, x); });
  sweep("nettet i blokker", [&] { Solid x = S; x.dirtyAll = true; std::vector<int> ch; SolidMesher ms; ms.update(x, ch); });
  sweep("avviket", [&] { SolidMesh x = M; DevStats st; deviation(x, mo, 0.1, st); });
  // STEP-leseren fanger feilen selv og svarer med en tekst
  int no = 0; bool ok = false;
  for (double n = 300; !ok && n < 1e8; n *= 1.35) {
    std::vector<std::array<float, 3>> t; StepInfo I;
    left = (long long)n;
    try { ok = loadStep(step, t, I, err) && !I.bad && left > 0; } catch (const std::bad_alloc&) {}
    left = -1; runs++; no += !ok;
  }
  std::printf("  STEP: fanget %d\n", no);
  if (!ok || !no) { std::printf("AVVIK STEP\n"); fails++; }
  // hjelpetrådene feiler, men ikke tråden som kalte
  bg::failIn = "tråd";
  bool got = false;
  try { bg::each(4, [](unsigned) {}); } catch (const std::bad_alloc&) { got = true; }
  if (!got) { std::printf("AVVIK hjelpetråd\n"); fails++; }
  std::printf("%d kjøringer der minnet tok slutt, %d avvik\n", runs, fails);
  return fails != 0;
}
