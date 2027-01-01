#include <atomic>
#include "plot.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>

#include "background.h"
#include "gl.h"
#include "theme.h"
#include "../engine/i18n.h"

using namespace nc;

static const char* VS = R"(#version 330 core
layout(location=0) in vec3 aP0; layout(location=1) in vec3 aP1; layout(location=2) in vec4 aC; layout(location=3) in vec4 aI;
uniform vec3 uM0; uniform vec3 uM1; uniform float uS; uniform vec2 uO; uniform vec2 uWH; uniform float uW;
uniform float uPos; uniform int uFm; uniform float uFv; uniform vec2 uFr;
uniform vec3 uM2; uniform float uDk; uniform int uSp; uniform vec2 uOp; uniform int uHid;
out vec4 vC; out float vD; flat out float vK; out float vF;
void main(){
  int id = gl_VertexID; float t = float(id & 1); float sd = (id >> 1) == 1 ? 1.0 : -1.0;
  vec2 a = vec2(uO.x + dot(uM0, aP0) * uS, uO.y - dot(uM1, aP0) * uS);
  vec2 b = vec2(uO.x + dot(uM0, aP1) * uS, uO.y - dot(uM1, aP1) * uS);
  vec2 d = b - a; float l = length(d); vec2 dir = l > 1e-4 ? d / l : vec2(1.0, 0.0); vec2 n = vec2(-dir.y, dir.x);
  float w = aI.x == 0.0 ? 1.1 : uW;
  vec2 p = mix(a, b, t) + n * sd * w * 0.5 + dir * (t * 2.0 - 1.0) * w * 0.35;
  float dep = uDk > 0.0 ? clamp(-dot(uM2, mix(aP0, aP1, t)) * uDk, -0.999, 0.999) - 0.002 : 0.0;
  gl_Position = vec4(p.x / uWH.x * 2.0 - 1.0, 1.0 - p.y / uWH.y * 2.0, dep, 1.0);
  vD = t * l; vK = aI.x;
  float alpha = aI.y < uPos ? 1.0 : 0.2;
  bool hit = uFm == 0 || (uFm == 1 ? abs(aI.z - uFv) < 0.5 : uFm == 2 ? abs(aI.w - uFv) < 0.5 : (aI.y >= uFr.x && aI.y < uFr.y));
  if (!hit) alpha *= 0.12;
  if (uSp > 0 && abs(aI.w - float(uSp)) > 0.5) alpha *= 0.18;
  vC = vec4(aC.rgb, aC.a * alpha); vF = 1.0;
  if ((uOp.y > 0.0 && (aI.y < uOp.x || aI.y >= uOp.y)) || (uHid == 1 && !hit)) gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
})";
static const char* FS = R"(#version 330 core
in vec4 vC; in float vD; flat in float vK; in float vF; out vec4 o;
void main(){ if (vK == 0.0 && mod(vD, 9.0) > 5.0) discard; o = vec4(vC.rgb * vC.a, vC.a); })";

static const char* SVS = R"(#version 330 core
layout(location=0) in vec3 aP; layout(location=1) in vec4 aN;
uniform vec3 uM0; uniform vec3 uM1; uniform vec3 uM2; uniform float uS; uniform vec2 uO; uniform vec2 uWH; uniform float uDk;
uniform int uMode; uniform vec3 uPal[127];
out vec3 vC; out float vK;
uniform int uSub; uniform float uSubZ; uniform vec2 uSubR; uniform float uSubMir;
out vec3 vN; out float vD;
void main(){
  vec3 p = aP; vec3 n = aN.xyz;
  if (uSub == 1) {  // hovedspindel -> andre spindel
    p.z += uSubZ;
    p.xy = vec2(p.x * uSubR.x + p.y * uSubR.y, -p.x * uSubR.y + p.y * uSubR.x);
    n.xy = vec2(n.x * uSubR.x + n.y * uSubR.y, -n.x * uSubR.y + n.y * uSubR.x);
    if (uSubMir > 0.5) { p.y = -p.y; n.y = -n.y; }
  }
  vec2 s = vec2(uO.x + dot(uM0, p) * uS, uO.y - dot(uM1, p) * uS);
  float d = dot(uM2, p);
  gl_Position = vec4(s.x / uWH.x * 2.0 - 1.0, 1.0 - s.y / uWH.y * 2.0, clamp(-d * uDk, -0.999, 0.999), 1.0);
  vN = n; vD = d;
  float w = aN.w; vC = vec3(0.0); vK = 0.0;
  if (uMode == 1) { int k = int(round(w * 127.0)); if (k > 0) { vC = uPal[k]; vK = 1.0; } }
  if (uMode == 2) {
    vK = 1.0;
    float a = abs(w) * 5.0;
    vec3 ok = vec3(0.36, 0.70, 0.42);
    vC = a <= 1.0 ? ok : w > 0.0 ? mix(vec3(0.45, 0.68, 0.95), vec3(0.08, 0.22, 0.80), clamp((a - 1.0) / 4.0, 0.0, 1.0)) : mix(vec3(0.98, 0.70, 0.35), vec3(0.85, 0.10, 0.10), clamp((a - 1.0) / 4.0, 0.0, 1.0));
  }
})";
static const char* SFS = R"(#version 330 core
in vec3 vN; in float vD; in vec3 vC; in float vK; out vec4 o;
uniform vec3 uM0; uniform vec3 uM1; uniform vec3 uM2; uniform int uSec; uniform vec3 uCol; uniform vec3 uCut;
void main(){
  if (uSec == 1 && vD > 0.0) discard;
  vec3 n = normalize(vN);
  float f = dot(n, uM2);
  if (uSec == 1 && f < -0.05) { o = vec4(uCut, 1.0); return; }
  n = f < 0.0 ? -n : n;
  vec3 L = normalize(uM2 * 0.85 + uM1 * 0.45 + uM0 * 0.15);
  float dif = max(dot(n, L), 0.0);
  float rim = max(dot(n, uM2), 0.0);
  float sp = pow(max(dot(n, normalize(L + uM2)), 0.0), 48.0);
  vec3 c = mix(uCol, vC, vK > 0.5 ? 1.0 : 0.0) * (0.32 + 0.5 * dif + 0.2 * rim) + vec3(0.22) * sp;
  o = vec4(c, 1.0);
})";

// verktøyet: akser og origo i programmets koordinater
static const char* TVS = R"(#version 330 core
layout(location=0) in vec3 aP; layout(location=1) in vec3 aN; layout(location=2) in float aK;
uniform vec3 uM0; uniform vec3 uM1; uniform vec3 uM2; uniform float uS; uniform vec2 uO; uniform vec2 uWH; uniform float uDk;
uniform vec3 uA0; uniform vec3 uA1; uniform vec3 uA2; uniform vec3 uOr;
out vec3 vN; flat out int vK; out float vD;
void main(){
  vec3 p = uOr + uA0 * aP.x + uA1 * aP.y + uA2 * aP.z;
  vN = uA0 * aN.x + uA1 * aN.y + uA2 * aN.z;
  vec2 s = vec2(uO.x + dot(uM0, p) * uS, uO.y - dot(uM1, p) * uS);
  gl_Position = vec4(s.x / uWH.x * 2.0 - 1.0, 1.0 - s.y / uWH.y * 2.0, clamp(-dot(uM2, p) * uDk, -0.999, 0.999), 1.0);
  vK = int(aK + 0.5); vD = dot(uM2, p);
})";
static const char* TFS = R"(#version 330 core
in vec3 vN; flat in int vK; in float vD; out vec4 o; uniform int uSec;
uniform vec3 uM0; uniform vec3 uM1; uniform vec3 uM2; uniform int uHit; uniform int uPart; uniform float uAl;
void main(){
  if ((uPart == 1) != (vK == 2)) discard;
  vec3 n = normalize(vN);
  if (uSec == 1) {  // kjoksen snittes sammen med emnet
    if (vD > 0.0) discard;
    if (dot(n, uM2) < -0.05) { o = vK == 5 ? vec4(0.62, 0.64, 0.67, 1.0) : vec4(0.50, 0.52, 0.56, 1.0); return; }
  }
  if (dot(n, uM2) < 0.0) n = -n;
  vec3 L = normalize(uM2 * 0.8 + uM1 * 0.5 + uM0 * 0.3);
  vec3 c = vK == 0 ? vec3(0.93, 0.72, 0.26) : vK == 1 ? vec3(0.74, 0.77, 0.81) : vK == 2 ? vec3(0.42, 0.46, 0.52) : vK == 4 ? vec3(0.36, 0.39, 0.44) : vK == 5 ? vec3(0.66, 0.69, 0.73) : vec3(0.20, 0.21, 0.23);
  if ((uHit & 1) != 0 && vK == 0) c = vec3(0.90, 0.16, 0.12);
  if ((uHit & 2) != 0 && (vK == 1 || vK == 2)) c = vec3(0.90, 0.16, 0.12);
  if ((uHit & 8) != 0 && vK == 5) c = vec3(0.90, 0.30, 0.24);
  float dif = max(dot(n, L), 0.0), sp = pow(max(dot(n, normalize(L + uM2)), 0.0), 40.0);
  float al = (uHit & 2) != 0 ? max(uAl, 0.7) : uAl;
  o = vec4((c * (0.38 + 0.68 * dif) + vec3(0.35) * sp) * al, al);
})";

static unsigned compile(unsigned type, const char* src, std::string& log) {
  unsigned s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  int ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) { char b[2048]; glGetShaderInfoLog(s, 2048, nullptr, b); log += b; }
  return s;
}

void Plot::init() {
  std::string log;
  unsigned v = compile(GL_VERTEX_SHADER, VS, log), f = compile(GL_FRAGMENT_SHADER, FS, log);
  prog = glCreateProgram();
  glAttachShader(prog, v); glAttachShader(prog, f); glLinkProgram(prog);
  int ok = 0;
  glGetProgramiv(prog, GL_LINK_STATUS, &ok);
  if (!ok) { char b[2048]; glGetProgramInfoLog(prog, 2048, nullptr, b); log += b; }
  glDeleteShader(v); glDeleteShader(f);
  glGenVertexArrays(1, &vao); glGenVertexArrays(1, &cVao);
  glGenBuffers(1, &vbo); glGenBuffers(1, &cVbo);
  glOk = ok && log.empty();
  if (glOk) {
    std::string sl;
    unsigned a = compile(GL_VERTEX_SHADER, SVS, sl), b = compile(GL_FRAGMENT_SHADER, SFS, sl);
    sProg = glCreateProgram();
    glAttachShader(sProg, a); glAttachShader(sProg, b); glLinkProgram(sProg);
    int sok = 0;
    glGetProgramiv(sProg, GL_LINK_STATUS, &sok);
    glDeleteShader(a); glDeleteShader(b);
    if (!sok || !sl.empty()) { glDeleteProgram(sProg); sProg = 0; }
  }
  if (glOk) {
    std::string tl;
    unsigned a = compile(GL_VERTEX_SHADER, TVS, tl), b = compile(GL_FRAGMENT_SHADER, TFS, tl);
    tProg = glCreateProgram();
    glAttachShader(tProg, a); glAttachShader(tProg, b); glLinkProgram(tProg);
    int tok = 0;
    glGetProgramiv(tProg, GL_LINK_STATUS, &tok);
    glDeleteShader(a); glDeleteShader(b);
    if (!tok || !tl.empty()) { glDeleteProgram(tProg); tProg = 0; }
    else {
      glGenVertexArrays(1, &tVao); glGenBuffers(1, &tVbo);
      glBindVertexArray(tVao);
      glBindBuffer(GL_ARRAY_BUFFER, tVbo);
      const int st = (int)sizeof(ToolMesh::V);
      glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, (void*)offsetof(ToolMesh::V, p));
      glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, st, (void*)offsetof(ToolMesh::V, n));
      glEnableVertexAttribArray(2); glVertexAttribPointer(2, 1, GL_UNSIGNED_BYTE, GL_FALSE, st, (void*)offsetof(ToolMesh::V, part));
      glBindVertexArray(0);
    }
  }
  const char* r = (const char*)glGetString(GL_RENDERER);
  glInfo = r ? r : "";
  if (!glOk) glInfo += tr(" (feil: ") + log + ")";
  layout(mode);
}

void Plot::layout(const std::string& md) {
  mode = md;
  std::vector<std::string> axs = md == "4" ? std::vector<std::string>{"XY", "3D", "ZX", "YZ"} : std::vector<std::string>{md};
  for (auto& v : vs) {
    if (v.fbo) glDeleteFramebuffers(1, &v.fbo);
    if (v.tex) glDeleteTextures(1, &v.tex);
    if (v.msFbo) glDeleteFramebuffers(1, &v.msFbo);
    if (v.msRb) glDeleteRenderbuffers(1, &v.msRb);
    if (v.msDepth) glDeleteRenderbuffers(1, &v.msDepth);
  }
  vs.clear();
  for (auto& a : axs) { View v; v.ax = a; vs.push_back(v); }
}

void Plot::mat(const View& v, float M[2][3]) const {
  auto S = [&](float a, float b, float c, float d, float e, float f) { M[0][0] = a; M[0][1] = b; M[0][2] = c; M[1][0] = d; M[1][1] = e; M[1][2] = f; };
  if (v.ax == "XY") S(1, 0, 0, 0, 1, 0);
  else if (v.ax == "YZ") S(0, 1, 0, 0, 0, 1);
  else if (v.ax == "ZX") { if (lathe) S(0, 0, 1, 1, 0, 0); else S(1, 0, 0, 0, 0, 1); }
  else {
    float c = std::cos(yaw), s = std::sin(yaw), p = std::sin(pitch), q = std::cos(pitch);
    if (lathe) S(0, s, c, q, -c * p, s * p); else S(c, -s, 0, s * p, c * p, q);
  }
}

bool Plot::pass(const Step& s) const { return fltMode == 0 || (fltMode == 1 ? s.k == (int)fltV : fltMode == 2 ? s.sp == (int)fltV : true); }
ImU32 Plot::ramp(double t) {
  t = std::max(0.0, std::min(1.0, t));
  static const float C[5][3] = {{0.15f, 0.35f, 0.85f}, {0.1f, 0.7f, 0.8f}, {0.2f, 0.7f, 0.25f}, {0.95f, 0.75f, 0.1f}, {0.85f, 0.15f, 0.1f}};
  double x = t * 4; int i = std::min(3, (int)x); double f = x - i;
  return ImGui::ColorConvertFloat4ToU32(ImVec4(C[i][0] + (C[i + 1][0] - C[i][0]) * f, C[i][1] + (C[i + 1][1] - C[i][1]) * f, C[i][2] + (C[i + 1][2] - C[i][2]) * f, 1));
}

void Plot::setMachine(std::shared_ptr<Machine> mm, bool la, bool keepSolid) {
  if (solid && mm != m && !keepSolid) setSolid(nullptr);
  bool first = !m || la != lathe;
  m = std::move(mm);
  lathe = la;
  pos = m ? (int)m->steps.size() : 0;
  bb = m ? m->bounds(fltMode, fltV) : std::nullopt;
  build();
  for (auto& v : vs) { if (v.fit || first) v.fit = true; v.dirty = true; }
}
void Plot::setFilter(int fm, double fv, int a, int b) {
  fltMode = fm; fltV = fv; selA = a; selB = b;
  if (m && fm == 3) {  // utstrekning av merkede steg
    Machine::BB r{{1e99, 1e99, 1e99}, {-1e99, -1e99, -1e99}};
    for (int i = std::max(0, a); i < std::min(b, (int)m->steps.size()); i++) { auto& s = m->steps[i]; if (s.t == 0 && b - a > 1) continue; for (int j = s.a; j <= s.b; j++) for (int k = 0; k < 3; k++) { r.lo[k] = std::min(r.lo[k], m->pts[j * 3 + k]); r.hi[k] = std::max(r.hi[k], m->pts[j * 3 + k]); } }
    bb = r.lo[0] <= r.hi[0] ? std::optional<Machine::BB>(r) : m->bounds();
  } else if (m) bb = m->bounds(fm, fv);
  for (auto& v : vs) { v.fit = true; v.dirty = true; }
}

// ett linjestykke: endene, fargen, og 0 for ilgang, steget, verktøyet og spindelen
struct Seg { float p0[3], p1[3]; uint8_t c[4]; float i[4]; };
static void uploadSegs(unsigned vao, unsigned vbo, const std::vector<Seg>& buf) {
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(buf.size() * sizeof(Seg)), buf.data(), GL_STATIC_DRAW);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Seg), (void*)offsetof(Seg, p0)); glVertexAttribDivisor(0, 1);
  glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Seg), (void*)offsetof(Seg, p1)); glVertexAttribDivisor(1, 1);
  glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Seg), (void*)offsetof(Seg, c)); glVertexAttribDivisor(2, 1);
  glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(Seg), (void*)offsetof(Seg, i)); glVertexAttribDivisor(3, 1);
  glBindVertexArray(0);
}
void Plot::setComp(std::vector<CompPath> c) { comp = std::move(c); compDirty = true; for (auto& v : vs) v.dirty = true; }
// kompensert bane (senter av skjærradien)
void Plot::buildComp() {
  nComp = 0;
  if (!m || !glOk) return;
  std::vector<Seg> buf;
  for (auto& cp : comp) for (size_t k = 1; k < cp.st.size(); k++) {
    const size_t st = (size_t)cp.st[k];
    if (st >= m->steps.size()) continue;
    const Step& s = m->steps[st];
    Seg x;
    std::memcpy(x.p0, &cp.p[k * 3 - 3], 12); std::memcpy(x.p1, &cp.p[k * 3], 12);
    for (int c = 0; c < 3; c++) x.c[c] = uint8_t(TH.comp >> (8 * c) & 255);
    x.c[3] = 0xF0;
    x.i[0] = 1; x.i[1] = (float)st; x.i[2] = (float)s.k; x.i[3] = (float)s.sp;
    buf.push_back(x);
  }
  nComp = (int)buf.size();
  uploadSegs(cVao, cVbo, buf);
  compDirty = false;
}
void Plot::build() {
  nSeg = 0;
  if (!m || !glOk) return;
  std::vector<Seg> buf;
  buf.reserve(m->pts.size() / 3);
  const auto& P = m->pts;
  // skala for mating og faktisk fart: 2. til 98. persentil
  auto speed = [&](const Step& s) {
    if (col == 4) { size_t i = (size_t)(&s - m->steps.data()); return solid && i < solid->vol.size() && s.dt > 1e-9 && solid->vol[i] > 0.001f ? solid->vol[i] / s.dt / 1000 : 0.0; }
    return col == 2 ? s.rate : s.dt > 1e-12 ? s.len / s.dt : 0.0;
  };
  if (col >= 2) {
    std::vector<double> v;
    for (auto& s : m->steps) if (s.t > 0 && s.len > 1e-6) { double x = speed(s); if (x > 0) v.push_back(x); }
    std::sort(v.begin(), v.end());
    colMin = v.empty() ? 0 : v[v.size() * 2 / 100];
    colMax = v.empty() ? 1 : v[std::min(v.size() - 1, v.size() * 98 / 100)];
    if (col == 4) colMin = 0;
    if (colMax <= colMin) colMax = colMin + 1;
  }
  for (size_t si = 0; si < m->steps.size(); si++) {
    const Step& s = m->steps[si];
    ImU32 c = s.lim ? TH.lim : s.t == 0 ? TH.rap : col == 1 ? toolColor(s.T) : col == 4 && speed(s) <= 0 ? TH.mut : col >= 2 ? ramp((speed(s) - colMin) / (colMax - colMin)) : s.t == 2 || s.t == 3 ? TH.arc : s.t == 4 ? TH.thr : TH.feed;
    uint8_t cc[4] = {uint8_t(c & 255), uint8_t((c >> 8) & 255), uint8_t((c >> 16) & 255), 255};
    float kind = s.t == 0 ? 0.f : 1.f;
    if (s.t == 0 && !rap) continue;
    for (int j = s.a; j < s.b; j++) {
      Seg x;
      for (int k = 0; k < 3; k++) { x.p0[k] = (float)P[j * 3 + k]; x.p1[k] = (float)P[(j + 1) * 3 + k]; }
      std::memcpy(x.c, cc, 4);
      x.i[0] = kind; x.i[1] = (float)si; x.i[2] = (float)s.k; x.i[3] = (float)s.sp;
      buf.push_back(x);
    }
  }
  nSeg = (int)buf.size();
  uploadSegs(vao, vbo, buf);
  colorsDirty = false;
}

std::optional<Machine::BB> Plot::stockBB() const {
  std::vector<std::vector<std::array<double, 3>>> o, in;
  std::vector<std::array<std::array<double, 3>, 2>> ls;
  stockPts(o, in, ls);
  if (o.empty()) return std::nullopt;
  Machine::BB b{{1e99, 1e99, 1e99}, {-1e99, -1e99, -1e99}};
  for (auto& r : o) for (auto& q : r) for (int k = 0; k < 3; k++) { b.lo[k] = std::min(b.lo[k], q[k]); b.hi[k] = std::max(b.hi[k], q[k]); }
  return b;
}
void Plot::stockPts(std::vector<std::vector<std::array<double, 3>>>& o, std::vector<std::vector<std::array<double, 3>>>& in, std::vector<std::array<std::array<double, 3>, 2>>& lines) const {
  if (!stock || !stock->on) return;
  const Stock& s = *stock;
  if (s.cyl) {
    double R = s.d / 2, ri = s.id / 2, z1 = s.z, z0 = s.z - s.l;
    auto ring = [](double r, double z) { std::vector<std::array<double, 3>> v; for (int i = 0; i <= 48; i++) v.push_back({r * std::cos(i / 48.0 * 2 * PI), r * std::sin(i / 48.0 * 2 * PI), z}); return v; };
    auto a = ring(R, z1), b = ring(R, z0);
    o = {a, b};
    if (ri > 0) in = {ring(ri, z1), ring(ri, z0)};
    for (int k : {0, 12, 24, 36}) lines.push_back({a[k], b[k]});
  } else {
    std::vector<std::array<double, 3>> c;
    for (int i = 0; i < 8; i++) c.push_back({i & 1 ? s.x1 : s.x0, i & 2 ? s.y1 : s.y0, i & 4 ? s.z1 : s.z0});
    o = {c};
    int e[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (auto& x : e) lines.push_back({c[x[0]], c[x[1]]});
  }
}

void Plot::fitV(View& v) {
  v.fit = true;
  auto sb = stockBB();
  std::optional<Machine::BB> b = bb;
  std::vector<std::array<double, 3>> pt;
  const bool part = sb && fitPart && showSolid && solidReady();
  if (part) {  // emnet med litt luft
    b = sb;
    std::vector<std::vector<std::array<double, 3>>> ou, in;
    std::vector<std::array<std::array<double, 3>, 2>> ls;
    stockPts(ou, in, ls);
    for (auto& r : ou) for (auto p : r) { if (solidSp() == 2 && solid->xf.on) p[2] += solid->xf.L; pt.push_back(p); }
  } else if (b && sb) for (int k = 0; k < 3; k++) { b->lo[k] = std::min(b->lo[k], sb->lo[k]); b->hi[k] = std::max(b->hi[k], sb->hi[k]); }
  else if (!b) b = sb;
  if (!b || v.lw <= 0) { v.s = 1; v.x = v.lw / 2.f; v.y = v.lh / 2.f; return; }
  float M[2][3];
  mat(v, M);
  double a0 = 1e99, a1 = -1e99, b0 = 1e99, b1 = -1e99;
  if (!part) for (int i = 0; i < 8; i++) pt.push_back({i & 1 ? b->hi[0] : b->lo[0], i & 2 ? b->hi[1] : b->lo[1], i & 4 ? b->hi[2] : b->lo[2]});
  for (auto& p : pt) {
    double a = M[0][0] * p[0] + M[0][1] * p[1] + M[0][2] * p[2], c = M[1][0] * p[0] + M[1][1] * p[1] + M[1][2] * p[2];
    a0 = std::min(a0, a); a1 = std::max(a1, a); b0 = std::min(b0, c); b1 = std::max(b1, c);
  }
  float pad = std::min(46.f, v.lw * .12f) + (part ? 0.06f * std::min(v.lw, v.lh) : 0.f);
  double s = std::min((v.lw - 2 * pad) / std::max(a1 - a0, 1e-3), (v.lh - 2 * pad) / std::max(b1 - b0, 1e-3));
  if (!(s > 0)) s = 1;
  s = std::min(s, 1e4);
  v.s = (float)s;
  v.x = (float)(v.lw / 2.0 - (a0 + a1) / 2 * s);
  v.y = (float)(v.lh / 2.0 + (b0 + b1) / 2 * s);
  v.dirty = true;
}
// stegene til verktøyet som går nå, når bare den banen skal vises
void Plot::opRange(int& oa, int& ob) const {
  oa = ob = 0;
  if (!opPath || !showSolid || !solidReady() || !m || m->steps.empty()) return;
  const int N = (int)m->steps.size(), at = std::max(0, std::min(N, pos > 0 ? pos : N) - 1), ti = m->steps[at].ti;
  for (oa = at; oa > 0 && m->steps[oa - 1].ti == ti; oa--) {}
  for (ob = at + 1; ob < N && m->steps[ob].ti == ti; ob++) {}
}
void Plot::zoomTool(float k) {
  if (!m || pos <= 0) return;
  const double* p = &m->pts[(size_t)m->steps[std::min(pos, (int)m->steps.size()) - 1].b * 3];
  for (auto& v : vs) {
    float M[2][3];
    mat(v, M);
    v.s *= k; v.fit = false; v.dirty = true;
    v.x = v.lw / 2 - (float)(M[0][0] * p[0] + M[0][1] * p[1] + M[0][2] * p[2]) * v.s;
    v.y = v.lh / 2 + (float)(M[1][0] * p[0] + M[1][1] * p[1] + M[1][2] * p[2]) * v.s;
  }
}
void Plot::fit() {
  bool all = true;
  for (auto& v : vs) all = all && v.fit;
  if (all && showSolid && solidReady()) fitPart = !fitPart;  // alt er alt tilpasset: bytt utsnitt
  for (auto& v : vs) fitV(v);
}

void Plot::ensureFbo(View& v) {
  // en tekstur per visning, gjenskapes ved ny størrelse
  GLint cur = 0;
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &cur);
  if (!v.fbo) { glGenFramebuffers(1, &v.fbo); glGenTextures(1, &v.tex); glGenFramebuffers(1, &v.msFbo); glGenRenderbuffers(1, &v.msRb); glGenRenderbuffers(1, &v.msDepth); v.org.x = -1; }
  if (v.org.x != v.w || v.org.y != v.h) {
    glBindTexture(GL_TEXTURE_2D, v.tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, v.w, v.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, v.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, v.tex, 0);
    GLint ms = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &ms);
    glBindRenderbuffer(GL_RENDERBUFFER, v.msRb);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, std::min(4, std::max(1, (int)ms)), GL_RGBA8, v.w, v.h);
    glBindRenderbuffer(GL_RENDERBUFFER, v.msDepth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, std::min(4, std::max(1, (int)ms)), GL_DEPTH_COMPONENT24, v.w, v.h);
    glBindFramebuffer(GL_FRAMEBUFFER, v.msFbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, v.msRb);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, v.msDepth);
    v.org = ImVec2((float)v.w, (float)v.h);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, cur);
}

void Plot::render(View& v) {
  if (!glOk || v.w <= 0 || v.h <= 0) return;
  ensureFbo(v);
  GLint curFb = 0, vp[4];
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &curFb);
  glGetIntegerv(GL_VIEWPORT, vp);
  glBindFramebuffer(GL_FRAMEBUFFER, v.msFbo);
  glViewport(0, 0, v.w, v.h);
  glDisable(GL_SCISSOR_TEST);
  glClearColor(0, 0, 0, 0);
  glClearDepth(1.0);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  prepFixture();
  prepTool();  // først: dybdeområdet avhenger av verktøyet
  drawSolid(v);
  drawFixture(v);
  drawTool3D(v, false);
  // cp: den kompenserte banen. Den ligger øverst, og bare det som er utført, vises
  auto path = [&](bool cp) {
    if (!m || !(cp ? nComp : nSeg)) return;
    const bool sol = showSolid && solid && sCount > 0 && sProg, dep = !cp && (sol || tCount);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(prog);
    float M[2][3];
    mat(v, M);
    float sc = ImGui::GetIO().DisplayFramebufferScale.x;
    glUniform3fv(glGetUniformLocation(prog, "uM0"), 1, M[0]);
    glUniform3fv(glGetUniformLocation(prog, "uM1"), 1, M[1]);
    glUniform1f(glGetUniformLocation(prog, "uS"), v.s * sc);
    glUniform2f(glGetUniformLocation(prog, "uO"), v.x * sc, v.y * sc);
    glUniform2f(glGetUniformLocation(prog, "uWH"), (float)v.w, (float)v.h);
    glUniform1f(glGetUniformLocation(prog, "uW"), (cp ? 1.6f : 1.7f) * sc);
    glUniform1f(glGetUniformLocation(prog, "uPos"), cp ? 1e9f : (float)pos);
    glUniform1i(glGetUniformLocation(prog, "uFm"), cp && fltMode == 3 ? 0 : fltMode);
    glUniform1f(glGetUniformLocation(prog, "uFv"), (float)fltV);
    glUniform2f(glGetUniformLocation(prog, "uFr"), (float)selA, (float)selB);
    glUniform1i(glGetUniformLocation(prog, "uHid"), cp ? 1 : 0);
    float M2[3] = {M[0][1] * M[1][2] - M[0][2] * M[1][1], M[0][2] * M[1][0] - M[0][0] * M[1][2], M[0][0] * M[1][1] - M[0][1] * M[1][0]};
    glUniform3fv(glGetUniformLocation(prog, "uM2"), 1, M2);
    glUniform1f(glGetUniformLocation(prog, "uDk"), dep ? (float)(1.0 / depthExt()) : 0.f);
    glUniform1i(glGetUniformLocation(prog, "uSp"), !cp && sol && solid->xf.on ? solidSp() : 0);
    int oa = 0, ob = 0;
    opRange(oa, ob);
    if (cp) { const int N = (int)m->steps.size(); ob = std::min(ob > 0 ? ob : N, pos > 0 ? pos : N); }
    glUniform2f(glGetUniformLocation(prog, "uOp"), (float)oa, (float)ob);
    if (dep) { glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); }
    glBindVertexArray(cp ? cVao : vao);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, cp ? nComp : nSeg);
    glBindVertexArray(0);
    glUseProgram(0);
    if (dep) { glDisable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); }
  };
  path(false);
  if (holdMode < 2) drawTool3D(v, true);
  path(true);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, v.msFbo);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, v.fbo);
  glBlitFramebuffer(0, 0, v.w, v.h, 0, 0, v.w, v.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  glBindFramebuffer(GL_FRAMEBUFFER, curFb);
  glViewport(vp[0], vp[1], vp[2], vp[3]);
  v.dirty = false;
}

static double niceStep(double raw) {
  double p = std::pow(10, std::floor(std::log10(raw))), f = raw / p;
  return (f < 1.5 ? 1 : f < 3.5 ? 2 : f < 7.5 ? 5 : 10) * p;
}
void Plot::grid(View& v, ImDrawList* dl, ImVec2 o) {
  ImVec2 e(o.x + v.lw, o.y + v.lh);
  dl->AddRectFilledMultiColor(o, e, TH.plotTop, TH.plotTop, TH.bg, TH.bg);
  if (v.ax == "3D") {  // aksekors
    float M[2][3];
    mat(v, M);
    ImVec2 c(o.x + 34, e.y - 34);
    const char* nm[3] = {"X", "Y", "Z"};
    ImU32 cc[3] = {IM_COL32(200, 60, 50, 255), IM_COL32(40, 150, 70, 255), IM_COL32(40, 90, 200, 255)};
    for (int k = 0; k < 3; k++) {
      ImVec2 t(c.x + M[0][k] * 24, c.y - M[1][k] * 24);
      dl->AddLine(c, t, cc[k], 2);
      dl->AddText(ImVec2(t.x + 2, t.y - 8), cc[k], nm[k]);
    }
    return;
  }
  float W = e.x - o.x, Hh = e.y - o.y;
  double st = niceStep(70 / v.s);
  int ia = v.ax == "XY" ? 0 : v.ax == "YZ" ? 1 : lathe ? 2 : 0, ib = v.ax == "XY" ? 1 : v.ax == "YZ" ? 2 : lathe ? 0 : 2;
  double a0 = (0 - v.x) / v.s, a1 = (W - v.x) / v.s, b0 = (v.y - Hh) / v.s, b1 = v.y / v.s;
  ImU32 gc = TH.dark ? IM_COL32(255, 255, 255, 14) : IM_COL32(0, 0, 0, 13);
  ImU32 tc = TH.mut;
  ImFont* f = ImGui::GetFont();
  float fs = ImGui::GetFontSize() * 0.82f;
  for (long long ka = (long long)std::ceil(a0 / st), ke = (long long)std::floor(a1 / st), n = 0; ka <= ke && n < 400; ka++, n++) {
    double a = ka * st;
    float x = o.x + v.x + (float)(a * v.s);
    bool z = std::fabs(a) < st * 1e-6;
    dl->AddLine(ImVec2(x, o.y), ImVec2(x, e.y), z ? (TH.dark ? IM_COL32(255, 255, 255, 50) : IM_COL32(0, 0, 0, 45)) : gc);
    double val = lathe && ia == 0 ? a * 2 : a;
    dl->AddText(f, fs, ImVec2(x + 3, e.y - fs - 3), tc, fmt(val, 3).c_str());
  }
  for (long long kb = (long long)std::ceil(b0 / st), ke = (long long)std::floor(b1 / st), n = 0; kb <= ke && n < 400; kb++, n++) {
    double b = kb * st;
    float y = o.y + v.y - (float)(b * v.s);
    bool z = std::fabs(b) < st * 1e-6;
    dl->AddLine(ImVec2(o.x, y), ImVec2(e.x, y), z ? (TH.dark ? IM_COL32(255, 255, 255, 50) : IM_COL32(0, 0, 0, 45)) : gc);
    double val = lathe && ib == 0 ? b * 2 : b;
    dl->AddText(f, fs, ImVec2(o.x + 3, y - fs - 1), tc, (std::string(lathe && ib == 0 ? "ø" : "") + fmt(val, 3)).c_str());
  }
  const char* A = "XYZ";
  std::string ha = std::string(1, A[ia]) + "+", hb = std::string(1, A[ib]) + "+";
  dl->AddText(ImVec2(e.x - 26, o.y + v.y - 20), TH.mut, ha.c_str());
  dl->AddText(ImVec2(o.x + v.x + 6, o.y + 22), TH.mut, hb.c_str());
}

/* ---------- Solid emne ---------- */
struct Plot::MeshJob {
  std::mutex mu;
  std::condition_variable cv;
  bool quit = false, ready = false;
  int want = -1, have = -2;
  int gen = 0, haveGen = -1, col = 0, outCol = 0;  // gen øker når farge eller modell endres
  std::shared_ptr<const StlModel> model; ModelRef ref;
  DevStats dev;
  bool snapReq = false; std::shared_ptr<const Solid> snap; int snapPos = -1;  // emnet til måling
  std::atomic<bool> stop{false}, busy{false};  // stop: avbryt avviksberegningen
  std::map<int, SolidMesh> out;  // endrede blokker
  bool reset = false;            // out erstatter hele nettet
  float r = 0, z0 = 0, z1 = 0;
  int outPos = -1;
  bool dead = false;             // bakgrunnstråden stoppet eller kom ikke i gang
  const char* fail = nullptr;    // hvorfor siste nett ikke kunne lages
  std::shared_ptr<SolidRun> run;
  std::shared_ptr<Machine> m;
};
void Plot::pushJob() {
  if (!job) return;
  { std::lock_guard<std::mutex> g(job->mu); job->gen++; job->col = solidCol; job->model = model; job->ref = modelRef; job->stop = true; }
  job->cv.notify_all();
}
void Plot::setSolidCol(int c) { if (c == solidCol) return; solidCol = c; pushJob(); }
void Plot::setModel(std::shared_ptr<const StlModel> s, const ModelRef& r) { model = std::move(s); modelRef = r; if (solidCol == 2) pushJob(); }
// uten modell vises emnet uten avvik, og da er det ingenting å vente på
bool Plot::devBusy() const { return job && !meshErr && (job->busy || meshCol != (solidCol == 2 && !model ? 0 : solidCol)); }
bool Plot::busy() const {
  if (!job || !m) return false;
  std::lock_guard<std::mutex> g(job->mu);
  if (job->dead) return false;  // tråden er borte. Etter en vanlig feil prøver den igjen ved neste stilling
  const int w = pos > 0 ? std::min(pos, (int)m->steps.size()) : (int)m->steps.size();
  return job->ready || job->busy || job->have != w || job->haveGen != job->gen;
}
bool Plot::copyMesh(SolidMesh& o) const {
  if (!solid || !m) return false;
  Solid e = solidAt(*solid, *m, pos > 0 ? pos : (int)m->steps.size());
  if (pos <= 0 || pos >= (int)m->steps.size()) dropLoose(e, 0.1);
  meshSolid(e, o);
  return !o.idx.empty();
}
void Plot::setSolid(std::shared_ptr<SolidRun> r) {
  if (job) { { std::lock_guard<std::mutex> g(job->mu); job->quit = true; job->stop = true; } job->cv.notify_all(); job.reset(); }
  solid = std::move(r); meshErr = nullptr;
  if (col == 4) colorsDirty = true;
  fKey = (const void*)1; toolKeyGl.clear(); dev = DevStats{};
  if (!solid) { sCount = 0; for (auto& b : sBlk) b.n = 0; solidPos = -1; }  // ellers vises det gamle nettet til det nye er klart
  for (auto& v : vs) v.dirty = true;
  if (!solid || !m || !sProg) return;
  auto j = std::make_shared<MeshJob>();
  j->run = solid; j->m = m; j->col = solidCol; j->model = model; j->ref = modelRef;
  job = j;
  bg::start("nett", [j] {
    SolidMesher ms; bool whole = true;  // whole: neste nett må lages helt på nytt
    Solid cur; int at = -1;  // fortsett fra forrige stilling når avspillingen går framover
    // Avviket tar lengre tid enn et bilde. Kom en ny stilling før det var målt (late), vises emnet med en gang uten avvik,
    // og avviket måles når stillingen har stått i ro litt (due). on: stillingen som er levert til visningen
    int on = -1; bool late = false, due = false;
    StlModel placed; std::shared_ptr<const StlModel> pm; std::string pk;
    for (;;) {
      int want, gen, col;
      std::shared_ptr<const StlModel> mo; ModelRef ref;
      {
        std::unique_lock<std::mutex> g(j->mu);
        j->busy = due;
        auto news = [&] { return j->quit || (j->want >= 0 && (j->want != j->have || j->gen != j->haveGen || (j->snapReq && at >= 0))); };
        if (due) j->cv.wait_for(g, std::chrono::milliseconds(300), news); else j->cv.wait(g, news);
        if (j->quit) return;
        if (j->snapReq && at >= 0 && j->want == j->have && j->gen == j->haveGen) {
          j->snapReq = false;
          g.unlock();
          std::shared_ptr<const Solid> q;
          try { auto e = std::make_shared<Solid>(cur); if (at >= (int)j->m->steps.size()) dropLoose(*e, 0.1); q = e; } catch (...) { bg::reason("maaling"); }
          g.lock();
          j->snap = q; j->snapPos = at;
          continue;
        }
        want = j->have = j->want; gen = j->haveGen = j->gen; col = j->col; mo = j->model; ref = j->ref;
        j->stop = false; j->busy = true;
      }
      try {
      bg::check("visning");
      int ck = 0;
      for (auto& c : j->run->ck) if (c.first <= want) ck = c.first;
      if (at >= 0 && at <= want && at >= ck) solidAdvance(*j->run, *j->m, cur, at, want);
      else cur = solidAt(*j->run, *j->m, want);
      at = want;
      const bool cmp = col == 2 && mo, end = want >= (int)j->m->steps.size();
      const bool grey = !cmp || (late && on != want);  // uten avvik
      const auto t0 = std::chrono::steady_clock::now();
      std::map<int, SolidMesh> parts;
      DevStats dv;
      bool reset = true;
      if (grey) {
        std::vector<int> ch;
        reset = whole;
        if (whole) cur.dirtyAll = true;
        if (cur.dirtyAll) reset = true;
        if (end) {  // løse biter vises ikke i den ferdige delen
          Solid e = cur;
          if (dropLoose(e, 0.1)) reset = true;
          ms.update(e, ch);
          whole = true;  // neste stilling starter fra emnet med bitene
        } else { ms.update(cur, ch); whole = false; }
        for (int b : ch) if (!reset || !ms.blocks[b].idx.empty()) parts[b] = ms.blocks[b];
      } else {
        SolidMesh& mesh = parts[0];
        if (end) { Solid e = cur; dropLoose(e, 0.1); meshSolid(e, mesh); } else meshSolid(cur, mesh);
        std::string k = std::to_string(ref.axis) + (ref.inch ? "i" : "m") + std::to_string(ref.c) + "/" + std::to_string(ref.x) + "/" + std::to_string(ref.y) + "/" + std::to_string(ref.z);
        if (pm != mo || pk != k) { placed = mo->placed(ref); placed.build(); pm = mo; pk = k; }
        deviation(mesh, placed, ref.tol, dv, &j->stop);
        if (dv.ok && dv.maxLess < 0 && !j->stop) {
          int st = stepThatCut(*j->run, *j->m, dv.pLess, want, &cur);
          if (st >= 0) { dv.lineLess = j->m->steps[st].line; dv.docLess = j->m->steps[st].doc; }
        }
      }
      std::lock_guard<std::mutex> g(j->mu);
      if (j->quit) return;
      if (!grey) {
        if (j->stop) { late = due = true; continue; }  // ny stilling eller farge før avviket var målt
        late = std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(500);
        whole = true;  // blokkene på skjermen er byttet ut
      }
      due = grey && cmp; on = want;
      if (reset) { j->out.clear(); j->reset = true; }
      for (auto& p : parts) j->out[p.first] = std::move(p.second);
      j->r = (float)cur.rmax; j->z0 = (float)cur.zlo; j->z1 = (float)cur.zhi;
      j->outPos = want; j->outCol = grey && col == 2 ? 0 : col; j->dev = dv; j->ready = true; j->fail = nullptr;
      bg::wake();
      } catch (...) {  // begynn på nytt ved neste stilling; det som var halvferdig, brukes ikke
        const char* why = bg::reason("visning");
        cur = Solid{}; at = on = -1; due = false; ms = SolidMesher{}; whole = true; placed = StlModel{}; pm.reset();
        std::lock_guard<std::mutex> g(j->mu);
        j->out.clear(); j->ready = false; j->fail = why;
        bg::wake();
      }
    }
  }, [j](const char* why) { std::lock_guard<std::mutex> g(j->mu); j->fail = why; j->dead = true; j->busy = false; });
}
void Plot::upload(GlBlock& b, const SolidMesh& mesh) {
  b.n = (int)mesh.idx.size();
  if (!b.n) return;
  if (!b.vao) {
    glGenVertexArrays(1, &b.vao); glGenBuffers(1, &b.vbo); glGenBuffers(1, &b.nbo); glGenBuffers(1, &b.ebo);
    glBindVertexArray(b.vao);
    glBindBuffer(GL_ARRAY_BUFFER, b.vbo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, (void*)0);
    glBindBuffer(GL_ARRAY_BUFFER, b.nbo);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_BYTE, GL_TRUE, 4, (void*)0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b.ebo);
  } else glBindVertexArray(b.vao);
  glBindBuffer(GL_ARRAY_BUFFER, b.vbo);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(mesh.pos.size() * sizeof(float)), mesh.pos.data(), GL_DYNAMIC_DRAW);
  glBindBuffer(GL_ARRAY_BUFFER, b.nbo);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)mesh.nrm.size(), mesh.nrm.data(), GL_DYNAMIC_DRAW);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(mesh.idx.size() * sizeof(uint32_t)), mesh.idx.data(), GL_DYNAMIC_DRAW);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}
void Plot::pollMesh() {
  if (!job || !m) return;
  int want = pos > 0 ? std::min(pos, (int)m->steps.size()) : (int)m->steps.size();
  std::map<int, SolidMesh> parts;
  bool got = false, reset = false;
  {
    std::lock_guard<std::mutex> g(job->mu);
    if (job->want != want) { job->want = want; job->stop = true; job->cv.notify_all(); }
    meshErr = job->fail;
    if (job->ready) { parts = std::move(job->out); job->out.clear(); reset = job->reset; job->reset = false; sR = job->r; sZ0 = job->z0; sZ1 = job->z1; solidPos = job->outPos; meshCol = job->outCol; dev = job->dev; job->ready = false; got = true; }
  }
  if (!got) return;
  if (!sCount && fitPart) for (auto& v : vs) if (v.fit) v.dirty = true;
  if (reset) for (auto& b : sBlk) b.n = 0;
  for (auto& p : parts) {
    if (p.first >= (int)sBlk.size()) sBlk.resize((size_t)p.first + 1);
    upload(sBlk[p.first], p.second);
  }
  sCount = 0;
  for (auto& b : sBlk) sCount += b.n;
  for (auto& v : vs) v.dirty = true;
}
// spindelen emnet vises i: filteret, ellers spindelen til steget som utføres
int Plot::solidSp() const {
  if (fltMode == 2) return (int)fltV;
  if (!m || m->steps.empty()) return 1;
  int k = std::max(0, std::min((pos > 0 ? pos : (int)m->steps.size()) - 1, (int)m->steps.size() - 1));
  return m->steps[k].sp == 2 ? 2 : 1;
}
void Plot::drawSolid(View& v) {
  if (!showSolid || !solid || !sCount || !sProg || !m) return;
  float M[2][3];
  mat(v, M);
  float M2[3] = {M[0][1] * M[1][2] - M[0][2] * M[1][1], M[0][2] * M[1][0] - M[0][0] * M[1][2], M[0][0] * M[1][1] - M[0][1] * M[1][0]};
  float sc = ImGui::GetIO().DisplayFramebufferScale.x;
  int sp = solidSp();
  const SubXf& xf = solid->xf;
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glUseProgram(sProg);
  glUniform3fv(glGetUniformLocation(sProg, "uM0"), 1, M[0]);
  glUniform3fv(glGetUniformLocation(sProg, "uM1"), 1, M[1]);
  glUniform3fv(glGetUniformLocation(sProg, "uM2"), 1, M2);
  glUniform1f(glGetUniformLocation(sProg, "uS"), v.s * sc);
  glUniform2f(glGetUniformLocation(sProg, "uO"), v.x * sc, v.y * sc);
  glUniform2f(glGetUniformLocation(sProg, "uWH"), (float)v.w, (float)v.h);
  glUniform1f(glGetUniformLocation(sProg, "uDk"), (float)(1.0 / depthExt()));
  glUniform1i(glGetUniformLocation(sProg, "uSub"), sp == 2 && xf.on ? 1 : 0);
  glUniform1f(glGetUniformLocation(sProg, "uSubZ"), (float)xf.L);
  glUniform2f(glGetUniformLocation(sProg, "uSubR"), (float)std::cos(xf.C * PI / 180), (float)std::sin(xf.C * PI / 180));
  glUniform1f(glGetUniformLocation(sProg, "uSubMir"), xf.mirY ? 1.f : 0.f);
  glUniform1i(glGetUniformLocation(sProg, "uSec"), section && v.ax != "3D" ? 1 : 0);
  ImVec4 c = TH.dark ? ImVec4(0.50f, 0.58f, 0.68f, 1) : ImVec4(0.60f, 0.68f, 0.78f, 1);
  glUniform3f(glGetUniformLocation(sProg, "uCol"), c.x, c.y, c.z);
  glUniform3f(glGetUniformLocation(sProg, "uCut"), 0.86f, 0.48f, 0.37f);
  glUniform1i(glGetUniformLocation(sProg, "uMode"), meshCol);
  if (meshCol == 1) {
    float pal[127 * 3] = {};
    for (size_t k = 1; k < solid->tagT.size() && k < 127; k++) { ImVec4 q = ImGui::ColorConvertU32ToFloat4(toolColor(solid->tagT[k])); pal[k * 3] = q.x; pal[k * 3 + 1] = q.y; pal[k * 3 + 2] = q.z; }
    glUniform3fv(glGetUniformLocation(sProg, "uPal"), 127, pal);
  }
  for (auto& b : sBlk) if (b.n) { glBindVertexArray(b.vao); glDrawElements(GL_TRIANGLES, b.n, GL_UNSIGNED_INT, nullptr); }
  glBindVertexArray(0);
  glUseProgram(0);
  glDisable(GL_DEPTH_TEST);
}

void Plot::drawStock(View& v, ImDrawList* dl, ImVec2 o) {
  if (showSolid && solidReady()) return;
  std::vector<std::vector<std::array<double, 3>>> ou, in;
  std::vector<std::array<std::array<double, 3>, 2>> lines;
  stockPts(ou, in, lines);
  if (ou.empty()) return;
  float M[2][3];
  mat(v, M);
  auto P = [&](const std::array<double, 3>& q) { return ImVec2(o.x + v.x + (float)((M[0][0] * q[0] + M[0][1] * q[1] + M[0][2] * q[2]) * v.s), o.y + v.y - (float)((M[1][0] * q[0] + M[1][1] * q[1] + M[1][2] * q[2]) * v.s)); };
  auto hull = [&](const std::vector<std::vector<std::array<double, 3>>>& rs) {
    std::vector<ImVec2> pts;
    for (auto& r : rs) for (auto& q : r) pts.push_back(P(q));
    std::sort(pts.begin(), pts.end(), [](ImVec2 a, ImVec2 b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    auto cr = [](ImVec2 a, ImVec2 b, ImVec2 c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
    std::vector<ImVec2> h;
    for (int pass = 0; pass < 2; pass++) {
      size_t st = h.size();
      for (auto& q : pts) { while (h.size() >= st + 2 && cr(h[h.size() - 2], h.back(), q) <= 0) h.pop_back(); h.push_back(q); }
      h.pop_back();
      std::reverse(pts.begin(), pts.end());
    }
    return h;
  };
  auto h = hull(ou);
  if (h.size() >= 3) { dl->AddConvexPolyFilled(h.data(), (int)h.size(), TH.stock); dl->AddPolyline(h.data(), (int)h.size(), TH.stockE, ImDrawFlags_Closed, 1.2f); }
  if (!in.empty()) { auto hi = hull(in); if (hi.size() >= 3) { dl->AddConvexPolyFilled(hi.data(), (int)hi.size(), (TH.bg & 0x00ffffff) | 0xB0000000); dl->AddPolyline(hi.data(), (int)hi.size(), TH.stockE, ImDrawFlags_Closed, 1.f); } }
  if (v.ax == "3D") {
    for (auto& r : ou) { std::vector<ImVec2> p; for (auto& q : r) p.push_back(P(q)); dl->AddPolyline(p.data(), (int)p.size(), (TH.stockE & 0x00ffffff) | 0xB0000000, ImDrawFlags_None, 1.0f); }
    for (auto& l : lines) dl->AddLine(P(l[0]), P(l[1]), (TH.stockE & 0x00ffffff) | 0xB0000000);
  }
}

static void dashLine(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float w) {
  float L = std::hypot(b.x - a.x, b.y - a.y);
  if (L < 1) return;
  ImVec2 d((b.x - a.x) / L, (b.y - a.y) / L);
  const float pat[4] = {10, 4, 2, 4};
  float t = 0; int k = 0;
  while (t < L) {
    float e = std::min(L, t + pat[k % 4]);
    if (k % 2 == 0) dl->AddLine(ImVec2(a.x + d.x * t, a.y + d.y * t), ImVec2(a.x + d.x * e, a.y + d.y * e), c, w);
    t = e; k++;
  }
}
void Plot::drawLim(View& v, ImDrawList* dl, ImVec2 o) {
  if (!lim) return;
  const PlotLim& L = *lim;
  float M[2][3];
  mat(v, M);
  auto P = [&](double x, double y, double z) { return ImVec2(o.x + v.x + (float)((M[0][0] * x + M[0][1] * y + M[0][2] * z) * v.s), o.y + v.y - (float)((M[1][0] * x + M[1][1] * y + M[1][2] * z) * v.s)); };
  float W = v.lw, Hh = v.lh;
  auto pos = [&](int i, double val) { return L.m ? val / (i ? 1 : L.xs) + L.hm[i] : val / (i ? 1 : L.xs); };
  bool side = v.ax == "XY" || v.ax == "3D";
  for (int i = 0; i < 3; i++) {
    bool on = i == 2 ? L.z : i ? L.y : L.x;
    if (!on) continue;
    for (int j = 0; j < 2; j++) {
      double val = i == 2 ? (j ? L.z1 : L.z0) : i ? (j ? L.y1 : L.y0) : (j ? L.x1 : L.x0);
      if (isNil(val)) continue;
      double c = pos(i, val);
      std::string t = std::string(1, "XYZ"[i]) + (j ? tr(" maks") : tr(" min"));
      if (L.xs > 1 && i == 0 && side) {  // X som sirkel på dreiemaskin
        if (c <= 0) continue;
        double z = bb ? bb->hi[2] : 0;
        ImVec2 prev;
        for (int a = 0; a <= 96; a++) { ImVec2 q = P(c * std::cos(a / 48.0 * PI), c * std::sin(a / 48.0 * PI), z); if (a) dashLine(dl, prev, q, TH.lim, 1.5f); prev = q; }
        ImVec2 q = P(c * .707, c * .707, z);
        dl->AddText(ImVec2(q.x + 4, q.y - 16), TH.lim, t.c_str());
        continue;
      }
      if (v.ax == "3D" || (L.xs > 1 && i == 1 && v.ax == "XY")) continue;
      if (M[0][i] == 1) { float x = o.x + v.x + (float)(c * v.s); dashLine(dl, ImVec2(x, o.y), ImVec2(x, o.y + Hh), TH.lim, 1.5f); dl->AddText(ImVec2(x + 4, o.y + 26), TH.lim, t.c_str()); }
      else if (M[1][i] == 1) { float y = o.y + v.y - (float)(c * v.s); dashLine(dl, ImVec2(o.x, y), ImVec2(o.x + W, y), TH.lim, 1.5f); dl->AddText(ImVec2(o.x + W - 70, y - 18), TH.lim, t.c_str()); }
    }
  }
}

void Plot::overlay(View& v, ImDrawList* dl, ImVec2 o) {
  if (!m) return;
  float M[2][3];
  mat(v, M);
  const auto& P = m->pts;
  auto S = [&](int i) { return ImVec2(o.x + v.x + (float)((M[0][0] * P[i * 3] + M[0][1] * P[i * 3 + 1] + M[0][2] * P[i * 3 + 2]) * v.s), o.y + v.y - (float)((M[1][0] * P[i * 3] + M[1][1] * P[i * 3 + 1] + M[1][2] * P[i * 3 + 2]) * v.s)); };
  // markerte steg
  std::vector<ImVec2> pl;
  for (int si : hl) {
    if (si < 0 || si >= (int)m->steps.size()) continue;
    const Step& s = m->steps[si];
    pl.clear();
    for (int j = s.a; j <= s.b; j++) pl.push_back(S(j));
    if (pl.size() >= 2) dl->AddPolyline(pl.data(), (int)pl.size(), TH.acc, ImDrawFlags_None, 3.2f);
  }
  // verktøyposisjon
  if (pos > 0 && pos <= (int)m->steps.size()) {
    const Step& s = m->steps[pos - 1];
    ImVec2 p = S(s.b);
    float A[4][3]; bool hit = false;
    bool shown = tProg && toolAt(pos - 1, A, hit);
    dl->AddCircleFilled(p, shown ? 3.f : 5.f, TH.acc);
    if (!shown) dl->AddCircle(p, 7, TH.bg, 0, 2);
    if (s.hasV && !shown) {
      double L = 40 / v.s;
      double q[3] = {P[s.b * 3] + s.v[0] * L, P[s.b * 3 + 1] + s.v[1] * L, P[s.b * 3 + 2] + s.v[2] * L};
      ImVec2 e(o.x + v.x + (float)((M[0][0] * q[0] + M[0][1] * q[1] + M[0][2] * q[2]) * v.s), o.y + v.y - (float)((M[1][0] * q[0] + M[1][1] * q[1] + M[1][2] * q[2]) * v.s));
      dl->AddLine(p, e, TH.acc, 3);
    }
  }
}

double Plot::depthExt() const {
  double e = 10;
  if (solid && sCount) e += sR + std::max(std::fabs(sZ0), std::fabs(sZ1)) + std::fabs(solid->xf.L);
  else if (bb) for (int k = 0; k < 3; k++) e += std::max(std::fabs(bb->lo[k]), std::fabs(bb->hi[k]));
  if (fReach > 0) e = std::max(e, fReach + 10 + (solid ? std::fabs(solid->xf.L) : 0));
  if (tCount && m && pos > 0 && pos <= (int)m->steps.size()) { const double* p = &m->pts[(size_t)m->steps[pos - 1].b * 3]; e = std::max(e, std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]) + tReach + 10); }
  return e;
}
// Plassering av verktøyet etter steg si. Returnerer false når det ikke kan tegnes.
bool Plot::toolAt(int si, float A[4][3], bool& hit) const {
  if (!showTool || !m || si < 0 || si >= (int)m->steps.size()) return false;
  const Step& s = m->steps[si];
  if (s.ti < 0 || s.ti >= (int)tools.size() || s.ref) return false;
  const double* P = &m->pts[(size_t)s.b * 3];
  double ax[3][3];
  const ToolDef& d = tools[s.ti];
  hit = false;
  if (!s.mill && !d.round()) {
    if (!solid || si >= (int)solid->shapeOf.size() || solid->shapeOf[si] < 0 || solid->shapes[(size_t)solid->shapeOf[si]].idle) return false;
    double r = std::hypot(P[0], P[1]), ux = r > 1e-6 ? P[0] / r : 1, uy = r > 1e-6 ? P[1] / r : 0;
    if (std::fabs(P[1]) < 1e-6) { ux = P[0] < 0 ? -1 : 1; uy = 0; }
    double q[3][3] = {{0, 0, 1}, {ux, uy, 0}, {-uy, ux, 0}};
    std::memcpy(ax, q, sizeof ax);
  } else {
    if (!d.round()) return false;
    double v[3] = {0, 0, 1};
    if (!s.mill) { if (solid && si < (int)solid->shapeOf.size() && solid->shapeOf[si] >= 0 && std::cos(solid->shapes[solid->shapeOf[si]].beta) < 0) v[2] = -1; }
    else if (s.hasV) { double l = std::sqrt(s.v[0] * s.v[0] + s.v[1] * s.v[1] + s.v[2] * s.v[2]); if (l > 1e-9) for (int k = 0; k < 3; k++) v[k] = s.v[k] / l; }
    if (s.cyl > 0 && solid) {  // G41/G42 i G7.1: fresen peker mot senter i det korrigerte punktet
      auto c = solid->compOf.find(si);
      const double l = c != solid->compOf.end() && !c->second.empty() ? std::hypot(c->second.back()[0], c->second.back()[1]) : 0;
      if (l > 1e-9 && std::fabs(v[2]) < 1e-3) { v[0] = c->second.back()[0] / l; v[1] = c->second.back()[1] / l; }
    }
    double e[3] = {0, 0, 0};
    e[std::fabs(v[1]) < 0.9 ? 1 : 0] = 1;
    double u[3] = {e[1] * v[2] - e[2] * v[1], e[2] * v[0] - e[0] * v[2], e[0] * v[1] - e[1] * v[0]}, l = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    for (double& x : u) x /= l;
    double w[3] = {v[1] * u[2] - v[2] * u[1], v[2] * u[0] - v[0] * u[2], v[0] * u[1] - v[1] * u[0]};
    for (int k = 0; k < 3; k++) { ax[0][k] = u[k]; ax[1][k] = w[k]; ax[2][k] = v[k]; }
  }
  for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) A[i][k] = (float)ax[i][k];
  double at[3] = {P[0], P[1], P[2]};
  if (solid) {  // G41/G42: verktøyet står på den korrigerte banen
    auto c = solid->compOf.find(si);
    if (c != solid->compOf.end() && !c->second.empty()) {
      auto& q = c->second.back();
      for (int k = 0; k < 3; k++) at[k] = q[k];
      if (!s.mill && !d.round()) { const TurnShape& sh = solid->shapes[solid->shapeOf[si]]; for (int k = 0; k < 3; k++) at[k] -= ax[0][k] * sh.tz + ax[1][k] * sh.tr; }
    }
  }
  for (int k = 0; k < 3; k++) A[3][k] = (float)at[k];
  hit = solid && si < (int)solid->mark.size() && (solid->mark[si] & 11);
  return true;
}
void Plot::prepTool() {
  tCount = 0;
  int si = pos - 1;
  bool hit = false;
  if (!tProg || pos <= 0 || !toolAt(si, tA, hit)) return;
  const Step& s = m->steps[si];
  const ToolDef& d = tools[s.ti];
  const bool turn = !s.mill && !d.round();
  const TurnShape* sh = turn ? &solid->shapes[solid->shapeOf[si]] : nullptr;
  std::string key = turn ? "t" + std::to_string(solid->shapeOf[si]) : "m" + toolToJson(d).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
  tHit = hit ? solid->mark[si] : 0;
  if (key != toolKeyGl) {
    ToolMesh tm = turn ? turnMesh(d, *sh) : millMesh(d);
    glBindBuffer(GL_ARRAY_BUFFER, tVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(tm.v.size() * sizeof(ToolMesh::V)), tm.v.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    toolKeyGl = key; tGl = (int)tm.v.size(); tReach = tm.reach;
  }
  tCount = tGl;
}
// Kjoks og bakker: lages når emnet er ferdig regnet, og tegnes på spindelen som vises
void Plot::prepFixture() {
  if (fKey == solid.get()) return;
  fKey = solid.get(); fReach = 0;
  for (int k = 0; k < 2; k++) {
    fCount[k] = 0;
    if (!solid || !tProg || !solid->fix[k].on) continue;
    ToolMesh tm;
    chuckMesh(solid->fix[k], tm);
    if (!fVao[k]) {
      glGenVertexArrays(1, &fVao[k]); glGenBuffers(1, &fVbo[k]);
      glBindVertexArray(fVao[k]); glBindBuffer(GL_ARRAY_BUFFER, fVbo[k]);
      const int st = (int)sizeof(ToolMesh::V);
      glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, (void*)0);
      glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, st, (void*)12);
      glEnableVertexAttribArray(2); glVertexAttribPointer(2, 1, GL_UNSIGNED_BYTE, GL_FALSE, st, (void*)24);
      glBindVertexArray(0);
    }
    glBindBuffer(GL_ARRAY_BUFFER, fVbo[k]);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(tm.v.size() * sizeof(ToolMesh::V)), tm.v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    fCount[k] = (int)tm.v.size(); fReach = std::max(fReach, tm.reach);
  }
}
void Plot::drawFixture(View& v) {
  const int sp = solidSp(), k = sp == 2 ? 1 : 0;
  if (!showSolid || !solid || !sCount || !tProg || !fCount[k]) return;
  float M[2][3];
  mat(v, M);
  float M2[3] = {M[0][1] * M[1][2] - M[0][2] * M[1][1], M[0][2] * M[1][0] - M[0][0] * M[1][2], M[0][0] * M[1][1] - M[0][1] * M[1][0]};
  float sc = ImGui::GetIO().DisplayFramebufferScale.x;
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
  glUseProgram(tProg);
  auto U = [&](const char* n) { return glGetUniformLocation(tProg, n); };
  glUniform3fv(U("uM0"), 1, M[0]); glUniform3fv(U("uM1"), 1, M[1]); glUniform3fv(U("uM2"), 1, M2);
  glUniform1f(U("uS"), v.s * sc); glUniform2f(U("uO"), v.x * sc, v.y * sc); glUniform2f(U("uWH"), (float)v.w, (float)v.h);
  glUniform1f(U("uDk"), (float)(1.0 / depthExt()));
  const char* N[4] = {"uA0", "uA1", "uA2", "uOr"};
  for (int i = 0; i < 4; i++) { D3 e{}; if (i < 3) e[(size_t)i] = 1; e = fromMain(e, sp, i < 3); const float f[3] = {(float)e[0], (float)e[1], (float)e[2]}; glUniform3fv(U(N[i]), 1, f); }
  const int hit = pos > 0 && pos <= (int)solid->mark.size() ? solid->mark[(size_t)pos - 1] & 8 : 0;
  glUniform1i(U("uHit"), hit); glUniform1i(U("uPart"), 0); glUniform1f(U("uAl"), 1.f); glUniform1i(U("uSec"), section && v.ax != "3D" ? 1 : 0);
  glBindVertexArray(fVao[k]);
  glDrawArrays(GL_TRIANGLES, 0, fCount[k]);
  glBindVertexArray(0);
  glUseProgram(0);
  glDisable(GL_DEPTH_TEST);
}
void Plot::drawTool3D(View& v, bool holder) {
  if (!tCount) return;
  glBindVertexArray(tVao);
  float M[2][3];
  mat(v, M);
  float M2[3] = {M[0][1] * M[1][2] - M[0][2] * M[1][1], M[0][2] * M[1][0] - M[0][0] * M[1][2], M[0][0] * M[1][1] - M[0][1] * M[1][0]};
  float sc = ImGui::GetIO().DisplayFramebufferScale.x;
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
  glUseProgram(tProg);
  auto U = [&](const char* n) { return glGetUniformLocation(tProg, n); };
  glUniform3fv(U("uM0"), 1, M[0]); glUniform3fv(U("uM1"), 1, M[1]); glUniform3fv(U("uM2"), 1, M2);
  glUniform1f(U("uS"), v.s * sc); glUniform2f(U("uO"), v.x * sc, v.y * sc); glUniform2f(U("uWH"), (float)v.w, (float)v.h);
  glUniform1f(U("uDk"), (float)(1.0 / depthExt()));
  glUniform3fv(U("uA0"), 1, tA[0]); glUniform3fv(U("uA1"), 1, tA[1]); glUniform3fv(U("uA2"), 1, tA[2]); glUniform3fv(U("uOr"), 1, tA[3]);
  glUniform1i(U("uSec"), 0); glUniform1i(U("uHit"), tHit & 7); glUniform1i(U("uPart"), holder ? 1 : 0); glUniform1f(U("uAl"), holder && holdMode == 0 ? 0.42f : 1.f);
  if (holder && holdMode == 0) {  // først dybden, så bare den nærmeste flaten blir gjennomsiktig
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glDrawArrays(GL_TRIANGLES, 0, tCount);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthFunc(GL_LEQUAL); glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  }
  glDrawArrays(GL_TRIANGLES, 0, tCount);
  glDisable(GL_BLEND);
  glBindVertexArray(0);
  glUseProgram(0);
  glDisable(GL_DEPTH_TEST);
}

/* ---------- Klikk og måling ---------- */
D3 Plot::intoMain(const D3& p, int sp, bool dir) const {
  if (!solid) return p;
  auto q = toMain(solid->xf, sp, p[0], p[1], p[2] + (dir && sp == 2 && solid->xf.on ? solid->xf.L : 0));
  return {q[0], q[1], q[2]};
}
D3 Plot::fromMain(const D3& p, int sp, bool dir) const {
  if (!solid || sp != 2 || !solid->xf.on) return p;
  const SubXf& xf = solid->xf;
  const double c = std::cos(xf.C * PI / 180), s = std::sin(xf.C * PI / 180);
  return {p[0] * c + p[1] * s, (-p[0] * s + p[1] * c) * (xf.mirY ? -1 : 1), p[2] + (dir ? 0 : xf.L)};
}
std::shared_ptr<const Solid> Plot::snapshot() {
  if (!job || !showSolid || !sCount) return nullptr;
  std::lock_guard<std::mutex> g(job->mu);
  if (job->snap && job->snapPos == solidPos && job->want == job->have) return job->snap;
  if (!job->snapReq) { job->snap.reset(); job->snapReq = true; job->cv.notify_all(); }
  return nullptr;
}
// Nærmeste punkt på banen som vises: steget, eller -1. verts: endene av steget går foran midten
int Plot::pathAt(const View& v, ImVec2 mp, double px, D3& p, D3& dir, bool verts) const {
  if (!m) return -1;
  float M[2][3];
  mat(v, M);
  int oa = 0, ob = 0;
  opRange(oa, ob);
  const auto& P = m->pts;
  double best = px * px; int bi = -1;
  const int N = (int)m->steps.size();
  for (int si = ob > 0 ? std::max(0, oa) : 0; si < (ob > 0 ? std::min(N, ob) : N); si++) {
    const Step& s = m->steps[(size_t)si];
    if (meas == 2 && s.t != 2 && s.t != 3) continue;
    if ((s.t == 0 && !rap) || !pass(s) || (fltMode == 3 && (si < selA || si >= selB))) continue;
    double x0 = 0, y0 = 0;
    for (int j = s.a; j <= s.b; j++) {
      const double* q = &P[(size_t)j * 3];
      const double x = v.x + (M[0][0] * q[0] + M[0][1] * q[1] + M[0][2] * q[2]) * v.s - mp.x, y = v.y - (M[1][0] * q[0] + M[1][1] * q[1] + M[1][2] * q[2]) * v.s - mp.y;
      if (verts && (j == s.a || j == s.b)) {
        const double d = (x * x + y * y) * 0.6;  // endene går litt foran
        if (d < best) { best = d; bi = si; p = {q[0], q[1], q[2]}; dir = {0, 0, 0}; }
      }
      if (j > s.a) {
        const double dx = x - x0, dy = y - y0, l = dx * dx + dy * dy, f = l > 1e-12 ? std::max(0.0, std::min(1.0, -(x0 * dx + y0 * dy) / l)) : 0, ex = x0 + dx * f, ey = y0 + dy * f, d = ex * ex + ey * ey;
        if (d < best) { best = d; bi = si; for (int k = 0; k < 3; k++) { p[(size_t)k] = q[k - 3] + (q[k] - q[k - 3]) * f; dir[(size_t)k] = q[k] - q[k - 3]; } }
      }
      x0 = x; y0 = y;
    }
  }
  return bi;
}
Plot::Click Plot::pickAt(const View& v, ImVec2 mp, const std::shared_ptr<const Solid>& s, double snapPx, double pathPx) const {
  Click c;
  c.sp = solidSp(); c.pos = solidPos; c.s = s;
  if (pathPx > 0) {
    const int k = pathAt(v, mp, pathPx, c.p.p, c.p.n, meas == 1);
    if (k >= 0) { c.p.kind = SurfPick::PATH; c.p.step = k; c.sp = m->steps[(size_t)k].sp == 2 ? 2 : 1; c.main = c.p; c.main.p = intoMain(c.p.p, c.sp); return c; }
  }
  if (!s) return c;
  float M[2][3];
  mat(v, M);
  const double a = (mp.x - v.x) / v.s, b = (v.y - mp.y) / v.s;
  D3 ex = {M[0][0], M[0][1], M[0][2]}, ey = {M[1][0], M[1][1], M[1][2]}, d = {-(ex[1] * ey[2] - ex[2] * ey[1]), -(ex[2] * ey[0] - ex[0] * ey[2]), -(ex[0] * ey[1] - ex[1] * ey[0])};
  Eye e;
  e.o = intoMain({ex[0] * a + ey[0] * b, ex[1] * a + ey[1] * b, ex[2] * a + ey[2] * b}, c.sp);
  e.ex = intoMain(ex, c.sp, true); e.ey = intoMain(ey, c.sp, true); e.dir = intoMain(d, c.sp, true);
  e.px = 1.0 / v.s; e.sec = section && v.ax != "3D";
  // positivt: fest til kanter. Negativt: bare når det ikke er en flate under markøren, som på snittflaten
  c.main = pickSurface(*s, e, std::max(0.0, snapPx));
  if (snapPx < 0 && c.main.kind != SurfPick::FACE) { SurfPick q = pickSurface(*s, e, -snapPx); if (q.ok()) c.main = q; }
  c.p = c.main;
  c.p.p = fromMain(c.main.p, c.sp); c.p.n = fromMain(c.main.n, c.sp, true);
  return c;
}
void Plot::click(int i, ImVec2 mp) {
  if (!m) return;
  if (!meas) {
    D3 p, n;
    const bool sol = showSolid && solidReady();
    const int k = pathAt(vs[(size_t)i], mp, sol ? 4 : 12, p, n, false);
    if (k >= 0) { if (onPick) onPick(k); return; }
    if (!sol) return;
  }
  pend.on = true; pend.view = i; pend.mp = mp; pend.at = ImGui::GetTime();
}
// Klikket venter til emnet er hentet fra bakgrunnstråden
void Plot::runClick() {
  if (!pend.on) return;
  if (pend.view >= (int)vs.size()) { pend.on = false; return; }
  const bool sol = showSolid && solidReady();
  auto s = sol ? snapshot() : nullptr;
  if (sol && !s && ImGui::GetTime() - pend.at < 10) return;
  pend.on = false;
  const View& v = vs[(size_t)pend.view];
  const bool sec = section && v.ax != "3D";
  if (meas) { if (onMeasure) { Click c = pickAt(v, pend.mp, s, snapFor(v), measPath && meas != 4 ? 6 : 0); if (c.p.ok()) onMeasure(c); } }
  else if (onSurface) { Click c = pickAt(v, pend.mp, s, sec ? -12 : 0, 0); if (c.p.ok()) onSurface(c); }
}
// Diameter, vinkel og den første flaten for dybde gjelder flater: der festes det bare til kanten av et snitt
double Plot::snapFor(const View& v) const { return meas == 1 ? 9 : section && v.ax != "3D" ? -12 : 0; }
void Plot::hoverMeas(int i, ImVec2 mp, bool on) {
  if (!on || pend.on) { if (hovView == i) { hovView = -1; hov = Click{}; } return; }
  auto s = showSolid && solidReady() ? snapshot() : nullptr;
  const View& v = vs[(size_t)i];
  const float k[6] = {v.x, v.y, v.s, yaw, pitch, (float)(meas * 10 + measN)};
  if (hovView == i && mp.x == hovMp.x && mp.y == hovMp.y && !hovSnap.owner_before(s) && !s.owner_before(hovSnap) && !std::memcmp(k, hovKey, sizeof k)) return;
  hovView = i; hovMp = mp; hovSnap = s; std::memcpy(hovKey, k, sizeof k);
  hov = pickAt(v, mp, s, snapFor(v), measPath && meas != 4 ? 6 : 0);
  hov.s.reset();
}
void Plot::clickAt(const std::string& ax, double a, double b) {
  for (int i = 0; i < (int)vs.size(); i++) if (vs[(size_t)i].ax == ax) { const View& v = vs[(size_t)i]; click(i, ImVec2(v.x + (float)(a * v.s), v.y - (float)(b * v.s))); return; }
}
void Plot::drawMeas(View& v, ImDrawList* dl, ImVec2 o, int i) {
  if (!meas) return;
  float M[2][3];
  mat(v, M);
  auto P = [&](const D3& q) { return ImVec2(o.x + v.x + (float)((M[0][0] * q[0] + M[0][1] * q[1] + M[0][2] * q[2]) * v.s), o.y + v.y - (float)((M[1][0] * q[0] + M[1][1] * q[1] + M[1][2] * q[2]) * v.s)); };
  const ImU32 c = TH.lim, bg = TH.bg;
  auto mark = [&](ImVec2 p, int kind) {
    if (kind == SurfPick::CORNER) { dl->AddRect(ImVec2(p.x - 5, p.y - 5), ImVec2(p.x + 5, p.y + 5), bg, 0.f, 0, 4.f); dl->AddRect(ImVec2(p.x - 5, p.y - 5), ImVec2(p.x + 5, p.y + 5), c, 0.f, 0, 2.f); }
    else if (kind == SurfPick::EDGE) { dl->AddTriangle(ImVec2(p.x, p.y - 6), ImVec2(p.x + 6, p.y + 5), ImVec2(p.x - 6, p.y + 5), bg, 4); dl->AddTriangle(ImVec2(p.x, p.y - 6), ImVec2(p.x + 6, p.y + 5), ImVec2(p.x - 6, p.y + 5), c, 2); }
    else { dl->AddCircle(p, 5, bg, 0, 4); dl->AddCircle(p, 5, c, 0, 2); }
  };
  if (hovView == i && hov.p.ok()) mark(P(hov.p.p), hov.p.kind);
  const MeasDraw& d = measDraw;
  if (d.sp && solid && d.sp != solidSp()) return;
  std::vector<ImVec2> r;
  for (auto& q : d.ring) r.push_back(P(q));
  if (r.size() > 2) { dl->AddPolyline(r.data(), (int)r.size(), bg, ImDrawFlags_Closed, 4.f); dl->AddPolyline(r.data(), (int)r.size(), c, ImDrawFlags_Closed, 2.f); }
  for (auto& l : d.lines) { dl->AddLine(P(l[0]), P(l[1]), bg, 4); dl->AddLine(P(l[0]), P(l[1]), c, 2); }
  for (auto& q : d.pts) { dl->AddCircleFilled(P(q), 5, bg); dl->AddCircleFilled(P(q), 3.5f, c); }
  if (!d.label.empty()) {
    ImVec2 p = P(d.at), z = ImGui::CalcTextSize(d.label.c_str());
    p.x = std::max(o.x + 4, std::min(o.x + v.lw - z.x - 12, p.x + 10)); p.y = std::max(o.y + 4, std::min(o.y + v.lh - z.y - 8, p.y - z.y - 10));
    dl->AddRectFilled(ImVec2(p.x - 5, p.y - 3), ImVec2(p.x + z.x + 5, p.y + z.y + 3), bg, 4);
    dl->AddRect(ImVec2(p.x - 5, p.y - 3), ImVec2(p.x + z.x + 5, p.y + z.y + 3), c, 4);
    dl->AddText(p, TH.ink, d.label.c_str());
  }
}

void Plot::draw(ImVec2 size) {
  ImGuiIO& io = ImGui::GetIO();
  if ((colorsDirty || compDirty) && m) buildComp();
  if (colorsDirty && m) build();
  pollMesh();
  ImVec2 o0 = ImGui::GetCursorScreenPos();
  int n = (int)vs.size();
  int cols = n == 4 ? 2 : 1, rowsN = n == 4 ? 2 : 1;
  float gap = n == 4 ? 4 : 0;
  float cw = (size.x - gap * (cols - 1)) / cols, chh = (size.y - gap * (rowsN - 1)) / rowsN;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  float fb = io.DisplayFramebufferScale.x;
  for (int i = 0; i < n; i++) {
    View& v = vs[i];
    ImVec2 o(o0.x + (i % cols) * (cw + gap), o0.y + (i / cols) * (chh + gap));
    int w = std::max(1, (int)(cw * fb)), h = std::max(1, (int)(chh * fb));
    v.lw = cw; v.lh = chh;
    if (w != v.w || h != v.h) { v.w = w; v.h = h; v.dirty = true; if (v.fit) fitV(v); }
    if (v.fit && v.dirty) fitV(v);
    if (v.dirty) render(v);
    dl->PushClipRect(o, ImVec2(o.x + cw, o.y + chh), true);
    grid(v, dl, o);
    drawStock(v, dl, o);
    dl->AddCallback([](const ImDrawList*, const ImDrawCmd*) { glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); }, nullptr);
    dl->AddImage((ImTextureID)(intptr_t)v.tex, o, ImVec2(o.x + cw, o.y + chh), ImVec2(0, 1), ImVec2(1, 0));
    dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
    drawLim(v, dl, o);
    overlay(v, dl, o);
    drawMeas(v, dl, o, i);
    dl->AddText(ImVec2(o.x + 8, o.y + 6), TH.ink, v.ax.c_str());
    dl->AddRect(o, ImVec2(o.x + cw, o.y + chh), TH.ln);
    dl->PopClipRect();
    // mus
    ImGui::SetCursorScreenPos(o);
    ImGui::PushID(i);
    ImGui::InvisibleButton("v", ImVec2(cw, chh), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    ImGui::PopID();
    bool hov = ImGui::IsItemHovered();
    ImVec2 mp(io.MousePos.x - o.x, io.MousePos.y - o.y);
    if (hov && io.MouseWheel != 0) {
      float k = std::pow(1.18f, io.MouseWheel);
      v.x = mp.x - (mp.x - v.x) * k; v.y = mp.y - (mp.y - v.y) * k; v.s *= k;
      v.fit = false; v.dirty = true;
    }
    for (int b = 0; b < 3; b++) if (hov && ImGui::IsMouseClicked(b)) { dragView = i; dragStart = io.MousePos; dragMoved = false; dragBtn = b; }
    if (dragView == i) {
      if (ImGui::IsMouseDown(dragBtn)) {
        ImVec2 d = io.MouseDelta;
        if (std::fabs(io.MousePos.x - dragStart.x) + std::fabs(io.MousePos.y - dragStart.y) > 3) dragMoved = true;
        if (dragMoved && (d.x || d.y)) {
          if (v.ax == "3D" && dragBtn == 0 && !io.KeyShift) {
            yaw += d.x * 0.01f; pitch = std::max(-1.55f, std::min(1.55f, pitch + d.y * 0.01f));
            for (auto& q : vs) if (q.ax == "3D") q.dirty = true;
          } else { v.x += d.x; v.y += d.y; }
          v.fit = false; v.dirty = true;
        }
      } else {
        if (!dragMoved && dragBtn == 0 && m) click(i, mp);
        dragView = -1;
      }
    }
    if (hov && onHover && v.ax != "3D") {
      double a = (mp.x - v.x) / v.s, b = (v.y - mp.y) / v.s;
      std::string na = v.ax == "XY" ? "X" : v.ax == "YZ" ? "Y" : lathe ? "Z" : "X", nb = v.ax == "XY" ? "Y" : v.ax == "YZ" ? "Z" : lathe ? "X" : "Z";
      if (lathe && na == "X") a *= 2;
      if (lathe && nb == "X") b *= 2;
      onHover(tr("Plott: ") + na + " " + fmt(a, 3) + "  " + nb + " " + fmt(b, 3));
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0) && !meas) { fitV(v); }
    if (meas) hoverMeas(i, mp, hov && dragView < 0);
  }
  runClick();
  ImGui::SetCursorScreenPos(ImVec2(o0.x, o0.y + size.y));
}

