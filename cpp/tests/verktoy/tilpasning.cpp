// tilpasning PROGRAM MASKIN: flytt emnet vekk og finn det igjen med fitModel
#include "ui/model.h"
#include <cstdio>
#include <chrono>
#include <fstream>
#include <sstream>
using namespace nc;
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
int main(int c,char**v){std::ifstream i(v[1]);std::stringstream s;s<<i.rdbuf();Doc d;d.id=1;d.name="t";d.lines=splitLines(s.str());d.ctl=v[2];d.lathe=true;Opt o;o.tm=timeDefaults(d.ctl);Machine m({&d},1,o);m.run();m.finish();
 Analysis a=analyze(d,{&d});SolidRun r;std::vector<std::string>n;r.defs=toolDefs(m,&a,{},{},&n);auto g=guessStock(m,&r.defs);r.xf.L=g.subL;std::vector<ToolInfo>TI(r.defs.size());for(size_t q=0;q<TI.size();q++)TI[q].geo.r=compRadius(r.defs[q]);r.comp=compensate(m,TI);r.start.initCyl(g.z,g.l,g.d,0);runSolid(r,m);
 Solid e=solidAt(r,m,(int)m.steps.size());dropLoose(e,.1);SolidMesh M;meshSolid(e,M);std::string st=stlFromMesh(M);
 std::map<int,double> vt,air,tt;std::map<int,std::string> nm;for(size_t q=0;q<m.steps.size();q++){auto&S=m.steps[q];if(!S.t||S.ref||S.ti<0)continue;vt[S.ti]+=r.vol[q];tt[S.ti]+=S.dt;if(r.vol[q]<=0.001)air[S.ti]+=S.dt;}
 for(auto&k:vt)printf("  %s %.1f mm3, mating %.2f min, luft %.0f %%\n",n[k.first].c_str(),k.second,tt[k.first],100*air[k.first]/std::max(1e-9,tt[k.first]));
 StlModel mo;std::string err;if(!mo.load(st,err)){puts(err.c_str());return 1;}
 // flytt modellen vekk
 ModelRef t;t.axis=4;t.c=37.3;StlModel w=mo.placed(t);t=ModelRef{};t.axis=1;t.c=90;t.x=12;t.y=-7;t.z=55;w=w.placed(t);
 double t0=now();ModelRef R0;double sc;ModelRef f=fitModel(w,e,R0,sc);printf("tilpasning %.2f s treff %.3f akse %d c %.2f x %.3f y %.3f z %.3f\n",now()-t0,sc,f.axis,f.c,f.x,f.y,f.z);
 StlModel P=w.placed(f);t0=now();P.build();printf("tre %.2f s, %zu trekanter\n",now()-t0,P.p.size()/3);DevStats D;SolidMesh M2;meshSolid(e,M2);t0=now();deviation(M2,P,.1,D);printf("avvik %.2f s innen %.2f%% mer %.2f%% mindre %.2f%% maks %.3f %.3f\n",now()-t0,100*D.in/D.area,100*D.more/D.area,100*D.less/D.area,D.maxMore,D.maxLess);
 // modell som er 1 mm for lang i X-retning lokalt: flytt fasit 0.3 i z
 f.z+=.3;P=w.placed(f);P.build();meshSolid(e,M2);deviation(M2,P,.1,D);t0=now();int sp=D.maxLess<0?stepThatCut(r,m,D.pLess,(int)m.steps.size()):-1;printf("forskjøvet .3: innen %.2f%% maks %.3f %.3f verktøy T%g linje %d (%.2f s)\n",100*D.in/D.area,D.maxMore,D.maxLess,r.tagT[D.tagLess],sp<0?-1:m.steps[sp].line+1,now()-t0);
 if(c>3){std::ofstream(v[3],std::ios::binary)<<stlFromMesh(M);}
}
