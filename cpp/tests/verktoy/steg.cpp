// steg PROGRAM MASKIN fra til maks: skriv ut stegene fra motoren for et linjeområde
#include "ui/model.h"
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace nc;
int main(int c,char**v){std::ifstream i(v[1]);std::stringstream s;s<<i.rdbuf();Doc d;d.id=1;d.name="t";d.lines=splitLines(s.str());d.ctl=v[2];d.lathe=true;Opt o;o.tm=timeDefaults(d.ctl);Machine m({&d},1,o);m.run();m.finish();int a=atoi(v[3]),b=atoi(v[4]),n=0;for(auto&S:m.steps)if(S.line+1>=a&&S.line+1<=b&&n++<atoi(v[5]))printf("L%d t%d mill%d ref%d hasV%d v(%.2f %.2f %.2f) rot%d (%.2f %.2f %.2f)->(%.2f %.2f %.2f) %s\n",S.line+1,S.t,S.mill,S.ref,S.hasV,S.v[0],S.v[1],S.v[2],S.rotV,m.pts[S.a*3],m.pts[S.a*3+1],m.pts[S.a*3+2],m.pts[S.b*3],m.pts[S.b*3+1],m.pts[S.b*3+2],d.lines[S.line].c_str());}
