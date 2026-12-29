// Arbeid i bakgrunnstråder. Et unntak som slipper ut av en tråd, stopper hele programmet, så alt fanges her.
#pragma once
#include <atomic>
#include <cstdio>
#include <cstring>
#include <exception>
#include <mutex>
#include <new>
#include <stdexcept>
#include <thread>
#include <vector>
#include "../engine/i18n.h"

namespace bg {
// Bare for testene: arbeid med dette navnet feiler som om minnet var slutt («tråd» er hjelpetrådene i each)
inline std::atomic<const char*> failIn{nullptr};
inline void check(const char* name) { const char* f = failIn.load(std::memory_order_relaxed); if (f && !std::strcmp(f, name)) throw std::bad_alloc(); }

// Kalles når noe er ferdig i bakgrunnen, så vinduet tegnes med en gang i stedet for ved neste runde. Settes i main.cpp
inline std::atomic<void (*)()> wakeFn{nullptr};
inline void wake() noexcept { if (auto f = wakeFn.load()) f(); }

// Tekst til brukeren for unntaket som behandles nå (kalles i en catch). Faste tekster, så den aldri trenger minne selv
inline const char* reason(const char* name) {
  try { throw; }
  catch (const std::bad_alloc&) { return tr("ikke nok minne"); }
  catch (const std::length_error&) { return tr("ikke nok minne"); }
  catch (const std::exception& e) { std::fprintf(stderr, "%s: %s\n", name, e.what()); return tr("uventet feil"); }
  catch (...) { return tr("uventet feil"); }
}

// Kjør work i en egen tråd. Går det galt, kalles failed(tekst) i stedet, også når tråden ikke kan startes
template <class W, class E> void start(const char* name, W work, E failed) {
  try {
    std::thread([name, work, failed]() mutable {
      try { check(name); work(); } catch (...) { failed(reason(name)); }
      wake();
    }).detach();
  } catch (...) { failed(reason(name)); }
}

// Kjør run(0) … run(nt - 1) samtidig og vent på alle. Det første unntaket kastes videre i tråden som kalte.
// Kan ikke alle trådene startes, gjør tråden som kalte resten selv
template <class F> void each(unsigned nt, F&& run) {
  std::exception_ptr err;
  std::mutex mu;
  auto safe = [&](unsigned id) {
    try { if (id) check(tr("tråd")); run(id); } catch (...) { std::lock_guard<std::mutex> g(mu); if (!err) err = std::current_exception(); }
  };
  std::vector<std::thread> th;
  unsigned k = 1;
  try { th.reserve(nt ? nt - 1 : 0); for (; k < nt; k++) th.emplace_back(safe, k); } catch (...) {}
  safe(0);
  for (; k < nt; k++) safe(k);
  for (auto& t : th) t.join();
  if (err) std::rethrow_exception(err);
}

// f(i, tråd) for i = 0 … n - 1, fordelt på høyst nt tråder. Resten hoppes over når én har feilet
template <class F> void parallel(size_t n, unsigned nt, F&& f) {
  if (n < nt) nt = (unsigned)n;
  if (nt <= 1) { for (size_t i = 0; i < n; i++) f(i, 0u); return; }
  std::atomic<size_t> next{0};
  each(nt, [&](unsigned id) {
    try { for (size_t i; (i = next.fetch_add(1)) < n;) f(i, id); } catch (...) { next = n; throw; }
  });
}
}  // namespace bg
