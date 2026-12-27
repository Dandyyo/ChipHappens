#include <atomic>
#include "plot.h"

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <thread>

#include "gl.h"
#include "theme.h"

using namespace nc;

static const char* VS = R"(#version 330 core
layout(location=0) in vec3 aP0; layout(location=1) in vec3 aP1; layout(location=2) in vec4 aC; layout(location=3) in vec4 aI;
uniform vec3 uM0; uniform vec3 uM1; uniform float uS; uniform vec2 uO; uniform vec2 uWH; uniform float uW;
uniform float uPos; uniform int uFm; uniform float uFv; uniform vec2 uFr;
uniform vec3 uM2; uniform float uDk; uniform int uSp;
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
  glGenVertexArrays(1, &vao);
  glGenBuffers(1, &vbo);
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
    else {
      glGenVertexArrays(1, &sVao); glGenBuffers(1, &sVbo); glGenBuffers(1, &sNbo); glGenBuffers(1, &sEbo);
      glBindVertexArray(sVao);
      glBindBuffer(GL_ARRAY_BUFFER, sVbo);
      glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, (void*)0);
      glBindBuffer(GL_ARRAY_BUFFER, sNbo);
      glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_BYTE, GL_TRUE, 4, (void*)0);
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sEbo);
      glBindVertexArray(0);
    }
  }
  const char* r = (const char*)glGetString(GL_RENDERER);
  glInfo = r ? r : "";
  if (!glOk) glInfo += " (feil: " + log + ")";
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

void Plot::setMachine(std::shared_ptr<Machine> mm, bool la) {
  if (solid && mm != m) setSolid(nullptr);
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

void Plot::build() {
  nSeg = 0;
  if (!m || !glOk) return;
  struct I { float p0[3], p1[3]; uint8_t c[4]; float i[4]; };
  std::vector<I> buf;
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
      I x;
      for (int k = 0; k < 3; k++) { x.p0[k] = (float)P[j * 3 + k]; x.p1[k] = (float)P[(j + 1) * 3 + k]; }
      std::memcpy(x.c, cc, 4);
      x.i[0] = kind; x.i[1] = (float)si; x.i[2] = (float)s.k; x.i[3] = (float)s.sp;
      buf.push_back(x);
    }
  }
  nSeg = (int)buf.size();
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, buf.size() * sizeof(I), buf.data(), GL_STATIC_DRAW);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(I), (void*)offsetof(I, p0)); glVertexAttribDivisor(0, 1);
  glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(I), (void*)offsetof(I, p1)); glVertexAttribDivisor(1, 1);
  glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(I), (void*)offsetof(I, c)); glVertexAttribDivisor(2, 1);
  glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(I), (void*)offsetof(I, i)); glVertexAttribDivisor(3, 1);
  glBindVertexArray(0);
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
  if (b && sb) for (int k = 0; k < 3; k++) { b->lo[k] = std::min(b->lo[k], sb->lo[k]); b->hi[k] = std::max(b->hi[k], sb->hi[k]); }
  else if (!b) b = sb;
  if (!b || v.lw <= 0) { v.s = 1; v.x = v.lw / 2.f; v.y = v.lh / 2.f; return; }
  float M[2][3];
  mat(v, M);
  double a0 = 1e99, a1 = -1e99, b0 = 1e99, b1 = -1e99;
  for (int i = 0; i < 8; i++) {
    double p[3] = {i & 1 ? b->hi[0] : b->lo[0], i & 2 ? b->hi[1] : b->lo[1], i & 4 ? b->hi[2] : b->lo[2]};
    double a = M[0][0] * p[0] + M[0][1] * p[1] + M[0][2] * p[2], c = M[1][0] * p[0] + M[1][1] * p[1] + M[1][2] * p[2];
    a0 = std::min(a0, a); a1 = std::max(a1, a); b0 = std::min(b0, c); b1 = std::max(b1, c);
  }
  float pad = std::min(46.f, v.lw * .12f);
  double s = std::min((v.lw - 2 * pad) / std::max(a1 - a0, 1e-3), (v.lh - 2 * pad) / std::max(b1 - b0, 1e-3));
  if (!(s > 0)) s = 1;
  s = std::min(s, 1e4);
  v.s = (float)s;
  v.x = (float)(v.lw / 2.0 - (a0 + a1) / 2 * s);
  v.y = (float)(v.lh / 2.0 + (b0 + b1) / 2 * s);
  v.dirty = true;
}
void Plot::fit() { for (auto& v : vs) fitV(v); }

void Plot::ensureFbo(View& v) {
  static int texW = 0;
  (void)texW;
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
  drawSolid(v);
  if (nSeg && m) {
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
    glUniform1f(glGetUniformLocation(prog, "uW"), 1.7f * sc);
    glUniform1f(glGetUniformLocation(prog, "uPos"), (float)pos);
    glUniform1i(glGetUniformLocation(prog, "uFm"), fltMode);
    glUniform1f(glGetUniformLocation(prog, "uFv"), (float)fltV);
    glUniform2f(glGetUniformLocation(prog, "uFr"), (float)selA, (float)selB);
    bool sol = showSolid && solid && sCount > 0 && sProg;
    float M2[3] = {M[0][1] * M[1][2] - M[0][2] * M[1][1], M[0][2] * M[1][0] - M[0][0] * M[1][2], M[0][0] * M[1][1] - M[0][1] * M[1][0]};
    glUniform3fv(glGetUniformLocation(prog, "uM2"), 1, M2);
    glUniform1f(glGetUniformLocation(prog, "uDk"), sol ? (float)(1.0 / (sR + std::max(std::fabs(sZ0), std::fabs(sZ1)) + std::fabs(solid->xf.L) + 10)) : 0.f);
    glUniform1i(glGetUniformLocation(prog, "uSp"), sol && solid->xf.on ? solidSp() : 0);
    if (sol) { glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); }
    glBindVertexArray(vao);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, nSeg);
    glBindVertexArray(0);
    glUseProgram(0);
    if (sol) { glDisable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); }
  }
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
  std::atomic<bool> stop{false}, busy{false};  // stop: avbryt avviksberegningen
  SolidMesh out;
  int outPos = -1;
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
bool Plot::devBusy() const { return job && (job->busy || meshCol != solidCol); }
bool Plot::copyMesh(SolidMesh& o) const {
  if (!solid || !m) return false;
  Solid e = solidAt(*solid, *m, pos > 0 ? pos : (int)m->steps.size());
  if (pos <= 0 || pos >= (int)m->steps.size()) dropLoose(e, 0.1);
  meshSolid(e, o);
  return !o.idx.empty();
}
void Plot::setSolid(std::shared_ptr<SolidRun> r) {
  if (job) { { std::lock_guard<std::mutex> g(job->mu); job->quit = true; job->stop = true; } job->cv.notify_all(); job.reset(); }
  solid = std::move(r);
  if (col == 4) colorsDirty = true;
  if (!solid) { sCount = 0; solidPos = -1; dev = DevStats{}; }  // ellers vises det gamle nettet til det nye er klart
  for (auto& v : vs) v.dirty = true;
  if (!solid || !m || !sProg) return;
  auto j = std::make_shared<MeshJob>();
  j->run = solid; j->m = m; j->col = solidCol; j->model = model; j->ref = modelRef;
  job = j;
  std::thread([j] {
    Solid cur; int at = -1;  // fortsett fra forrige stilling når avspillingen går framover
    StlModel placed; std::shared_ptr<const StlModel> pm; std::string pk;
    for (;;) {
      int want, gen, col;
      std::shared_ptr<const StlModel> mo; ModelRef ref;
      {
        std::unique_lock<std::mutex> g(j->mu);
        j->busy = false;
        j->cv.wait(g, [&] { return j->quit || (j->want >= 0 && (j->want != j->have || j->gen != j->haveGen)); });
        if (j->quit) return;
        want = j->have = j->want; gen = j->haveGen = j->gen; col = j->col; mo = j->model; ref = j->ref;
        j->stop = false; j->busy = true;
      }
      int ck = 0;
      for (auto& c : j->run->ck) if (c.first <= want) ck = c.first;
      if (at >= 0 && at <= want && at >= ck) solidAdvance(*j->run, *j->m, cur, at, want);
      else cur = solidAt(*j->run, *j->m, want);
      at = want;
      SolidMesh mesh;
      DevStats dv;
      bool cmp = col == 2 && mo;
      if (want >= (int)j->m->steps.size()) { Solid e = cur; dropLoose(e, 0.1); meshSolid(e, mesh, cmp ? 8 : 64); }
      else meshSolid(cur, mesh, cmp ? 8 : 64);
      if (cmp) {
        std::string k = std::to_string(ref.axis) + (ref.inch ? "i" : "m") + std::to_string(ref.c) + "/" + std::to_string(ref.x) + "/" + std::to_string(ref.y) + "/" + std::to_string(ref.z);
        if (pm != mo || pk != k) { placed = mo->placed(ref); placed.build(); pm = mo; pk = k; }
        deviation(mesh, placed, ref.tol, dv, &j->stop);
        if (dv.ok && dv.maxLess < 0 && !j->stop) {
          int st = stepThatCut(*j->run, *j->m, dv.pLess, want);
          if (st >= 0) { dv.lineLess = j->m->steps[st].line; dv.docLess = j->m->steps[st].doc; }
        }
      }
      std::lock_guard<std::mutex> g(j->mu);
      if (j->quit) return;
      if (cmp && (j->stop || gen != j->gen)) continue;
      j->out = std::move(mesh); j->outPos = want; j->outCol = col == 2 && !cmp ? 0 : col; j->dev = dv; j->ready = true;
    }
  }).detach();
}
void Plot::pollMesh() {
  if (!job || !m) return;
  int want = pos > 0 ? std::min(pos, (int)m->steps.size()) : (int)m->steps.size();
  SolidMesh mesh;
  bool got = false;
  {
    std::lock_guard<std::mutex> g(job->mu);
    if (job->want != want) { job->want = want; job->stop = true; job->cv.notify_all(); }
    if (job->ready) { mesh = std::move(job->out); solidPos = job->outPos; meshCol = job->outCol; dev = job->dev; job->ready = false; got = true; }
  }
  if (!got) return;
  glBindBuffer(GL_ARRAY_BUFFER, sVbo);
  glBufferData(GL_ARRAY_BUFFER, mesh.pos.size() * sizeof(float), mesh.pos.data(), GL_DYNAMIC_DRAW);
  glBindBuffer(GL_ARRAY_BUFFER, sNbo);
  glBufferData(GL_ARRAY_BUFFER, mesh.nrm.size(), mesh.nrm.data(), GL_DYNAMIC_DRAW);
  glBindVertexArray(sVao);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sEbo);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.idx.size() * sizeof(uint32_t), mesh.idx.data(), GL_DYNAMIC_DRAW);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  sCount = (int)mesh.idx.size();
  sR = mesh.r; sZ0 = mesh.z0; sZ1 = mesh.z1;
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
  double ext = sR + std::max(std::fabs(sZ0), std::fabs(sZ1)) + std::fabs(xf.L) + 10;
  glUniform1f(glGetUniformLocation(sProg, "uDk"), (float)(1.0 / ext));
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
  glBindVertexArray(sVao);
  glDrawElements(GL_TRIANGLES, sCount, GL_UNSIGNED_INT, nullptr);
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
  for (int i = 0; i < 2; i++) {
    bool on = i ? L.y : L.x;
    if (!on) continue;
    for (int j = 0; j < 2; j++) {
      double val = i ? (j ? L.y1 : L.y0) : (j ? L.x1 : L.x0);
      if (isNil(val)) continue;
      double c = pos(i, val);
      std::string t = std::string(i ? "Y" : "X") + (j ? " maks" : " min");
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
  // kompensert bane (senter av skjærradien)
  if (showComp && !comp.empty()) {
    ImU32 cc = (TH.m & 0x00ffffff) | 0xF0000000;
    for (auto& cp : comp) {
      pl.clear();
      for (size_t k = 0; k < cp.st.size(); k++) {
        int st = cp.st[k];
        if (pos > 0 && st >= pos) break;
        if (st < (int)m->steps.size() && !pass(m->steps[st])) { if (pl.size() >= 2) dl->AddPolyline(pl.data(), (int)pl.size(), cc, ImDrawFlags_None, 1.6f); pl.clear(); continue; }
        const float* q = &cp.p[k * 3];
        pl.push_back(ImVec2(o.x + v.x + (float)((M[0][0] * q[0] + M[0][1] * q[1] + M[0][2] * q[2]) * v.s), o.y + v.y - (float)((M[1][0] * q[0] + M[1][1] * q[1] + M[1][2] * q[2]) * v.s)));
      }
      if (pl.size() >= 2) dl->AddPolyline(pl.data(), (int)pl.size(), cc, ImDrawFlags_None, 1.6f);
    }
  }
  // verktøyposisjon
  if (pos > 0 && pos <= (int)m->steps.size()) {
    const Step& s = m->steps[pos - 1];
    ImVec2 p = S(s.b);
    bool shown = showTool && drawTool(v, dl, o, s, pos - 1);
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

// Verktøyet i gjeldende posisjon: skjæreplaten i ZX-planet, eller omrisset av fres og bor
bool Plot::drawTool(View& v, ImDrawList* dl, ImVec2 o, const Step& s, int si) {
  if (s.ti < 0 || s.ti >= (int)tools.size() || s.ref) return false;
  const ToolDef& d = tools[s.ti];
  float M[2][3];
  mat(v, M);
  const double *q0 = &m->pts[(size_t)s.b * 3];
  double P[3] = {q0[0], q0[1], q0[2]};
  auto S = [&](double x, double y, double z) { return ImVec2(o.x + v.x + (float)((M[0][0] * x + M[0][1] * y + M[0][2] * z) * v.s), o.y + v.y - (float)((M[1][0] * x + M[1][1] * y + M[1][2] * z) * v.s)); };
  ImU32 cut = IM_COL32(236, 190, 70, 190), body = TH.dark ? IM_COL32(150, 162, 178, 120) : IM_COL32(110, 122, 138, 110), ln = TH.dark ? IM_COL32(240, 240, 240, 230) : IM_COL32(30, 36, 44, 230);
  std::vector<ImVec2> pl;
  auto poly = [&](ImU32 fill) {
    if (pl.size() < 3) return;
    double A = 0;  // AddConvexPolyFilled vil ha urviseren for kantutjevning
    for (size_t i = 0; i < pl.size(); i++) { auto &a = pl[i], &b = pl[(i + 1) % pl.size()]; A += a.x * b.y - b.x * a.y; }
    if (A < 0) std::reverse(pl.begin(), pl.end());
    if (std::fabs(A) > 2) dl->AddConvexPolyFilled(pl.data(), (int)pl.size(), fill);
    dl->AddPolyline(pl.data(), (int)pl.size(), ln, ImDrawFlags_Closed, 1.2f);
  };
  if (!s.mill) {
    if (!solid || si >= (int)solid->shapeOf.size() || solid->shapeOf[si] < 0) return false;
    const TurnShape& sh = solid->shapes[solid->shapeOf[si]];
    if (sh.poly.size() < 3) return false;
    double r = std::hypot(P[0], P[1]), ux = r > 1e-6 ? P[0] / r : 1, uy = r > 1e-6 ? P[1] / r : 0;
    if (std::fabs(P[1]) < 1e-6) { ux = P[0] < 0 ? -1 : 1; uy = 0; }
    for (auto& k : sh.poly) pl.push_back(S(P[0] + ux * k[1], P[1] + uy * k[1], P[2] + k[0]));
    poly(cut);
    return true;
  }
  if (!d.round()) return false;
  double ax[3] = {0, 0, 1};
  if (s.hasV) { double l = std::sqrt(s.v[0] * s.v[0] + s.v[1] * s.v[1] + s.v[2] * s.v[2]); if (l > 1e-9) for (int k = 0; k < 3; k++) ax[k] = s.v[k] / l; }
  double N[3] = {M[0][1] * M[1][2] - M[0][2] * M[1][1], M[0][2] * M[1][0] - M[0][0] * M[1][2], M[0][0] * M[1][1] - M[0][1] * M[1][0]};
  double n[3] = {ax[1] * N[2] - ax[2] * N[1], ax[2] * N[0] - ax[0] * N[2], ax[0] * N[1] - ax[1] * N[0]};
  double nl = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
  ToolProfile t = toolProfile(d);
  if (nl < 0.05) {  // sett langs aksen
    ImVec2 c = S(P[0], P[1], P[2]);
    dl->AddCircleFilled(c, (float)(t.R * v.s), cut);
    dl->AddCircle(c, (float)(t.R * v.s), ln, 0, 1.2f);
    return true;
  }
  for (double& x : n) x /= nl;
  auto at = [&](double a, double r) { return S(P[0] + ax[0] * a + n[0] * r, P[1] + ax[1] * a + n[1] * r, P[2] + ax[2] * a + n[2] * r); };
  auto rect = [&](double a0, double a1, double r, ImU32 f) { pl = {at(a0, r), at(a1, r), at(a1, -r), at(a0, -r)}; poly(f); };
  double top = d.out > 0 && d.hd > 0 ? d.out : std::max(t.neckTo, t.len + 2 * t.R);
  rect(t.len, std::max(top, t.len + 0.1), t.neckR > 0 ? t.neckR : t.R * (d.kind == ToolDef::FACE ? 0.6 : 1), body);
  if (d.out > 0 && d.hd > 0) rect(d.out, d.out + d.hd, d.hd / 2, body);
  // omriss av den skjærende delen (konveks)
  std::vector<std::array<double, 2>> pr;
  if (t.ball) { double tm = std::acos(std::max(-1.0, std::min(1.0, (t.ballA - t.ballTop) / t.ballR))); for (int i = 0; i <= 12; i++) pr.push_back({t.ballA - t.ballR * std::cos(tm * i / 12), t.ballR * std::sin(tm * i / 12)}); }
  auto segs = t.cut;
  std::sort(segs.begin(), segs.end(), [](auto& a, auto& b) { return a.a0 < b.a0; });
  for (auto& g : segs) { pr.push_back({g.a0, g.r0}); pr.push_back({g.a1, g.r1}); }
  pl.clear();
  for (auto& k : pr) pl.push_back(at(k[0], k[1]));
  for (size_t i = pr.size(); i-- > 0;) pl.push_back(at(pr[i][0], -pr[i][1]));
  poly(cut);
  return true;
}

void Plot::draw(ImVec2 size) {
  ImGuiIO& io = ImGui::GetIO();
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
        if (!dragMoved && dragBtn == 0 && m && onPick) {  // klikk: nærmeste bane
          float M[2][3];
          mat(v, M);
          double best = 12 * 12; int bi = -1;
          const auto& P = m->pts;
          for (size_t si = 0; si < m->steps.size(); si++) {
            const Step& s = m->steps[si];
            if ((s.t == 0 && !rap) || !pass(s)) continue;
            for (int j = s.a; j <= s.b; j++) {
              float x = v.x + (float)((M[0][0] * P[j * 3] + M[0][1] * P[j * 3 + 1] + M[0][2] * P[j * 3 + 2]) * v.s);
              float y = v.y - (float)((M[1][0] * P[j * 3] + M[1][1] * P[j * 3 + 1] + M[1][2] * P[j * 3 + 2]) * v.s);
              double d2 = (x - mp.x) * (x - mp.x) + (y - mp.y) * (y - mp.y);
              if (d2 < best) { best = d2; bi = (int)si; }
            }
          }
          if (bi >= 0) onPick(bi);
        }
        dragView = -1;
      }
    }
    if (hov && onHover && v.ax != "3D") {
      double a = (mp.x - v.x) / v.s, b = (v.y - mp.y) / v.s;
      std::string na = v.ax == "XY" ? "X" : v.ax == "YZ" ? "Y" : lathe ? "Z" : "X", nb = v.ax == "XY" ? "Y" : v.ax == "YZ" ? "Z" : lathe ? "X" : "Z";
      if (lathe && na == "X") a *= 2;
      if (lathe && nb == "X") b *= 2;
      onHover("Plott: " + na + " " + fmt(a, 3) + "  " + nb + " " + fmt(b, 3));
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) { fitV(v); }
  }
  ImGui::SetCursorScreenPos(ImVec2(o0.x, o0.y + size.y));
}

