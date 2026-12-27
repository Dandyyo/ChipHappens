// kompensering PROGRAM MASKIN: G41/G42 per bane. «langs aksen» skal være 0.
#include "ui/solid.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <set>
using namespace nc;
int main(int,char**v){std::ifstream i(v[1]);std::stringstream s;s<<i.rdbuf();Doc d;d.id=1;d.name="t";d.lines=splitLines(s.str());d.ctl=v[2];d.lathe=true;Opt o;o.tm=timeDefaults(d.ctl);Machine m({&d},1,o);m.run();m.finish();Analysis a=analyze(d,{&d});auto D=toolDefs(m,&a,{},{});std::vector<ToolInfo>T(D.size());for(size_t q=0;q<T.size();q++){T[q].geo.r=compRadius(D[q]);T[q].geo.comp=D[q].comp;}
 auto C=compensate(m,T);std::set<int> done;for(auto&c:C){auto&S=m.steps[c.step0];if(!S.mill)continue;bool rot=false;for(int k=c.step0;k<=c.step1;k++)rot|=m.steps[k].rotV;double off=0,ax=0;for(size_t k=0;k<c.st.size();k++){auto&q=m.steps[c.st[k]];const double*p=&m.pts[q.b*3];double dx[3];double best=1e9,al=0;for(int z=q.a;z<=q.b;z++){double L=0,A=0;for(int t=0;t<3;t++){dx[t]=c.p[k*3+t]-m.pts[z*3+t];L+=dx[t]*dx[t];A+=dx[t]*S.v[t];}if(L<best){best=L;al=A;}}(void)p;off=std::max(off,std::sqrt(best));ax=std::max(ax,std::fabs(al));}
  printf("linje %d T%g R%.2f G%d akse (%.2f %.2f %.2f) svinger %d: forskyvning %.3f, langs aksen %.3f\n",S.line+1,S.T,T[S.ti].geo.r,S.comp,S.v[0],S.v[1],S.v[2],rot,off,ax);}}
