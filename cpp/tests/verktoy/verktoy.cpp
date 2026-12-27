// verktoy PROGRAM MASKIN: avvirket volum, rekkevidde og anslåtte holdermål per verktøy
#include "ui/model.h"
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace nc;
int main(int,char**v){std::ifstream i(v[1]);std::stringstream s;s<<i.rdbuf();Doc d;d.id=1;d.name="t";d.lines=splitLines(s.str());d.ctl=v[2];d.lathe=true;Opt o;o.tm=timeDefaults(d.ctl);Machine m({&d},1,o);m.run();m.finish();Analysis a=analyze(d,{&d});
 SolidRun r;std::vector<std::string>n,t;r.defs=toolDefs(m,&a,{},{},&n,&t);auto g=guessStock(m,&r.defs);r.xf.L=g.subL;r.start.initCyl(g.z,g.l,g.d,0);{std::vector<ToolInfo> TI(r.defs.size());for(size_t q=0;q<TI.size();q++){TI[q].geo.r=compRadius(r.defs[q]);TI[q].geo.comp=r.defs[q].comp;}r.comp=compensate(m,TI);}runSolid(r,m);
 std::map<int,std::pair<int,int>> c;for(int h:r.estHits){auto&q=c[m.steps[h].ti];if(!q.first++)q.second=m.steps[h].line+1;}
 std::map<int,double> V;for(size_t q=0;q<r.vol.size();q++)V[m.steps[q].ti]+=r.vol[q];
 double tot=0;for(auto&q:V)tot+=q.second;printf("sum vol %.2f, start-slutt %.2f\n",tot/1000,(r.start.volume()-solidAt(r,m,m.steps.size()).volume())/1000);
 for(size_t q=0;q<r.defs.size();q++){ToolBody b=toolBody(r.defs[q]);printf("%-8s %-44s vol %8.2f rekkevidde %6.1f utstikk %5.1f skaft %4.1f holder %4.0f treff %d (linje %d)\n",n[q].c_str(),t[q].substr(0,44).c_str(),V[q]/1000,r.reach[q],b.out,b.shank,b.holder,c[q].first,c[q].second);}
 for(auto&h:r.shapes)if(!h.hold.empty())printf("  form %s %s bar D%.0f bore%d L%.0f\n",n[h.tool].c_str(),t[h.tool].c_str(),h.barD,h.bore,h.barL);}
