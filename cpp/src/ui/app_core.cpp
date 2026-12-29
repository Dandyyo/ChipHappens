#include <GLFW/glfw3.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <regex>

#include "../../gen/embedded.h"
#include "../../third_party/pfd/portable-file-dialogs.h"
#include "app.h"
#include "files.h"
#include "lang.h"
#include "theme.h"

using namespace nc;

std::string dur(double t) {
  long long s = std::llround(t * 60);
  char b[64];
  if (s >= 3600) std::snprintf(b, sizeof b, "%lld t %lld min", s / 3600, s % 3600 / 60);
  else if (s >= 60) std::snprintf(b, sizeof b, "%lld min %lld s", s / 60, s % 60);
  else std::snprintf(b, sizeof b, "%lld s", s);
  return b;
}
static double now() { return ImGui::GetTime(); }

App::App() {}
App::~App() { gen++; if (worker.joinable()) worker.join(); }

void App::msg(const std::string& t, double sec) { msgText = t; msgUntil = now() + sec; }

/* ---------- Innstillinger ---------- */
static json timeJ(const TimeCfg& c) {
  return {{"rapX", c.rapX}, {"rapY", c.rapY}, {"rapZ", c.rapZ}, {"rapB", c.rapB}, {"rapC", c.rapC}, {"accRap", c.accRap}, {"accFeed", c.accFeed}, {"jdev", c.jdev}, {"minBlock", c.minBlock},
          {"rotFeed", c.rotFeed}, {"toolChange", c.toolChange}, {"turret", c.turret}, {"spAccMill", c.spAccMill}, {"spAccTurn", c.spAccTurn}, {"modeChange", c.modeChange}, {"mCode", c.mCode},
          {"bIndex", c.bIndex}, {"extCall", c.extCall}, {"factor", c.factor}};
}
static TimeCfg timeF(const json& j, const std::string& ctl) {
  TimeCfg c = timeDefaults(ctl);
  auto g = [&](const char* k, double& v) { if (j.contains(k) && j[k].is_number()) v = j[k].get<double>(); };
  g("rapX", c.rapX); g("rapY", c.rapY); g("rapZ", c.rapZ); g("rapB", c.rapB); g("rapC", c.rapC); g("accRap", c.accRap); g("accFeed", c.accFeed); g("jdev", c.jdev); g("minBlock", c.minBlock);
  g("rotFeed", c.rotFeed); g("toolChange", c.toolChange); g("turret", c.turret); g("spAccMill", c.spAccMill); g("spAccTurn", c.spAccTurn); g("modeChange", c.modeChange); g("mCode", c.mCode);
  g("bIndex", c.bIndex); g("extCall", c.extCall); g("factor", c.factor);
  return c;
}
void App::loadSettings() {
  std::string t;
  if (!files::read(cfgDir + "/settings.json", t)) return;
  json j = json::parse(t, nullptr, false);
  if (!j.is_object()) return;  // ødelagt fil: bruk standardverdier
  auto B = [&](const char* k, bool& v) { if (j.contains(k) && j[k].is_boolean()) v = j[k]; };
  auto D = [&](const char* k, double& v) { if (j.contains(k) && j[k].is_number()) v = j[k]; };
  auto F = [&](const char* k, float& v) { if (j.contains(k) && j[k].is_number()) v = j[k]; };
  auto S = [&](const char* k, std::string& v) { if (j.contains(k) && j[k].is_string()) v = j[k]; };
  auto I = [&](const char* k, int& v) { if (j.contains(k) && j[k].is_number_integer()) v = j[k]; };
  B("calc", O.calc); B("skip", O.skip); D("hx", O.hx); D("hy", O.hy); D("hz", O.hz); S("links", O.links); S("tail", O.tail); F("fs", O.fs); F("ui", O.ui);
  S("eol", O.eol); S("mach", O.mach); S("theme", O.theme); B("side", O.side); B("plot", O.plot); B("split", O.split); B("rap", O.rap); B("tcpT", O.tcpT);
  S("tab", O.tab); S("flt", O.flt); I("col", O.col); F("speed", O.speed); F("sideW", O.sideW); F("plotW", O.plotW);
  I("winW", O.winW); I("winH", O.winH); I("winX", O.winX); I("winY", O.winY); B("winMax", O.winMax);
  if (j.contains("start") && j["start"].is_object()) for (auto& [k, v] : j["start"].items()) if (v.is_string()) O.start[k] = v;
  if (j.contains("view") && j["view"].is_object()) for (auto& [k, v] : j["view"].items()) if (v.is_string()) O.view[k] = v;
  if (j.contains("kinds") && j["kinds"].is_array()) { O.kinds.clear(); for (auto& v : j["kinds"]) if (v.is_string()) O.kinds.insert(v.get<std::string>()); if (O.kinds.empty()) O.kinds.insert("tool"); }
  if (j.contains("recent") && j["recent"].is_array()) for (auto& v : j["recent"]) if (v.is_string()) O.recent.push_back(v);
  if (j.contains("lim") && j["lim"].is_object())
    for (auto& [k, v] : j["lim"].items()) {
      if (!v.is_object()) continue;
      LimSet L;
      if (v.contains("on") && v["on"].is_boolean()) L.on = v["on"];
      if (v.contains("sys") && v["sys"].is_string()) L.sys = v["sys"];
      for (auto [n, p] : {std::pair<const char*, std::string*>{"x0", &L.x0}, {"x1", &L.x1}, {"y0", &L.y0}, {"y1", &L.y1}, {"z0", &L.z0}, {"z1", &L.z1}, {"b0", &L.b0}, {"b1", &L.b1}, {"c0", &L.c0}, {"c1", &L.c1}}) if (v.contains(n) && v[n].is_string()) *p = v[n];
      if (v.contains("ax") && v["ax"].is_array()) for (size_t i = 0; i < 5 && i < v["ax"].size(); i++) if (v["ax"][i].is_boolean()) L.ax[i] = v["ax"][i];
      O.lim[k] = L;
    }
  B("ckLoad", O.ckLoad); D("loadF", O.loadF); { double v = O.loadVal; D("loadVal", v); O.loadVal = v >= 0 && v < LOAD_N ? (int)v : LOAD_AREA; } if (!(O.loadF >= 1.1 && O.loadF <= 4)) O.loadF = 1.6; B("stopLim", O.stopLim); B("stopTool", O.stopTool); B("stopM0", O.stopM0); B("stopZ", O.stopZ); B("stopStock", O.stopStock); D("stopZv", O.stopZv); S("ribbon", O.ribbon); B("ribbonMin", O.ribbonMin);
  B("matSim", O.matSim); B("opPath", O.opPath); I("holdMode", O.holdMode); O.holdMode = std::max(0, std::min(2, O.holdMode)); B("showComp", O.showComp); B("spinCheck", O.spinCheck); D("arcTol", O.arcTol); S("dbgCond", O.dbgCond); B("dbgCondOn", O.dbgCondOn); I("histKeep", O.histKeep);
  O.arcTol = std::max(0.001, std::min(1.0, O.arcTol)); O.histKeep = std::max(5, std::min(500, O.histKeep));
  B("ckCss", O.ckCss); B("ckComp", O.ckComp); B("ckDir", O.ckDir); B("minimap", O.minimap);
  if (j.contains("smax") && j["smax"].is_object()) for (auto& [k, v] : j["smax"].items()) if (v.is_array() && v.size() == 3) { auto& a = O.smax[k]; for (size_t i = 0; i < 3; i++) if (v[i].is_number()) a[i] = std::max(0.0, std::min(1e6, v[i].get<double>())); }
  if (j.contains("toolR") && j["toolR"].is_object()) for (auto& [k, v] : j["toolR"].items()) if (v.is_number() && v.get<double>() > 0) O.toolR[k] = v;
  if (j.contains("solidCol") && j["solidCol"].is_number_integer()) O.solidCol = std::max(0, std::min(2, j["solidCol"].get<int>()));
  if (j.contains("tools") && j["tools"].is_object()) for (auto& [k, v] : j["tools"].items()) { ToolDef d; if (toolFromJson(v, d)) O.tools[k] = d; }
  if (j.contains("myTools") && j["myTools"].is_array()) for (auto& v : j["myTools"]) { ToolDef d; if (toolFromJson(v, d)) O.myTools.push_back(d); }
  B("section", O.section); B("solidFine", O.solidFine);
  if (j.contains("snippets") && j["snippets"].is_array()) { O.snippets = json::array(); for (auto& v : j["snippets"]) if (v.is_object() && v.contains("name") && v["name"].is_string() && v.contains("text") && v["text"].is_string()) O.snippets.push_back({{"name", v["name"]}, {"ctl", v.contains("ctl") && v["ctl"].is_string() ? v["ctl"].get<std::string>() : ""}, {"text", v["text"]}}); }
  if (j.contains("watches") && j["watches"].is_array()) for (auto& v : j["watches"]) if (v.is_string()) O.watches.push_back(v);
  if (j.contains("dests") && j["dests"].is_array()) for (auto& v : j["dests"]) if (v.is_object()) {
    Dest d;
    try { d.name = v.value("name", ""); d.dir = v.value("dir", ""); d.ext = v.value("ext", ""); d.nameMode = v.value("nameMode", 0); d.eol = v.value("eol", "crlf"); d.enc = v.value("enc", "keep"); d.check = v.value("check", true); }
    catch (...) { continue; }  // feil type i filen
    O.dests.push_back(d);
  }
  if (j.contains("time") && j["time"].is_object()) for (auto& [k, v] : j["time"].items()) if (v.is_object()) O.time[k] = timeF(v, k);
  if (O.mach == "mill" || O.mach == "lathe" || O.mach == "mazt") O.mach = "auto";
  O.fs = std::max(9.f, std::min(32.f, O.fs));
  O.ui = std::max(0.7f, std::min(2.5f, O.ui));
}
void App::saveSettings() {
  json j;
  j["calc"] = O.calc; j["skip"] = O.skip; j["hx"] = O.hx; j["hy"] = O.hy; j["hz"] = O.hz; j["links"] = O.links; j["tail"] = O.tail; j["fs"] = O.fs; j["ui"] = O.ui;
  j["eol"] = O.eol; j["mach"] = O.mach; j["theme"] = O.theme; j["side"] = O.side; j["plot"] = O.plot; j["split"] = O.split; j["rap"] = O.rap; j["tcpT"] = O.tcpT;
  j["tab"] = O.tab; j["flt"] = O.flt; j["col"] = O.col; j["speed"] = O.speed; j["sideW"] = O.sideW; j["plotW"] = O.plotW;
  j["winW"] = O.winW; j["winH"] = O.winH; j["winX"] = O.winX; j["winY"] = O.winY; j["winMax"] = O.winMax;
  j["start"] = O.start; j["view"] = O.view; j["kinds"] = O.kinds; j["recent"] = O.recent;
  json l = json::object();
  for (auto& [k, L] : O.lim) l[k] = {{"on", L.on}, {"sys", L.sys}, {"x0", L.x0}, {"x1", L.x1}, {"y0", L.y0}, {"y1", L.y1}, {"z0", L.z0}, {"z1", L.z1}, {"b0", L.b0}, {"b1", L.b1}, {"c0", L.c0}, {"c1", L.c1}, {"ax", {L.ax[0], L.ax[1], L.ax[2], L.ax[3], L.ax[4]}}};
  j["lim"] = l;
  j["ckLoad"] = O.ckLoad; j["loadF"] = O.loadF; j["loadVal"] = O.loadVal; j["stopLim"] = O.stopLim; j["stopTool"] = O.stopTool; j["stopM0"] = O.stopM0; j["stopZ"] = O.stopZ; j["stopStock"] = O.stopStock; j["stopZv"] = O.stopZv; j["ribbon"] = O.ribbon; j["ribbonMin"] = O.ribbonMin;
  json ds = json::array();
  for (auto& d : O.dests) ds.push_back({{"name", d.name}, {"dir", d.dir}, {"ext", d.ext}, {"nameMode", d.nameMode}, {"eol", d.eol}, {"enc", d.enc}, {"check", d.check}});
  j["dests"] = ds;
  j["ckCss"] = O.ckCss; j["ckComp"] = O.ckComp; j["ckDir"] = O.ckDir; j["smax"] = O.smax; j["minimap"] = O.minimap;
  j["matSim"] = O.matSim; j["opPath"] = O.opPath; j["holdMode"] = O.holdMode; j["showComp"] = O.showComp; j["spinCheck"] = O.spinCheck; j["arcTol"] = O.arcTol; j["toolR"] = O.toolR; j["tools"] = json::object(); for (auto& [k, v] : O.tools) j["tools"][k] = toolToJson(v);
  j["myTools"] = json::array(); for (auto& v : O.myTools) j["myTools"].push_back(toolToJson(v));
  j["section"] = O.section; j["solidFine"] = O.solidFine; j["solidCol"] = O.solidCol;
  if (O.snippets.is_array()) j["snippets"] = O.snippets;
  j["watches"] = O.watches; j["dbgCond"] = O.dbgCond; j["dbgCondOn"] = O.dbgCondOn; j["histKeep"] = O.histKeep;
  json tm = json::object();
  for (auto& [k, c] : O.time) tm[k] = timeJ(c);
  j["time"] = tm;
  std::string err;
  if (!files::writeAtomic(cfgDir + "/settings.json", j.dump(1), &err)) msg("Innstillingene kunne ikke lagres: " + err, 9);
}
void App::saveSession() {
  json j;
  json ds = json::array();
  for (auto& d : docs) {
    json x = {{"name", d->name}, {"path", d->path}, {"enc", d->enc}, {"eol", d->eol}, {"dirty", d->text.dirty()}, {"ctl", d->autoCtl ? json(nullptr) : json(d->ctl)}, {"bps", d->bps}, {"marks", d->text.marks}};
    // uendrede filer på disk lastes på nytt; bare endrede og nye lagres med tekst
    if (d->path.empty() || d->text.dirty()) x["text"] = d->text.text("\n");
    if (d->stock) { auto& s = *d->stock; x["stock"] = {{"on", s.on}, {"cyl", s.cyl}, {"d", s.d}, {"id", s.id}, {"l", s.l}, {"z", s.z}, {"x0", s.x0}, {"x1", s.x1}, {"y0", s.y0}, {"y1", s.y1}, {"z0", s.z0}, {"z1", s.z1}, {"sub", s.sub}, {"subL", s.subL}, {"subC", s.subC}, {"subMir", s.subMir}};
      if (s.chSet) for (auto& c : s.ch) x["stock"]["ch"].push_back({{"on", c.on}, {"size", c.size}, {"jaw", c.jaw}, {"od", c.od}, {"h", c.h}, {"bore", c.bore}, {"jl", c.jl}, {"jw", c.jw}, {"jh", c.jh}, {"n", c.n}, {"ang", c.ang}, {"grip", c.grip}, {"z", std::isnan(c.z) ? json(nullptr) : json(c.z)}, {"d", std::isnan(c.d) ? json(nullptr) : json(c.d)}});
    }
    if (d->model) { auto& r = *d->model; x["model"] = {{"path", r.path}, {"axis", r.axis}, {"c", r.c}, {"x", r.x}, {"y", r.y}, {"z", r.z}, {"inch", r.inch}, {"tol", r.tol}}; }
    ds.push_back(x);
  }
  j["docs"] = ds;
  auto idx = [&](Document* p) { for (size_t i = 0; i < docs.size(); i++) if (docs[i].get() == p) return (int)i; return 0; };
  j["p"] = {idx(panes[0].d), idx(panes[1].d)};
  j["act"] = act;
  std::string err;
  if (!files::writeAtomic(cfgDir + "/session.json", j.dump(), &err)) msg("Økten kunne ikke mellomlagres: " + err, 9);
}
void App::loadSession() {
  std::string t;
  json j;
  if (files::read(cfgDir + "/session.json", t)) j = json::parse(t, nullptr, false);
  if (j.is_object() && j.contains("docs") && j["docs"].is_array() && !j["docs"].empty()) {
    for (auto& x : j["docs"]) try {
      if (!x.is_object()) continue;
      std::string path = x.value("path", ""), text, enc = x.value("enc", "utf8");
      bool fromDisk = false;
      if (x.contains("text") && x["text"].is_string()) text = x["text"];
      else if (!path.empty()) {
        std::string raw;
        if (!files::read(path, raw)) continue;  // filen er borte
        enc = validUtf8(raw) ? "utf8" : "latin1";
        text = enc == "utf8" ? raw : latin1ToUtf8(raw);
        fromDisk = true;
      } else continue;
      Document* d = addDoc(x.value("name", "uten navn.nc"), text, path, enc, x.value("eol", ""), x.contains("ctl") && x["ctl"].is_string() ? x["ctl"].get<std::string>() : "");
      if (x.value("dirty", false)) d->text.setDirty();
      if (!fromDisk && !path.empty()) d->mtime = files::mtime(path);
      if (x.contains("bps") && x["bps"].is_array()) for (auto& b : x["bps"]) if (b.is_number_integer()) d->bps.insert(b.get<int>());
      if (x.contains("marks") && x["marks"].is_array()) for (auto& b : x["marks"]) if (b.is_number_integer() && b.get<int>() >= 0 && b.get<int>() < (int)d->text.lines.size()) d->text.marks.insert(b.get<int>());
      if (x.contains("stock") && x["stock"].is_object()) {
        auto& s = x["stock"]; Stock k;
        k.on = s.value("on", true); k.cyl = s.value("cyl", true);
        for (auto [n, p] : {std::pair<const char*, double*>{"d", &k.d}, {"id", &k.id}, {"l", &k.l}, {"z", &k.z}, {"x0", &k.x0}, {"x1", &k.x1}, {"y0", &k.y0}, {"y1", &k.y1}, {"z0", &k.z0}, {"z1", &k.z1}, {"subL", &k.subL}, {"subC", &k.subC}})
          if (s.contains(n) && s[n].is_number()) *p = s[n];
        if (s.contains("sub") && s["sub"].is_boolean()) k.sub = s["sub"];
        if (s.contains("subMir") && s["subMir"].is_boolean()) k.subMir = s["subMir"];
        if (s.contains("ch") && s["ch"].is_array() && s["ch"].size() == 2) {
          k.chSet = true;
          for (size_t q = 0; q < 2; q++) {
            auto& u = s["ch"][q]; Chuck& c = k.ch[q];
            if (!u.is_object()) continue;
            auto N = [&](const char* n, double& v, double lo, double hi) { if (u.contains(n) && u[n].is_number()) { double y = u[n]; if (y >= lo && y <= hi) v = y; } };
            if (u.contains("on") && u["on"].is_boolean()) c.on = u["on"];
            double sz = c.size, jw = c.jaw, n = c.n;
            N("size", sz, 0, 15); N("jaw", jw, 0, 3); N("n", n, 1, 12); c.size = (int)sz; c.jaw = (int)jw; c.n = (int)n;
            N("od", c.od, 20, 2000); N("h", c.h, 5, 1000); N("bore", c.bore, 0, 1000); N("jl", c.jl, 5, 1000); N("jw", c.jw, 2, 1000); N("jh", c.jh, 2, 1000); N("ang", c.ang, -360, 360); N("grip", c.grip, 0.5, 500); N("z", c.z, -5000, 5000); N("d", c.d, 1, 2000);
          }
        }
        d->stock = k;
      }
      if (x.contains("model") && x["model"].is_object()) {
        auto& s = x["model"]; ModelRef r;
        r.path = s.value("path", ""); r.axis = std::max(0, std::min(5, s.value("axis", 4))); r.inch = s.value("inch", false);
        for (auto [n, p] : {std::pair<const char*, double*>{"c", &r.c}, {"x", &r.x}, {"y", &r.y}, {"z", &r.z}, {"tol", &r.tol}}) if (s.contains(n) && s[n].is_number()) *p = std::max(-1e4, std::min(1e4, s[n].get<double>()));
        if (!(r.tol >= 0.001)) r.tol = 0.1;
        if (!r.path.empty()) d->model = r;
      }
    } catch (...) { continue; }  // ødelagt oppføring i øktfilen
  }
  if (docs.empty()) for (auto& s : data["samples"]) addDoc(s["name"], s["text"], "", "utf8", "", "", true);
  int p0 = 0, p1 = 1;
  if (j.is_object() && j.contains("p") && j["p"].is_array() && j["p"].size() == 2 && j["p"][0].is_number_integer() && j["p"][1].is_number_integer()) { p0 = j["p"][0].get<int>(); p1 = j["p"][1].get<int>(); }
  p0 = std::max(0, std::min(p0, (int)docs.size() - 1)); p1 = std::max(0, std::min(p1, (int)docs.size() - 1));
  show(0, docs[p0].get());
  show(1, docs[p1].get());
  act = O.split && j.is_object() && j.contains("act") && j["act"].is_number_integer() && j["act"].get<int>() == 1 ? 1 : 0;
}

/* ---------- Dokumenter ---------- */
nc::Doc App::engineDoc(const Document& d) const {
  nc::Doc e;
  e.id = d.id; e.name = d.name; e.lines = d.text.lines; e.ctl = d.ctl; e.lathe = true; e.ver = d.text.ver;
  static const std::regex re("M\\s*(\\d+)\\s*=\\s*(\\w+)", std::regex::icase);
  for (std::sregex_iterator it(O.tail.begin(), O.tail.end(), re), en; it != en; ++it) {
    std::string w = lower((*it)[2].str());
    long mnum = std::strtol((*it)[1].str().c_str(), nullptr, 10);
    if (mnum < 0 || mnum > 9999) continue;
    e.tail.push_back({(int)mnum, startsWith(w, "frem") || startsWith(w, "fram") || startsWith(w, "inn") || startsWith(w, "på")});
  }
  return e;
}
void App::setCtl(Document* d, const std::string& c) { d->ctl = normCtl(c); }
Document* App::addDoc(const std::string& name, const std::string& text, const std::string& path, const std::string& enc, const std::string& eol, const std::string& ctl, bool fresh) {
  auto d = std::make_unique<Document>();
  d->id = uid++;
  d->name = name; d->path = path; d->enc = enc;
  d->eol = !eol.empty() ? eol : text.find("\r\n") != std::string::npos ? "crlf" : (!path.empty() || (text.find('\n') != std::string::npos && !fresh)) ? "lf" : O.eol;
  d->text.setText(text);
  d->autoCtl = ctl.empty();
  setCtl(d.get(), ctl.empty() ? detect(d->text.lines, O.mach) : ctl);
  if (!path.empty()) d->mtime = files::mtime(path);
  Document* p = d.get();
  docs.push_back(std::move(d));
  return p;
}
void App::show(int i, Document* d) {
  if (!d) return;
  Pane& p = panes[i];
  if (p.d != d) {
    p.d = d;
    p.ed.doc = &d->text;
    p.ed.cur = p.ed.anchor = Pos{};
    p.ed.wantScrollTo = true; p.ed.scrollToLine = 0;
    p.ed.pads.clear(); p.ed.padsVer++; p.ed.chars.clear();
  }
}
void App::pick(int i, Document* d) {
  act = i;
  show(i, d);
  refresh();
  if (cmp.on) doDiff();
  saveSession();
}
void App::removeDoc(Document* d) {
  for (int i = 0; i < 2; i++) if (panes[i].d == d) panes[i].d = nullptr;
  docs.erase(std::remove_if(docs.begin(), docs.end(), [&](auto& x) { return x.get() == d; }), docs.end());
  if (docs.empty()) addDoc("ny.nc", "%\n\n%", "", "utf8", "", "", true);
  for (int i = 0; i < 2; i++) if (!panes[i].d) {
    Document* o = panes[1 - i].d;
    Document* n = nullptr;
    for (auto& x : docs) if (x.get() != o) { n = x.get(); break; }
    panes[i].d = nullptr;
    show(i, n ? n : docs[0].get());
  }
  simCache.clear(); simOrder.clear();
  refresh(true);
  if (cmp.on) doDiff();
  saveSession();
}
void App::closeDoc(Document* d, bool force) {
  if (!force && d->text.dirty()) { closeQueue = {d}; openDlg("save"); return; }
  removeDoc(d);
}
void App::addRecent(const std::string& p) {
  O.recent.erase(std::remove(O.recent.begin(), O.recent.end(), p), O.recent.end());
  O.recent.insert(O.recent.begin(), p);
  if (O.recent.size() > 12) O.recent.resize(12);
  saveSettings();
}
void App::openFiles(const std::vector<std::string>& paths) {
  Document* last = nullptr;
  std::string mod;
  int n = 0;
  for (auto& p : paths) {
    Document* ex = nullptr;
    for (auto& d : docs) if (!d->path.empty() && d->path == p) ex = d.get();
    if (ex) { last = ex; continue; }
    std::string raw;
    if (!files::read(p, raw)) { msg("Kan ikke åpne " + files::baseName(p)); continue; }
    // en CAD-modell er ikke et program: legg den i sammenligningen
    const auto dot = p.rfind('.');
    const std::string ext = dot == std::string::npos ? "" : lower(p.substr(dot));
    if (isStep(raw) || ext == ".stl") { mod = p; continue; }
    if (raw.substr(0, 4000).find('\0') != std::string::npos) { msg(files::baseName(p) + " er ikke en tekstfil"); continue; }
    bool u8 = validUtf8(raw);
    std::string text = u8 ? raw : latin1ToUtf8(raw);
    if (u8 && text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF) text = text.substr(3);
    last = addDoc(files::baseName(p), text, p, u8 ? "utf8" : "latin1");
    addRecent(p);
    n++;
  }
  // fjern tomt «ny.nc» når noe annet er åpnet
  if (last) {
    for (auto& d : docs) if (d->name == "ny.nc" && !d->text.dirty() && d.get() != last) {
      std::string t = d->text.text();
      t.erase(std::remove_if(t.begin(), t.end(), [](char c) { return c == '%' || c == '\n' || c == ' '; }), t.end());
      if (t.empty()) { Document* x = d.get(); for (int i = 0; i < 2; i++) if (panes[i].d == x) panes[i].d = nullptr; docs.erase(std::remove_if(docs.begin(), docs.end(), [&](auto& y) { return y.get() == x; }), docs.end()); break; }
    }
    for (int i = 0; i < 2; i++) if (!panes[i].d) show(i, last);
    pick(act, last);
    if (n == 2 && O.split) {
      Document* other = docs[docs.size() - 2].get();
      show(1 - act, other);
    }
    if (n == 1) msg("Åpnet " + last->name);
  }
  if (!mod.empty() && cur()) {
    modelWin = true;
    openModel(mod);
    msg(files::baseName(mod) + " er lagt inn som modell for " + cur()->name + (O.matSim ? "" : ". Slå på «Solid emne» for å se avviket."), 8);
  }
}
void App::openDialog() {
  auto r = pfd::open_file("Åpne NC-program", "", {"NC-programmer", "*.nc *.NC *.eia *.EIA *.txt *.TXT *.tap *.TAP *.cnc *.min *.mpf *.MPF *.gcode *.ngc *.ptp *.pim", "Alle filer", "*"}, pfd::opt::multiselect).result();
  if (!r.empty()) openFiles(r);
}
bool App::save(Document* d, bool as) {
  if (!d) return false;
  std::string path = d->path;
  if (as || path.empty()) {
    std::string def = d->name;
    static const std::regex ext("\\.(nc|txt|tap|cnc|min|eia|mpf|gcode|ngc|ptp|pim)$", std::regex::icase);
    if (!std::regex_search(def, ext)) def += ".nc";
    if (!d->path.empty()) def = files::dirName(d->path) + "/" + def;
    path = pfd::save_file("Lagre som", def, {"NC-programmer", "*.nc *.eia *.txt *.tap *.min *.mpf", "Alle filer", "*"}, pfd::opt::force_overwrite).result();
    if (path.empty()) return false;
  } else if (d->mtime >= 0 && files::exists(path) && files::mtime(path) > d->mtime) {
    json st = {{"doc", d->id}};
    openDlg("conflict", st);
    return false;
  }
  std::string t = d->text.text(d->eol == "crlf" ? "\r\n" : "\n");
  if (d->enc == "latin1") t = utf8ToLatin1(t);
  std::string err;
  { // historikk: ta vare på filen slik den var før første lagring
    std::string old;
    Document tmp; tmp.path = path; tmp.name = files::baseName(path);
    if (files::exists(path) && files::read(path, old)) histSave(&tmp, old, true);
  }
  if (!files::writeAtomic(path, t, &err)) { msg("Lagring feilet: " + err, 9); return false; }
  { Document tmp; tmp.path = path; tmp.name = files::baseName(path); histSave(&tmp, t, false); }
  d->path = path; d->name = files::baseName(path); d->mtime = files::mtime(path);
  d->text.markClean();
  addRecent(path);
  saveSession();
  msg("Lagret " + d->name);
  return true;
}
void App::newDoc() {
  static int n = 1;
  Document* d = addDoc("ny" + std::to_string(n++) + ".nc", "%\nO0001 (NYTT PROGRAM)\nG21 G90 G17 G40 G49 G80\n\nM30\n%", "", "utf8", "", "", true);
  pick(act, d);
  ed().setCursor({3, 0});
  ed().focused = true;
}
void App::changed(Document* d) {
  changedAt = now();
  (void)d;
}

/* ---------- Simulering ---------- */
std::optional<Limits> App::limOpt(const std::string& ctl) const {
  auto it = O.lim.find(ctl);
  if (it == O.lim.end() || !it->second.on) return std::nullopt;
  const LimSet& L = it->second;
  auto p = [](const std::string& s) { return s.empty() ? NIL : parseNum(s); };
  Limits l;
  l.x0 = p(L.x0); l.x1 = p(L.x1); l.y0 = p(L.y0); l.y1 = p(L.y1);
  l.x = !isNil(l.x0) || !isNil(l.x1); l.y = !isNil(l.y0) || !isNil(l.y1); l.m = L.sys == "m";
  l.z0 = p(L.z0); l.z1 = p(L.z1); l.b0 = p(L.b0); l.b1 = p(L.b1); l.c0 = p(L.c0); l.c1 = p(L.c1);
  l.x = l.x && L.ax[0]; l.y = l.y && L.ax[1];
  l.z = L.ax[2] && (!isNil(l.z0) || !isNil(l.z1)); l.b = L.ax[3] && (!isNil(l.b0) || !isNil(l.b1)); l.c = L.ax[4] && (!isNil(l.c0) || !isNil(l.c1));
  if (!l.x && !l.y && !l.z && !l.b && !l.c) return std::nullopt;
  return l;
}
nc::Opt App::simOpt(const Document& d) const {
  nc::Opt o;
  o.calc = O.calc; o.skip = O.skip; o.home = {O.hx, O.hy, O.hz}; o.links = O.links; o.tail = O.tail; o.tcpT = O.tcpT; o.prog = d.prog;
  for (auto& [k, v] : O.start) { double x = parseNum(v); if (!isNil(x)) o.start.push_back({k, x}); }
  o.lim = limOpt(d.ctl);
  o.tm = O.tm(d.ctl);
  o.arcTol = O.arcTol; o.spinCheck = O.spinCheck;
  o.ck.css = O.ckCss; o.ck.comp = O.ckComp;
  if (auto it = O.smax.find(d.ctl); it != O.smax.end()) for (int i = 0; i < 3; i++) o.ck.smax[i] = it->second[(size_t)i];
  return o;
}
void App::refresh(bool force) {
  Document* d = cur();
  if (!d) return;
  nc::Opt o = simOpt(*d);
  json k = {o.calc, o.skip, o.home, o.links, o.tail, o.tcpT, o.prog, O.start, d->ctl, timeJ(o.tm), o.arcTol, o.spinCheck, o.ck.css, o.ck.comp, o.ck.smax[0], o.ck.smax[1], o.ck.smax[2]};
  if (o.lim) { auto& l = *o.lim; k.push_back({l.x0, l.x1, l.y0, l.y1, l.m, l.x, l.y, l.z, l.z0, l.z1, l.b, l.b0, l.b1, l.c, l.c0, l.c1}); }
  for (auto& x : docs) k.push_back(std::to_string(x->id) + ":" + std::to_string(x->text.ver) + ":" + x->ctl);
  std::string key = k.dump();
  if (!force) {
    auto it = simCache.find(std::to_string(d->id));
    if (it != simCache.end() && it->second->key == key) {
      if (sim != it->second) { sim = it->second; ready(); }
      return;
    }
    if (pending && pending->key == key) return;
  }
  long long g = ++gen;
  wantGen = g;
  if (worker.joinable()) worker.join();
  auto r = std::make_shared<SimResult>();
  r->gen = g; r->docId = d->id; r->key = key;
  for (auto& x : docs) r->snap.push_back(std::make_unique<nc::Doc>(engineDoc(*x)));
  simStatus = "Regner …";
  worker = std::thread([this, r, o]() mutable {
    auto t0 = std::chrono::steady_clock::now();
    try {
      std::vector<const nc::Doc*> dp;
      const nc::Doc* md = nullptr;
      for (auto& x : r->snap) { dp.push_back(x.get()); if (x->id == r->docId) md = x.get(); }
      if (!md) throw std::runtime_error("dokumentet finnes ikke");
      r->ana = std::make_shared<Analysis>(analyze(*md, dp));
      auto m = std::make_shared<Machine>(dp, r->docId, o);
      while (!m->done) {
        m->run(20000);
        if (gen.load() != r->gen) return;
      }
      m->finish();
      for (size_t i = 0; i < m->steps.size(); i++) r->lineMap[{m->steps[i].doc, m->steps[i].line}].push_back((int)i);
      r->m = m;
    } catch (const std::bad_alloc&) { r->m.reset(); r->ana.reset(); r->error = "ikke nok minne til å simulere programmet"; }
    catch (const std::exception& e) { r->error = e.what(); }
    r->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::lock_guard<std::mutex> l(mu);
    if (gen.load() == r->gen) pending = r;
  });
}
void App::pollSim() {
  // endringer: vent litt før ny simulering
  if (changedAt >= 0 && now() - changedAt > 0.3) {
    changedAt = -1;
    for (auto& d : docs) if (d->autoCtl) setCtl(d.get(), detect(d->text.lines, O.mach));
    refresh();
    if (cmp.on) doDiff();
    saveSession();
  }
  std::shared_ptr<SimResult> r;
  {
    std::lock_guard<std::mutex> l(mu);
    if (pending && pending->gen == gen.load()) { r = pending; pending.reset(); }
  }
  if (!r) return;
  if (worker.joinable()) worker.join();
  if (!r->m) { simStatus = "Feil: " + r->error; return; }
  std::string k = std::to_string(r->docId);
  simCache[k] = r;
  simOrder.erase(std::remove(simOrder.begin(), simOrder.end(), k), simOrder.end());
  simOrder.push_back(k);
  while (simOrder.size() > 3) { simCache.erase(simOrder.front()); simOrder.erase(simOrder.begin()); }
  Document* d = cur();
  if (!d || d->id != r->docId) return;
  sim = r;
  ready();
}
void App::ready() {
  Document* d = cur();
  auto& m = sim->m;
  static int lastDoc = -1; static std::string lastVk;
  bool newD = lastDoc != d->id || lastVk != d->vk();
  lastDoc = d->id; lastVk = d->vk();
  if (newD || plot.vs.empty()) { plot.layout(O.view[d->vk()]); }
  tpos = (int)m->tl.size();
  setFlt(false);
  plotExtra();
  plot.rap = O.rap; plot.col = O.col; plot.section = O.section; plot.solidCol = O.solidCol; plot.opPath = O.opPath; plot.holdMode = O.holdMode;
  plot.setMachine(m, true);
  if (newD) plot.fit();
  plot.setPos((int)m->steps.size());
  if (selSim) applySel();
  simStatus = thousands(m->count) + " blokker, " + thousands((long long)m->steps.size()) + " bevegelser, ca. " + dur(m->time);
  cursorMoved();
}
void App::plotExtra() {
  Document* d = cur();
  auto L = limOpt(d->ctl);
  if (L) {
    PlotLim p; p.x = L->x; p.y = L->y; p.m = L->m; p.x0 = L->x0; p.x1 = L->x1; p.y0 = L->y0; p.y1 = L->y1; p.z = L->z; p.z0 = L->z0; p.z1 = L->z1; p.xs = 2; p.hm[0] = O.hx; p.hm[1] = O.hy; p.hm[2] = O.hz;
    plot.lim = p;
  } else plot.lim.reset();
  if (d->stock && d->stock->on) plot.stock = d->stock; else plot.stock.reset();
  for (auto& v : plot.vs) v.dirty = true;
}
int App::toolAt() {
  if (!sim) return 0;
  Document* d = cur();
  int l = ed().cur.line;
  auto it = sim->lineMap.find({d->id, l});
  if (it != sim->lineMap.end()) return sim->m->steps[it->second[0]].k;
  int k = 0;
  auto& T = sim->m->tools;
  for (size_t i = 0; i < T.size(); i++) if (T[i].doc == d->id && T[i].line <= l) k = (int)i + 1;
  return k;
}
void App::setFlt(bool fit) {
  int fm = 0; double fv = 0;
  if (O.flt == "t") { fk = toolAt(); fm = 1; fv = fk; }
  else if (O.flt == "1" || O.flt == "2") { fm = 2; fv = (int)toLL(O.flt); }
  if (fit) plot.setFilter(fm, fv);
  else { plot.fltMode = fm; plot.fltV = fv; }
}
void App::setT(int t, bool jump) {
  if (!sim) return;
  auto& m = *sim->m;
  tpos = std::max(0, std::min((int)m.tl.size(), t));
  plot.setPos(m.stepEnd(tpos));
  int i = tpos - 1;
  if (i >= 0 && (tpos < (int)m.tl.size() || jump)) {
    int line = m.tl[i], did = m.td[i];
    for (int p = 0; p < 2; p++) {
      if (!panes[p].d || panes[p].d->id != did || (p == 1 && !O.split)) continue;
      panes[p].ed.center(line);
      break;
    }
  }
}
void App::play() {
  if (playing) { stop(); return; }
  if (!sim || sim->m->tl.empty()) return;
  if (tpos >= (int)sim->m->tl.size()) setT(0);
  playing = true; playAcc = 0;
}
std::vector<nc::Prob> App::allProbs() {
  std::vector<nc::Prob> r;
  if (!sim) return r;
  std::set<std::pair<int, int>> k;
  for (auto& p : sim->ana->probs) { r.push_back(p); k.insert({p.doc, p.line}); }
  for (auto p : sim->m->probs) {
    static const std::regex re("^(Linjen kan ikke|GOTO|Finner ikke program|M98)");
    if (std::regex_search(p.msg, re) && k.count({p.doc, p.line})) continue;
    p.run = true;
    r.push_back(p);
  }
  for (auto& p : toolProbs) r.push_back(p);
  if (solidSim == sim.get()) for (auto& p : fixProbs) r.push_back(p);
  if (solidSim == sim.get()) for (auto& p : loadProbs) r.push_back(p);
  auto o = [](const std::string& s) { return s == "feil" ? 0 : s == "advarsel" ? 1 : 2; };
  std::stable_sort(r.begin(), r.end(), [&](auto& a, auto& b) { return o(a.sev) != o(b.sev) ? o(a.sev) < o(b.sev) : a.line < b.line; });
  return r;
}

/* ---------- Navigasjon ---------- */
void App::gotoLine(int line, Document* d, int col, bool noHist) {
  if (d && d != cur()) {
    int o = -1;
    for (int p = 0; p < (O.split ? 2 : 1); p++) if (panes[p].d == d) o = p;
    if (o >= 0) act = o; else show(act, d);
    if (!cmp.on) refresh();
  }
  if (!noHist) { hist.push_back({cur(), ed().cur.line}); if (hist.size() > 100) hist.erase(hist.begin()); }
  line = std::max(0, std::min(line, (int)cur()->text.lines.size() - 1));
  ed().setCursor({line, col});
  ed().center(line);
  ed().focused = true;
  cursorMoved();
}
void App::back() {
  while (!hist.empty()) {
    auto [d, l] = hist.back(); hist.pop_back();
    for (auto& x : docs) if (x.get() == d) { gotoLine(l, d, 0, true); return; }
  }
}
void App::hopTool(int k) {
  if (!sim) return;
  int l = ed().cur.line, n = -1;
  for (auto& i : sim->ana->items) {
    if (i.k != "tool") continue;
    if (k > 0 && i.line > l) { n = i.line; break; }
    if (k < 0 && i.line < l) n = i.line;
  }
  if (n < 0) msg(k > 0 ? "Ingen flere verktøyskifter" : "Ingen tidligere verktøyskifter");
  else gotoLine(n);
}
bool App::goDef(Pos c, bool click) {
  if (!sim) return false;
  const std::string& t = cur()->text.lines[c.line];
  auto bp = parse(t);
  const Block& b = *bp;
  const Prog* p = progOf(*sim->ana->ix, c.line);
  const Word* w = nullptr;
  for (auto& x : b.st.words) if (c.col >= x.s && c.col <= x.e) { w = &x; break; }
  auto lab = [&](double v) -> bool {
    if (!p) return false;
    auto it = p->labels.find((long long)v);
    if (it == p->labels.end()) { msg("N" + jsNum(v) + " finnes ikke"); return true; }
    gotoLine(it->second[0]);
    return true;
  };
  if (b.st.go.has && b.st.go.f < 0 && c.col >= b.gotoAt[0] && c.col <= b.gotoAt[1]) return lab(b.st.go.v);
  if (w && w->hasStatic() && (w->L == 'H' || w->L == 'Q') && b.hasM(98) && !b.word('P')) return lab(w->v);
  if (w && w->hasStatic() && (w->L == 'P' || w->L == 'Q')) {
    bool g7073 = false;
    for (int g : b.G) if (g >= 700 && g <= 730) g7073 = true;
    if (g7073 && p) { auto it = p->labels.find((long long)w->v); if (it != p->labels.end()) { gotoLine(it->second[0]); return true; } }
    if (b.hasM(98) || b.hasG(650) || b.hasG(660)) {
      std::vector<Document*> order{cur()};
      for (auto& d : docs) order.push_back(d.get());
      for (Document* d : order) {
        nc::Doc e = engineDoc(*d);
        auto ix = index(e);
        for (auto& q : ix->progs) if ((q.o.has && !q.o.str && q.o.n == (long long)w->v) || (!q.o.has && q.hasFo && q.fo == (long long)w->v)) { gotoLine(q.start, d); return true; }
      }
      msg("O" + jsNum(w->v) + " er ikke åpnet");
      return true;
    }
  }
  for (auto& r : b.refs) if (c.col >= r.s && c.col <= r.e) {
    O.tab = "var";
    vq = r.n.str ? r.n.name : "#" + std::to_string(r.n.n);
    if (click) {
      for (auto& [k, v] : sim->ana->vars) if (v.n == r.n) for (auto& u : v.uses) if (u.w) { gotoLine(u.line); return true; }
    }
    return true;
  }
  return false;
}
double App::varVal(const VK& n, Document* d, int line, bool& found) {
  found = false;
  if (!sim) return NIL;
  bool loc = !n.str && n.n > 0 && n.n <= 33;
  std::string k = n.str ? "#<" + n.name + ">" : "#" + std::to_string(n.n);
  if (loc) {
    const Index* ix = nullptr;
    for (auto& a : sim->m->all) if (a->docId == d->id) ix = a.get();
    if (!ix) return NIL;
    const Prog* p = progOf(*ix, line);
    if (!p) return NIL;
    k = progName(*p, *ix) + k;
  }
  double v;
  found = sim->m->valueAtFound(k, tpos, v);
  return found ? v : NIL;
}
std::string App::describe(Document* d, Pos q) {
  std::string out;
  const std::string& t = d->text.lines[q.line];
  if (sim && sim->docId == d->id)
    for (auto& x : allProbs()) if (x.doc == d->id && x.line == q.line && x.sev != "info") out += std::string(x.sev == "feil" ? "Feil: " : "Advarsel: ") + x.msg + "\n";
  auto bp = parse(t);
  const Block& b = *bp;
  for (auto& r : b.refs) if (q.col >= r.s && q.col < r.e) {
    bool f;
    double v = varVal(r.n, d, q.line, f);
    out += (r.n.str ? r.n.name : "#" + std::to_string(r.n.n)) + " = " + (f ? fmt(v) : std::string("ikke satt")) + "\n" + varInfo(r.n);
    return out;
  }
  for (auto& w : b.st.words) if (q.col >= w.s && q.col < w.e) {
    if ((w.L == 'G' || w.L == 'M') && w.hasStatic() && !w.comma) {
      auto e = lang::code(std::string(1, w.L) + jsNum(w.L == 'G' ? g10(w.v) / 10.0 : w.v), d->ctl);
      if (e) out += (*e)[0].get<std::string>() + " " + (*e)[1].get<std::string>() + ((*e)[2].get<std::string>().empty() ? "" : "\n" + (*e)[2].get<std::string>());
    } else if (!w.comma) {
      auto a = lang::adr(w.L);
      if (!a.empty()) out += std::string(1, w.L) + " " + a;
    }
    break;
  }
  while (!out.empty() && out.back() == '\n') out.pop_back();
  return out;
}
void App::cursorMoved() {
  if (!sim) return;
  Document* d = cur();
  auto it = sim->lineMap.find({d->id, ed().cur.line});
  std::vector<int> h;
  if (it != sim->lineMap.end()) h.assign(it->second.begin(), it->second.begin() + std::min<size_t>(2000, it->second.size()));
  plot.hl = h;
  if (O.flt == "t" && toolAt() != fk) setFlt(true);
}

/* ---------- Søk ---------- */
void App::findOpen() {
  findOn = true; findFocus = true;
  std::string s = ed().selText();
  if (!s.empty() && s.find('\n') == std::string::npos) findQ = s;
}
void App::findClose() { findOn = false; findQ.clear(); for (auto& p : panes) p.ed.findText.clear(); ed().focused = true; }
bool findAll(const std::vector<std::string>& L, const std::string& q, bool cs, bool re, std::vector<std::array<int, 3>>& out, std::string& err) {
  out.clear();
  if (q.empty()) return true;
  std::regex r;
  try {
    std::string pat = q;
    if (!re) { std::string x; for (char c : pat) { if (std::strchr(".^$|()[]{}*+?\\", c)) x += '\\'; x += c; } pat = x; }
    r = std::regex(pat, cs ? std::regex::ECMAScript : std::regex::ECMAScript | std::regex::icase);
  } catch (...) { err = "Ugyldig uttrykk"; return false; }
  for (int l = 0; l < (int)L.size(); l++)
    for (std::sregex_iterator it(L[l].begin(), L[l].end(), r), e; it != e; ++it) {
      if (!it->length(0)) break;
      out.push_back({l, (int)it->position(0), (int)it->length(0)});
    }
  return true;
}
void App::findGo(int k) {
  std::vector<std::array<int, 3>> fm;
  std::string err;
  if (!findAll(cur()->text.lines, findQ, findCase, findRe, fm, err)) { findInfo = err; return; }
  if (fm.empty()) { findInfo = findQ.empty() ? "" : "Ingen treff"; return; }
  Pos c = k > 0 ? ed().selB() : ed().selA();
  int i = -1;
  if (k > 0) { for (size_t j = 0; j < fm.size(); j++) if (fm[j][0] > c.line || (fm[j][0] == c.line && fm[j][1] >= c.col)) { i = (int)j; break; } if (i < 0) i = 0; }
  else { for (int j = (int)fm.size() - 1; j >= 0; j--) if (fm[j][0] < c.line || (fm[j][0] == c.line && fm[j][1] + fm[j][2] <= c.col)) { i = j; break; } if (i < 0) i = (int)fm.size() - 1; }
  auto& m = fm[i];
  ed().selectRange({m[0], m[1]}, {m[0], m[1] + m[2]});
  ed().center(m[0]);
  findInfo = std::to_string(i + 1) + " av " + std::to_string(fm.size());
}
void App::findReplace(bool all) {
  std::vector<std::array<int, 3>> fm;
  std::string err;
  if (!findAll(cur()->text.lines, findQ, findCase, findRe, fm, err) || fm.empty()) return;
  auto rep = [&](const std::string& s) {
    if (!findRe) return findR;
    try { return std::regex_replace(s, std::regex(findQ, findCase ? std::regex::ECMAScript : std::regex::ECMAScript | std::regex::icase), findR, std::regex_constants::format_first_only); } catch (...) { return findR; }
  };
  if (all) {
    auto L = cur()->text.lines;
    for (auto it = fm.rbegin(); it != fm.rend(); ++it) { auto& m = *it; std::string s = L[m[0]].substr(m[1], m[2]); L[m[0]] = L[m[0]].substr(0, m[1]) + rep(s) + L[m[0]].substr(m[1] + m[2]); }
    applyLines(L, std::to_string(fm.size()) + " erstattet");
    return;
  }
  std::string s = ed().selText();
  for (auto& m : fm) if (ed().hasSel() && ed().selA() == Pos{m[0], m[1]} && ed().selB() == Pos{m[0], m[1] + m[2]}) { ed().insert(rep(s)); break; }
  findGo(1);
}

/* ---------- Sammenligning ---------- */
void App::startCmp() {
  if (docs.size() < 2) { msg("Åpne to programmer for å sammenligne"); return; }
  if (!O.split) setSplit(true);
  if (panes[0].d == panes[1].d) for (auto& d : docs) if (d.get() != cur()) { show(1 - act, d.get()); break; }
  cmp.on = true; cmp.i = -1; cmp.plotWas = O.plot;
  if (scale * 1500 > ImGui::GetIO().DisplaySize.x) O.plot = false;
  doDiff();
  if (!cmp.b.empty()) goDiff(0);
}
void App::endCmp() {
  if (!cmp.on) return;
  cmp.on = false;
  O.plot = cmp.plotWas;
  for (int k = 0; k < 2; k++) { auto& p = panes[k]; p.ed.pads.clear(); p.ed.padsVer++; p.ed.chars.clear(); dk[k].clear(); }
  refresh();
}
void App::doDiff() {
  if (!cmp.on) return;
  for (int k = 0; k < 2; k++) { auto& p = panes[k]; p.ed.chars.clear(); p.ed.pads.assign(p.d->text.lines.size(), 0); p.ed.padsVer++; dk[k].assign(p.d->text.lines.size(), 0); }
  if (panes[0].d == panes[1].d) { cmp.b.clear(); return; }
  NormOpt o; o.n = cmp.n; o.ws = cmp.ws; o.cm = cmp.cm;
  std::vector<std::string> A, B;
  for (auto& t : panes[0].d->text.lines) A.push_back(normLine(t, o));
  for (auto& t : panes[1].d->text.lines) B.push_back(normLine(t, o));
  cmp.b = diff(A, B);
  if (cmp.i >= (int)cmp.b.size()) cmp.i = (int)cmp.b.size() - 1;
  auto& La = panes[0].d->text.lines; auto& Lb = panes[1].d->text.lines;
  auto& pa = panes[0].ed.pads; auto& pb = panes[1].ed.pads;
  for (size_t n = 0; n < cmp.b.size(); n++) {
    auto [a0, a1, b0, b1] = cmp.b[n];
    int na = a1 - a0, nb = b1 - b0;
    if (na < nb && a1 < (int)pa.size()) pa[a1] += nb - na;
    if (nb < na && b1 < (int)pb.size()) pb[b1] += na - nb;
    for (int i = a0; i < a1; i++) dk[0][i] = i - a0 < nb ? 1 : 2;
    for (int i = b0; i < b1; i++) dk[1][i] = i - b0 < na ? 1 : 3;
    // tegnforskjeller i endrede linjer
    if (n < 1500) for (int i = 0; i < std::min({na, nb, 200}); i++) {
      auto tok = [](const std::string& s) {
        std::vector<std::string> t;
        size_t k = 0;
        while (k < s.size()) {
          size_t st = k;
          if (std::isspace((unsigned char)s[k])) { while (k < s.size() && std::isspace((unsigned char)s[k])) k++; }
          else if (std::isalpha((unsigned char)s[k]) && k + 1 < s.size() && (std::isdigit((unsigned char)s[k + 1]) || s[k + 1] == '.' || s[k + 1] == '-' || s[k + 1] == '+')) { k++; if (s[k] == '-' || s[k] == '+') k++; while (k < s.size() && (std::isdigit((unsigned char)s[k]) || s[k] == '.')) k++; }
          else if (std::isdigit((unsigned char)s[k]) || s[k] == '.') { while (k < s.size() && (std::isdigit((unsigned char)s[k]) || s[k] == '.')) k++; }
          else k++;
          t.push_back(s.substr(st, k - st));
        }
        return t;
      };
      auto ta = tok(La[a0 + i]), tb = tok(Lb[b0 + i]);
      if (ta.size() + tb.size() > 400) continue;
      for (auto& d : diff(ta, tb)) {
        auto add = [&](EditorView& e, int line, const std::vector<std::string>& t, int f, int en) {
          if (f == en) return;
          int s = 0; for (int q = 0; q < f; q++) s += (int)t[q].size();
          int l = 0; for (int q = f; q < en; q++) l += (int)t[q].size();
          e.chars.push_back({line, s, s + l, TH.dchx});
        };
        add(panes[0].ed, a0 + i, ta, d[0], d[1]);
        add(panes[1].ed, b0 + i, tb, d[2], d[3]);
      }
    }
  }
}
void App::goDiff(int i) {
  if (!cmp.on || cmp.b.empty()) return;
  int n = (int)cmp.b.size();
  cmp.i = ((i % n) + n) % n;
  auto [a0, a1, b0, b1] = cmp.b[cmp.i];
  panes[0].ed.setCursor({std::min(a0, (int)panes[0].d->text.lines.size() - 1), 0});
  panes[1].ed.setCursor({std::min(b0, (int)panes[1].d->text.lines.size() - 1), 0});
  int row = a1 > a0 ? panes[0].ed.rowOf(a0) : panes[1].ed.rowOf(b0);
  for (auto& p : panes) { p.ed.wantScrollTo = false; p.ed.scrollLock = std::max(0.f, row - p.ed.visibleRows / 3.f); }
}
void App::copyDiff(int to) {
  if (!cmp.on || cmp.b.empty()) return;
  if (cmp.i < 0) cmp.i = 0;
  auto [a0, a1, b0, b1] = cmp.b[cmp.i];
  Pane& dst = panes[to];
  auto& src = panes[1 - to].d->text.lines;
  int f = to == 0 ? a0 : b0, t = to == 0 ? a1 : b1, sf = to == 0 ? b0 : a0, st = to == 0 ? b1 : a1;
  std::vector<std::string> L = dst.d->text.lines;
  L.erase(L.begin() + f, L.begin() + t);
  L.insert(L.begin() + f, src.begin() + sf, src.begin() + st);
  if (L.empty()) L.push_back("");
  dst.d->text.replaceAll(L, dst.ed.cur);
  int i = cmp.i;
  cmp.i = -1;
  doDiff();
  changed(dst.d);
  if (!cmp.b.empty()) goDiff(std::min(i, (int)cmp.b.size() - 1));
}

/* ---------- Tekstoperasjoner ---------- */
void App::applyLines(const std::vector<std::string>& ls, const std::string& m) {
  if (ls == cur()->text.lines) { msg("Ingen endringer"); return; }
  Pos c = ed().cur;
  cur()->text.replaceAll(ls, c);
  ed().cur = ed().anchor = cur()->text.clamp(c);
  changed(cur());
  if (!m.empty()) msg(m);
}
std::pair<int, int> App::selRange(bool& has) {
  has = ed().hasSel();
  if (!has) return {ed().cur.line, ed().cur.line};
  Pos a = ed().selA(), b = ed().selB();
  int e = b.col ? b.line : std::max(a.line, b.line - 1);
  return {a.line, e};
}
void App::partOp(const std::function<std::vector<std::string>(const std::vector<std::string>&)>& f) {
  bool has;
  auto [a, b] = selRange(has);
  auto& L = cur()->text.lines;
  if (!has) { applyLines(f(L), ""); return; }
  std::vector<std::string> mid(L.begin() + a, L.begin() + b + 1), out(L.begin(), L.begin() + a);
  auto r = f(mid);
  out.insert(out.end(), r.begin(), r.end());
  out.insert(out.end(), L.begin() + b + 1, L.end());
  applyLines(out, "");
}
void App::toggleSkip() {
  bool has;
  auto [a, b] = selRange(has);
  auto L = cur()->text.lines;
  bool all = true;
  for (int l = a; l <= b; l++) { std::string t = trim(L[l]); if (!t.empty() && t[0] != '/') all = false; }
  for (int l = a; l <= b; l++) {
    std::string& t = L[l];
    size_t k = 0;
    while (k < t.size() && (t[k] == ' ' || t[k] == '\t')) k++;
    if (all) { if (k < t.size() && t[k] == '/') t.erase(k, 1); }
    else if (!trim(t).empty() && t[k] != '/' && t[k] != '%') t = "/" + t;
  }
  applyLines(L, "");
}
void App::toggleComment() {
  bool has;
  auto [a, b] = selRange(has);
  auto L = cur()->text.lines;
  for (int l = a; l <= b; l++) {
    std::string& t = L[l];
    std::string tt = trim(t);
    if (tt.empty() || tt[0] == '%') continue;
    std::string te = trimEnd(t);
    if (!te.empty() && te[0] == '(' && te.back() == ')' && te.substr(1, te.size() - 2).find_first_of("()") == std::string::npos) {
      std::string in = te.substr(1, te.size() - 2);
      for (auto& c : in) { if (c == '<') c = '('; else if (c == '>') c = ')'; }
      t = in;
    } else {
      std::string in = t;
      for (auto& c : in) { if (c == '(') c = '<'; else if (c == ')') c = '>'; }
      t = "(" + in + ")";
    }
  }
  applyLines(L, "");
}
void App::waitCheck() {
  Document* a = panes[0].d;
  Document* b = O.split ? panes[1].d : a;
  auto A = waits(engineDoc(*a));
  bool one = !A[2].empty() || a == b;
  auto& L = A[1];
  auto R = one ? A[2] : waits(engineDoc(*b))[1];
  if (L.empty() && R.empty()) { msg("Fant ingen ventekoder. Velg Integrex eller NTX som maskintype og vis de to kanalene i delt vindu.", 8); return; }
  std::vector<std::string> x, y;
  for (auto& w : L) x.push_back(w.m);
  for (auto& w : R) y.push_back(w.m);
  auto D = diff(x, y);
  json st;
  st["names"] = one ? json{"Øvre (G109 L1)", "Nedre (G109 L2)"} : json{a->name, b->name};
  st["n"] = L.size();
  json rows = json::array();
  for (auto& d : D) {
    std::string l, r;
    for (int i = d[0]; i < d[1]; i++) l += (l.empty() ? "" : ", ") + L[i].m + " (linje " + std::to_string(L[i].line + 1) + ")";
    for (int i = d[2]; i < d[3]; i++) r += (r.empty() ? "" : ", ") + R[i].m + " (linje " + std::to_string(R[i].line + 1) + ")";
    rows.push_back({l.empty() ? "mangler" : l, r.empty() ? "mangler" : r});
  }
  st["rows"] = rows;
  openDlg("waits", st);
}
void App::setSplit(bool on) {
  O.split = on;
  if (on && !panes[1].d) show(1, docs[0].get());
  if (on && panes[1].d == panes[0].d) for (auto& d : docs) if (d.get() != panes[0].d) { show(1, d.get()); break; }
  if (!on) { if (cmp.on) endCmp(); act = 0; }
  saveSettings();
}

// Vis samme ventekode i den andre ruten (samme nummer i rekkefølgen)
void App::syncWait(const std::string& m, int line) {
  Document* a = cur();
  Pane& p = panes[1 - act];
  Document* d = p.d;
  auto Wa = waits(engineDoc(*a));
  int h = 1, n = 1;
  for (auto& [hh, l] : Wa) {
    bool hit = false;
    for (auto& x : l) if (x.line == line) hit = true;
    if (!hit) continue;
    h = hh; n = 0;
    for (auto& x : l) if (x.m == m && x.line <= line) n++;
  }
  auto W = waits(engineDoc(*d));
  auto& L = d == a ? W[3 - h] : (!W[1].empty() ? W[1] : W[2]);
  int k = 0;
  for (auto& x : L) if (x.m == m && ++k == n) { p.ed.setCursor({x.line, 0}); p.ed.center(x.line); return; }
  msg(m + " finnes ikke i den andre kanalen");
}
