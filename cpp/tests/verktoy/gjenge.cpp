// gjenge PROGRAM MASKIN: gjengeprofil i tall
#include "ui/model.h"
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace nc;
int main(int,char**v){std::ifstream i(v[1]);std::stringstream s;s<<i.rdbuf();Doc d;d.id=1;d.name="t";d.lines=splitLines(s.str());d.ctl=v[2];d.lathe=true;Opt o;o.tm=timeDefaults(d.ctl);Machine m({&d},1,o);m.run();m.finish();Analysis a=analyze(d,{&d});
 SolidRun r;r.defs=toolDefs(m,&a,{},{});auto g=guessStock(m,&r.defs);r.start.initCyl(g.z,g.l,g.d,0);runSolid(r,m);Solid e=solidAt(r,m,m.steps.size());int n=0;for(auto&q:m.steps)if(q.t==4&&n++<30)printf("gj %d: r %.3f->%.3f z %.2f->%.2f F%.2f\n",n,m.pts[q.a*3],m.pts[q.b*3],m.pts[q.a*3+2],m.pts[q.b*3+2],q.F);
 for(auto&h:r.shapes)if(r.defs[h.tool].kind==2){for(auto&p:h.poly)printf("(%.3f,%.3f) ",p[0],p[1]);puts("");}
 const Solid::End*E;int y=std::lround(-e.o[1]/e.h);for(int k=e.n[2]-1;k>=0;k--){double z=e.o[2]+k*e.h;if(z>-9||z<-14)continue;auto*q=e.ray(0,k,y,&E);if(q->n)printf("z%.2f r%.3f\n",z,E[2*q->n-1].p);}}
