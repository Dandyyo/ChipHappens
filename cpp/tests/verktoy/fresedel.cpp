// fresedel PROGRAM x0 x1 y0 y1 z0 z1 UT.txt MASKIN [mm per enhet] [T "kommentar" ...]: ren fresedel. MODEL=fil.stl gir avvik.
#include "ui/model.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <fstream>
#include <sstream>
#include <regex>
#include <cmath>
using namespace nc;
static const char* UT(const char* n) { static std::string b[8]; static int k = 0; const char* d = getenv("UT"); std::string& r = b[k++ % 8]; r = std::string(d ? d : ".") + "/" + n; return r.c_str(); }
struct Img { int w, h; std::vector<float> z; std::vector<unsigned char> c; };
void render(const SolidMesh& M, const char* file, double yaw, double pitch, bool section, int W = 900, int H = 700) {
  // akser: skjerm x, skjerm y, dybde (mot betrakter)
  double cy = cos(yaw), sy = sin(yaw), p = sin(pitch), q = cos(pitch);
  double m0[3] = {0, sy, cy}, m1[3] = {q, -cy * p, sy * p};
  double m2[3] = {m0[1] * m1[2] - m0[2] * m1[1], m0[2] * m1[0] - m0[0] * m1[2], m0[0] * m1[1] - m0[1] * m1[0]};
  size_t nv = M.pos.size() / 3;
  double a0 = 1e30, a1 = -1e30, b0 = 1e30, b1 = -1e30;
  for (size_t i = 0; i < nv; i++) { const float* v = &M.pos[i * 3]; double a = m0[0]*v[0]+m0[1]*v[1]+m0[2]*v[2], b = m1[0]*v[0]+m1[1]*v[1]+m1[2]*v[2]; a0 = std::min(a0,a); a1 = std::max(a1,a); b0 = std::min(b0,b); b1 = std::max(b1,b); }
  double sc = std::min((W - 40) / (a1 - a0), (H - 40) / (b1 - b0));
  Img im{W, H, std::vector<float>(W * H, -1e30f), std::vector<unsigned char>(W * H * 3, 235)};
  for (size_t t = 0; t + 2 < M.idx.size(); t += 3) {
    double X[3], Y[3], Z[3], D[3]; float nn[3][3]; bool cut = false;
    for (int k = 0; k < 3; k++) {
      const float* v = &M.pos[M.idx[t + k] * 3]; const int8_t* n = &M.nrm[M.idx[t + k] * 4];
      X[k] = 20 + (m0[0]*v[0]+m0[1]*v[1]+m0[2]*v[2] - a0) * sc; Y[k] = H - 20 - (m1[0]*v[0]+m1[1]*v[1]+m1[2]*v[2] - b0) * sc;
      Z[k] = m2[0]*v[0]+m2[1]*v[1]+m2[2]*v[2]; D[k] = Z[k];
      for (int j = 0; j < 3; j++) nn[k][j] = n[j] / 127.f;
    }
    (void)cut;
    int x0 = std::max(0, (int)floor(std::min({X[0],X[1],X[2]}))), x1 = std::min(W-1, (int)ceil(std::max({X[0],X[1],X[2]})));
    int y0 = std::max(0, (int)floor(std::min({Y[0],Y[1],Y[2]}))), y1 = std::min(H-1, (int)ceil(std::max({Y[0],Y[1],Y[2]})));
    double den = (Y[1]-Y[2])*(X[0]-X[2]) + (X[2]-X[1])*(Y[0]-Y[2]);
    if (fabs(den) < 1e-12) continue;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
      double px = x + .5, py = y + .5;
      double l0 = ((Y[1]-Y[2])*(px-X[2]) + (X[2]-X[1])*(py-Y[2])) / den, l1 = ((Y[2]-Y[0])*(px-X[2]) + (X[0]-X[2])*(py-Y[2])) / den, l2 = 1 - l0 - l1;
      if (l0 < -1e-6 || l1 < -1e-6 || l2 < -1e-6) continue;
      double z = l0*Z[0]+l1*Z[1]+l2*Z[2];
      // snitt: fjern halvdelen mot betrakteren
      if (section) { double wpos = z; if (wpos > 0) continue; }
      if (z <= im.z[y*W+x]) continue;
      im.z[y*W+x] = (float)z;
      double n[3]; for (int j = 0; j < 3; j++) n[j] = l0*nn[0][j]+l1*nn[1][j]+l2*nn[2][j];
      double nl = sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]) + 1e-9;
      double dd = (n[0]*m2[0]+n[1]*m2[1]+n[2]*m2[2]) / nl;
      unsigned char* o = &im.c[(y*W+x)*3];
      if (dd < 0) { o[0] = 215; o[1] = 120; o[2] = 95; continue; }  // innsiden: snittflate
      double l = 0.25 + 0.75 * dd; if (getenv("TAG")) { int g = M.nrm[M.idx[t] * 4 + 3] & 255; if (g) { double hh = g * 2.399963; for (int j = 0; j < 3; j++) o[j] = (unsigned char)(l * (130 + 110 * cos(hh + j * 2.094))); continue; } }
      o[0] = (unsigned char)std::min(255.0, 120 * l + 40); o[1] = (unsigned char)std::min(255.0, 150 * l + 40); o[2] = (unsigned char)std::min(255.0, 185 * l + 40);
    }
  }
  std::ofstream f(file, std::ios::binary); f << "P6\n" << W << " " << H << "\n255\n"; f.write((char*)im.c.data(), im.c.size());
}
int main(int c,char**v){ // prog x0 x1 y0 y1 z0 z1(mm) out
  std::ifstream i(v[1]);std::stringstream s;s<<i.rdbuf();Doc d;d.id=1;d.name="t";d.lines=splitLines(s.str());d.ctl=v[9];d.lines[1]+=" ";for(size_t q=1;q<d.lines.size();q++)if(d.lines[q].find("G90")!=std::string::npos&&d.lines[q].find("G10")==std::string::npos){d.lines.insert(d.lines.begin()+q+1,"G10.9 X0");break;}d.lathe=false;Opt o;o.tm=timeDefaults(d.ctl);Machine m({&d},1,o);m.run();m.finish();
  double b[6];for(int k=0;k<6;k++)b[k]=atof(v[2+k]);double cx=(b[0]+b[1])/2,cy=(b[2]+b[3])/2;
  double lo[3]={1e9,1e9,1e9},hi[3]={-1e9,-1e9,-1e9};
  double U=c>10?atof(v[10]):25.4; std::vector<std::pair<double,std::string>> TT; for(int k=11;k+1<c;k+=2)TT.push_back({atof(v[k]),v[k+1]});
  SolidRun r;
  for(auto&t:m.tools){std::string cm;for(int l=t.line-1;l>=0&&l>t.line-9;l--)if(d.lines[l].find('(')!=std::string::npos&&(std::regex_search(d.lines[l],std::regex("DRILL|MILL|E\\.M|REAM|NOSE|TAP|ROUNDING|CHAMFER|BALL")))&&d.lines[l].find("OPERATION")==std::string::npos&&d.lines[l].find("DEEP")==std::string::npos&&d.lines[l].find("HOLES")==std::string::npos){cm=d.lines[l];break;}for(auto&q:TT)if(q.first==t.T)cm=q.second;auto D=toolDefFromText(cm);if(cm.find("#30")!=std::string::npos)D.R=1.632;if(cm.find("LET. B")!=std::string::npos)D.R=3.0226;if(cm.find("WITH")!=std::string::npos){D.kind=ToolDef::CHAMFER;D.tip=2*(3.175-.508);}if(U!=1&&cm.find(34)==std::string::npos&&cm.find("#30")==std::string::npos&&cm.find("LET. B")==std::string::npos){D.R*=U;D.cr*=U;D.lc*=U;D.tip*=U;D.w*=U;}r.defs.push_back(D);printf("  T%g %s | %s %s\n",t.T,cm.c_str(),toolKindName(D.kind),toolSummary(D).c_str());}
  for(size_t q=0;q+2<m.pts.size();q+=3)for(int k=0;k<3;k++)m.pts[q+k]*=U;
  for(auto&x:m.steps){x.mill=true;x.sp=1;if(x.t&&!x.ref)for(int q=x.a;q<=x.b;q++)for(int k=0;k<3;k++){lo[k]=std::min(lo[k],m.pts[q*3+k]);hi[k]=std::max(hi[k],m.pts[q*3+k]);}}
  printf("mating x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f steg %zu\n",lo[0],hi[0],lo[1],hi[1],lo[2],hi[2],m.steps.size());
  for(size_t q=0;q+2<m.pts.size();q+=3){m.pts[q]-=cx;m.pts[q+1]-=cy;}
  r.start.initBox(b[0]-cx,b[1]-cx,b[2]-cy,b[3]-cy,b[4],b[5],true); {std::vector<ToolInfo> TI(r.defs.size());for(size_t q=0;q<TI.size();q++){TI[q].geo.r=compRadius(r.defs[q]);TI[q].geo.comp=r.defs[q].comp;}r.comp=compensate(m,TI);} runSolid(r,m); Solid e=solidAt(r,m,(int)m.steps.size());
  printf("%.0f ms kropp %zu anslått %zu treff %zu volum %.2f -> %.2f\n",r.ms,r.bodyHits.size(),r.estHits.size(),r.hits.size(),r.start.volume()/1000,e.volume()/1000);
  if(getenv("VOL")){double pv=1e18;int st=-1;for(int q=0;q<=(int)m.steps.size();q+=std::max<int>(1,m.steps.size()/40)){double vv=solidAt(r,m,q).volume()/1000;printf("   %d linje %d vol %.2f\n",q,q?m.steps[q-1].line+1:0,vv);}}
  if(getenv("ST")){for(int q=0;q<30;q++){auto&S=m.steps[q];printf("   t%d ref%d L%d a(%.1f %.1f %.1f) b(%.1f %.1f %.1f) ti%d %s\n",S.t,S.ref,S.line+1,m.pts[S.a*3],m.pts[S.a*3+1],m.pts[S.a*3+2],m.pts[S.b*3],m.pts[S.b*3+1],m.pts[S.b*3+2],S.ti,d.lines[S.line].c_str());}}
  for(size_t k=0;k<r.hits.size()&&k<6;k++)printf("  treff linje %d %s\n",m.steps[r.hits[k]].line+1,d.lines[m.steps[r.hits[k]].line].c_str());
  if(getenv("MODEL")){std::ifstream q(getenv("MODEL"),std::ios::binary);std::stringstream z;z<<q.rdbuf();StlModel mo;std::string er;mo.load(z.str(),er);ModelRef R;R.x=-cx;R.y=-cy;StlModel P=mo.placed(R);P.build();SolidMesh M;Solid e2=e;dropLoose(e2,.1);meshSolid(e2,M);DevStats D;deviation(M,P,.1,D);if(getenv("PIC")){for(size_t q=3;q<M.nrm.size();q+=4)M.nrm[q]=std::abs(M.nrm[q])<26?1:M.nrm[q]>0?3:5;setenv("TAG","1",1);render(M,UT("m1.ppm"),0.6,0.5,false,1100,900);render(M,UT("m2.ppm"),0.6,-2.4,false,1100,900);}printf("APP-avvik: innen %.2f%% mer %.2f%% mindre %.2f%% maks %.3f %.3f\n",100*D.in/D.area,100*D.more/D.area,100*D.less/D.area,D.maxMore,D.maxLess);if(D.maxLess<0){int st=stepThatCut(r,m,D.pLess,(int)m.steps.size());printf("  dypest ved %.2f %.2f %.2f linje %d %s\n",D.pLess[0]+cx,D.pLess[1]+cy,D.pLess[2],st<0?-1:m.steps[st].line+1,st<0?"":d.lines[m.steps[st].line].c_str());}}
  // høydekart: z for øverste materiale i rutenett 0.5 mm
  FILE*f=fopen(v[8],"w"); for(double y=b[2]+.25;y<b[3];y+=.5)for(double x=b[0]+.25;x<b[1];x+=.5){double X=x-cx,Y=y-cy,R=hypot(X,Y),t=atan2(Y,X);if(t<0)t+=2*PI;double z=-1e3;(void)R;(void)t;const Solid::End*E;auto*rr=e.ray(2,(int)std::lround((Y-e.o[1])/e.h),(int)std::lround((X-e.o[0])/e.h),&E);if(rr&&rr->n)z=E[2*rr->n-1].p;fprintf(f,"%.3f %.3f %.4f\n",x,y,z);} fclose(f);}
