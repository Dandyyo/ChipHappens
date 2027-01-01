// Verdien av variabler og uttrykk etter en gitt blokk i en ferdig simulering. Brukes av makro-feilsøkeren
#pragma once
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "../engine/machine.h"

namespace dbg {
inline std::string progAt(const nc::Machine& m, int blk) {
  if (blk < 0 || blk >= (int)m.tl.size()) return "";
  for (auto& ix : m.all) if (ix->docId == m.td[(size_t)blk]) { const nc::Prog* p = nc::progOf(*ix, m.tl[(size_t)blk]); return p ? nc::progName(*p, *ix) : ""; }
  return "";
}

class Values {
 public:
  // gen: nummeret til simuleringen. Kalles før verdiene leses, og gjør ingenting når simuleringen er den samme
  void use(long long gen, std::shared_ptr<const nc::Machine> sim, std::vector<const nc::Doc*> docs, int mainDoc) {
    if (gen == g && m) return;
    clear();
    g = gen; m = std::move(sim); d = std::move(docs); md = mainDoc;
    shared = false;
    for (auto& ix : m->all) for (auto& b : ix->bl) shared = shared || b->hasM(98) || b->hasM(198);
  }
  void clear() { for (auto& x : re) x.reset(); m.reset(); g = -1; }
  // Regn ut vilkåret i «IF [..]» slik det var etter t blokker. false: kan ikke regnes ut
  bool eval(const nc::Block& b, int t, double& out) {
    if (!m) return false;
    At c(*this, t);
    try { out = b.eval(b.ifE, c); return true; } catch (...) { return false; }
  }
  // Systemvariabler simulatoren regner selv. false for andre
  bool system(const nc::VK& k, int t, double& out) {
    if (!m || !m->computed(k)) return false;
    try { out = replay(t).get(k); return true; } catch (...) { return false; }
  }

 private:
  struct At : nc::Ctx {
    Values& o; int t; std::string prog;
    At(Values& o, int t) : o(o), t(t), prog(progAt(*o.m, std::max(0, t - 1))) {}
    double get(const nc::VK& k) override {
      if (!k.str && k.n == 0) return nc::NIL;
      const bool loc = !k.str && k.n >= 1 && k.n <= 33;
      if (loc && o.shared && t > 0) return o.local(k, t);
      double v;
      // historikken har alt programmet har skrevet i #1–#33, #100–#999 og variabler med navn
      if ((k.str || k.n < 1000) && o.m->valueAtFound(k.str ? "#<" + k.name + ">" : (loc ? prog : "") + "#" + std::to_string(k.n), t, v)) return v;
      if (loc || (!k.str && k.n >= 100 && k.n <= 999)) return nc::NIL;
      return o.replay(t).get(k);
    }
  };
  // Lokale variabler i et program med M98. Historikken fører dem på programmet som skrev dem, men M98 har de samme som
  // programmet som kalte. Linjen med kallet og M99 endrer dem ikke selv, og da er nivået etter linjen et annet
  double local(const nc::VK& k, int t) {
    nc::Machine& r = replay(t);
    return r.depth() == m->tf[(size_t)t - 1] ? r.get(k) : replay(t - 1).get(k);
  }
  // Stilling, modalkoder, nullpunkter og navn fra SETVN står ikke i historikken. Da kjøres programmet på nytt fram til blokken
  // (under 0,1 s for 40 000 blokker). Tre kopier, fordi vinduet viser verdien både etter blokken og før den, og local() kan
  // trenge den før der igjen
  nc::Machine& replay(int t) {
    auto at = [](const std::unique_ptr<nc::Machine>& x) { return x ? (int)x->tl.size() : -1; };
    std::unique_ptr<nc::Machine>*b = nullptr, *far = &re[0];
    for (auto& x : re) {
      if (x && at(x) <= t && (!b || at(x) > at(*b))) b = &x;
      if (*far && (!x || at(x) > at(*far))) far = &x;
    }
    if (!b) {  // alle er forbi: en ledig, eller den som er kommet lengst, begynner forfra
      b = far;
      *b = std::make_unique<nc::Machine>(d, md, m->opt);
    }
    while (!(*b)->done && at(*b) < t) (*b)->run(1);
    return **b;
  }
  long long g = -1;
  std::shared_ptr<const nc::Machine> m;
  std::vector<const nc::Doc*> d;
  int md = 0;
  bool shared = false;  // programmet har M98
  std::unique_ptr<nc::Machine> re[3];
};
}  // namespace dbg
