// CHL 2026 native - the OpenGL ES 3 renderer (Android). The same drawing calls as the vitaGL renderer
// (platform_vitagl.cpp), done with one small shader: vertex colour x texture, like the Vita's fixed pipeline.
//  - The 2D layer (menus, HUD, text) and the 3D view share one vertex layout (V3c: position, colour bytes, uv), so the
//    game's own arrays go to the GPU as they are, with no conversion.
//  - Geometry that never changes (rink, crowd, nets, apartment) lives in its own GPU buffer, sent once.
//  - The picture is the game's 960 x 544 layout drawn at the screen's full resolution (1920 x 1080 on a 1080p
//    handheld: every edge, line and texture is drawn twice as fine), 4x MSAA.
#include "platform.h"
#include "canvas.h"
#include "gles_plat.h"
#include "pack.h"
#include "font_atlas.h"
#ifdef __ANDROID__
#include <GLES3/gl3.h>
#else
#include "gles_min.h"   // (the PC check: the few GL ES declarations it needs, written out)
#endif
#include <zlib.h>
#include <map>
#include <vector>
#include <cstring>
#include <cstdio>
#include <algorithm>

static GLuint g_prog = 0, g_font = 0, g_tex3d[10] = {0}, g_vbo = 0;
static GLint u_m = -1, u_tex = -1, u_use = -1, u_grade = -1;
static int g_mode = -1, g_winW = 960, g_winH = 544, g_vx = 0, g_vy = 0, g_vw = 960, g_vh = 544;
static size_t g_ring = 0; static const size_t RING = 16u << 20;   // the streaming buffer: draws are appended, renewed when full
static std::vector<V3c> g_tmp;
static const GLuint A_P = 0, A_C = 1, A_T = 2;

// THE LOOK (3D only, uGrade 1; menus and the HUD are drawn as they are): what a TV broadcast does to a hockey picture -
//  - depth: the far end of the arena a little hazy (the air of a big building), so the play stands out in front of it;
//  - a filmic grade: a gentle S-curve (deeper darks, highlights that roll off instead of clipping), a touch more
//    colour, the shadows a shade cooler and the lights a shade warmer.
static const char *VS = "#version 300 es\n"
  "layout(location = 0) in vec3 aP; layout(location = 1) in vec4 aC; layout(location = 2) in vec2 aT;\n"
  "uniform mat4 uM; out vec4 vC; out vec2 vT; out float vD;\n"
  "void main() { vC = aC; vT = aT; gl_Position = uM * vec4(aP, 1.0); vD = gl_Position.w; }\n";
static const char *FS = "#version 300 es\nprecision mediump float;\n"
  "in vec4 vC; in vec2 vT; in float vD; uniform sampler2D uTex; uniform float uUse; uniform float uGrade; out vec4 o;\n"
  "void main() { vec4 c = uUse > 0.5 ? vC * texture(uTex, vT) : vC;\n"
  "  if (uGrade > 0.5) { vec3 x = c.rgb;\n"
  "    float l = dot(x, vec3(0.299, 0.587, 0.114)); x = mix(vec3(l), x, 1.1);\n"                              // (a touch more colour)
  "    x = clamp(x, 0.0, 1.0); x = mix(x, x * x * (3.0 - 2.0 * x), 0.32 * (1.0 - smoothstep(0.55, 0.9, l)));\n" // (the S-curve, in the darks and middle only: the ice keeps its detail)
  "    x = x * (1.0 - 0.07 * smoothstep(0.7, 1.0, l));\n"                                                         // (the brightest whites rolled off a little, not clipped)
  "    x *= mix(vec3(0.965, 0.985, 1.035), vec3(1.025, 1.0, 0.97), smoothstep(0.25, 0.85, l));\n"              // (cool shadows, warm lights)
  "    float f = smoothstep(110.0, 340.0, vD) * 0.28; x = mix(x, vec3(0.50, 0.56, 0.66), f);\n"                 // (the far end in the haze)
  "    c.rgb = x; }\n"
  "  o = c; }\n";

static GLuint compile(GLenum t, const char *src) {
  GLuint s = glCreateShader(t); glShaderSource(s, 1, &src, nullptr); glCompileShader(s); GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) { char log[1024] = {0}; glGetShaderInfoLog(s, sizeof log - 1, nullptr, log); plat_log(std::string("shader: ") + log); }
  return s; }
static void texParams() {
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT); }
static void loadFont() {
  { int w = 0, h = 0; std::vector<unsigned char> px;   // (the data pack's sharper font: the same letters in the same places, twice the size)
    if (packImage("font.png", w, h, px) && w == FONT_W * 2 && h == FONT_H * 2) { glGenTextures(1, &g_font); glBindTexture(GL_TEXTURE_2D, g_font); texParams();
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); return; } }
  std::vector<unsigned char> a((size_t)FONT_W * FONT_H); uLongf len = (uLongf)a.size();
  if (uncompress(a.data(), &len, FONT_Z, FONT_Z_LEN) != Z_OK) return;
  std::vector<unsigned char> rgba(a.size() * 4);
  for (size_t i = 0; i < a.size(); i++) { rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255; rgba[i * 4 + 3] = a[i]; }
  glGenTextures(1, &g_font); glBindTexture(GL_TEXTURE_2D, g_font); texParams();
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, FONT_W, FONT_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data()); }

// the textures the game sent, kept here too: when Android takes the GL context away (the app goes to the background)
// they are sent again by themselves
struct TexKeep { int w = 0, h = 0; std::vector<unsigned char> px; }; static TexKeep g_keep[10];
bool gles_init() {
  GLuint vs = compile(GL_VERTEX_SHADER, VS), fs = compile(GL_FRAGMENT_SHADER, FS);
  g_prog = glCreateProgram(); glAttachShader(g_prog, vs); glAttachShader(g_prog, fs);
  glBindAttribLocation(g_prog, A_P, "aP"); glBindAttribLocation(g_prog, A_C, "aC"); glBindAttribLocation(g_prog, A_T, "aT");
  glLinkProgram(g_prog); GLint ok = 0; glGetProgramiv(g_prog, GL_LINK_STATUS, &ok);
  if (!ok) { char log[1024] = {0}; glGetProgramInfoLog(g_prog, sizeof log - 1, nullptr, log); plat_log(std::string("link: ") + log); return false; }
  glUseProgram(g_prog); u_m = glGetUniformLocation(g_prog, "uM"); u_tex = glGetUniformLocation(g_prog, "uTex"); u_use = glGetUniformLocation(g_prog, "uUse"); u_grade = glGetUniformLocation(g_prog, "uGrade");
  glUniform1i(u_tex, 0); glActiveTexture(GL_TEXTURE0);
  glGenBuffers(1, &g_vbo); glBindBuffer(GL_ARRAY_BUFFER, g_vbo); glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)RING, nullptr, GL_STREAM_DRAW); g_ring = 0;
  glEnableVertexAttribArray(A_P); glEnableVertexAttribArray(A_C);
  glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDisable(GL_CULL_FACE);
  loadFont();
  for (int i = 0; i < 10; i++) if (g_keep[i].w) { TexKeep k = g_keep[i]; plat_tex(i, k.w, k.h, k.px.data()); }
  g_mode = -1; return true; }
struct StaticBuf { GLuint vbo = 0; int n = -1; uint32_t ver = 0; const void *data = nullptr; unsigned used = 0; };
static std::map<const void *, StaticBuf> g_static; static unsigned g_frame = 0;
void gles_lost() { g_prog = 0; g_font = 0; g_vbo = 0; for (GLuint &t : g_tex3d) t = 0; g_static.clear(); g_mode = -1; }
void gles_view(int w, int h) {
  g_winW = w; g_winH = h; const float s = std::min(w / 960.f, h / 544.f);
  g_vw = (int)(960 * s + .5f); g_vh = (int)(544 * s + .5f); g_vx = (w - g_vw) / 2; g_vy = (h - g_vh) / 2; }
void plat_clip3d(float x, float y, float w, float h) {
  if (w <= 0 || h <= 0) { glScissor(g_vx, g_vy, g_vw, g_vh); return; }
  const float s = g_vw / 960.f; int x0 = g_vx + (int)(x * s), y0 = g_vy + (int)((544 - y - h) * s); glScissor(x0, y0, std::max(1, (int)(w * s)), std::max(1, (int)(h * s))); }
void gles_to_game(float wx, float wy, float &gx, float &gy) { gx = (wx - g_vx) * 960.f / g_vw; gy = (wy - g_vy) * 544.f / g_vh; }

// ---- drawing
static void pointers(size_t off) {   // the bound buffer's layout (V3c), starting at off bytes
  glVertexAttribPointer(A_P, 3, GL_FLOAT, GL_FALSE, sizeof(V3c), (const void *)(off));
  glVertexAttribPointer(A_C, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(V3c), (const void *)(off + 12));
  glVertexAttribPointer(A_T, 2, GL_FLOAT, GL_FALSE, sizeof(V3c), (const void *)(off + 16)); }
static void useTex(GLuint t) {
  if (t) { glBindTexture(GL_TEXTURE_2D, t); glEnableVertexAttribArray(A_T); glUniform1f(u_use, 1); }
  else { glDisableVertexAttribArray(A_T); glVertexAttrib2f(A_T, 0, 0); glUniform1f(u_use, 0); } }
// n vertices into the streaming buffer, drawn
static void stream(const V3c *v, int n) {
  if (n <= 0 || !g_prog) return; const size_t bytes = (size_t)n * sizeof(V3c);
  glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
  if (bytes > RING) { for (int at = 0; at < n; at += 300000) stream(v + at, std::min(300000, n - at)); return; }
  if (g_ring + bytes > RING) { glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)RING, nullptr, GL_STREAM_DRAW); g_ring = 0; }   // (a fresh buffer: the GPU keeps the old one until it's done)
  glBufferSubData(GL_ARRAY_BUFFER, (GLintptr)g_ring, (GLsizeiptr)bytes, v); pointers(g_ring); glDrawArrays(GL_TRIANGLES, 0, n);
  g_ring += (bytes + 63) & ~(size_t)63; }
static void mode2D() {
  if (g_mode == 0) return; g_mode = 0;
  glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glUniform1f(u_grade, 0);
  const float o[16] = {2.f / 960, 0, 0, 0, 0, -2.f / 544, 0, 0, 0, 0, -1, 0, -1, 1, 0, 1}; glUniformMatrix4fv(u_m, 1, GL_FALSE, o); }
static inline V3c vx(float x, float y, uint32_t c, float u = 0, float v = 0) { V3c q; q.x = x; q.y = y; q.z = 0; q.c = c; q.u = u; q.v = v; return q; }
void plat_tris(const float *p, const uint32_t *c, int n, float ox, float oy, float k) {
  n -= n % 3; if (n <= 0 || !g_prog) return; mode2D(); useTex(0);
  g_tmp.resize(n); for (int i = 0; i < n; i++) g_tmp[i] = vx(p[i * 2] * k + ox, p[i * 2 + 1] * k + oy, c[i]);
  stream(g_tmp.data(), n); }
void plat_glyphs(const float *g, int n, uint32_t col, float ox, float oy, float k) {
  if (!g_font || n <= 0) return; mode2D(); useTex(g_font); g_tmp.resize((size_t)n * 6);
  for (int i = 0; i < n; i++, g += 7) {
    float x0 = g[0] * k + ox, y0 = g[1] * k + oy, s = g[6] * k, x1 = x0 + g[4] * s, y1 = y0 + g[5] * s;
    float u0 = g[2] / FONT_W, v0 = g[3] / FONT_H, u1 = (g[2] + g[4]) / FONT_W, v1 = (g[3] + g[5]) / FONT_H; V3c *o = &g_tmp[(size_t)i * 6];
    o[0] = vx(x0, y0, col, u0, v0); o[1] = vx(x1, y0, col, u1, v0); o[2] = vx(x1, y1, col, u1, v1); o[3] = o[0]; o[4] = o[2]; o[5] = vx(x0, y1, col, u0, v1); }
  stream(g_tmp.data(), n * 6); }
void plat_glyph_quads(const float *q, int n, uint32_t col) {
  if (!g_font || n <= 0) return; mode2D(); useTex(g_font); g_tmp.resize((size_t)n * 6);
  for (int i = 0; i < n; i++, q += 12) {
    float u0 = q[8] / FONT_W, v0 = q[9] / FONT_H, u1 = q[10] / FONT_W, v1 = q[11] / FONT_H; V3c *o = &g_tmp[(size_t)i * 6];
    o[0] = vx(q[0], q[1], col, u0, v0); o[1] = vx(q[2], q[3], col, u1, v0); o[2] = vx(q[4], q[5], col, u1, v1); o[3] = o[0]; o[4] = o[2]; o[5] = vx(q[6], q[7], col, u0, v1); }
  stream(g_tmp.data(), n * 6); }
void plat_tex_tris(const float *q, const uint32_t *c, int n, int tex, float ox, float oy, float k) {
  n -= n % 3; if (n <= 0 || tex < 0 || tex >= 10 || !g_tex3d[tex]) return; mode2D(); useTex(g_tex3d[tex]);
  g_tmp.resize(n); for (int i = 0; i < n; i++) g_tmp[i] = vx(q[i * 4] * k + ox, q[i * 4 + 1] * k + oy, c[i], q[i * 4 + 2], q[i * 4 + 3]);
  stream(g_tmp.data(), n); }
bool plat_gpu3d() { return true; }
void plat_tex(int slot, int w, int h, const unsigned char *rgba) {
  if (slot < 0 || slot >= 10 || !rgba) return;
  TexKeep &K = g_keep[slot]; if (K.px.data() != rgba) { K.w = w; K.h = h; K.px.assign(rgba, rgba + (size_t)w * h * 4); }
  if (!g_prog) return;
  if (!g_tex3d[slot]) glGenTextures(1, &g_tex3d[slot]);
  glBindTexture(GL_TEXTURE_2D, g_tex3d[slot]); texParams();
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
  if (slot >= 8) { glGenerateMipmap(GL_TEXTURE_2D); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); } }   // (the sculpted heads' skin: mip-mapped, it's seen from a few pixels to a full screen)
// the state for a 3D draw (mode: see platform.h)
static void begin3d(const float *m16, int mode, int tex) {
  g_mode = 1; glUniformMatrix4fv(u_m, 1, GL_FALSE, m16); glUniform1f(u_grade, mode == 3 || mode == 4 ? 0.f : 1.f);   // (the shadows and the added light aren't graded: they blend onto what is)
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(mode == 0 ? GL_TRUE : GL_FALSE);
  useTex(tex >= 0 && tex < 10 ? g_tex3d[tex] : 0);
  if (mode == 3) glBlendEquation(GL_MIN);                 // shadows: the darker of the two, so overlaps never add up
  if (mode == 4) glBlendFunc(GL_SRC_ALPHA, GL_ONE); }      // light: added on (glows, flashes)
static void end3d(int mode) { if (mode == 3) glBlendEquation(GL_FUNC_ADD); if (mode == 4) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
void plat_draw3d(const float *m16, const V3c *v, int n, int mode, int tex) {
  n -= n % 3; if (n <= 0 || !g_prog) return; begin3d(m16, mode, tex); stream(v, n); end3d(mode); }
// key: the cache (stable for the life of the game). Batches not drawn for ~10 s are freed, so this can never grow
void plat_draw3d_static(const float *m16, const void *key, const V3c *v, int n, int mode, int tex, uint32_t ver) {
  n -= n % 3; if (n <= 0 || !g_prog) return;
  StaticBuf &S = g_static[key]; S.used = g_frame;
  if (!S.vbo) glGenBuffers(1, &S.vbo);
  glBindBuffer(GL_ARRAY_BUFFER, S.vbo);
  if (S.n != n || S.ver != ver || S.data != (const void *)v) { S.n = n; S.ver = ver; S.data = v; glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)n * sizeof(V3c)), v, GL_STATIC_DRAW); }
  begin3d(m16, mode, tex); pointers(0); glDrawArrays(GL_TRIANGLES, 0, n); end3d(mode); }
void plat_draw3d_free(const void *key) { auto it = g_static.find(key); if (it == g_static.end()) return; if (it->second.vbo && g_prog) glDeleteBuffers(1, &it->second.vbo); g_static.erase(it); }
void gles_tick() {
  if (++g_frame % 300) return;
  for (auto it = g_static.begin(); it != g_static.end();) { if (g_frame - it->second.used > 600) { if (it->second.vbo && g_prog) glDeleteBuffers(1, &it->second.vbo); it = g_static.erase(it); } else ++it; } }
// a new frame: the whole window cleared (the bars black), then the game's picture area
void gles_begin(unsigned clear) {
  glViewport(0, 0, g_winW, g_winH); glDisable(GL_SCISSOR_TEST); glClearColor(0, 0, 0, 1); glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glViewport(g_vx, g_vy, g_vw, g_vh); glEnable(GL_SCISSOR_TEST); glScissor(g_vx, g_vy, g_vw, g_vh);
  glClearColor((clear & 255) / 255.f, ((clear >> 8) & 255) / 255.f, ((clear >> 16) & 255) / 255.f, 1); glClear(GL_COLOR_BUFFER_BIT);
  if (g_prog) glUseProgram(g_prog); g_mode = -1; mode2D(); }
