// Kommandolinjeverktøy for motoren: leser et testtilfelle (JSON) og skriver resultatet som JSON.
// Bruk: nccli tilfelle.json [ut.json]   eller   nccli --file program.nc [--ctl maz] [--time]
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>

#include "../src/engine/analyze.h"
#include "../src/engine/machine.h"
#include "../third_party/json/json.hpp"

using json = nlohmann::json;
using namespace nc;

static double r6(double v) { return std::isnan(v) ? -9.99e99 : std::round(v * 1e5) / 1e5; }
static json num(double v) { return std::isnan(v) ? json(nullptr) : json(r6(v)); }

static void fillOpt(Opt& o, const json& j) {
  if (j.contains("calc")) o.calc = j["calc"].get<bool>();
  if (j.contains("skip")) o.skip = j["skip"].get<bool>();
  if (j.contains("rapid")) o.rapid = j["rapid"].get<double>();
  if (j.contains("home")) for (int i = 0; i < 3; i++) o.home[i] = j["home"][i].is_null() ? 0 : j["home"][i].get<double>();
  if (j.contains("links") && j["links"].is_string()) o.links = j["links"];
  if (j.contains("tail") && j["tail"].is_string()) o.tail = j["tail"];
  if (j.contains("prog") && j["prog"].is_number()) o.prog = j["prog"];
  if (j.contains("tcpT") && j["tcpT"].is_boolean()) o.tcpT = j["tcpT"];
  if (j.contains("tc") && j["tc"].is_number()) o.tc = j["tc"];
  if (j.contains("tf") && j["tf"].is_number()) o.tf = j["tf"];
  if (j.contains("maxSteps")) o.maxSteps = j["maxSteps"];
  if (j.contains("maxBlocks")) o.maxBlocks = j["maxBlocks"];
  if (j.contains("start") && j["start"].is_object())
    for (auto& [k, v] : j["start"].items()) if (v.is_number()) o.start.push_back({k, v.get<double>()});
  if (j.contains("lim") && j["lim"].is_object()) {
    Limits L; auto& l = j["lim"];
    if (l.contains("x") && l["x"].is_array()) { L.x = true; L.x0 = l["x"][0].is_null() ? NIL : l["x"][0].get<double>(); L.x1 = l["x"][1].is_null() ? NIL : l["x"][1].get<double>(); }
    if (l.contains("y") && l["y"].is_array()) { L.y = true; L.y0 = l["y"][0].is_null() ? NIL : l["y"][0].get<double>(); L.y1 = l["y"][1].is_null() ? NIL : l["y"][1].get<double>(); }
    L.m = l.value("m", false);
    o.lim = L;
  }
}

int main(int argc, char** argv) {
  const char* use = "bruk: nccli tilfelle.json [ut.json] | --file prog [--ctl maz|ntx|fl|qt] [--legacy] [--set navn=verdi] [--probs] [--tools]\n";
  if (argc < 2 || std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h") { std::fprintf(stderr, "%s", use); return 2; }
  std::string a1 = argv[1];
  if (a1 == "--grensetest") {  // les utenfor en vector: skal stoppes av grensesjekken (se CMakeLists.txt)
    std::vector<int> v(3);
    std::printf("grensesjekken virker ikke: %d\n", v[(size_t)argc + 6]);
    return 0;
  }
  if (a1 == "--file") {  // rask kjøring av en fil med tidsrapport
    if (argc < 3) { std::fprintf(stderr, "%s", use); return 2; }
    std::ifstream f(argv[2], std::ios::binary);
    if (!f) { std::fprintf(stderr, "finner ikke %s\n", argv[2]); return 1; }
    std::stringstream ss; ss << f.rdbuf();
    std::string t = ss.str();
    if (!validUtf8(t)) t = latin1ToUtf8(t);
    Doc d; d.id = 1; d.name = argv[2]; d.lines = splitLines(t);
    std::string ctl = "";
    Opt o;
    std::vector<std::string> sets;
    bool showProbs = false, showTools = false;
    for (int i = 3; i < argc; i++) {
      std::string k = argv[i];
      bool more = i + 1 < argc;
      if (k == "--ctl" && more) ctl = argv[++i];
      else if (k == "--legacy") o.legacyTime = true;
      else if (k == "--set" && more) { sets.push_back(argv[++i]); }
      else if (k == "--probs") showProbs = true;
      else if (k == "--tools") showTools = true;
      else { std::fprintf(stderr, "ukjent valg %s\n%s", k.c_str(), use); return 2; }
    }
    if (!ctl.empty() && ctl != "maz" && ctl != "ntx" && ctl != "fl" && ctl != "qt") { std::fprintf(stderr, "ukjent maskin %s (maz, ntx, fl eller qt)\n", ctl.c_str()); return 2; }
    d.ctl = ctl.empty() ? detect(d.lines, "auto") : ctl; d.lathe = true;
    o.tm = timeDefaults(d.ctl);
    for (auto& kv : sets) {
      { auto e = kv.find('='); if (e == std::string::npos) { std::fprintf(stderr, "--set trenger navn=verdi\n"); return 2; }
        std::string n = kv.substr(0, e); double v = parseNum(kv.substr(e + 1)); if (isNil(v)) { std::fprintf(stderr, "ugyldig tall i %s\n", kv.c_str()); return 2; }
        auto& c = o.tm;
        if (n == "accFeed") c.accFeed = v; else if (n == "jdev") c.jdev = v; else if (n == "minBlock") c.minBlock = v; else if (n == "toolChange") c.toolChange = v;
        else if (n == "rotFeed") c.rotFeed = v; else if (n == "mCode") c.mCode = v; else if (n == "modeChange") c.modeChange = v; else if (n == "accRap") c.accRap = v;
        else if (n == "spAccTurn") c.spAccTurn = v; else if (n == "spAccMill") c.spAccMill = v; else if (n == "bIndex") c.bIndex = v; else if (n == "factor") c.factor = v;
        else if (n == "rapX") c.rapX = v; else if (n == "rapY") c.rapY = v; else if (n == "rapZ") c.rapZ = v; else if (n == "turret") c.turret = v; else if (n == "extCall") c.extCall = v; else if (n == "rapC") c.rapC = v;
        else { std::fprintf(stderr, "ukjent %s\n", n.c_str()); return 2; }
      }
    }
    auto t0 = std::chrono::steady_clock::now();
    Machine m({&d}, 1, o);
    m.run();
    m.finish();
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    auto mm = [](double min) { int s = (int)std::round(min * 60); char b[32]; std::snprintf(b, 32, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60); return std::string(b); };
    std::printf("maskin %s, %lld blokker, %zu bevegelser, %.0f ms\n", d.ctl.c_str(), m.count, m.steps.size(), ms);
    std::printf("total   %s\n", mm(m.time).c_str());
    std::printf("mating  %s\nilgang  %s\ngjenging %s\n", mm(m.tsum.cut).c_str(), mm(m.tsum.rapid).c_str(), mm(m.tsum.thread).c_str());
    for (int k = 0; k < TK_N; k++) std::printf("%-24s %s\n", TIME_KIND_NAMES[k], mm(m.tsum.kind[k]).c_str());
    if (showProbs) for (auto& p : m.probs) std::printf("%-9s linje %-6d %s\n", p.sev.c_str(), p.line + 1, p.msg.c_str());
    if (showTools)
      for (auto& t : m.tools) std::printf("T%-8s l.%-6d mating %s ilgang %s annet %s\n", fmt(t.T).c_str(), t.line + 1, mm(t.cut).c_str(), mm(t.rap).c_str(), mm(t.other).c_str());
    return 0;
  }
  std::ifstream f(argv[1]);
  json c = json::parse(f);
  std::vector<std::unique_ptr<Doc>> docs;
  for (auto& d : c["docs"]) {
    auto p = std::make_unique<Doc>();
    p->id = d["id"]; p->name = d.value("name", ""); p->lines = d["lines"].get<std::vector<std::string>>();
    p->ctl = d.contains("ctl") && d["ctl"].is_string() ? d["ctl"].get<std::string>() : "";
    p->lathe = d.value("lathe", false);
    if (d.contains("tail") && d["tail"].is_array()) for (auto& t : d["tail"]) p->tail.push_back({t[0].get<int>(), t[1].get<bool>()});
    docs.push_back(std::move(p));
  }
  std::vector<const Doc*> dp;
  for (auto& d : docs) dp.push_back(d.get());
  Opt o;
  o.legacyTime = true;
  fillOpt(o, c["opt"]);
  json out;
  try {
    Machine m(dp, c["main"].get<int>(), o);
    m.run();
    m.finish();
    out["ctl"] = m.ctl; out["count"] = m.count; out["done"] = m.done; out["time"] = r6(m.time);
    json st = json::array();
    for (auto& s : m.steps) st.push_back({s.t, s.a, s.b, s.line, s.doc, r6(s.len), r6(s.T), r6(s.F), r6(s.S), r6(s.C), num(s.B), s.k, s.lim, s.sp, s.hd});
    out["steps"] = st;
    json pt = json::array();
    for (double v : m.pts) pt.push_back(std::round(v * 1e3) / 1e3);
    out["pts"] = pt;
    json pr = json::array();
    for (auto& p : m.probs) pr.push_back({p.sev, p.line, p.doc, p.msg});
    out["probs"] = pr;
    out["tl"] = m.tl;
    json h = json::object();
    for (auto& [k, v] : m.hist) h[k] = {num(v.last), v.w, v.x.size()};
    out["hist"] = h;
    json ot = json::array();
    for (auto& x : m.out) ot.push_back({x.t, x.line});
    out["out"] = ot;
    json tl = json::array();
    for (auto& t : m.tools) tl.push_back({r6(t.T), t.line, r6(t.rap), r6(t.cut), t.n, t.zmin > 1e299 ? json(nullptr) : json(r6(t.zmin))});
    out["tools"] = tl;
    const Doc* md = nullptr;
    for (auto d : dp) if (d->id == c["main"].get<int>()) md = d;
    if (!md) md = dp[0];
    Analysis A = analyze(*md, dp);
    json it = json::array();
    for (auto& i : A.items) it.push_back({i.k, i.line, i.title, i.sub, num(i.S), num(i.F)});
    out["items"] = it;
    json ap = json::array();
    for (auto& p : A.probs) ap.push_back({p.sev, p.line, p.msg});
    out["aprobs"] = ap;
    json vs = json::object();
    for (auto& [k, v] : A.vars) vs[k] = {v.uses.size(), v.note, v.prog};
    out["vars"] = vs;
  } catch (const std::exception& e) {
    out["crash"] = e.what();
  }
  std::string s = out.dump();
  if (argc > 2) { std::ofstream w(argv[2]); w << s; } else std::cout << s << "\n";
  return 0;
}
