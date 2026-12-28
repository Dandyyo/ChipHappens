// avspilling PROGRAM MASKIN fin(0/1): tid per bilde, og at blokknettet er likt et fullt nett
#include "ui/solid.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace nc;
double now(){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();}
int main(int,char**v){std::ifstream i(v[1]);std::stringstream s;s<<i.rdbuf();Doc d;d.id=1;d.name="t";d.lines=splitLines(s.str());d.ctl=v[2];d.lathe=true;Opt o;o.tm=timeDefaults(d.ctl);Machine m({&d},1,o);m.run();m.finish();Analysis a=analyze(d,{&d});
 SolidRun r;r.defs=toolDefs(m,&a,{},{});inferGrooves(m,r.defs);auto g=guessStock(m,&r.defs);r.xf.L=g.subL;r.start.initCyl(g.z,g.l,g.d,0,atoi(v[3]));double t=now();runSolid(r,m);printf("kjøring %.0f ms\n",now()-t);
 for(int p0:{100,2000,9000,30000}){Solid c=solidAt(r,m,p0);double ta=0,tm=0;size_t n=0;SolidMesher ms;std::vector<int> ch;c.dirtyAll=true;ms.update(c,ch);for(int k=0;k<20;k++){double t0=now();solidAdvance(r,m,c,p0+k*5,p0+k*5+5);double t1=now();ms.update(c,ch);ta+=t1-t0;tm+=now()-t1;n+=ch.size();}printf("steg %d: framdrift %.1f ms, nett %.1f ms, %zu blokker på 20 bilder\n",p0,ta/20,tm/20,n);SolidMesher f;f.full(c);size_t bad=0;for(size_t q=0;q<f.blocks.size();q++)if(f.blocks[q].pos!=ms.blocks[q].pos||f.blocks[q].nrm!=ms.blocks[q].nrm)bad++;double t0=now();SolidMesh M;meshSolid(c,M);printf("  ulik fullt nett: %zu blokker, fullt nett %.0f ms, %zu trekanter\n",bad,now()-t0,M.idx.size()/3);}}
