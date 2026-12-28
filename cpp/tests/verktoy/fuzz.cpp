// fuzz FIL ... : kjør ødelagte programmer med tilfeldige verktøy (bygges med ASan/UBSan)
#include "ui/toolmesh.h"
#include "ui/model.h"
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace nc;
int main(int argc, char** argv) { simCells = 4e5;
  for (int a = 1; a < argc; a++) {
    std::ifstream f(argv[a]); std::stringstream ss; ss << f.rdbuf();
    for (const char* ctl : {"maz", "ntx", "fl", "qt"}) {
      Doc d; d.id = 1; d.name = "t"; d.lines = splitLines(ss.str()); d.ctl = ctl; d.lathe = true;
      Opt o; o.tm = timeDefaults(d.ctl); o.maxSteps = 200000; o.maxBlocks = 300000;
      Machine m({&d}, 1, o); m.run(); m.finish();
      Analysis an = analyze(d, {&d});
      auto ti = toolInfos(m, &an, {});
      auto cp = compensate(m, ti);
      SolidRun run;
      run.defs = toolDefs(m, &an, {}, {});inferGrooves(m,run.defs);
      { static unsigned sd=7; auto rnd=[&]{sd=sd*1103515245+12345;return (sd>>16)&0x7fff;}; auto&C=toolCatalog(); for(auto&D:run.defs){ int q=rnd()%4; if(q==0) D=C[rnd()%C.size()].def; else if(q==1){ static const double V[]={0,0.001,0.3,1,5,90,179.9,180,400}; auto v=[&]{return V[rnd()%9];}; nlohmann::json J={{"kind",rnd()%15},{"R",v()},{"ang",v()},{"w",v()},{"ic",v()},{"kr",v()},{"cr",v()},{"lc",v()},{"tip",v()},{"neck",v()},{"hd",v()},{"out",v()},{"ref",rnd()%3},{"shape",std::string(1,"CDVWTSREK"[rnd()%9])}}; ToolDef N; if(toolFromJson(J,N)) {D=N; toolSummary(N); toolToJson(N);} } } };
      inferGrooves(m, run.defs);
      SolidGuess g = guessStock(m, &run.defs);
      run.xf.L = g.subL > 0 ? g.subL : 50;
      if (a % 2) run.start.initBox(-40, 40, -30, 30, -80, 2); else run.start.initCyl(g.z, g.l > 0 ? g.l : 80, g.d > 0 ? g.d : 100, a % 3 ? 10 : 0);
      {std::vector<ToolInfo> TI(run.defs.size());for(size_t q=0;q<TI.size();q++){TI[q].geo.r=compRadius(run.defs[q]);TI[q].geo.comp=run.defs[q].comp;}run.comp=compensate(m,TI);} runSolid(run, m);
      for(int p:{0,1, (int)m.steps.size() / 2, (int)m.steps.size(), (int)m.steps.size() + 5}) { Solid S = solidAt(run, m, p); if (p == (int)m.steps.size()) { SolidMesh M; meshSolid(S, M); for (auto& D : run.defs) { if (D.round()) millMesh(D); } for (auto& h : run.shapes) turnMesh(run.defs[h.tool], h); if (a % 2 == 0 && ctl[0] != 'q') { std::string st = stlFromMesh(M), er; StlModel mo; if (mo.load(st, er)) { ModelRef R; R.z = 0.3; double sc; if (ctl[0] == 'm' && a == 2) R = fitModel(mo, S, R, sc); StlModel P = mo.placed(R); P.build(); DevStats D; deviation(M, P, 0.1, D); if (D.maxLess < 0) stepThatCut(run, m, D.pLess, p); } } } for (auto& q : m.steps) stepAxis(q, 0.5); }
      auto df = diff(d.lines, ops::upperAll(d.lines));
      auto rn = ops::renumber(d.lines, 10, 10, "all");
      ops::nospaces(d.lines); ops::spaces(d.lines); ops::nocomments(d.lines); ops::noblank(d.lines); ops::unnumber(d.lines);
      ops::values(d.lines, 'X', '+', 1.5, true, 0, (int)d.lines.size() - 1);
      for (int t : {0, 1, (int)m.tl.size()}) m.stepEnd(t);
      clearIndexCache();
    }
  }
  std::printf("ok\n");
}
