#include <map>
#include <chrono>
#include <cctype>
// CHL 2026 native - the 3D view (first pass): a perspective broadcast camera behind the play, and the arena,
// nets, puck, skaters, goalies and the ref as low-poly lit models. Everything is projected here and drawn as
// flat-shaded triangles, back to front (no depth buffer on vita2d). The game itself is unchanged: same world
// (feet, x along the rink, y across, z up), same physics. SELECT switches between this and the classic view.
#include "game.h"
#include "emblem.h"
#include "logos.h"
#include "pack.h"
#include "sk_int.h"
#include "menu.h"
#include <functional>
#include <cstdlib>

#include "tex_uv.h"
#include "tex_player.h"
#include "tex_arena.h"
#include <zlib.h>
bool g_view3d = true;
bool g_texOn = true;      // TEXTURES (settings): off = the plain shaded look, in case a Vita shows them wrongly
bool g_camHigh = false;   // CAMERA HIGH: the overhead view (attack straight up the screen); LOW: the broadcast view
int g_camMode = 0;        // the camera (settings): 0 BROADCAST - close behind the play, the players big (the default); 1 CLASSIC - the old low camera, further back; 2 HIGH (g_camHigh)
// how much detail a size on screen gets: the broadcast camera is closer, so everyone comes out bigger and would get the
// finer meshes - the frame cost twice what it did. There the detail goes by about .6 of the size (set with the camera):
// about the old camera's cost, and still finer than before on screen
static double g_detK = 1;

// ---------------------------------------------------------------- the camera
// single precision: the Vita's CPU does floats far faster than doubles, and every triangle goes through these
struct V3 { float x, y, z; V3() : x(0), y(0), z(0) {} V3(double a, double b, double c) : x((float)a), y((float)b), z((float)c) {} };
static inline V3 operator+(V3 a, V3 b) { V3 o; o.x = a.x + b.x; o.y = a.y + b.y; o.z = a.z + b.z; return o; }
static inline V3 operator-(V3 a, V3 b) { V3 o; o.x = a.x - b.x; o.y = a.y - b.y; o.z = a.z - b.z; return o; }
static inline V3 operator*(V3 a, double k) { float f = (float)k; V3 o; o.x = a.x * f; o.y = a.y * f; o.z = a.z * f; return o; }
static inline double dot(V3 a, V3 b) { return (double)(a.x * b.x + a.y * b.y + a.z * b.z); }
static inline V3 cross(V3 a, V3 b) { V3 o; o.x = a.y * b.z - a.z * b.y; o.y = a.z * b.x - a.x * b.z; o.z = a.x * b.y - a.y * b.x; return o; }
static inline V3 norm(V3 a) { float l = std::sqrt(dot(a, a)); return l > 1e-9f ? a * (1 / l) : V3{0, 0, 1}; }
static struct { V3 e, f, r, u; double F, sx, sy; } C3;
static const double NEARZ = 4.0;   // the camera never gets closer than this; a larger near plane keeps depth precise far away (no flicker)
static bool onTeamU() { if (!SK || !SK->user) return false; for (Skater *q : SK->T[0].on) if (q == SK->user) return true; return false; }
static void cam3Update() {
  // our own follow: the puck (or whoever has it), a little ahead of it, smoothed; ends kept in view
  static double fx = RK.L / 2, fy = RK.cy; static const Game *last = nullptr;
  double tx = RK.L / 2, ty = RK.cy;
  if (SK) { const Puck &P = SK->puck; tx = P.x + (P.owner ? std::cos(P.owner->ang) * 6 : 0); ty = P.y; if (SK->phase == PH_PREVIEW || SK->phase == PH_INTRO) tx = RK.L / 2; }
  static bool lastHigh = false; bool hi = g_camHigh;
#ifdef HOST_BUILD
  if (getenv("CHL_CAMHI")) hi = true;
  if (getenv("CHL_CAMMODE")) g_camMode = atoi(getenv("CHL_CAMMODE"));   // (tests: 0 broadcast, 1 classic)
#endif
  // HIGH: straight down over the play, the full width of the ice (both benches) in view; it runs right to each end,
  // so in your own zone your net sits at the bottom of the screen and in theirs at the top.
  // LOW: the NHL low camera - up above the end, about 40 degrees down; in your own zone it backs up over the end
  // boards so your net is near the bottom of the screen, in theirs the net and end boards fill the top.
  if (hi) { tx = clamp(tx + 1, 21, RK.L - 21); ty = RK.cy + (ty - RK.cy) * .15; }
  else if (g_camMode == 1) { tx = clamp(tx - 6, 12, RK.L - 32); ty = RK.cy + (ty - RK.cy) * .3; }
  else { tx = clamp(tx - 4, 22, RK.L - 30); ty = RK.cy + (ty - RK.cy) * .55; }   // (broadcast: closer, so it follows the puck across the ice more)
  // heading for the bench (the CPU taking you there, or you skating there tired): the view eases toward the bench and
  // lifts a little so the green circle is easy to see, then eases back as you return to the play
  static double bk = 0; { double want = 0;
    if (SK && SK->user && !SK->drill && onTeamU()) { const Skater *u = SK->user; BenchSpot B = skBench(); double dx = B.x - u->x, dy = B.y - u->y, d = hyp(dx, dy);
      if (SK->benchRun) want = 1; else if (skBenchOpen() && d < 45 && (u->vx * dx + u->vy * dy) / std::max(1.0, d) > 6) want = 1; }
    bk += (want - bk) * (want > bk ? .035 : .025);
    if (bk > .002) { BenchSpot B = skBench(); double k = bk * bk * (3 - 2 * bk); tx += (B.x - (hi ? 0 : 4) - tx) * k * .6; ty += (RK.cy + (B.y - RK.cy) * (hi ? .55 : .7) - ty) * k; } }
  static int lastMode = -1;
  if (last != SK || lastHigh != hi || lastMode != g_camMode) { fx = tx; fy = ty; last = SK; lastHigh = hi; lastMode = g_camMode; } else { fx += (tx - fx) * .09; fy += (ty - fy) * (hi ? .08 : g_camMode == 0 ? .075 : .06); }
  double cx = fx, cy = fy;
  V3 t;
  if (hi) { C3.e = {cx - 13, cy, 84}; t = {cx, cy, 0}; }             // overhead, tipped just a little toward the attack
  else if (g_camMode == 1) { C3.e = {cx - 56, cy, 50}; t = {cx + 8, cy, 0}; }
  // BROADCAST: lower than the classic camera (30 degrees down, not 38) and nearer two thirds as far away - the players
  // a good deal bigger, the far boards, glass and crowd across the top of the picture the way TV shows it - and it
  // leans a little toward the middle of the ice when the play is along the boards (the near boards stay out of the way)
  else { C3.e = {cx - 38, RK.cy + (cy - RK.cy) * .8, 26}; t = {cx + 7, cy, 0}; }
  if (bk > .002) { double k = bk * bk * (3 - 2 * bk); C3.e.z += (float)(hi ? 10 * k : 9 * k); if (!hi) C3.e.x -= (float)(7 * k); }
  // a goal: the camera comes down and in on the scorer while he celebrates, then eases back for the faceoff
  { static double gk = 0; static V3 ge, gt; bool on = false;
    if (SK && SK->phase == PH_GOAL && SK->hasCel && SK->cel.sc) { for (Skater *q : skAll()) if (q == SK->cel.sc) on = true; }
    if (on) { const Skater *q = SK->cel.sc; double sg = tdir(SK->cel.team), sy = q->y < RK.cy ? 1 : -1;
      V3 e2 = {clamp(q->x - sg * 19, 6.0, RK.L - 6.0), clamp(q->y + sy * 9, 5.0, RK.Wd - 5.0), 8.5}, t2 = {q->x, q->y, 3.6};
      if (gk <= 0) { ge = e2; gt = t2; } else { ge = ge + (e2 - ge) * .12; gt = gt + (t2 - gt) * .2; } }
    gk = clamp(gk + (on ? .05 : -.07), 0, 1);
    if (gk > 0) { double k = gk * gk * (3 - 2 * gk); C3.e = C3.e + (ge - C3.e) * k; t = t + (gt - t) * k; } }
#if defined(HOST_BUILD) || defined(CHL_GODOT)
  if (const char *cs = getenv("CHL_CAM")) { double v[6]; if (sscanf(cs, "%lf,%lf,%lf,%lf,%lf,%lf", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) == 6) { C3.e = {v[0], v[1], v[2]}; t = {v[3], v[4], v[5]}; } }   // tests: a close-up camera
  if (const char *cs = getenv("CHL_CAMSK")) { int i = 0; double dx = 10, dy = -10, dz = 6; sscanf(cs, "%d,%lf,%lf,%lf", &i, &dx, &dy, &dz); auto all = skAll(); if (SK && i < (int)all.size()) { Skater *q = all[i]; C3.e = {q->x + dx, q->y + dy, dz}; t = {q->x, q->y, getenv("CHL_CAMSKZ") ? atof(getenv("CHL_CAMSKZ")) : 3.4}; } }   // tests: close on one skater
  if (const char *cs = getenv("CHL_CAMG")) { int ti = 1; double dx = -14, dy = 0, dz = 4.5, tz = 4, ty = 0, tx = 0; sscanf(cs, "%d,%lf,%lf,%lf,%lf,%lf,%lf", &ti, &dx, &dy, &dz, &tz, &ty, &tx); if (SK) { const Goalie &q = SK->T[ti & 1].g; C3.e = {q.x + dx, q.y + dy, dz}; t = {q.x + tx, q.y + ty, tz}; } }   // tests: on a goalie
  if (getenv("CHL_CAMSK") && SK && SK->user) { const Skater *q = SK->user; double ox = atof(getenv("CHL_CAMSK")); C3.e = {q->x + ox, q->y - 19, 6.5}; t = {q->x + 2, q->y, 2.8}; }   // tests: close on your skater
  if (const char *cs = getenv("CHL_CAMU")) { double dx = 8, dy = 0, dz = 4, tz = 3; sscanf(cs, "%lf,%lf,%lf,%lf", &dx, &dy, &dz, &tz); if (SK && SK->user) { const Skater *q = SK->user; C3.e = {q->x + dx, q->y + dy, dz}; t = {q->x, q->y, tz}; } }   // tests: close on your skater, from (dx, dy)
  if (getenv("CHL_CAMNEAR") && SK) { const Puck &P = SK->puck; double ox = atof(getenv("CHL_CAMNEAR")); C3.e = {P.x + ox, P.y - 16, 8}; t = {P.x, P.y, 2.5}; }   // tests: close on the puck
#endif
  g_detK = (!hi && g_camMode == 0) ? .6 : 1;
  C3.f = norm(t - C3.e); C3.r = norm(cross({0, 0, 1}, C3.f)); C3.u = cross(C3.f, C3.r);
  C3.F = W * .9; C3.sx = W / 2; C3.sy = H * .5 + .05 * U;
#ifdef HOST_BUILD
  if (getenv("CHL_ZOOM")) C3.F *= atof(getenv("CHL_ZOOM"));   // tests: a long lens for close-ups
#endif
}
static inline V3 toCam(V3 p) { V3 v = p - C3.e; return {dot(v, C3.r), dot(v, C3.u), dot(v, C3.f)}; }
static inline Pt camProj(V3 c) { return {C3.sx + c.x / c.z * C3.F, C3.sy - c.y / c.z * C3.F}; }
#ifdef HOST_BUILD
bool g_hideGoalies = false, g_noUpdate = false;   // tests (the hitbox audit): draw the scene without the goalies / draw without stepping the game
void sk3Ray(double px, double py, double o[3], double dir[3]) { V3 d = norm(C3.f + C3.r * ((px - C3.sx) / C3.F) + C3.u * (-(py - C3.sy) / C3.F)); o[0] = C3.e.x; o[1] = C3.e.y; o[2] = C3.e.z; dir[0] = d.x; dir[1] = d.y; dir[2] = d.z; }
#endif
Pt sk3Proj(double x, double y, double z) { V3 c = toCam({x, y, z}); if (c.z < NEARZ) c.z = NEARZ; return camProj(c); }
double sk3Scale(double x, double y, double z) { V3 c = toCam({x, y, z}); return C3.F / std::max(NEARZ, (double)c.z); }

// ---------------------------------------------------------------- the triangle queue
struct Tri3 { float x[3], y[3]; uint32_t c; float od, td; };
static std::vector<Tri3> Q;          // sorted (back to front)
static double g_objDepth = 0;         // the object being built: its triangles sort together
#ifdef HOST_BUILD
// (tools: the goalie's gear captured as triangles for the Godot build - sk3GoalieDump. Colours raw, unlit; the baked
// shading in the alpha)
struct CapTri { V3 p[3]; uint32_t c[3]; V3 n; int part; };
static std::vector<CapTri> *g_cap = nullptr; static int g_capPart = 0, g_capMask = 0;
#define CAPPART(n) (g_capPart = (n))
#else
#define CAPPART(n) ((void)0)
#endif
static const V3 LIGHT = norm({-.35, .45, 1});
static V3 g_half = {0, 0, 1};   // the sheen's half vector (set per frame)
static Col litColAvg(uint32_t a, uint32_t b, uint32_t c) {
  auto ch = [&](int sh) { return (float)((((a >> sh) & 255) + ((b >> sh) & 255) + ((c >> sh) & 255)) / 3.0); };
  return Col(ch(0), ch(8), ch(16), ch(24) / 255.f);
}
static uint32_t litCol(Col c, V3 n, double a) {
#ifdef HOST_BUILD
  if (g_cap) return Col(c.r, c.g, c.b, (float)(c.a * a)).pack();
#endif
  // a key light from above, a fill from the camera's side (so faces toward us never go muddy), a touch of sheen
  double key = std::max(0.0, dot(n, LIGHT)), fill = std::max(0.0, -dot(n, C3.f)), k = .5 + .38 * key + .3 * fill;
  double hv = std::max(0.0, dot(n, g_half)), h2 = hv * hv, h4 = h2 * h2, h8 = h4 * h4, sh = h8 * h4 * .35;
  Col o(std::min(255.0, c.r * k + 255 * sh), std::min(255.0, c.g * k + 255 * sh), std::min(255.0, c.b * k + 255 * sh), c.a * a); return o.pack();
}
// GPU path (vitaGL): world-space triangles by pass; the see-through ones are sorted back to front
static bool g_gpu = false;
static std::vector<V3c> GB[6];                       // 0 solid (arena), 1 painted on the ice, 2 reflections under the ice, 3 solid (people: their own texture),
                                                     // 4 pictures on people (numbers, crests, faces: see-through round the edges, so drawn after the solids without writing depth)
static int g_buf = 0;                                // where solid shapes go: 0 the arena, 3 people
static bool g_tex = false;                           // textures are loaded and switched on this frame
static bool g_refl = false;                          // what's being built shows in the ice (GPU path)
static bool g_keep = false;                          // building cached geometry: keep every face (no culling)
#include "natworld.h"
NatWorld g_natW;
#ifdef CHL_GODOT
bool g_natOn = true;                                 // (the Godot app draws the players itself: natworld.h)
#else
bool g_natOn = false;
#endif
static NatSk *g_natSk = nullptr;                     // the skater whose pose is being written down
static bool g_natPort = false;                       // (the menus' hero for the Godot app: a pose written down with no game round it)
static void natV(float *o, V3 v) { o[0] = v.x; o[1] = v.y; o[2] = v.z; }
struct ATri { V3c v[3]; float d; }; static std::vector<ATri> GA;
static const int HEAD_TEX = 8, HEAD_OVER = 9;   // the sculpted heads' texture slots (head3d.inc)
static std::vector<V3c> GL_HEAD, GL_HEADO;      // this frame's heads (solid, the skin texture) and what's over them (beards, brows: see-through)
static std::vector<V3c> GL_ADD, GL_POST, GL_LOGO[2], GL_ICELOGO[2];   // (logos: [0] the sharp copy, texture 4; [1] the small one, texture 5)   // (GL_LOGO: your own team logos, from their own texture)
            // light: glows added on top (lamps, flashes, glare); the last touch over the whole picture (the vignette)
// every vertex carries a texture coordinate; plain shapes point at a white patch (the same spot in both atlases)
static const float WU = (TP_WHITE.u0 + TP_WHITE.u1) / 2, WV = (TP_WHITE.v0 + TP_WHITE.v1) / 2;
static inline V3c vc(V3 p, uint32_t c) { V3c o; o.x = (float)p.x; o.y = (float)p.y; o.z = (float)p.z; o.c = c; o.u = WU; o.v = WV; return o; }
static inline V3c vt(V3 p, uint32_t c, float u, float v) { V3c o; o.x = (float)p.x; o.y = (float)p.y; o.z = (float)p.z; o.c = c; o.u = u; o.v = v; return o; }
// the textures: two atlases drawn by tools/make_textures.py and built into the app (zlib). The arena's is used as it is;
// the people's is kept at three sizes and the one that suits how big the players are on screen is used each frame
// (hand-made mip levels: far players would shimmer with the full-size one)
static int g_plod = 0;
// the crowd in the teams' colours: the fans' shirts, caps, scarves and signs are grey in the atlas and marked (alpha
// 254 the home jersey, 253 the home team's second colour, 252 the visitors); painted here when the teams change
static std::vector<unsigned char> g_arenaTex; static uint32_t g_crowdKey = 1; static int g_aW = TEXA_W, g_aH = TEXA_H;   // (the arena atlas as loaded: built in, or the pack's sharper one)
static void crowdTint(Col hm, Col hs, Col aw) {
  if (g_arenaTex.empty()) return; std::vector<unsigned char> a = g_arenaTex; const Col T[4] = {hm, hm, hs, aw};
  const int gp = 6 * g_aW / TEXA_W;
  for (const TexR *R : {&TA_CROWD, &TA_UPPER}) { int x0 = std::max(0, (int)(R->u0 * g_aW) - gp), x1 = std::min(g_aW, (int)(R->u1 * g_aW) + gp), y0 = std::max(0, (int)(R->v0 * g_aH) - gp), y1 = std::min(g_aH, (int)(R->v1 * g_aH) + gp);
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { unsigned char *q = &a[((size_t)y * g_aW + x) * 4]; int c = 255 - q[3]; if (c < 1 || c > 3) continue;
      float g = (q[0] + q[1] + q[2]) / (3 * 200.f); const Col &t = T[c]; float lift = t.r + t.g + t.b < 90 ? 22.f * g : 0;   // (black shirts: a little sheen, or they'd vanish)
      q[0] = (unsigned char)std::min(255.f, t.r * g + lift); q[1] = (unsigned char)std::min(255.f, t.g * g + lift); q[2] = (unsigned char)std::min(255.f, t.b * g + lift); q[3] = 255; } }
  for (size_t i = 3; i < a.size(); i += 4) if (a[i] >= 252 && a[i] < 255) a[i] = 255;
  plat_tex(0, g_aW, g_aH, a.data());
}
static void crowdColours() {   // (each frame: cheap unless the teams have changed)
  Col hm = SK ? SK->T[SK->homeTi].col : hex("#2563eb"), hs = SK ? SK->T[SK->homeTi].stripe : hex("#f8fafc"), aw = SK ? SK->T[1 - SK->homeTi].col : hex("#dc2626");
  uint32_t k = hm.pack() * 2654435761u ^ hs.pack() * 40503u ^ aw.pack(); if (k == g_crowdKey) return; g_crowdKey = k; crowdTint(hm, hs, aw); }
extern bool g_hq; static bool headLoad();
static void texInit() {
  static bool done = false; if (done) return; done = true;
  if (g_hq) headLoad();   // (the sculpted head's pictures with the rest: decoding them mid-game would stall a frame)
  // (the data pack's sharper atlases - the same pictures in the same places at twice the size - when it has them)
  std::vector<unsigned char> a; int pw = 0, ph = 0; uLongf len = 0;
  if (packImage("arena.png", pw, ph, a) && pw == TEXA_W * 2 && ph == TEXA_H * 2) { g_aW = pw; g_aH = ph; }
  else { a.resize((size_t)TEXA_W * TEXA_H * 4); len = (uLongf)a.size(); if (uncompress(a.data(), &len, TEXA_Z, TEXA_Z_LEN) != Z_OK) return; g_aW = TEXA_W; g_aH = TEXA_H; }
  g_arenaTex = a; g_crowdKey = 1; crowdColours();
  customLogosInit();
  int w = TEXP_W, h = TEXP_H;
  if (packImage("player.png", pw, ph, a) && pw == TEXP_W * 2 && ph == TEXP_H * 2) { w = pw; h = ph; }
  else { a.resize((size_t)TEXP_W * TEXP_H * 4); len = (uLongf)a.size(); if (uncompress(a.data(), &len, TEXP_Z, TEXP_Z_LEN) != Z_OK) return; }
  plat_tex(1, w, h, a.data());
  for (int lv = 2; lv <= 3; lv++) { int w2 = w / 2, h2 = h / 2; std::vector<unsigned char> b((size_t)w2 * h2 * 4);
    for (int y = 0; y < h2; y++) for (int x = 0; x < w2; x++) { float acc[4] = {0, 0, 0, 0};   // (colour weighted by alpha, so see-through edges don't go dark)
        for (int k = 0; k < 4; k++) { const unsigned char *q = &a[((size_t)(y * 2 + (k >> 1)) * w + x * 2 + (k & 1)) * 4]; float al = q[3]; acc[0] += q[0] * al; acc[1] += q[1] * al; acc[2] += q[2] * al; acc[3] += al; }
        unsigned char *o = &b[((size_t)y * w2 + x) * 4]; if (acc[3] > 0) { o[0] = (unsigned char)(acc[0] / acc[3]); o[1] = (unsigned char)(acc[1] / acc[3]); o[2] = (unsigned char)(acc[2] / acc[3]); } else { o[0] = o[1] = o[2] = 255; } o[3] = (unsigned char)(acc[3] / 4); }
    plat_tex(lv, w2, h2, b.data()); a.swap(b); w = w2; h = h2; }
}
// geometry built once and kept (ice, crowd, nets) still has to be cut at the camera's near plane every frame: the GPU
// does not do that reliably, and a triangle reaching behind the camera turns into a long smeared strip on screen
[[maybe_unused]] static void appendClip(std::vector<V3c> &dst, const std::vector<V3c> &src);
// geometry that never changes (crowd, ice, nets) goes to the GPU straight from its cache: no copy, no CPU clipping
// (the GPU clips at the near plane), converted for the GPU once (g_statVer: bumped whenever a cache is rebuilt)
static std::vector<const std::vector<V3c> *> SB[6]; static uint32_t g_statVer = 1;
static void addStatic(int buf, const std::vector<V3c> &v) { if (!v.empty()) SB[buf].push_back(&v);
#ifdef HOST_BUILD
  if (getenv("CHL_VTXDBG")) { static std::map<const void *, size_t> seen; if (seen[&v] != v.size()) { seen[&v] = v.size(); fprintf(stderr, "static batch %p buf %d: %zu verts\n", (const void *)&v, buf, v.size()); } }
#endif
}
// part of a picture: a sub-rectangle (fractions) of a sheet
static inline TexR cell(const TexR &r, double x0, double y0, double x1, double y1) { TexR o; o.u0 = (float)(r.u0 + (r.u1 - r.u0) * x0); o.u1 = (float)(r.u0 + (r.u1 - r.u0) * x1); o.v0 = (float)(r.v0 + (r.v1 - r.v0) * y0); o.v1 = (float)(r.v0 + (r.v1 - r.v0) * y1); return o; }
static bool decalC(V3 bl, V3 br, V3 tr, V3 tl, const TexR &r, uint32_t c, V3 n, int buf, bool cull = true);
// a convex polygon in world space: near-clipped, then either queued for the GPU or projected and fanned here.
// n: its outward normal (back faces skipped), or null for both sides; immediate: painted on the ice (drawn under
// everything standing on it)
static void poly(const V3 *p, int n, Col col, const V3 *nrm, double a = 1, bool lit = true, bool immediate = false) {
  if (n < 3) return;
  V3 cen = {0, 0, 0}; for (int i = 0; i < n; i++) cen = cen + p[i]; cen = cen * (1.0 / n);
  V3 N = nrm ? *nrm : norm(cross(p[1] - p[0], p[2] - p[0]));
  if (nrm && !g_keep && dot(N, cen - C3.e) >= 0) return;          // facing away
  if (!nrm && dot(N, cen - C3.e) > 0) N = N * -1;      // two-sided: light the side we see
#ifdef HOST_BUILD
  if (g_cap) { uint32_t k = Col(col.r, col.g, col.b, (float)(col.a * a)).pack(); for (int i = 1; i + 1 < n; i++) g_cap->push_back({{p[0], p[i], p[i + 1]}, {k, k, k}, N, g_capPart + 100}); return; }   // (+100: a flat piece, no shading in its alpha)
#endif
  uint32_t c = lit ? litCol(col, N, a) : withA(col, (float)(col.a * a)).pack();
  // clip against the near plane (in front of the camera by NEARZ)
  V3 out[20]; int m = std::min(n, 16), k = 0;
  if (g_keep && g_gpu) { for (int i = 0; i < m; i++) out[k++] = p[i]; }   // geometry built once and kept: the GPU clips it each frame
  else for (int i = 0; i < m; i++) { V3 A = p[i], B = p[(i + 1) % m]; double da = dot(A - C3.e, C3.f) - NEARZ, db = dot(B - C3.e, C3.f) - NEARZ;
    if (da >= 0) out[k++] = A; if ((da >= 0) != (db >= 0)) { double t = da / (da - db); out[k++] = A + (B - A) * t; } }
  if (k < 3) return;
  double td = dot(cen - C3.e, C3.f);
  if (g_gpu) {
    bool see = (c >> 24) < 250;
    for (int i = 1; i + 1 < k; i++) {
      if (immediate) { GB[1].push_back(vc(out[0], c)); GB[1].push_back(vc(out[i], c)); GB[1].push_back(vc(out[i + 1], c)); }
      else if (see) { ATri t; t.v[0] = vc(out[0], c); t.v[1] = vc(out[i], c); t.v[2] = vc(out[i + 1], c); t.d = (float)td; GA.push_back(t); }
      else { GB[0].push_back(vc(out[0], c)); GB[0].push_back(vc(out[i], c)); GB[0].push_back(vc(out[i + 1], c));
        if (g_refl) { Col rc((float)((c & 255) * .78 + 8), (float)(((c >> 8) & 255) * .78 + 12), (float)(((c >> 16) & 255) * .78 + 20)); uint32_t r = rc.pack();
          for (V3 q : {out[0], out[i], out[i + 1]}) { q.z = -q.z; GB[2].push_back(vc(q, r)); } } }
    }
    return;
  }
  Pt s[20]; double minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9;
  for (int i = 0; i < k; i++) { V3 cc = toCam(out[i]); if (cc.z < NEARZ) cc.z = NEARZ; s[i] = camProj(cc); minX = std::min(minX, s[i].x); maxX = std::max(maxX, s[i].x); minY = std::min(minY, s[i].y); maxY = std::max(maxY, s[i].y); }
  if (maxX < 0 || minX > W || maxY < 0 || minY > H) return;
  for (int i = 1; i + 1 < k; i++) {
    if (immediate) ctx.rawTri(s[0].x, s[0].y, s[i].x, s[i].y, s[i + 1].x, s[i + 1].y, c);
    else { Tri3 t; t.x[0] = s[0].x; t.y[0] = s[0].y; t.x[1] = s[i].x; t.y[1] = s[i].y; t.x[2] = s[i + 1].x; t.y[2] = s[i + 1].y; t.c = c; t.od = (float)g_objDepth; t.td = (float)td; Q.push_back(t); }
  }
}
// the GPU's clip matrix for this camera: the same projection the CPU path uses (near 4 ft, far 500 ft)
static void clipMatrix(float *m) {
  const double n = NEARZ, f = 500, A = 2 * C3.F / W, B = 2 * C3.sx / W - 1, Cc = 2 * C3.F / H, D = 1 - 2 * C3.sy / H, E = (f + n) / (f - n), G = -2 * f * n / (f - n);
  // rows of P * V, V = [r; u; fwd] with -dot(axis, eye)
  const V3 R = C3.r, Uu = C3.u, Fw = C3.f, e = C3.e;
  double rows[4][4] = {
    {A * R.x + B * Fw.x, A * R.y + B * Fw.y, A * R.z + B * Fw.z, -A * dot(R, e) - B * dot(Fw, e)},
    {Cc * Uu.x + D * Fw.x, Cc * Uu.y + D * Fw.y, Cc * Uu.z + D * Fw.z, -Cc * dot(Uu, e) - D * dot(Fw, e)},
    {E * Fw.x, E * Fw.y, E * Fw.z, -E * dot(Fw, e) + G},
    {Fw.x, Fw.y, Fw.z, -dot(Fw, e)}};
  for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) m[c * 4 + r] = (float)rows[r][c];
}
static void flushGPU() {
  ctx.flush();   // the 2D drawn so far (the backdrop) goes first
  float M[16]; clipMatrix(M);
  if (g_natW.on) { memcpy(g_natW.m16, M, sizeof M); natV(g_natW.camF, C3.f); natV(g_natW.half, g_half); }
  int ta = g_tex ? 0 : -1, tp = g_tex ? 1 + g_plod : -1;
#ifdef HOST_BUILD
  { static long sv = 0, dv = 0, fr = 0; for (int b = 0; b < 6; b++) for (auto *v : SB[b]) sv += (long)v->size(); for (int b = 0; b < 6; b++) dv += (long)GB[b].size(); dv += (long)GA.size() * 3 + (long)(GL_ADD.size() + GL_POST.size() + GL_LOGO[0].size() + GL_LOGO[1].size());
    if (getenv("CHL_VTXDBG") && ++fr % 600 == 0) fprintf(stderr, "verts per frame: static %ld dynamic %ld\n", sv / fr, dv / fr); }
#endif
  auto stat = [&](int b, int mode, int tex) { for (auto *v : SB[b]) plat_draw3d_static(M, (const void *)v, v->data(), (int)v->size(), mode, tex, g_statVer); SB[b].clear(); };
  stat(2, 0, ta);
  if (!GB[2].empty()) plat_draw3d(M, GB[2].data(), (int)GB[2].size(), 0, ta);   // the players, nets and boards mirrored under the ice
  stat(0, 0, ta);
  if (!GB[0].empty()) plat_draw3d(M, GB[0].data(), (int)GB[0].size(), 0, ta);
  if (!GB[3].empty()) plat_draw3d(M, GB[3].data(), (int)GB[3].size(), 0, tp);
  if (!GL_HEAD.empty()) plat_draw3d(M, GL_HEAD.data(), (int)GL_HEAD.size(), 0, HEAD_TEX);   // the sculpted heads (their own skin picture)
  stat(1, 1, ta);
  // your own centre-ice logo: over the painted ice, under everything drawn on it each frame (the faceoff rings, aim lines)
  for (int k = 0; k < 2; k++) if (!GL_ICELOGO[k].empty()) plat_draw3d(M, GL_ICELOGO[k].data(), (int)GL_ICELOGO[k].size(), 1, 4 + k);
  if (!GB[1].empty()) plat_draw3d(M, GB[1].data(), (int)GB[1].size(), 1, ta);
  if (!GB[5].empty()) plat_draw3d(M, GB[5].data(), (int)GB[5].size(), 3, -1);   // cast shadows, over the ice and its paint
  stat(4, 1, tp);
  if (!GB[4].empty()) plat_draw3d(M, GB[4].data(), (int)GB[4].size(), 1, tp);
  if (!GL_HEADO.empty()) plat_draw3d(M, GL_HEADO.data(), (int)GL_HEADO.size(), 1, HEAD_OVER);   // their beards, brows, freckles
  if (!GA.empty()) { std::sort(GA.begin(), GA.end(), [](const ATri &a, const ATri &b) { return a.d > b.d; });
    std::vector<V3c> v; v.reserve(GA.size() * 3); for (auto &t : GA) for (int i = 0; i < 3; i++) v.push_back(t.v[i]); plat_draw3d(M, v.data(), (int)v.size(), 2, ta); }
  for (int k = 0; k < 2; k++) if (!GL_LOGO[k].empty()) plat_draw3d(M, GL_LOGO[k].data(), (int)GL_LOGO[k].size(), 2, 4 + k);
  if (!GL_ADD.empty()) plat_draw3d(M, GL_ADD.data(), (int)GL_ADD.size(), 4, -1);
  if (!GL_POST.empty()) plat_draw3d(M, GL_POST.data(), (int)GL_POST.size(), 2, -1);
  GL_ADD.clear(); GL_POST.clear(); for (int k = 0; k < 2; k++) { GL_LOGO[k].clear(); GL_ICELOGO[k].clear(); }
  GB[0].clear(); GB[1].clear(); GB[2].clear(); GB[3].clear(); GB[4].clear(); GB[5].clear(); GA.clear(); GL_HEAD.clear(); GL_HEADO.clear();
}
static void quad(V3 a, V3 b, V3 c, V3 d, Col col, const V3 *n, double al = 1, bool lit = true, bool imm = false) { V3 p[4] = {a, b, c, d}; poly(p, 4, col, n, al, lit, imm); }
static void flushQ() {
  std::sort(Q.begin(), Q.end(), [](const Tri3 &a, const Tri3 &b) { if (a.od != b.od) return a.od > b.od; return a.td > b.td; });
  for (auto &t : Q) ctx.rawTri(t.x[0], t.y[0], t.x[1], t.y[1], t.x[2], t.y[2], t.c);
  Q.clear();
}
static void objAt(double x, double y, double z = 0) { g_objDepth = toCam({x, y, z}).z; }

// ---------------------------------------------------------------- models: boxes in a local frame
// local frame: x forward, y to the left, z up; M = rotation (3 columns) + origin
struct M3 { V3 X, Y, Z, O; V3 ap(V3 p) const { return O + X * p.x + Y * p.y + Z * p.z; } V3 dir(V3 p) const { return X * p.x + Y * p.y + Z * p.z; } };
static M3 frameAt(double x, double y, double z, double yaw) { M3 m; m.X = {std::cos(yaw), std::sin(yaw), 0}; m.Y = {-std::sin(yaw), std::cos(yaw), 0}; m.Z = {0, 0, 1}; m.O = {x, y, z}; return m; }
// rotate the frame about its own y (pitch: + tips the top forward), x (roll: + tips toward -y), z (yaw)
static M3 pitch(M3 m, double a) { double c = std::cos(a), s = std::sin(a); M3 o = m; o.X = m.X * c + m.Z * -s; o.Z = m.X * s + m.Z * c; return o; }
static M3 roll(M3 m, double a) { double c = std::cos(a), s = std::sin(a); M3 o = m; o.Y = m.Y * c + m.Z * s; o.Z = m.Y * -s + m.Z * c; return o; }
static M3 pitchF(M3 m, double a) { double c = std::cos(a), s = std::sin(a); M3 o = m; o.X = m.X * c - m.Z * s; o.Z = m.X * s + m.Z * c; return o; }   // tip forward (+X) by a
static M3 moveTo(M3 m, V3 p) { m.O = m.ap(p); return m; }
static void natM3(float *o, const M3 &m) { natV(o, m.O); natV(o + 3, m.X); natV(o + 6, m.Y); natV(o + 9, m.Z); }
static void natC(uint8_t *o, Col c) { o[0] = (uint8_t)std::max(0.f, std::min(255.f, c.r)); o[1] = (uint8_t)std::max(0.f, std::min(255.f, c.g)); o[2] = (uint8_t)std::max(0.f, std::min(255.f, c.b)); }
static M3 yawFrame(V3 p, double yaw) { return frameAt(p.x, p.y, p.z, yaw); }
// a box: center c, half sizes h, in frame m
// a box hanging from a joint: from the joint down its own -z by len
// an n-sided prism standing on z (puck, posts)
static void prism(V3 c, double r, double h, int n, Col side, Col top) {
  std::vector<V3> b(n), t(n);
  for (int i = 0; i < n; i++) { double a = i * 2 * PI / n; b[i] = {c.x + std::cos(a) * r, c.y + std::sin(a) * r, c.z}; t[i] = b[i] + V3{0, 0, h}; }
  for (int i = 0; i < n; i++) { int j = (i + 1) % n; double a = (i + .5) * 2 * PI / n; V3 nn = {std::cos(a), std::sin(a), 0}; quad(b[i], b[j], t[j], t[i], side, &nn); }
  V3 up = {0, 0, 1}; poly(t.data(), std::min(n, 16), top, &up);
}
// a flat disc / ring on the ice, drawn now (under everything standing on it)
static void iceDisc(double x, double y, double r, Col c, int n = 12, double z = .03) {
  std::vector<V3> p(n); for (int i = 0; i < n; i++) { double a = i * 2 * PI / n; p[i] = {x + std::cos(a) * r, y + std::sin(a) * r, z}; } poly(p.data(), n, c, nullptr, 1, false, true);
}
static void iceArc(double x, double y, double r0, double r1, double a0, double a1, Col c, int n = 20, double z = .02) {
  for (int i = 0; i < n; i++) { double u0 = a0 + (a1 - a0) * i / n, u1 = a0 + (a1 - a0) * (i + 1) / n;
    quad({x + std::cos(u0) * r0, y + std::sin(u0) * r0, z}, {x + std::cos(u1) * r0, y + std::sin(u1) * r0, z}, {x + std::cos(u1) * r1, y + std::sin(u1) * r1, z}, {x + std::cos(u0) * r1, y + std::sin(u0) * r1, z}, c, nullptr, 1, false, true); }
}
static void iceRect(double x0, double y0, double x1, double y1, Col c, double z = .02) { quad({x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, c, nullptr, 1, false, true); }

// ---------------------------------------------------------------- the arena
// the rink's outline (rounded corners), counter-clockwise
static const std::vector<Pt> &rinkOutline() {
  static std::vector<Pt> o; if (!o.empty()) return o;
  const double L = RK.L, Wd = RK.Wd, r = RK.cr; const int n = 8;
  auto corner = [&](double cx, double cy, double a0) { for (int i = 0; i <= n; i++) { double a = a0 + i * (PI / 2) / n; o.push_back({cx + std::cos(a) * r, cy + std::sin(a) * r}); } };
  corner(L - r, r, -PI / 2); corner(L - r, Wd - r, 0); corner(r, Wd - r, PI / 2); corner(r, r, PI);
  // the long straight sides in pieces (so the boards sort well against the players)
  std::vector<Pt> f; for (size_t i = 0; i < o.size(); i++) { Pt a = o[i], b = o[(i + 1) % o.size()]; double d = hyp(b.x - a.x, b.y - a.y); int k = std::max(1, (int)std::ceil(d / 10));
    for (int j = 0; j < k; j++) f.push_back({a.x + (b.x - a.x) * j / k, a.y + (b.y - a.y) * j / k}); }
  o = f; return o;
}
static void drawCrowd() {
  // stands: rows rising away from the boards, a colour per seat block (fixed)
  static const char *shirts[12] = {"#ef4444", "#f8fafc", "#3b82f6", "#facc15", "#64748b", "#1e293b", "#f97316", "#22c55e", "#e2e8f0", "#7c3aed", "#dc2626", "#0ea5e9"};
  const auto &O = rinkOutline(); size_t n = O.size(); double cx = RK.L / 2, cy = RK.cy;
  for (size_t i = 0; i < n; i++) {
    Pt a = O[i], b = O[(i + 1) % n]; double ex = (a.x + b.x) / 2 - cx, ey = (a.y + b.y) / 2 - cy;
    double ox = b.y - a.y, oy = -(b.x - a.x), ol = hyp(ox, oy); ox /= ol; oy /= ol; if (ox * ex + oy * ey < 0) { ox = -ox; oy = -oy; }   // outward
    V3 on = {-ox, -oy, .9}; on = norm(on);
    objAt((a.x + b.x) / 2 + ox * 30, (a.y + b.y) / 2 + oy * 30, 20);
    for (int r = 0; r < 6; r++) {
      double d0 = 6 + r * 4.2, d1 = d0 + 4.2, z0 = 6 + r * 2.6, z1 = z0 + 2.6;
      SkRng R((int)(i * 31 + r * 7 + 3)); Col c = hex(R() < .5 ? shirts[(int)(R() * 12) % 12] : (r % 2 ? "#273449" : "#1f2a3d"));
      quad({a.x + ox * d0, a.y + oy * d0, z0}, {b.x + ox * d0, b.y + oy * d0, z0}, {b.x + ox * d1, b.y + oy * d1, z1}, {a.x + ox * d1, a.y + oy * d1, z1}, c, &on);
      V3 rn = {-ox, -oy, 0}; quad({a.x + ox * d1, a.y + oy * d1, z0}, {b.x + ox * d1, b.y + oy * d1, z0}, {b.x + ox * d1, b.y + oy * d1, z1}, {a.x + ox * d1, a.y + oy * d1, z1}, hex("#151c2b"), &rn);
    }
  }
}
// the GPU crowd: tiered seating with rows of fans (a shirt and a head each, a good share in the home colours),
// built once per game and kept - depth-tested with everything else, and no CPU cost per frame
[[maybe_unused]] static void appendClip(std::vector<V3c> &dst, const std::vector<V3c> &src) {
  const float ex = (float)C3.e.x, ey = (float)C3.e.y, ez = (float)C3.e.z, fx = (float)C3.f.x, fy = (float)C3.f.y, fz = (float)C3.f.z, nz = (float)NEARZ;
  auto dep = [&](const V3c &v) { return (v.x - ex) * fx + (v.y - ey) * fy + (v.z - ez) * fz - nz; };
  auto mix = [](const V3c &a, const V3c &b, float t) { V3c o; o.x = a.x + (b.x - a.x) * t; o.y = a.y + (b.y - a.y) * t; o.z = a.z + (b.z - a.z) * t; uint32_t c = 0;
    for (int k = 0; k < 32; k += 8) { float ca = (a.c >> k) & 255, cb = (b.c >> k) & 255; c |= (uint32_t)(ca + (cb - ca) * t + .5f) << k; } o.c = c; o.u = a.u + (b.u - a.u) * t; o.v = a.v + (b.v - a.v) * t; return o; };
  dst.reserve(dst.size() + src.size());
  for (size_t i = 0; i + 2 < src.size(); i += 3) {
    const V3c *v = &src[i]; float d[3] = {dep(v[0]), dep(v[1]), dep(v[2])};
    if (d[0] >= 0 && d[1] >= 0 && d[2] >= 0) { dst.push_back(v[0]); dst.push_back(v[1]); dst.push_back(v[2]); continue; }
    if (d[0] < 0 && d[1] < 0 && d[2] < 0) continue;
    V3c out[4]; int k = 0;
    for (int j = 0; j < 3; j++) { int n = (j + 1) % 3; if (d[j] >= 0) out[k++] = v[j]; if ((d[j] >= 0) != (d[n] >= 0)) out[k++] = mix(v[j], v[n], d[j] / (d[j] - d[n])); }
    for (int j = 1; j + 1 < k; j++) { dst.push_back(out[0]); dst.push_back(out[j]); dst.push_back(out[j + 1]); }
  }
}
// The stands, full to the rafters: a lower bowl that starts right behind the glass (behind the benches where they
// are), a lit ribbon board round the arena, an upper bowl above it and a dark wall up to the roof. With textures the
// bowls are pictures of a packed crowd (a handful of triangles instead of thousands); without, rows of plain fans.
static void drawCrowdPlain();
static void drawCrowdGeo() {
  if (!g_tex) { drawCrowdPlain(); return; }
  const auto &O = rinkOutline(); size_t n = O.size(); double cx = RK.L / 2, cy = RK.cy; double cum = 0;
  uint32_t wh = Col(255, 255, 255, 1).pack(), dim = Col(205, 210, 222, 1).pack(), wall = hex("#0c111c").pack(), ledge = hex("#1a2130").pack(), conc = hex("#111723").pack();
  auto flat = [&](V3 a, V3 b, V3 c, V3 d, uint32_t col) { GB[0].push_back(vc(a, col)); GB[0].push_back(vc(b, col)); GB[0].push_back(vc(c, col)); GB[0].push_back(vc(a, col)); GB[0].push_back(vc(c, col)); GB[0].push_back(vc(d, col)); };
  // each outline point's own way out (the mitre of its two edges), so the stands meet at the corners with no gaps
  std::vector<Pt> EN(n), VN(n);
  for (size_t i = 0; i < n; i++) { Pt a = O[i], b = O[(i + 1) % n]; double ex = (a.x + b.x) / 2 - cx, ey = (a.y + b.y) / 2 - cy;
    double ox = b.y - a.y, oy = -(b.x - a.x), ol = hyp(ox, oy); ox /= ol; oy /= ol; if (ox * ex + oy * ey < 0) { ox = -ox; oy = -oy; } EN[i] = {ox, oy}; }
  for (size_t i = 0; i < n; i++) { Pt p = EN[(i + n - 1) % n], q = EN[i]; double mx = p.x + q.x, my = p.y + q.y, ml = hyp(mx, my); if (ml < 1e-6) { mx = q.x; my = q.y; ml = 1; } mx /= ml; my /= ml;
    double k = 1 / std::max(.5, mx * q.x + my * q.y); VN[i] = {mx * k, my * k}; }
  for (size_t i = 0; i < n; i++) {
    Pt a = O[i], b = O[(i + 1) % n]; double ox = EN[i].x, oy = EN[i].y; Pt na = VN[i], nb = VN[(i + 1) % n];
    double len = hyp(b.x - a.x, b.y - a.y); V3 fn = {-ox, -oy, 0};
    // behind the benches the first rows give way to the bench itself
    bool bench = oy > .9 && (a.x + b.x) / 2 > RK.L / 2 - 43 && (a.x + b.x) / 2 < RK.L / 2 + 43;
    double d0 = bench ? 7.2 : 1.3, z0 = bench ? 6.9 : SK_BH + .4, d1 = 27, z1 = 21.5, d2 = 52, z2 = 42;
    auto P = [&](const Pt &q, double d, double z) { Pt m = (&q == &a) ? na : nb; return V3{q.x + m.x * d, q.y + m.y * d, z}; };
    auto band = [&](double da, double za, double db, double zb, const TexR &r, double tile, double vTop, double vBot, uint32_t col) {
      double u0 = cum / tile; u0 -= std::floor(u0); double du = len / tile; if (u0 + du > 1) u0 = 1 - du;
      decalC(P(a, da, za), P(b, da, za), P(b, db, zb), P(a, db, zb), cell(r, u0, vTop, u0 + du, vBot), col, fn, 0, false); };
    if (!bench) flat(P(a, .45, SK_BH - .2), P(b, .45, SK_BH - .2), P(b, d0, z0), P(a, d0, z0), ledge);            // the ledge behind the glass
    else flat(P(a, 6.4, 0), P(b, 6.4, 0), P(b, d0, z0), P(a, d0, z0), wall);
    band(d0, z0, d1, z1, TA_CROWD, 58, bench ? .22 : 0, 1, wh);                                                   // the lower bowl
    band(d1, z1, d1, z1 + 2.6, TA_RIBBON, 62, 0, 1, wh);                                                           // the ribbon board
    band(d1, z1 + 2.6, d2, z2, TA_UPPER, 76, 0, 1, dim);                                                          // the upper bowl
    flat(P(a, d2, z2), P(b, d2, z2), P(b, d2, z2 + 30), P(a, d2, z2 + 30), wall);                                  // up to the roof
    flat(P(a, .45, -.5), P(b, .45, -.5), P(b, .45, SK_BH - .2), P(a, .45, SK_BH - .2), conc);                      // (behind the boards)
    cum += len;
  }
}
static void drawCrowdPlain() {
  static const char *shirts[10] = {"#f8fafc", "#1e293b", "#64748b", "#facc15", "#3b82f6", "#ef4444", "#22c55e", "#f97316", "#cbd5e1", "#7c3aed"};
  static const char *skins[4] = {"#f1c6a5", "#d9a47c", "#a8714f", "#6b4630"};
  Col home = SK ? SK->T[0].col : hex("#2563eb"), homeS = SK ? SK->T[0].stripe : hex("#f8fafc"), away = SK ? SK->T[1].col : hex("#dc2626");
  const auto &O = rinkOutline(); size_t n = O.size(); double cx = RK.L / 2, cy = RK.cy; V3 up = {0, 0, 1};
  for (size_t i = 0; i < n; i++) {
    Pt a = O[i], b = O[(i + 1) % n]; double ex = (a.x + b.x) / 2 - cx, ey = (a.y + b.y) / 2 - cy;
    double ox = b.y - a.y, oy = -(b.x - a.x), ol = hyp(ox, oy); ox /= ol; oy /= ol; if (ox * ex + oy * ey < 0) { ox = -ox; oy = -oy; }
    double sx = b.x - a.x, sy = b.y - a.y, sl = hyp(sx, sy); V3 fn = {-ox, -oy, 0};
    for (int r = 0; r < 6; r++) {
      double d0 = 6 + r * 3.6, d1 = d0 + 3.6, z0 = 5.5 + r * 2.4, z1 = z0 + 2.4;
      Col step = hex(r % 2 ? "#1b2333" : "#202a3c"), rise = hex("#121826");
      quad({a.x + ox * d0, a.y + oy * d0, z0}, {b.x + ox * d0, b.y + oy * d0, z0}, {b.x + ox * d1, b.y + oy * d1, z0}, {a.x + ox * d1, a.y + oy * d1, z0}, step, &up);
      quad({a.x + ox * d1, a.y + oy * d1, z0}, {b.x + ox * d1, b.y + oy * d1, z0}, {b.x + ox * d1, b.y + oy * d1, z1}, {a.x + ox * d1, a.y + oy * d1, z1}, rise, &fn);
      int m = std::max(1, (int)(sl / 2.3)); SkRng R((int)(i * 131 + r * 17 + 5));
      for (int k = 0; k < m; k++) { if (R() < .12) continue;   // an empty seat here and there
        double t = (k + .5 + (R() - .5) * .35) / m, px = a.x + sx * t + ox * (d0 + 1.6), py = a.y + sy * t + oy * (d0 + 1.6), w = .65, h = 1.5 + R() * .35;
        double q = R(); Col sh = q < .38 ? home : q < .46 ? homeS : q < .55 ? away : hex(shirts[(int)(R() * 10) % 10]);
        double tx = sx / sl * w, ty = sy / sl * w;
        quad({px - tx, py - ty, z0}, {px + tx, py + ty, z0}, {px + tx * .9, py + ty * .9, z0 + h}, {px - tx * .9, py - ty * .9, z0 + h}, sh, &fn);   // the shirt
        double hz = z0 + h, hs = .38; Col sk = hex(skins[(int)(R() * 4) % 4]);
        quad({px - tx * .55, py - ty * .55, hz}, {px + tx * .55, py + ty * .55, hz}, {px + tx * .55, py + ty * .55, hz + hs * 2}, {px - tx * .55, py - ty * .55, hz + hs * 2}, sk, &fn); } }
  }
}
static void drawCrowd3() {
  if (g_tex) crowdColours();
  static std::vector<V3c> C; static unsigned cg = 0; static uint32_t ck = 0; uint32_t key = (SK ? SK->T[0].col.pack() * 7u ^ SK->T[1].col.pack() : 0) + (g_tex ? 1 : 0);
  if (cg != (SK ? SK->serial : 0) || ck != key || C.empty()) { size_t b0 = GB[0].size(); bool kk = g_keep, kr = g_refl; g_keep = true; g_refl = false; drawCrowdGeo(); g_keep = kk; g_refl = kr;
    C.assign(GB[0].begin() + b0, GB[0].end()); GB[0].resize(b0); cg = SK ? SK->serial : 0; ck = key; g_statVer++; }
  addStatic(0, C);
}
static bool g_iceNat = false;   // (building the ice for the Godot app: it paints the ice itself, so only the centre-ice emblem)
static void iceEmblem();
static void drawIceGeo() {
  if (g_iceNat) { iceEmblem(); return; }
  const auto &O = rinkOutline(); std::vector<V3> p; for (auto &q : O) p.push_back({q.x, q.y, 0});
  // the ice as a fan (convex), drawn in slices so the near-plane clip stays small
  V3 c = {RK.L / 2, RK.cy, 0}; Col ice = hex("#d6e0ea");   // (a cool grey-white, not paper white: the white skate marks show on it, as on TV)
  if (g_gpu) {   // polished ice: a floor well under it, the reflections in between, the ice itself a little see-through
    Col fl = hex("#bccbdb"); quad({-40, -40, -16}, {RK.L + 40, -40, -16}, {RK.L + 40, RK.Wd + 40, -16}, {-40, RK.Wd + 40, -16}, fl, nullptr, 1, false);
    ice = withA(ice, .72f); }
  for (size_t i = 0; i < p.size(); i++) { V3 t[3] = {c, p[i], p[(i + 1) % p.size()]}; poly(t, 3, ice, nullptr, 1, false, true); }
  const double L = RK.L, Wd = RK.Wd, cy = RK.cy, gl = RK.gl;
  // the paint is under the ice: a little of the ice's frost over it, softer than paint on top would be
  auto under = [&](const char *h) { Col k = hex(h), w = hex("#d6e0ea"); const float m = .2f; return Col(k.r + (w.r - k.r) * m, k.g + (w.g - k.g) * m, k.b + (w.b - k.b) * m, 1); };
  Col red = under("#d23c42"), blue = under("#3158c0"), crease = under("#8ab4ec");
  iceRect(L / 2 - .5, 0.6, L / 2 + .5, Wd - .6, red);
  for (double bx : {L / 2 - SK_BLUE / 2 - 0.0, L / 2 + SK_BLUE / 2}) iceRect(bx - .5, .6, bx + .5, Wd - .6, blue);
  for (double gx : {gl, L - gl}) iceRect(gx - .15, 3.5, gx + .15, Wd - 3.5, red);
  iceArc(L / 2, cy, 14.6, 15, 0, 2 * PI, blue, 32); iceDisc(L / 2, cy, .7, blue, 10);
  for (double fx : {gl + 20, L - gl - 20}) for (double fy : {cy - 22, cy + 22}) { iceArc(fx, fy, 14.6, 15, 0, 2 * PI, red, 28); iceDisc(fx, fy, 1, red, 10); }
  for (double fx : {L / 2 - SK_BLUE / 2 + 5, L / 2 + SK_BLUE / 2 - 5}) for (double fy : {cy - 22, cy + 22}) iceDisc(fx, fy, 1, red, 10);
  // the goal creases: filled light blue, edged in red, ending at the posts
  for (int e = 0; e < 2; e++) { double gx = e ? L - gl : gl, d = e ? -1 : 1, X[16], Y[16]; int n = creaseOutline(X, Y);
    for (int i = 0; i + 1 < n; i++) { V3 t[3] = {{gx, cy, .02}, {gx + d * X[i], cy + Y[i], .02}, {gx + d * X[i + 1], cy + Y[i + 1], .02}}; poly(t, 3, crease, nullptr, 1, false, true); }
    for (int i = 0; i + 1 < n; i++) { double ax = X[i], ay = Y[i], bx = X[i + 1], by = Y[i + 1], ex = bx - ax, ey = by - ay, l = std::max(1e-6, hyp(ex, ey)), nx = -ey / l * .25, ny = ex / l * .25;
      if (nx * ((ax + bx) / 2) + ny * ((ay + by) / 2) > 0) { nx = -nx; ny = -ny; }   // (the line's width goes in, toward the net)
      quad({gx + d * ax, cy + ay, .025}, {gx + d * bx, cy + by, .025}, {gx + d * (bx + nx), cy + by + ny, .025}, {gx + d * (ax + nx), cy + ay + ny, .025}, red, nullptr, 1, false, true); } }
  // the NHL details: the crease outline, hash marks and L's at the end-zone circles, the trapezoid behind each net,
  // the referee's crease, and the home team's logo disc at centre ice
  for (double fx : {gl + 20, L - gl - 20}) for (double fy : {cy - 22, cy + 22}) {
    for (double sx : {-1.0, 1.0}) for (double sy : {-1.0, 1.0}) {
      iceRect(fx + sx * 1.5 - .1, fy + sy * 15, fx + sx * 1.5 + .1, fy + sy * 17, red, .025);                 // hash marks
      double ax = fx + sx * 2, ay = fy + sy * .75;                                                             // the L's around the dot
      iceRect(std::min(ax, ax + sx * 4), ay - .1, std::max(ax, ax + sx * 4), ay + .1, red, .025);
      iceRect(ax - .1, std::min(ay, ay + sy * 3), ax + .1, std::max(ay, ay + sy * 3), red, .025); } }
  for (int e = 0; e < 2; e++) { double gx = e ? L - gl : gl, bk = e ? L - .8 : .8; for (double sy : {-1.0, 1.0}) {   // the trapezoid
      double y0 = cy + sy * 11, y1 = cy + sy * 14; V3 a = {gx, y0, .025}, b = {bk, y1, .025}, n = {0, sy * .1, 0};
      quad(a - n, b - n, b + n, a + n, red, nullptr, 1, false, true); } }
  iceArc(L / 2, .7, 9.6, 10, 0, PI, red, 14, .025);                                                            // the referee's crease
  if (g_tex) {
    // what the skates have done to the ice: a see-through layer of fine cuts (tiles; left off where a tile would poke past a corner)
    auto inside = [&](double x, double y) { double r = RK.cr, qx = std::max(0.0, std::max(r - x, x - (L - r))), qy = std::max(0.0, std::max(r - y, y - (Wd - r))); return qx * qx + qy * qy <= (r - .5) * (r - .5) && x > .5 && x < L - .5 && y > .5 && y < Wd - .5; };
    // (two layers, finer than they were: the bright cuts, and over them the same marks turned and darker - the
    // crisscross of a game's worth of skating that reads on TV)
    V3 up = {0, 0, 1};
    for (int layer = 0; layer < 2; layer++) {
      const int NX = layer ? 34 : 28, NY = layer ? 14 : 12; double tw = L / NX, th = Wd / NY; uint32_t wh = (layer ? Col(150, 166, 188, .7f) : Col(255, 255, 255, .95f)).pack(); const float z = layer ? .0225f : .022f;
      for (int ix = 0; ix < NX; ix++) for (int iy = 0; iy < NY; iy++) { double x0 = ix * tw, y0 = iy * th, x1 = x0 + tw, y1 = y0 + th;
        if (!inside(x0, y0) || !inside(x1, y0) || !inside(x1, y1) || !inside(x0, y1)) continue;
        double u0 = ((ix + layer) % 2) * .5, v0 = ((iy + ix * layer) % 2) * .5;
        if (layer) decalC({x0, y1, z}, {x1, y1, z}, {x1, y0, z}, {x0, y0, z}, cell(TA_SCRATCH, v0, u0, v0 + .5, u0 + .5), wh, up, 1, false);   // (turned a quarter)
        else decalC({x0, y0, z}, {x0, y1, z}, {x1, y1, z}, {x1, y0, z}, cell(TA_SCRATCH, v0, u0, v0 + .5, u0 + .5), wh, up, 1, false); } }
    // sponsors painted under the ice (invented names), reading the way the cameras look: up the rink
    static const double AX[4] = {-52, -17.5, 17.5, 52}; uint32_t ad = Col(255, 255, 255, .5f).pack();
    for (int k = 0; k < 4; k++) { double ax = L / 2 + AX[k], hw = 13, hh = 1.9;
      decalC({ax - hh, cy - hw, .024}, {ax - hh, cy + hw, .024}, {ax + hh, cy + hw, .024}, {ax + hh, cy - hw, .024}, cell(TA_ICEADS, 0, k * .25, 1, k * .25 + .25), ad, up, 1, false); }
    if (!SK) { double r = 8.2; decalC({L / 2 - r, cy - r, .03}, {L / 2 - r, cy + r, .03}, {L / 2 + r, cy + r, .03}, {L / 2 + r, cy - r, .03}, TA_LOGO, Col(255, 255, 255, 1).pack(), up, 1, false); }
  }
  iceEmblem();
}
// centre ice: the home team's emblem (opaque, each layer a hair above the last; reads up the ice for the cameras)
static void iceEmblem() {
  const double L = RK.L, cy = RK.cy;
  if (SK && g_tex && customLogoHas(SK->T[SK->homeTi].ab.empty() ? SK->T[SK->homeTi].name : SK->T[SK->homeTi].ab)) {}   // (your own logo: drawn each frame, see drawIceLogo)
  else if (SK) { const Team &H = SK->T[SK->homeTi]; Col EC[ECN]; emblemCols(H.ab.empty() ? H.name : H.ab, H.col, H.stripe, EC); const auto &tr = emblemTris(H.ab.empty() ? H.name : H.ab);
    double r = 7.6, n = (double)tr.size(); int i = 0;
    for (auto &t : tr) { double z = .028 + .004 * i / n; V3 q[3]; for (int k = 0; k < 3; k++) q[k] = {L / 2 + t.y[k] * r, cy + t.x[k] * r, z}; poly(q, 3, EC[t.c], nullptr, 1, false, true); i++; } }
}
// your own home logo at centre ice: the picture laid flat (from its own texture, so not part of the ice's cache)
static void drawIceLogo() {
  if (!SK || !g_tex) return; const Team &H = SK->T[SK->homeTi]; const double r = 7.6, L = RK.L, cy = RK.cy, z = .032;
  float uv[4]; int tx = 4; if (!customLogo(H.ab.empty() ? H.name : H.ab, uv, 2 * r * C3.F / std::max(1.0, (double)dot(V3{L / 2, cy, 0} - C3.e, C3.f)), tx)) return; uint32_t k = Col(244, 247, 252, 1).pack();   // (the ice is lit evenly)
  auto P = [&](double x, double y) { return V3{L / 2 + y * r, cy + x * r, z}; };   // (as the drawn emblem: reads the right way round from the main camera, its top toward +x)
  V3c a = vt(P(-1, 1), k, uv[0], uv[1]), b = vt(P(1, 1), k, uv[2], uv[1]), c = vt(P(1, -1), k, uv[2], uv[3]), d = vt(P(-1, -1), k, uv[0], uv[3]);
  for (V3c v : {a, b, c, a, c, d}) GL_ICELOGO[tx - 4].push_back(v); }
// the ice and all its markings never change during a game: on the GPU it's built once and reused every frame
static void drawIce() {
  if (!g_gpu) { drawIceGeo(); return; }
#ifdef HOST_BUILD
  if (getenv("CHL_NOICECACHE")) { drawIceGeo(); return; }
#endif
  static std::vector<V3c> C0, C1; static unsigned cg = 0; static uint32_t ck = 0; uint32_t key = (SK ? SK->T[SK->homeTi].col.pack() ^ (SK->T[SK->homeTi].stripe.pack() * 31u) ^ (uint32_t)SK->homeTi * 977u : 0) + (g_tex ? 1 : 0) + (g_natW.on ? 2 : 0);
  if (cg != (SK ? SK->serial : 0) || ck != key || (C1.empty() && C0.empty() && !g_natW.on)) { size_t b0 = GB[0].size(), b1 = GB[1].size(); bool kk = g_keep; g_keep = true; g_iceNat = g_natW.on; drawIceGeo(); g_iceNat = false; g_keep = kk;
    C0.assign(GB[0].begin() + b0, GB[0].end()); C1.assign(GB[1].begin() + b1, GB[1].end()); GB[0].resize(b0); GB[1].resize(b1); cg = SK ? SK->serial : 0; ck = key; g_statVer++;
#ifdef HOST_BUILD
    if (getenv("CHL_PROF")) fprintf(stderr, "ICE cache %zu %zu (GA %zu)\n", C0.size(), C1.size(), GA.size());
#endif
  }
  addStatic(0, C0); addStatic(1, C1);
}
// the arena lights reflected in the polished ice: each light in the roof shows up where the ice mirrors it toward the
// camera - soft white glows, stretched toward you, that slide across the ice as the camera moves (like the real thing)
static void drawIceLights() {
  static const double LX[4] = {.16, .39, .61, .84}, LY[2] = {.27, .73}; const double LZ = 70; V3 E = C3.e;
  for (double fx : LX) for (double fy : LY) {
    V3 Lp = {RK.L * fx, RK.Wd * fy, -LZ}; double t = E.z / (E.z + LZ); V3 P = E + (Lp - E) * t; P.z = .035;
    if (P.x < 4 || P.x > RK.L - 4 || P.y < 4 || P.y > RK.Wd - 4) continue;
    double dx = P.x - E.x, dy = P.y - E.y, dl = hyp(dx, dy); V3 ua = dl > 1 ? V3{dx / dl, dy / dl, 0} : V3{1, 0, 0}, ub = {-ua.y, ua.x, 0};
    double a = 4.5 + dl * .06, b = 2.6; const int N = 16;
    for (int layer = 0; layer < 3; layer++) { double k = 1 - layer * .3; Col c = rgba(255, 255, 255, .09 + layer * .04);
      for (int i = 0; i < N; i++) { double a0 = 2 * PI * i / N, a1 = 2 * PI * (i + 1) / N;
        V3 tri[3] = {P, P + ua * (std::cos(a0) * a * k) + ub * (std::sin(a0) * b * k), P + ua * (std::cos(a1) * a * k) + ub * (std::sin(a1) * b * k)};
        poly(tri, 3, c, nullptr, 1, false, true); } }
  }
}
static void drawBoardsGeo() {
  const auto &O = rinkOutline(); size_t n = O.size(); double cx = RK.L / 2, cy = RK.cy;
  for (size_t i = 0; i < n; i++) {
    Pt a = O[i], b = O[(i + 1) % n]; double mx = (a.x + b.x) / 2, my = (a.y + b.y) / 2;
    V3 in = norm({cx - mx, (cy - my) * 2.3, 0});
    objAt(mx, my, 1);
    quad({a.x, a.y, 0}, {b.x, b.y, 0}, {b.x, b.y, SK_BH}, {a.x, a.y, SK_BH}, hex("#f8fafc"), nullptr);            // the boards
    { V3 k = norm(V3{in.x, in.y, 0}) * .06; V3 a0 = V3{a.x, a.y, 0} + k, b0 = V3{b.x, b.y, 0} + k;      // kick plate: a hair in front of the boards (the same plane flickered)
      quad(a0, b0, b0 + V3{0, 0, .9}, a0 + V3{0, 0, .9}, hex("#f2c230"), nullptr); }
    if (g_tex && hyp(b.x - a.x, b.y - a.y) > 8) { V3 k = norm(V3{in.x, in.y, 0}) * .07; int ad = (int)((i * 5 + 3) % 8);   // (seen from inside the rink: left to right)
      V3 pa = V3{a.x, a.y, 0} + k, pb = V3{b.x, b.y, 0} + k; bool flip = dot(cross(V3{b.x - a.x, b.y - a.y, 0}, V3{0, 0, 1}), in) > 0; if (flip) std::swap(pa, pb);
      decalC(pa + V3{0, 0, 1.0}, pb + V3{0, 0, 1.0}, pb + V3{0, 0, SK_BH - .2}, pa + V3{0, 0, SK_BH - .2}, cell(TA_ADS, (ad % 4) * .25, (ad / 4) * .5, (ad % 4) * .25 + .25, (ad / 4) * .5 + .5), Col(250, 250, 250, 1).pack(), k, 0, false); }
    V3 o = in * -.5; V3 up = {0, 0, 1};
    quad({a.x, a.y, SK_BH}, {b.x, b.y, SK_BH}, V3{b.x, b.y, SK_BH} + o, V3{a.x, a.y, SK_BH} + o, hex("#d43a3a"), &up);   // the top rail
    quad({a.x, a.y, SK_BH}, {b.x, b.y, SK_BH}, {b.x, b.y, SK_BH + 5.5}, {a.x, a.y, SK_BH + 5.5}, rgba(200, 225, 245, .16), nullptr, 1, false);   // glass
    quad({a.x, a.y, SK_BH + 5.38}, {b.x, b.y, SK_BH + 5.38}, {b.x, b.y, SK_BH + 5.55}, {a.x, a.y, SK_BH + 5.55}, rgba(236, 244, 252, .5), nullptr, 1, false);   // (its top edge catching the light)
  }
  // THE STANCHIONS: the glass is in panels, each held in a post on top of the boards - about every 8 ft round the rink,
  // a pale upright with the gap between panels beside it (it's what makes glass read as glass)
  { double per = 0; for (size_t i = 0; i < n; i++) { Pt a = O[i], b = O[(i + 1) % n]; per += hyp(b.x - a.x, b.y - a.y); }
    const int NS = std::max(8, (int)(per / 8)); const double step = per / NS; double acc = 0, next = step * .5;
    for (size_t i = 0; i < n; i++) { Pt a = O[i], b = O[(i + 1) % n]; double sl = hyp(b.x - a.x, b.y - a.y); if (sl < 1e-6) continue; V3 dir = {(b.x - a.x) / sl, (b.y - a.y) / sl, 0}, in = norm({cx - (a.x + b.x) / 2, (cy - (a.y + b.y) / 2) * 2.3, 0});
      while (next <= acc + sl) { double t = next - acc; V3 p = V3{a.x, a.y, 0} + dir * t + in * .05; const double hw = .13, z0 = SK_BH, z1 = SK_BH + 5.45; objAt(p.x, p.y, 1);
        quad(p - dir * hw + V3{0, 0, z0}, p + dir * hw + V3{0, 0, z0}, p + dir * hw + V3{0, 0, z1}, p - dir * hw + V3{0, 0, z1}, rgba(226, 234, 242, .72), nullptr, 1, false);
        quad(p - in * hw + V3{0, 0, z0}, p + in * hw + V3{0, 0, z0}, p + in * hw + V3{0, 0, z1}, p - in * hw + V3{0, 0, z1}, rgba(206, 216, 228, .6), nullptr, 1, false);
        next += step; }
      acc += sl; } }
}
// the boards, ads, rail and glass never move: on the GPU they're built once (lit as seen from inside the rink) and reused
static void drawBoards() {
  if (!g_gpu) { drawBoardsGeo(); return; }
  static std::vector<V3c> C0, C2, C4; static std::vector<ATri> CA; static bool built = false; static bool tex0 = false;
  if (!built || tex0 != g_tex) { size_t b0 = GB[0].size(), b2 = GB[2].size(), b4 = GB[4].size(), ba = GA.size(); bool kk = g_keep; V3 e0 = C3.e; g_keep = true;
    C3.e = {RK.L / 2, RK.cy, 40}; drawBoardsGeo(); C3.e = e0; g_keep = kk;
    C0.assign(GB[0].begin() + b0, GB[0].end()); C2.assign(GB[2].begin() + b2, GB[2].end()); C4.assign(GB[4].begin() + b4, GB[4].end()); CA.assign(GA.begin() + ba, GA.end());
    GB[0].resize(b0); GB[2].resize(b2); GB[4].resize(b4); GA.resize(ba); built = true; tex0 = g_tex; g_statVer++; }
  addStatic(0, C0); addStatic(2, C2); addStatic(4, C4);
  for (ATri t : CA) { V3 c = {(t.v[0].x + t.v[1].x + t.v[2].x) / 3, (t.v[0].y + t.v[1].y + t.v[2].y) / 3, (t.v[0].z + t.v[1].z + t.v[2].z) / 3}; t.d = (float)dot(c - C3.e, C3.f); GA.push_back(t); }
}
// the far end banners and the scoreboard lights (simple)
static void drawArena() {
  ctx.fill("#0e1422"); ctx.fillRect(0, 0, W, H);
  Grad g = gLin(0, 0, 0, H * .45); g.add(0, hex("#060a14")); g.add(1, hex("#18213a")); ctx.fill(g); ctx.fillRect(0, 0, W, H * .45);
  if (g_natW.on) return;   // (the Godot app draws the stands, the ice, its lights and the home crest at centre ice itself)
  if (g_gpu) drawCrowd3(); else { drawCrowd(); flushQ(); }
  drawIce(); drawIceLogo();
  if (g_gpu) drawIceLights();
}

// ---------------------------------------------------------------- smooth shapes (Gouraud: a lit colour per corner)
// heights in the 3D view are drawn 1.7x the physics' (players, nets and the puck are NHL Hitz-sized; the puck's
// flight and the crossbar line up with what the game decides)
static const double VZ = 1.7;
// level of detail: 1 near the camera, down to about .45 far away (fewer sides on every round shape, no reflection)
double g_lod = 1;
static double lodFor(double x, double y, double z) { double dpt = dot(V3{x, y, z} - C3.e, C3.f); return clamp(44 * g_detK / std::max(1.0, dpt), .32, 1); }   // (a player 75 ft away is about 70 px tall: lod .59)
// is something standing at (x, y) anywhere near the picture? (whole models are skipped when it isn't)
static bool g_portrait = false;   // building a card portrait: no camera to cull against
// THE FINER MODELS (Android): every round part built with more sides, limbs curved smoothly through their joints
// (extra rings along a spline), and the gear modelled in detail (gloves with fingers round the stick, sculpted skates
// with laces, holders and steel). It scales with how big a player is on screen: up close twice the detail, far away the
// same as the Vita. The Vita build never turns it on (its models, speed and look are exactly as before).
#if defined(__ANDROID__) || defined(CHL_GODOT)
bool g_hq = true;
#else
bool g_hq = false;   // (the PC build: CHL_HQ=1 shows the Android models)
#endif
static inline double hqMul() { if (!g_hq) return 1; if (g_portrait) return 2; return 1 + clamp((g_lod - .55) / .3, 0, 1); }
static inline int hqN(int n) { return g_hq ? (int)std::lround(n * hqMul()) : n; }
static bool nearView(double x, double y, double z, double r) {
  if (g_portrait) return true;
  V3 c = toCam({x, y, z}); if (c.z < NEARZ - r) return false; double zz = std::max(NEARZ, (double)c.z), m = r * C3.F / zz; Pt q = camProj({c.x, c.y, (float)zz});
  return q.x > -m && q.x < W + m && q.y > -m && q.y < H + m;
}
// ---------------------------------------------------------------- shading: worked out once per VERTEX, not per corner
// A PS2-style light rig in vertex colours: a key light from the rafters, a soft fill from the camera, light bouncing up
// off the ice, a rim of light around every silhouette, and a highlight whose strength is the material's gloss
// (helmets and masks shine, cloth barely does). k scales the colour, s adds white.
struct Lt { float k, s, t = 0; };   // t: warm (the key light from the rafters) against cool (the fill from the camera side)
static float g_gloss = .3f;
static inline Lt lightAt(V3 n) {
#ifdef HOST_BUILD
  if (g_cap) { Lt o; o.k = 1; o.s = 0; o.t = 0; return o; }
#endif
  float key = std::max(0.f, (float)dot(n, LIGHT)), fc = (float)-dot(n, C3.f), fill = std::max(0.f, fc), hemi = .5f + .5f * n.z;
  float k = .3f + .15f * hemi + .48f * key + .18f * fill;   // (the rafters' light does more of the work, the fill from the camera less: shapes read round, the way arena light models them)
  float hv = std::max(0.f, (float)dot(n, g_half)), h2 = hv * hv, h4 = h2 * h2, h8 = h4 * h4, sh = h8 * h4 * g_gloss;
  float rm = 1 - std::min(1.f, std::fabs(fc)); rm = rm * rm * rm * (.07f + .13f * hemi);
  Lt o; o.k = k; o.s = sh + rm; o.t = key - .55f * fill; return o;
}
static inline uint32_t litV(const Col &c, Lt l, float ao = 1) {
#ifdef HOST_BUILD
  if (g_cap) return Col(c.r, c.g, c.b, std::min(1.f, std::max(0.f, l.k * ao))).pack();
#endif
  float k = l.k * ao, s = 255 * l.s * ao, kr = k * (1 + .075f * l.t), kb = k * (1 - .085f * l.t);
  Col o(std::min(255.f, c.r * kr + s), std::min(255.f, c.g * k + s), std::min(255.f, c.b * kb + s * 1.04f), c.a); return o.pack();
}
// a colour as it shows mirrored in the ice: dimmed and cooled (integer maths: this runs for every reflected corner)
static inline uint32_t reflCol(uint32_t k) { uint32_t r = ((k & 255) * 200 >> 8) + 8, g = (((k >> 8) & 255) * 200 >> 8) + 12, b = (((k >> 16) & 255) * 200 >> 8) + 20; return r | g << 8 | b << 16 | (k & 0xff000000u); }
// one shaded triangle whose corners are already lit; nn: its outward side (for culling); t: texture coordinates (or null)
static void striT(V3 a, V3 b, V3 c, uint32_t ca, uint32_t cb, uint32_t cc, V3 nn, const float *t) {
#ifdef HOST_BUILD
  if (g_cap) { g_cap->push_back({{a, b, c}, {ca, cb, cc}, nn, g_capPart}); return; }
#endif
  if (!g_keep) { V3 cen = (a + b + c) * (1.0 / 3); if (dot(nn, cen - C3.e) > 0) return;    // facing away (convex shapes)
    if (dot(a - C3.e, C3.f) < NEARZ || dot(b - C3.e, C3.f) < NEARZ || dot(c - C3.e, C3.f) < NEARZ) return; }
  if (g_gpu) {
    std::vector<V3c> &B = GB[g_buf];
    if (t) { B.push_back(vt(a, ca, t[0], t[1])); B.push_back(vt(b, cb, t[2], t[3])); B.push_back(vt(c, cc, t[4], t[5])); }
    else { B.push_back(vc(a, ca)); B.push_back(vc(b, cb)); B.push_back(vc(c, cc)); }
    if (g_refl && g_lod > .72) for (int i = 0; i < 3; i++) { V3 q = i == 0 ? a : i == 1 ? b : c; uint32_t k = i == 0 ? ca : i == 1 ? cb : cc, rp = reflCol(k); q.z = -q.z;
      if (t && g_buf == 0) GB[2].push_back(vt(q, rp, t[i * 2], t[i * 2 + 1])); else if (!t || (k >> 24) > 250) GB[2].push_back(vc(q, rp)); }
    return;
  }
  Pt s[3]; V3 P[3] = {a, b, c}; for (int i = 0; i < 3; i++) s[i] = camProj(toCam(P[i]));
  double minX = std::min({s[0].x, s[1].x, s[2].x}), maxX = std::max({s[0].x, s[1].x, s[2].x}); if (maxX < 0 || minX > W) return;
  Col avg = litColAvg(ca, cb, cc); V3 cen = (a + b + c) * (1.0 / 3);
  Tri3 tq; for (int i = 0; i < 3; i++) { tq.x[i] = (float)s[i].x; tq.y[i] = (float)s[i].y; } tq.c = avg.pack(); tq.od = (float)g_objDepth; tq.td = (float)dot(cen - C3.e, C3.f); Q.push_back(tq);
}
static inline void striV(V3 a, V3 b, V3 c, uint32_t ca, uint32_t cb, uint32_t cc, V3 nn) { striT(a, b, c, ca, cb, cc, nn, nullptr); }
// a picture from the atlas on a flat four-cornered patch (bottom-left, bottom-right, top-right, top-left), lit like
// the surface it lies on (n: the way it faces). Used for numbers, crests, faces, adverts. Clipped at the near plane.
// buf: 0 / 3 solid, 1 on the ice. False if textures are off (the caller draws its plain version instead).
static bool decalC(V3 bl, V3 br, V3 tr, V3 tl, const TexR &r, uint32_t c, V3 n, int buf, bool cull) {
  if (!g_tex) return false;
  V3 P[4] = {bl, br, tr, tl}; float U[4][2] = {{r.u0, r.v1}, {r.u1, r.v1}, {r.u1, r.v0}, {r.u0, r.v0}};
  if (cull && !g_keep && dot(n, (bl + tr) * .5 - C3.e) > 0) return true;
  V3 O[8]; float OU[8][2]; int k = 0;
  if (g_keep) { for (int i = 0; i < 4; i++) { O[k] = P[i]; OU[k][0] = U[i][0]; OU[k][1] = U[i][1]; k++; } }
  else for (int i = 0; i < 4; i++) { int j = (i + 1) % 4; double da = dot(P[i] - C3.e, C3.f) - NEARZ, db = dot(P[j] - C3.e, C3.f) - NEARZ;
    if (da >= 0) { O[k] = P[i]; OU[k][0] = U[i][0]; OU[k][1] = U[i][1]; k++; }
    if ((da >= 0) != (db >= 0)) { float t = (float)(da / (da - db)); O[k] = P[i] + (P[j] - P[i]) * t; OU[k][0] = U[i][0] + (U[j][0] - U[i][0]) * t; OU[k][1] = U[i][1] + (U[j][1] - U[i][1]) * t; k++; } }
  std::vector<V3c> &B = GB[buf];
  for (int i = 1; i + 1 < k; i++) { B.push_back(vt(O[0], c, OU[0][0], OU[0][1])); B.push_back(vt(O[i], c, OU[i][0], OU[i][1])); B.push_back(vt(O[i + 1], c, OU[i + 1][0], OU[i + 1][1]));
    if (buf == 0 && g_refl) { Col rc((float)((c & 255) * .78 + 8), (float)(((c >> 8) & 255) * .78 + 12), (float)(((c >> 16) & 255) * .78 + 20), (c >> 24) / 255.f); uint32_t rp = rc.pack();
      for (int q = 0; q < 3; q++) { int id = q == 0 ? 0 : i + q - 1; V3 m = O[id]; m.z = -m.z; GB[2].push_back(vt(m, rp, OU[id][0], OU[id][1])); } } }
  return true;
}
static bool decal(V3 bl, V3 br, V3 tr, V3 tl, const TexR &r, Col col, V3 n) { if (!g_tex) return false; return decalC(bl, br, tr, tl, r, litV(col, lightAt(n)), n, g_buf == 3 ? 4 : g_buf); }
// a flat, lit patch lying on a surface (numbers, crests, trim): n is the way it faces
static void patch(const V3 *p, int n, Col col, V3 nrm) {
  uint32_t c = litV(col, lightAt(nrm)); for (int i = 1; i + 1 < n; i++) striV(p[0], p[i], p[i + 1], c, c, c, nrm);
}
// a unit sphere, made once: rings of points with their normals
struct UnitSphere { int st, sl; std::vector<V3> p; };
static const UnitSphere &sphereT(int st, int sl) {
  static std::map<int, UnitSphere> M; int key = st * 100 + sl; auto it = M.find(key); if (it != M.end()) return it->second;
  UnitSphere S; S.st = st; S.sl = sl;
  for (int i = 0; i <= st; i++) { double v = PI * i / st, z = std::cos(v), r = std::sin(v); for (int j = 0; j <= sl; j++) { double u = 2 * PI * j / sl; S.p.push_back({r * std::cos(u), r * std::sin(u), z}); } }
  return M[key] = S;
}
// an ellipsoid: centre c in frame m, radii (along the frame's x, y, z); aoLow darkens its underside (0 = not at all)
static void blob(const M3 &m, V3 c, V3 r, Col col, int st = 5, int sl = 8, float aoLow = 0, const TexR *tr = nullptr) {
  st = std::max(3, (int)std::lround((st - 1) * (.4 + .6 * g_lod))); sl = std::max(5, (int)std::lround((sl - 2) * g_lod));
  if (g_hq) { st = std::min(16, hqN(st)); sl = std::min(28, hqN(sl)); }
  const UnitSphere &S = sphereT(st, sl); V3 o = m.ap(c);
  static V3 P[512], N[512]; static uint32_t Cc[512]; int nv = (S.st + 1) * (S.sl + 1); if (nv > 512) return;
  V3 ax = m.X * r.x, ay = m.Y * r.y, az = m.Z * r.z, bx = m.X * (1 / r.x), by = m.Y * (1 / r.y), bz = m.Z * (1 / r.z);
  for (int i = 0; i < nv; i++) { const V3 &q = S.p[i]; P[i] = o + ax * q.x + ay * q.y + az * q.z; N[i] = norm(bx * q.x + by * q.y + bz * q.z);
    Cc[i] = litV(col, lightAt(N[i]), aoLow > 0 ? 1 - aoLow * std::max(0.f, -q.z) : 1); }
  for (int i = 0; i < S.st; i++) for (int j = 0; j < S.sl; j++) {
    int a = i * (S.sl + 1) + j, b = a + S.sl + 1, c2 = b + 1, d = a + 1;
    if (tr && g_tex) { float u0 = tr->u0 + (tr->u1 - tr->u0) * j / S.sl, u1 = tr->u0 + (tr->u1 - tr->u0) * (j + 1) / S.sl, v0 = tr->v0 + (tr->v1 - tr->v0) * i / S.st, v1 = tr->v0 + (tr->v1 - tr->v0) * (i + 1) / S.st;
      float t1[6] = {u0, v0, u1, v1, u0, v1}, t2[6] = {u0, v0, u1, v0, u1, v1};
      if (i > 0) striT(P[a], P[c2], P[b], Cc[a], Cc[c2], Cc[b], N[a] + N[c2] + N[b], t1);
      if (i < S.st - 1) striT(P[a], P[d], P[c2], Cc[a], Cc[d], Cc[c2], N[a] + N[d] + N[c2], t2); continue; }
    if (i > 0) striV(P[a], P[c2], P[b], Cc[a], Cc[c2], Cc[b], N[a] + N[c2] + N[b]);   // (wound so the normals face out)
    if (i < S.st - 1) striV(P[a], P[d], P[c2], Cc[a], Cc[d], Cc[c2], N[a] + N[d] + N[c2]);
  }
}
static void ball(V3 c, double r, Col col, int st = 4, int sl = 7) { M3 m = frameAt(c.x, c.y, c.z, 0); blob(m, {0, 0, 0}, {r, r, r}, col, st, sl); }
// a tapered tube from a (radius ra) to b (radius rb), with round ends
static void tube(V3 a, V3 b, double ra, double rb, Col col, int n = 7, bool caps = true) {
  n = std::max(3, (int)std::lround((n - 1) * g_lod)); n = std::min(g_hq ? 32 : 16, hqN(n));
  V3 d = b - a; double L = std::sqrt(dot(d, d)); if (L < 1e-4) return; V3 z = d * (1 / L);
  V3 x = std::fabs(z.z) < .9 ? norm(cross(z, {0, 0, 1})) : norm(cross(z, {1, 0, 0})), y = cross(z, x);
  double sl = (ra - rb) / L;   // the side's slope: normals tilt toward the thin end
  static const struct Circ { float c[33][33], s[33][33]; Circ() { for (int k = 1; k <= 32; k++) for (int i = 0; i <= k; i++) { c[k][i] = (float)std::cos(2 * PI * i / k); s[k][i] = (float)std::sin(2 * PI * i / k); } } } T;
  V3 A[33], Bq[33], Nn[33]; uint32_t Cc[33];
  for (int i = 0; i <= n; i++) { V3 r0 = x * T.c[n][i] + y * T.s[n][i]; Nn[i] = norm(r0 + z * sl); A[i] = a + r0 * ra; Bq[i] = b + r0 * rb; Cc[i] = litV(col, lightAt(Nn[i])); }
  for (int i = 0; i < n; i++) { V3 nn = Nn[i] + Nn[i + 1]; striV(A[i], A[i + 1], Bq[i + 1], Cc[i], Cc[i + 1], Cc[i + 1], nn); striV(A[i], Bq[i + 1], Bq[i], Cc[i], Cc[i + 1], Cc[i], nn); }
  if (caps) { ball(a, ra, col, 4, n); ball(b, rb, col, 4, n); }   // (blob trims these to 3 x n-2)
}
// a box with its edges softened by the shading (pads, blockers, skates)
static void rbox(const M3 &m, V3 c, V3 h, Col col, double soft = .9) {
  static const int F[6][4] = {{4, 6, 7, 5}, {0, 1, 3, 2}, {2, 3, 7, 6}, {0, 4, 5, 1}, {1, 5, 7, 3}, {0, 2, 6, 4}};
  V3 P[8], Nc[8]; int i = 0;
  for (int sx = -1; sx <= 1; sx += 2) for (int sy = -1; sy <= 1; sy += 2) for (int sz = -1; sz <= 1; sz += 2) { P[i] = m.ap({c.x + sx * h.x, c.y + sy * h.y, c.z + sz * h.z}); Nc[i] = (m.X * sx + m.Y * sy + m.Z * sz) * (soft * .57735); i++; }
  const V3 Fn[6] = {m.X, m.X * -1, m.Y, m.Y * -1, m.Z, m.Z * -1};
  for (int f = 0; f < 6; f++) { if (!g_keep && dot(Fn[f], P[F[f][0]] - C3.e) > 0) continue;
    uint32_t cc[4]; for (int k = 0; k < 4; k++) cc[k] = litV(col, lightAt(norm(Fn[f] + Nc[F[f][k]])));
    striV(P[F[f][0]], P[F[f][1]], P[F[f][2]], cc[0], cc[1], cc[2], Fn[f]); striV(P[F[f][0]], P[F[f][2]], P[F[f][3]], cc[0], cc[2], cc[3], Fn[f]); }
}

// ---------------------------------------------------------------- lofted surfaces: rings swept along a path
// each ring: centre c, axes u (radius a) and v (radius b), a superellipse profile (n = 2 round, higher = boxier),
// the colour of the band from this ring to the next, and ao: how much light reaches it (creases, hems and the
// places where two parts meet are darkened - baked ambient occlusion). Smooth normals from the grid itself;
// every vertex is lit once.
struct Ring { V3 c, u, v; double a, b, n; Col col; float ao = 1, tv = 0; };   // tv: where this ring is down the texture (0 top .. 1 bottom)
// the superellipse round a ring, made once per (segments, shape) and shared: x, y per segment, no pow per frame
static const float *ringTab(int seg, double n) {
  static std::map<int, std::vector<float>> tab; int key = seg * 1000 + (int)std::lround(n * 100); auto it = tab.find(key);
  if (it == tab.end()) { std::vector<float> t2((size_t)seg * 2); double e = 2 / (std::lround(n * 100) / 100.0);
    for (int j = 0; j < seg; j++) { double t = 2 * PI * j / seg, cs = std::cos(t), sn = std::sin(t); t2[(size_t)j * 2] = (float)((cs < 0 ? -1 : 1) * std::pow(std::fabs(cs), e)); t2[(size_t)j * 2 + 1] = (float)((sn < 0 ? -1 : 1) * std::pow(std::fabs(sn), e)); }
    it = tab.emplace(key, std::move(t2)).first; }
  return it->second.data(); }
template <class CF> static void loftF(const std::vector<Ring> &R, int seg, bool capA, bool capB, CF colf, const TexR *tr = nullptr, int urep = 1) {
  if (!g_tex) tr = nullptr;
  int nr = (int)R.size(); if (nr < 2) return;
  static std::vector<V3> P, N; static std::vector<Lt> Lv; P.resize(nr * seg); N.resize(nr * seg); Lv.resize(nr * seg);
  for (int i = 0; i < nr; i++) {
    const float *pr = ringTab(seg, R[i].n); V3 ua = R[i].u * R[i].a, vb = R[i].v * R[i].b;
    for (int j = 0; j < seg; j++) P[i * seg + j] = R[i].c + ua * pr[j * 2] + vb * pr[j * 2 + 1]; }
  for (int i = 0; i < nr; i++) for (int j = 0; j < seg; j++) {
    V3 tj = P[i * seg + (j + 1) % seg] - P[i * seg + (j + seg - 1) % seg], ti = P[std::min(nr - 1, i + 1) * seg + j] - P[std::max(0, i - 1) * seg + j];
    V3 n = norm(cross(tj, ti)); if (dot(n, P[i * seg + j] - R[i].c) < 0) n = n * -1; N[i * seg + j] = n; Lt l = lightAt(n); l.k *= R[i].ao; l.s *= R[i].ao; Lv[i * seg + j] = l; }
  for (int i = 0; i + 1 < nr; i++) for (int j = 0; j < seg; j++) {
    int a = i * seg + j, b = i * seg + (j + 1) % seg, c = (i + 1) * seg + (j + 1) % seg, d = (i + 1) * seg + j;
    Col col = colf(i, j, R[i].col); if (col.a <= 0) continue;   // (alpha 0: a hole in the surface)
    V3 nn = N[a] + N[b] + N[c] + N[d];
    if (!g_keep && dot(nn, P[a] - C3.e) > 0 && dot(nn, P[c] - C3.e) > 0) continue;
    uint32_t ca = litV(col, Lv[a]), cb = litV(col, Lv[b]), cc = litV(col, Lv[c]), cd = litV(col, Lv[d]);
    if (tr) { float fu = (float)j * urep / seg; fu -= std::floor(fu); float du = tr->u1 - tr->u0, dv = tr->v1 - tr->v0, u0 = tr->u0 + du * fu, u1 = tr->u0 + du * (fu + (float)urep / seg), v0 = tr->v0 + dv * R[i].tv, v1 = tr->v0 + dv * R[i + 1].tv;
      float t1[6] = {u0, v0, u1, v0, u1, v1}, t2[6] = {u0, v0, u1, v1, u0, v1}; striT(P[a], P[b], P[c], ca, cb, cc, nn, t1); striT(P[a], P[c], P[d], ca, cc, cd, nn, t2); continue; }
    striV(P[a], P[b], P[c], ca, cb, cc, nn); striV(P[a], P[c], P[d], ca, cc, cd, nn); }
  auto cap = [&](int i, double sgn) { V3 ax = norm(R[std::min(nr - 1, i + (sgn > 0 ? 0 : 1))].c - R[std::max(0, i - (sgn > 0 ? 1 : 0))].c) * sgn, ctr = R[i].c + ax * (std::min(R[i].a, R[i].b) * .35);
    uint32_t cx = litV(R[i].col, lightAt(ax), R[i].ao);
    for (int j = 0; j < seg; j++) { int a = i * seg + j, b = i * seg + (j + 1) % seg; striV(P[a], P[b], ctr, litV(R[i].col, Lv[a]), litV(R[i].col, Lv[b]), cx, N[a] + N[b] + ax); } };
  if (capA) cap(0, -1); if (capB) cap(nr - 1, 1);
}
static void loft(const std::vector<Ring> &R, int seg, bool capA, bool capB, const TexR *tr = nullptr, int urep = 1) { loftF(R, seg, capA, capB, [](int, int, Col c) { return c; }, tr, urep); }
static inline V3 lerp3(V3 a, V3 b, double t) { return a + (b - a) * t; }
static inline double hyp3(V3 v) { return std::sqrt(dot(v, v)); }
static inline double crS(double p0, double p1, double p2, double p3, double t) {   // Catmull-Rom, one number
  double t2 = t * t, t3 = t2 * t; return .5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (-p0 + 3 * p1 - 3 * p2 + p3) * t3); }
static inline V3 crV(V3 p0, V3 p1, V3 p2, V3 p3, double t) { return {crS(p0.x, p1.x, p2.x, p3.x, t), crS(p0.y, p1.y, p2.y, p3.y, t), crS(p0.z, p1.z, p2.z, p3.z, t)}; }

// two axes across a direction (for round sections along it)
static void across(V3 d, V3 hint, V3 &u, V3 &v) { u = norm(hint - d * dot(hint, d)); if (dot(u, u) < .5) u = norm(cross(d, {0, 0, 1})); v = norm(cross(d, u)); }
// a limb along a path: at each point a radius, the colour of the band that starts there, and its ao
struct LP { V3 p; double r; Col c; float ao = 1; double n = 2, rb = 0; };   // rb: a different radius across (0 = round)
static const TexR *g_limbTex = nullptr;   // the cloth the next limbs are made of (their length runs down it)
static void limbN(const LP *L, int n, V3 hint, int seg, bool capA, bool capB) {
  static std::vector<Ring> R; R.clear(); seg = std::max(5, (int)std::lround(seg * g_lod)); seg = hqN(seg);
  // (the finer models: extra points between the given ones, on a smooth curve through them - knees and elbows bend
  // round instead of meeting at a corner)
  static std::vector<LP> S2; const int sub = g_hq && n > 2 ? (int)std::lround(hqMul() * 1.5) - 1 : 0;
  if (sub > 0) { S2.clear(); for (int i = 0; i < n; i++) { S2.push_back(L[i]); if (i + 1 >= n) break;
      const V3 p0 = L[i > 0 ? i - 1 : 0].p, p1 = L[i].p, p2 = L[i + 1].p, p3 = L[std::min(n - 1, i + 2)].p;
      for (int q = 1; q <= sub; q++) { const double t = (double)q / (sub + 1); LP m = L[i]; m.p = crV(p0, p1, p2, p3, t); m.r = L[i].r + (L[i + 1].r - L[i].r) * t;
        m.rb = (L[i].rb > 0 || L[i + 1].rb > 0) ? (L[i].rb > 0 ? L[i].rb : L[i].r) + ((L[i + 1].rb > 0 ? L[i + 1].rb : L[i + 1].r) - (L[i].rb > 0 ? L[i].rb : L[i].r)) * t : 0;
        m.n = L[i].n + (L[i + 1].n - L[i].n) * t; m.ao = (float)(L[i].ao + (L[i + 1].ao - L[i].ao) * t); S2.push_back(m); } }
    L = S2.data(); n = (int)S2.size(); }
  for (int i = 0; i < n; i++) { V3 d = norm(L[std::min(n - 1, i + 1)].p - L[i > 0 ? i - 1 : 0].p); V3 u, v; across(d, hint, u, v);
    Ring r; r.c = L[i].p; r.u = u; r.v = v; r.a = L[i].r; r.b = L[i].rb > 0 ? L[i].rb : L[i].r; r.n = L[i].n; r.col = L[i].c; r.ao = L[i].ao; r.tv = n > 1 ? (float)i / (n - 1) : 0; R.push_back(r); }
  loft(R, seg, capA, capB, g_limbTex);
}
static void limb(std::initializer_list<LP> L, V3 hint, int seg, bool capA, bool capB) { limbN(L.begin(), (int)L.size(), hint, seg, capA, capB); }
// a number painted on a surface: seven-segment digits, h tall, centred at c; right: the reader's right, up, n: facing
static void paintNum(int num, V3 c, V3 right, V3 up, V3 n, double h, Col col) {
  static const unsigned char SEGS[10] = {0x77, 0x24, 0x5d, 0x6d, 0x2e, 0x6b, 0x7b, 0x25, 0x7f, 0x6f};   // bits: top, upper-left, upper-right, middle, lower-left, lower-right, bottom
  int d[2] = {num / 10 % 10, num % 10}, nd = num >= 10 ? 2 : 1; double w = h * .5, t = h * .16, gap = h * .14, tot = nd * w + (nd - 1) * gap;
  for (int k = 0; k < nd; k++) { int dg = nd == 2 ? d[k] : d[1]; V3 o = c + right * (-tot / 2 + k * (w + gap) + w / 2); unsigned m = SEGS[dg];
    auto bar = [&](double x0, double y0, double x1, double y1) { V3 q[4] = {o + right * x0 + up * y0, o + right * x1 + up * y0, o + right * x1 + up * y1, o + right * x0 + up * y1}; patch(q, 4, col, n); };
    double hw = w / 2, hh = h / 2;
    if (m & 1) bar(-hw, hh - t, hw, hh); if (m & 2) bar(-hw, 0, -hw + t, hh); if (m & 4) bar(hw - t, 0, hw, hh); if (m & 8) bar(-hw, -t / 2, hw, t / 2);
    if (m & 16) bar(-hw, -hh, -hw + t, 0); if (m & 32) bar(hw - t, -hh, hw, 0); if (m & 64) bar(-hw, -hh, hw, -hh + t); }
}

// ---------------------------------------------------------------- nets: NHL shape (posts, crossbar, the rounded base hoop, mesh)
static void drawNetGeo(int side) {
  // an NHL-style net: red posts and crossbar; a shallow white top shelf curving back from the crossbar; a deep
  // rounded base frame wrapped in thick white padding; ONE thick padded centre support from the back of the top
  // shelf down to the back of the base; the mesh runs right up to the posts and the crossbar
  const double gx = defendX(side), d = -tdir(side), cy = RK.cy, hw = RK.post, h = (PZ + .2) * VZ, dp = RK.netD * 1.25, r = .2;
  Col red = hex("#d42020"), white = hex("#eef2f7"), padC = hex("#e7ebf1"), mesh = rgba(236, 240, 246, .22), cord = hex("#eef2f7");
  objAt(gx + d * dp * .5, cy, 1.5);
  // the frame paths: the base sweeps well back (a rounded "D"), the top shelf is about half as deep
  const int N = 28; std::vector<V3> base, top, bn;
  // both frames are the same rounded "D" (a superellipse by angle): flat sides running straight back from the
  // posts, a rounded back. They start exactly at the posts, so the side mesh closes against them
  auto se = [](double v) { return (v < 0 ? -1 : 1) * std::pow(std::fabs(v), 2 / 3.2); };
  for (int i = 0; i <= N; i++) { double a = -PI / 2 + PI * i / N, cx = i == 0 || i == N ? 0 : se(std::cos(a)), sy = i == 0 ? -1 : i == N ? 1 : se(std::sin(a));
    base.push_back({gx + d * dp * cx, cy + sy * hw, .3}); top.push_back({gx + d * dp * .46 * cx, cy + sy * hw, h - .05}); }
  for (int i = 0; i <= N; i++) { V3 tg = base[std::min(N, i + 1)] - base[std::max(0, i - 1)]; V3 o = norm(cross(tg, {0, 0, 1})); if (dot(o, V3{d, 0, 0} + V3{0, base[i].y - cy, 0} * .2) < 0) o = o * -1; bn.push_back(o); }
  // the padded base: a soft white cushion following the frame on the ice
  { std::vector<Ring> R; for (int i = 0; i <= N; i++) R.push_back({base[i] + V3{0, 0, -.02}, bn[i], {0, 0, 1}, .36, .32, 2.6, padC}); loft(R, 8, true, true); }
  // the top shelf tube and the single centre support (thick and padded), leaning from the shelf's back to the base's back
  for (int i = 0; i < N; i++) tube(top[i], top[i + 1], r * .55, r * .55, white, 6, false);
  { V3 tc = top[N / 2], bc = base[N / 2] + V3{-d * .3, 0, .2}; tube(tc, bc, .3, .3, white, 8, false); blob(frameAt(tc.x, tc.y, tc.z, 0), {0, 0, 0}, {.3, .3, .3}, white, 4, 8); }
  // a water bottle on the top shelf
  { V3 wb = top[N / 2 - 6] + V3{-d * .4, 0, .25}; M3 m = frameAt(wb.x, wb.y, wb.z, PI / 2 + .3); rbox(m, {0, 0, 0}, {.5, .18, .18}, hex("#dc2626"), .9); rbox(m, {.52, 0, 0}, {.08, .1, .1}, white, .6); }
  // posts and crossbar (red, rounded), with white base plates where they meet the padding
  V3 pl = {gx, cy - hw, 0}, pr = {gx, cy + hw, 0};
  tube(pl, pl + V3{0, 0, h}, r, r, red, 10); tube(pr, pr + V3{0, 0, h}, r, r, red, 10); tube(pl + V3{0, 0, h}, pr + V3{0, 0, h}, r, r, red, 10, false);
  for (V3 p : {pl, pr}) blob(frameAt(p.x, p.y, .5, 0), {0, 0, 0}, {.3, .3, .1}, white, 3, 8);
  // the mesh: see-through panels with a fine grid of cords (thin flat strips, two triangles each)
  auto cordS = [&](V3 a, V3 b, V3 n) { V3 w = cross(b - a, n); double l = std::sqrt(dot(w, w)); if (l < 1e-6) return; w = w * (.034 / l); quad(a - w, b - w, b + w, a + w, cord, nullptr, 1, false); };
  V3 cb = {gx, cy, 0};
  for (int i = 0; i < N; i++) quad(base[i] + V3{0, 0, .3}, base[i + 1] + V3{0, 0, .3}, top[i + 1], top[i], mesh, nullptr, 1, false);
  auto cbar = [&](int i) { return V3{gx, top[i].y, h}; };   // the point on the crossbar straight in front of top[i]
  for (int i = 0; i < N; i++) quad(cbar(i), cbar(i + 1), top[i + 1], top[i], mesh, nullptr, 1, false);
  const int RW = 9;   // back wall: rows around, columns up
  for (int i = 0; i <= N; i++) cordS(base[i] + V3{0, 0, .3}, top[i], bn[i]);
  for (int k = 1; k <= RW; k++) { double z = (double)k / (RW + 1); for (int i = 0; i < N; i++) {
    V3 a = lerp3(base[i] + V3{0, 0, .3}, top[i], z), b = lerp3(base[i + 1] + V3{0, 0, .3}, top[i + 1], z); cordS(a, b, bn[i]); } }
  for (int i = 1; i < N; i++) cordS(cbar(i), top[i], {0, 0, 1});   // the roof
  for (int k = 1; k <= 3; k++) { double z = k / 4.0; for (int i = 0; i < N; i++) {
    V3 a = lerp3(cbar(i), top[i], z), b = lerp3(cbar(i + 1), top[i + 1], z); cordS(a, b, {0, 0, 1}); } }
  (void)cb;
}
// the net never changes: on the GPU path it's built once (every face kept) and copied in each frame
static void drawNet(int side) {
  const double gx = defendX(side), d = -tdir(side), cy = RK.cy, dp = RK.netD * 1.25;
  if (!g_gpu) drawNetGeo(side);
  else if (g_natW.on) return;   // (the Godot app draws the nets, their bulge and the water bottle: NatArena)
  else {
    static std::vector<V3c> C[2][3]; static std::vector<ATri> CA[2]; static bool built[2] = {false, false};
    if (!built[side]) { size_t b0 = GB[0].size(), b2 = GB[2].size(), ba = GA.size(); bool kr = g_refl; g_keep = true; g_refl = true; drawNetGeo(side); g_keep = false; g_refl = kr;
      C[side][0].assign(GB[0].begin() + b0, GB[0].end()); C[side][2].assign(GB[2].begin() + b2, GB[2].end()); CA[side].assign(GA.begin() + ba, GA.end());
      GB[0].resize(b0); GB[2].resize(b2); GA.resize(ba); built[side] = true; g_statVer++; }
    if (nearView(gx + d * dp * .5, cy, 2, 9)) addStatic(0, C[side][0]);   // (out of the picture: nothing to draw)
    if (nearView(gx + d * dp * .5, cy, -2, 9)) addStatic(2, C[side][2]);
    if (!nearView(gx + d * dp * .5, cy, 2, 9)) return;
    double dd = dot(V3{gx + d * dp * .5, cy, 2} - C3.e, C3.f); for (ATri t : CA[side]) { t.d = (float)dd; GA.push_back(t); }
  }
  // a goal: the bulge
  const NetBulge &nb = SK->nb[side == 0 ? 0 : 1]; if (nb.on) { double k = std::max(0.0, 1 - nb.t / .6); blob(frameAt(gx + d * (dp + .5 * k), cy + nb.y, 1.6, 0), {0, 0, 0}, {.6 * k + .05, 1.3, 1.2}, rgba(240, 244, 250, .5)); }
}

// ---------------------------------------------------------------- people: PS2-era sports-game players
// Built from lofted surfaces (smooth, with real silhouettes) instead of boxes and balls: hockey pants, socks with
// their stripes over shin pads, skates with a white holder and steel, a jersey with a hem band, sleeve bands, a
// shoulder yoke, a crest and his number on the back, big cuffed gloves, a helmet with a visor.
static const double SCL = 1.6, GSCL = 1.72, GHEAD = GSCL / 1.3 * 1.18;   // (a goalie: bigger than a skater - 6'2" and up, plus his gear. Drawn to the scale of the net (8.2 ft x 5.3 ft here, a third bigger than life) so he fills it like a real goalie does; was 1.38)
// GHEAD: a goalie's head, scaled with his body (the mask is about a third of his shoulders' width)
struct Kit { Col jersey, stripe, trim, pants, helm, skin, sock, glove, num;
  Col yoke, yedge, forearm, cuff, collar, vneck, lace, numSh; int style = 0;   // (the sweater's design: kitDesign)
  Col mc[31]; };                                                                // (every colour slot of the pack's skater)
double g_idleT = -1;            // (Be a Pro's player screen: the idle's clock; < 0 off)
static bool g_prevBody = false;  // (that screen's skater: his face's build as the creator shows it)
extern uint32_t g_previewShape;
static const Kit *g_kitOv = nullptr;   // a card portrait's kit
// a kit's third colour: the club's real trim when it has one that shows against the jersey and stripe, else white, or grey or navy
static Col kitTrim(Col jersey, Col stripe, const Col *pal) {
  auto apart = [](Col a, Col b) { return std::fabs(a.r - b.r) + std::fabs(a.g - b.g) + std::fabs(a.b - b.b) > 90; };
  if (pal) for (int i = 2; i < 4; i++) if (apart(pal[i], jersey) && apart(pal[i], stripe)) return pal[i];
  if (pal) return stripe;   // (a club in two colours - red and white, blue and white - wears just the two)
  double lj = lum(jersey), ls = lum(stripe); return (lj > .78 || ls > .78) ? (lj < .3 || ls < .3 ? hex("#aab4c4") : hex("#1c2636")) : hex("#f4f6f9"); }
// the sweater's design, as NHL sweaters are made. The pack's skater has each part as its own colour slot (the yoke and the
// stripe on its edge, the collar and its V, the upper arm, six narrow bands at the hem and below the elbows, the forearm,
// the cuff, five bands on the socks), and a style paints them. In a style each letter is a colour of the club's:
//   J the body  S the stripe  T the trim (the third colour)  D dark (the club's dark, else near black)
//   K a darker tone of the body  L a lighter one  W white
// The hem's and the elbows' six bands read from the bottom (the hem's) and from the elbow down (the sleeve's)
struct SweaterStyle { const char *nm, *hem, *elb, *sock; char yoke, yedge, upper, fore, cuff, collar, glove; };
static const SweaterStyle STYLES[] = {
  {"classic",          "SSTTSS", "SSTTSS", "STTTS", 'J', 'J', 'J', 'J', 'S', 'D', 'D'},   // three wide bands (Vancouver's skate sweater)
  {"yoke",             "SSTTSS", "STTTTS", "SSTSS", 'D', 'S', 'J', 'D', 'D', 'D', 'D'},   // a dark yoke edged in the stripe, dark forearms (Florida's remix)
  {"contrast yoke",    "TSSSST", "TSSSST", "TSSST", 'S', 'T', 'J', 'J', 'S', 'S', 'D'},   // the yoke in the stripe colour, edged in the trim
  {"twin",             "JSJJSJ", "JSJJSJ", "SJJJS", 'J', 'J', 'J', 'J', 'S', 'S', 'D'},   // two thin stripes, the body between
  {"wide band",        "JSSSSJ", "SSSSSS", "JSSSJ", 'J', 'J', 'J', 'J', 'J', 'S', 'D'},   // one broad band
  {"bordered",         "TSSSST", "TSSSST", "TSSST", 'J', 'J', 'J', 'J', 'T', 'T', 'D'},   // a broad band edged in the trim
  {"triple",           "SJTTJS", "SJTTJS", "SJTJS", 'J', 'J', 'J', 'J', 'S', 'D', 'D'},   // a trim band between two stripes, the body between them
  {"tonal",            "LLKKLL", "LLKKLL", "LKKKL", 'K', 'L', 'J', 'K', 'K', 'K', 'D'},   // tones of the body's own colour (a modern third)
  {"dark sleeves",     "SSJJSS", "SSJJSS", "SSJSS", 'J', 'J', 'D', 'D', 'S', 'D', 'D'},   // the sleeves dark, striped in the body's colour
  {"shoulder caps",    "JJSSJJ", "SSJJSS", "JSSSJ", 'D', 'D', 'J', 'J', 'S', 'D', 'D'},   // a dark yoke without an edge, one thin hem stripe
  {"minimal",          "JJJJJJ", "JSSSSJ", "JJSJJ", 'J', 'J', 'J', 'J', 'S', 'S', 'J'},   // plain at the hem, one band at the elbow
  {"retro",            "SJSSJS", "SJSSJS", "SJSJS", 'J', 'J', 'J', 'J', 'S', 'S', 'D'},   // thin, gap, broad, gap, thin
  {"yoke twin",        "JSJJSJ", "JSJJSJ", "SJJJS", 'D', 'S', 'J', 'J', 'D', 'D', 'D'},   // a dark yoke, two thin stripes
  {"contrast sleeves", "SSTTSS", "TTJJTT", "STTTS", 'J', 'J', 'S', 'S', 'T', 'S', 'S'},   // the sleeves in the stripe colour
};
static const int NSTYLES = (int)(sizeof STYLES / sizeof STYLES[0]);
static uint32_t kitHash(const std::string &ab) { uint32_t h = 2166136261u; for (char c : ab) h = (h ^ (uint8_t)c) * 16777619u; return h; }
static int kitStyleOf(const std::string &ab) {
  if (ab == "FLA") return 1; if (ab == "VAN") return 0;
  return (int)(kitHash(ab) % NSTYLES); }
static bool kitApart(Col a, Col b) { return std::fabs(lum(a) - lum(b)) > .12 || std::fabs(a.r - b.r) + std::fabs(a.g - b.g) + std::fabs(a.b - b.b) > 110; }
// swapST: the club's stripe and trim the other way round (more variety: some clubs lead with their third colour)
static void kitDesign(Kit &k, int style, bool swapST = false) {
  style = ((style % NSTYLES) + NSTYLES) % NSTYLES; k.style = style; const SweaterStyle &S = STYLES[style];
  const Col J = k.jersey; const bool light = lum(J) > .8;
  Col St = k.stripe, Tr = k.trim;
  if (swapST && kitApart(Tr, J)) std::swap(St, Tr);
  if (!kitApart(St, J)) St = lum(J) > .5 ? hex("#141821") : hex("#f4f6f8");               // (a stripe you can see)
  if (!kitApart(Tr, J) || !kitApart(Tr, St)) Tr = lum(St) > .5 ? shade(St, -.38) : shade(St, .42);
  const Col D = kitApart(k.pants, J) ? k.pants : lum(J) > .2 ? hex("#141821") : shade(St, -.2);
  auto C = [&](char t) -> Col {
    if (light && (t == 'K' || t == 'L')) t = t == 'K' ? 'S' : 'T';                         // (tones of a white road sweater: its colours instead)
    switch (t) { case 'S': return St; case 'T': return Tr; case 'D': return D; case 'W': return hex("#f4f6f8");
      case 'K': return lum(J) < .12 ? shade(J, .3) : shade(J, -.3); case 'L': return lum(J) > .7 ? shade(J, -.16) : shade(J, .26); default: return J; } };
  k.stripe = St; k.trim = Tr;
  k.yoke = C(S.yoke); k.yedge = C(S.yedge); k.forearm = C(S.fore); k.cuff = C(S.cuff); k.collar = C(S.collar);
  // the gloves: the club's dark colour (its pants', else its sweater's, else near black), or a style's own where it's dark enough
  const Col gDark = lum(k.pants) < .45 ? k.pants : lum(J) < .45 ? J : hex("#141821");
  k.glove = S.glove == 'D' ? gDark : C(S.glove);
  if (!kitApart(k.yedge, k.yoke) && kitApart(k.yoke, J)) k.yedge = kitApart(St, k.yoke) ? St : kitApart(Tr, k.yoke) ? Tr : J;   // (an edge you can see)
  if (lum(k.glove) > .62) k.glove = gDark;                                                 // (no white or grey gloves)
  const Col upper = C(S.upper);
  // the collar's V: on a yoked sweater an insert of the body's colour laced in the collar's; else the collar's own colour
  const bool yoked = kitApart(k.yoke, J);
  if (yoked) { k.vneck = J; k.lace = k.collar; } else { k.vneck = k.collar; k.lace = kitApart(St, k.collar) ? St : lum(k.collar) > .55 ? hex("#1b2230") : hex("#f1f4f8"); }
  if (!kitApart(k.lace, k.vneck)) k.lace = lum(k.vneck) > .55 ? hex("#1b2230") : hex("#f1f4f8");
  // the shoulder numbers: on the yoke where there is one, else on the upper arm
  const Col under = yoked ? k.yoke : upper; k.numSh = lum(under) > .55 ? hex("#16202e") : hex("#f8fafc");
  // every slot, as the pack numbers them (tools/make_skater.py MAT)
  Col *m = k.mc; m[0] = J; m[1] = St; m[2] = Tr; m[3] = k.pants; m[4] = k.sock; m[5] = k.collar; m[6] = St; m[7] = Col(22, 24, 30, 1);
  m[8] = k.yoke; m[9] = k.yedge; m[10] = k.forearm; m[11] = k.cuff; m[12] = k.vneck; m[13] = upper;
  for (int i = 0; i < 6; i++) { m[14 + i] = C(S.hem[i]); m[20 + i] = C(S.elb[i]); }
  for (int i = 0; i < 5; i++) m[26 + i] = C(S.sock[i]); }
static Kit kitFor(const std::string &ab, Col col, Col stripe, bool awayKit);
static Kit kitOf(int team) { if (g_kitOv) return *g_kitOv; const Team &T = SK->T[team]; return kitFor(T.ab, T.col, T.stripe, T.awayKit); }
// a club's kit from its abbreviation and colours (home, or the white road sweater)
static Kit kitFor(const std::string &ab, Col col, Col stripe, bool awayKit) {
  struct { std::string ab; Col col, stripe; bool awayKit; } T{ab, col, stripe, awayKit};
  Kit k; k.jersey = T.col; k.stripe = T.stripe; double lj = lum(T.col), ls = lum(T.stripe);
  Col pal[4]; const bool hasPal = teamPal(T.ab, pal); k.trim = kitTrim(T.col, T.stripe, hasPal ? pal : nullptr);   // the third colour of the kit
  // NHL style: pants, helmet and gloves in the club's dark colour (black or navy where it has one: Boston, Pittsburgh,
  // Chicago...), else in the jersey's own colour (red for Detroit, blue for Toronto); the gloves cuffed in the stripe
  { Col dk = lj > .78 ? shade(T.stripe, -.3) : shade(T.col, -.1); if (hasPal) { double best = .2; for (int i = 0; i < 4; i++) { double l = lum(pal[i]); if (l < best) { best = l; dk = pal[i]; } } }
    if (lum(dk) < .06) dk = hex("#15181f");
    k.pants = dk; k.helm = shade(dk, .06); k.glove = dk; }
  k.skin = hex("#e0a878"); k.sock = T.col; k.num = lj > .6 ? hex("#16202e") : hex("#f8fafc");
  if (T.awayKit) {   // the road sweater: white, striped and numbered in the team's darker colour; pants, helmet and gloves stay
    Col dark = lj <= ls ? T.col : T.stripe, other = lj <= ls ? T.stripe : T.col; if (lum(dark) > .6) dark = shade(dark, -.45);
    k.jersey = hex("#f4f6f9"); k.stripe = dark; k.trim = lum(other) > .8 ? (hasPal && lum(pal[3]) < .8 && std::fabs(lum(pal[3]) - lum(dark)) > .08 ? pal[3] : shade(dark, .25)) : other; k.sock = hex("#f4f6f9"); k.num = dark;
    if (lj > .78) { k.pants = shade(dark, -.35); k.helm = shade(dark, -.1); k.glove = shade(dark, -.25); } }
  kitDesign(k, kitStyleOf(T.ab), (kitHash(T.ab) >> 9) & 1); return k; }
// a skate: boot, toe cap, tongue, the white holder and the steel
// the finer skate (Android, up close): a sculpted boot - rounded heel cup, the ankle collar, the instep sloping down
// to a capped toe - a padded tongue standing up out of it, laces criss-crossed up the front, the white plastic holder
// on its two towers, and the steel with its bright runner
static void skateHQ(const M3 &f, double s) {
  struct BK { double x, w, top, n; Col c; float ao; };
  const Col bootC = hex("#171b22"), heelC = hex("#232933"), toeC = hex("#2c333f"), trimC = hex("#8a96a8");
  const double sole = -.235;
  static const BK K[] = {{-.215, .05, .0, 2.2, heelC, .8f}, {-.2, .095, .1, 2.4, heelC, 1}, {-.13, .12, .135, 2.6, heelC, 1}, {-.04, .127, .14, 2.7, trimC, 1}, {-.02, .127, .13, 2.7, bootC, 1},
                         {.08, .125, .04, 2.7, bootC, 1}, {.2, .122, -.02, 2.7, bootC, 1}, {.31, .118, -.05, 2.6, toeC, 1}, {.42, .105, -.075, 2.5, toeC, 1}, {.49, .075, -.1, 2.3, toeC, .9f}, {.515, .03, -.13, 2.2, toeC, .8f}};
  const int nk = (int)(sizeof(K) / sizeof(K[0]));
  static std::vector<Ring> R; R.clear();
  for (int i = 0; i < nk; i++) { Ring q; const double zc = (sole + K[i].top) * .5, hb = (K[i].top - sole) * .5; q.c = f.ap({K[i].x * s, 0, zc * s}); q.u = f.Y; q.v = f.Z; q.a = K[i].w * s; q.b = hb * s; q.n = K[i].n; q.col = K[i].c; q.ao = K[i].ao; R.push_back(q); }
  loft(R, hqN(14), true, true);
  // the tongue: padded, standing up out of the boot and tipped forward over the laces
  { M3 t = pitchF(f, .32); blob(t, {.1 * s, 0, .07 * s}, {.05 * s, .085 * s, .14 * s}, hex("#d7dce3"), 6, 12); }
  // laces: criss-crossed up the instep (each one sits just on the surface of the boot there)
  auto topAt = [&](double x) { for (int i = 0; i + 1 < nk; i++) if (x <= K[i + 1].x) { double t = (x - K[i].x) / (K[i + 1].x - K[i].x); return K[i].top + (K[i + 1].top - K[i].top) * t; } return K[nk - 1].top; };
  if (hqMul() > 1.5) for (int k = 0; k < 5; k++) { const double x0 = .02 + k * .062, x1 = x0 + .062, w = .07;
    for (int sg = -1; sg <= 1; sg += 2) { V3 a = f.ap({x0 * s, sg * w * s, (topAt(x0) + .012) * s}), b = f.ap({x1 * s, -sg * w * s, (topAt(x1) + .012) * s}); tube(a, b, .01 * s, .01 * s, hex("#eef1f5"), 3, false); } }
  // the holder: a white plastic bar on a tower at the heel and one under the ball of the foot
  rbox(f, {.14 * s, 0, -.255 * s}, {.33 * s, .038 * s, .022 * s}, hex("#f1f5f9"), .6);
  rbox(f, {-.1 * s, 0, -.24 * s}, {.08 * s, .07 * s, .02 * s}, hex("#e6eaf0"), .7);
  rbox(f, {.33 * s, 0, -.24 * s}, {.09 * s, .065 * s, .02 * s}, hex("#e6eaf0"), .7);
  // the steel: a thin blade, its runner polished bright, the front curved up
  rbox(f, {.14 * s, 0, -.293 * s}, {.37 * s, .012 * s, .03 * s}, hex("#aeb9c8"), .4);
  rbox(f, {.14 * s, 0, -.322 * s}, {.33 * s, .009 * s, .004 * s}, hex("#eef3f9"), .3);
  { M3 nose = pitchF(moveTo(f, {.5 * s, 0, -.29 * s}), -.6); rbox(nose, {0, 0, 0}, {.05 * s, .012 * s, .025 * s}, hex("#aeb9c8"), .4); }
}
// the finer glove (Android, up close): the padded back of the hand, four finger rolls curled round the stick (or a fist),
// the thumb along the shaft. gl: the middle of the hand; fd: down the forearm into the hand; ax: the stick's line there
static void gloveHQ(V3 gl, V3 fd, V3 ax, double s, const Kit &K) {
  V3 A = norm(ax), F = norm(fd - A * dot(fd, A)); if (dot(F, F) < .5) F = norm(cross(A, V3{0, 0, 1})); V3 B = cross(A, F); if (dot(B, V3{0, 0, 1}) < 0) B = B * -1.0;
  M3 m; m.X = F; m.Y = A; m.Z = B; m.O = gl;
  const Col palm = shade(K.glove, -.35), roll = K.glove, band = K.stripe;
  // the back of the hand, over the knuckles (two padded panels)
  blob(m, {-.1 * s, 0, .065 * s}, {.17 * s, .155 * s, .1 * s}, roll, 6, 12, .25f);
  blob(m, {-.2 * s, 0, .02 * s}, {.08 * s, .165 * s, .125 * s}, band, 5, 10, .2f);
  // four fingers: thick rolls of padding side by side, curled round the stick, a little smaller toward the little finger
  for (int k = 0; k < 4; k++) { const double y = (-.096 + k * .064) * s, r = .118 * s, fr = (.058 - .004 * k) * s;
    V3 prev; for (int q = 0; q <= 5; q++) { const double th = PI * .45 - q * (PI * 1.05 / 5); V3 p = gl + A * y + (B * std::sin(th) + F * std::cos(th)) * r;
      if (q) tube(prev, p, fr, fr, q == 1 ? roll : q < 4 ? roll : palm, 5, true); prev = p; } }
  // the palm under the stick, and the thumb lying along the shaft
  blob(m, {-.05 * s, 0, -.08 * s}, {.11 * s, .14 * s, .06 * s}, palm, 5, 10);
  tube(gl - F * (.08 * s) + A * (.13 * s) - B * (.02 * s), gl + F * (.02 * s) + A * (.2 * s) - B * (.06 * s), .05 * s, .042 * s, roll, 5, true);
}
static void skate(const M3 &base, V3 ankle, double s) {
  M3 f = base; f.O = ankle; float g0 = g_gloss; g_gloss = .55f;
  if (g_hq && g_lod > .6 && hqMul() > 1.25) { skateHQ(f, s); g_gloss = g0; return; }
  rbox(f, {.02 * s, 0, -.06 * s}, {.2 * s, .125 * s, .17 * s}, hex("#171b22"));
  rbox(f, {.14 * s, 0, -.255 * s}, {.34 * s, .045 * s, .035 * s}, hex("#f1f5f9"), .5);
  if (g_lod > .6) {
    rbox(f, {.33 * s, 0, -.13 * s}, {.17 * s, .12 * s, .1 * s}, hex("#2c333f"));
    rbox(f, {.17 * s, 0, .03 * s}, {.09 * s, .085 * s, .1 * s}, hex("#d7dce3"), .7);
    rbox(f, {.15 * s, 0, -.29 * s}, {.38 * s, .016 * s, .028 * s}, hex("#9aa7b8"), .4); }
  else rbox(f, {.33 * s, 0, -.13 * s}, {.17 * s, .12 * s, .1 * s}, hex("#171b22"));
  g_gloss = g0;
}
// a soft shadow on the ice: dark under him, fading to nothing at its edge, pushed a little away from the lights
static void shadow(double x, double y, double r) {
  if (!g_gpu) { iceDisc(x, y, r, rgba(15, 23, 42, .22), 12, .04); return; }
  const int n = 12; uint32_t c0 = rgba(8, 16, 34, .36f).pack(), c1 = rgba(8, 16, 34, 0).pack(); V3 o = {x + .3, y - .38, .04};
  if (dot(o - C3.e, C3.f) < NEARZ + r * 1.3) return;
  for (int i = 0; i < n; i++) { double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
    GB[1].push_back(vc(o, c0)); GB[1].push_back(vc(o + V3{std::cos(a0) * r * 1.15, std::sin(a0) * r, 0}, c1)); GB[1].push_back(vc(o + V3{std::cos(a1) * r * 1.15, std::sin(a1) * r, 0}, c1)); }
}
// Cast shadows: every part of a body (a limb, the trunk, the head, the stick) throws a soft-edged shape onto the ice,
// away from the arena lights. They are drawn so each pixel keeps the darkest shadow over it (see plat_draw3d mode 3),
// which lets all those shapes overlap freely and still read as one shadow.
static bool g_shOn = false;
// (the shadows fall toward the camera's side of the rink and a little across it, where they can be seen at the players' feet)
static inline V3 shProj(V3 p) { double k = std::max(0.0, (double)p.z); return V3{p.x - .5 * k, p.y + .42 * k, .045}; }
// the soft dark round the skates where a player stands: the light from the whole roof blocked by his body (what makes
// him stand ON the ice rather than float over it), darkest in the middle, fading out to nothing
static void shBlob(V3 at, double r, double k = 1) {
  if (!g_shOn) return; V3 o = {at.x, at.y, .046f}; if (dot(o - C3.e, C3.f) < NEARZ + 2) return;
  const uint32_t c0 = rgba(255 - (int)(118 * k), 255 - (int)(106 * k), 255 - (int)(80 * k), .5f).pack(), cm = rgba(255 - (int)(52 * k), 255 - (int)(46 * k), 255 - (int)(34 * k), .3f).pack(), c1 = rgba(255, 255, 255, 0).pack();
  const int N = 18; std::vector<V3c> &G = GB[5];
  for (int i = 0; i < N; i++) { const double a0 = 2 * PI * i / N, a1 = 2 * PI * (i + 1) / N; V3 m0 = o + V3{std::cos(a0) * r * .45, std::sin(a0) * r * .45, 0}, m1 = o + V3{std::cos(a1) * r * .45, std::sin(a1) * r * .45, 0}, e0 = o + V3{std::cos(a0) * r, std::sin(a0) * r, 0}, e1 = o + V3{std::cos(a1) * r, std::sin(a1) * r, 0};
    G.push_back(vc(o, c0)); G.push_back(vc(m0, cm)); G.push_back(vc(m1, cm)); G.push_back(vc(m0, cm)); G.push_back(vc(e0, c1)); G.push_back(vc(e1, c1)); G.push_back(vc(m0, cm)); G.push_back(vc(e1, c1)); G.push_back(vc(m1, cm)); } }
static void shCap(V3 a, V3 b, double ra, double rb) {
  if (!g_shOn) return; V3 A = shProj(a), B = shProj(b);
  if (dot((A + B) * .5 - C3.e, C3.f) < NEARZ + 4) return;
  V3 d = B - A; double L = std::sqrt((double)dot(d, d)); d = L > 1e-3 ? d * (1 / L) : V3{1, 0, 0}; V3 n = {-d.y, d.x, 0};
  // a full-strength core with a soft rim (the colour also carries an alpha, used only where the darkest-wins blend isn't there)
  static const uint32_t c0 = rgba(112, 126, 160, .5f).pack(), c1 = rgba(255, 255, 255, 0).pack(); std::vector<V3c> &G = GB[5];
  const double IN = .8, OUT = 1.35;
  auto tri = [&](V3 p, uint32_t cp, V3 q, uint32_t cq, V3 r, uint32_t cr) { G.push_back(vc(p, cp)); G.push_back(vc(q, cq)); G.push_back(vc(r, cr)); };
  for (int sg = -1; sg <= 1; sg += 2) { V3 ia = A + n * (sg * ra * IN), ib = B + n * (sg * rb * IN), ea = A + n * (sg * ra * OUT), eb = B + n * (sg * rb * OUT);
    tri(A, c0, B, c0, ib, c0); tri(A, c0, ib, c0, ia, c0); tri(ia, c0, ib, c0, eb, c1); tri(ia, c0, eb, c1, ea, c1); }
  static const float CS[4] = {1, .5f, -.5f, -1}, SN[4] = {0, .866f, .866f, 0};
  for (int e = 0; e < 2; e++) { V3 o = e ? B : A, dd = e ? d : d * -1.0; double r = e ? rb : ra;
    for (int i = 0; i < 3; i++) { V3 u0 = n * CS[i] + dd * SN[i], u1 = n * CS[i + 1] + dd * SN[i + 1];
      tri(o, c0, o + u0 * (r * IN), c0, o + u1 * (r * IN), c0); tri(o + u0 * (r * IN), c0, o + u1 * (r * IN), c0, o + u1 * (r * OUT), c1); tri(o + u0 * (r * IN), c0, o + u1 * (r * OUT), c1, o + u0 * (r * OUT), c1); } }
}
// ---------------------------------------------------------------- heads: one human head for everyone
// A sculpted head (jaw, cheeks, brow, cranium, nose, ears) with one face wrapped right round it, on a neck. Skaters
// and officials wear a helmet that sits on the skull - shell, brim, ear guards, a chin strap, a clear visor for
// skaters; goalies wear a mask that wraps the whole head down past the chin, open at the face behind a wire cage.
static const double HEADH = .47 * 1.6;   // chin to crown, in feet (the same for every player)
static const double SKHEAD = 1.25;       // a skater's head beside his padded shoulders: real players stand about 7.5 helmets tall (it was nearer 10)
// f: X forward, Y to his side, Z up, origin under the chin. kind: 0 skater, 1 goalie, 2 official
// the look of the next head drawn: face picture, hair (geometry, in his own colour), helmet off (the creator), finer mesh
// shape: a per-player number that sets the build of the head - jaw, chin, cheeks, nose, ears, a shade of skin - so no two
// players with the same face picture look alike (0: the plain, middle-of-the-road head)
static struct HeadLook { int face = 0, hair = 0, brow = 0, build = 0, expr = 0, eye = 0, eyeC = 0, her = 0, herW = 100; Col hc = Col(58, 40, 28); bool noHelm = false, hiq = false; uint32_t shape = 0; } g_hl;
// the build of the face: each structure (Look::build) sets the dials, and a player's own number nudges them about
// (dials: 0 size, 1 jaw width, 2 chin length, 3 cheeks, 4 nose length, 5 nose prominence, 6 nose width, 7 ears,
// 8 skin lighter/darker, 9 skin warmer/cooler, 10 squareness, 11 chin width, 12 ears out, 13 head width)
static const int NDIAL = 40;
// heritage: the bones of a face as they run in families - each a nudge on the dials, the player's own number still
// spread round it (wide: within a family faces differ more than between them), the family's own features held a
// little closer. A mixed heritage sits between; the league's European majority is a mix of the European families by
// each player's own number (heritage 0), never by his name
// (dials 30 on: 30 a low nose bridge, 31 wide nostrils, 32 a flat midface, 33 the mouth forward, 34 the chin forward,
// 35 cheek width (the cheekbones' arches), 36 full lids, 37 a round nose tip, 38 an eye fold (the inner corner's,
// the crease low), 39 the eyes' tilt)
enum { HP_W, HP_NORD, HP_SLAV, HP_MED, HP_MIDE, HP_AFR, HP_EAS, HP_SEA, HP_SAS, HP_IND, NHPROF };
static const float *herProf(int p) {
  struct KV { int k; float v; };
  static float T[NHPROF][NDIAL]; static bool done = false;
  if (!done) { done = true;
    static const std::vector<KV> P[NHPROF] = {
      {},   // western and central European: the head as sculpted
      {{17, .45f}, {6, -.35f}, {30, -.45f}, {5, .2f}, {16, .5f}, {36, -.45f}, {29, -.35f}, {33, -.25f}, {34, .35f}, {1, .15f}, {15, .15f}, {23, .25f}, {4, .1f}, {13, -.15f}, {19, .1f}},   // northern: long, a high narrow nose, deep-set under a strong brow, thin lips, a strong chin
      {{13, .35f}, {35, .55f}, {15, .5f}, {4, -.3f}, {19, .45f}, {32, .25f}, {26, -.2f}, {1, .35f}, {10, .3f}, {29, -.1f}, {37, .35f}, {17, -.15f}, {36, .15f}, {39, .1f}},   // eastern: broad at the cheekbones, a shorter, turned-up nose, a square jaw
      {{4, .15f}, {5, .25f}, {18, .35f}, {30, -.4f}, {29, .25f}, {13, -.2f}, {26, .2f}, {36, -.35f}, {16, .25f}, {34, .1f}, {19, -.2f}, {14, -.1f}},   // southern: a longer, higher nose with a hump, bigger eyes set deep, fuller lips
      {{5, .35f}, {18, .45f}, {4, .25f}, {19, -.3f}, {30, -.5f}, {16, .45f}, {36, -.45f}, {29, .3f}, {17, .25f}, {13, -.2f}, {26, .15f}, {22, .1f}, {34, .1f}},   // Middle Eastern: a strong, high, arched nose, deep eyes under a heavy brow
      {{30, 1.05f}, {31, 1.1f}, {6, .55f}, {5, -.4f}, {37, .6f}, {19, .25f}, {29, 1.0f}, {33, .85f}, {21, .4f}, {34, -.25f}, {16, -.15f}, {23, -.4f}, {14, .3f}, {26, .15f}, {22, .25f}, {15, .2f}, {36, .25f}, {1, .1f}, {4, -.25f}, {20, .2f}},   // African: a low bridge and a broad nose, full lips, the mouth forward, a rounder brow
      {{30, .95f}, {32, .95f}, {35, .65f}, {15, .4f}, {5, -.45f}, {6, .3f}, {31, .45f}, {37, .35f}, {16, -.6f}, {36, 1.0f}, {23, -.2f}, {14, .45f}, {38, 1.0f}, {39, .45f}, {26, -.1f}, {17, -.1f}, {13, .4f}, {34, -.2f}, {33, .3f}, {29, .2f}, {1, .2f}, {10, .15f}, {4, -.15f}},   // East Asian: a low bridge, a flat midface, broad cheekbones, full lids with the fold, tilted eyes
      {{30, .85f}, {31, .75f}, {6, .4f}, {37, .45f}, {32, .55f}, {5, -.35f}, {38, .65f}, {39, .25f}, {36, .65f}, {29, .55f}, {33, .45f}, {14, .35f}, {17, -.3f}, {13, .3f}, {15, .3f}, {16, -.4f}, {34, -.2f}, {35, .35f}, {4, -.25f}},   // Southeast Asian: a low, broad nose, fuller lips, a shorter face, a softer fold
      {{5, .15f}, {4, .1f}, {18, .15f}, {30, -.2f}, {6, .2f}, {31, .25f}, {29, .4f}, {26, .3f}, {36, -.1f}, {16, .1f}, {17, .2f}, {13, -.2f}, {34, -.1f}, {15, .1f}, {33, .2f}, {19, -.3f}, {37, .2f}},   // South Asian: a longer nose, its tip down, big eyes, fuller lips
      {{35, .8f}, {15, .8f}, {13, .4f}, {17, .1f}, {30, .1f}, {5, .3f}, {18, .35f}, {6, .3f}, {32, .4f}, {36, .5f}, {38, .35f}, {39, .2f}, {16, .1f}, {1, .5f}, {10, .4f}, {29, .2f}, {33, .1f}, {34, .1f}, {26, -.15f}, {31, .2f}}};   // Indigenous: broad, high cheekbones, a strong jaw, a straight or arched nose, full lids
    for (int q = 0; q < NHPROF; q++) for (const KV &e : P[q]) T[q][e.k] = e.v; }
  return T[std::max(0, std::min(NHPROF - 1, p))]; }
// this player's heritage on every dial (g_hl: his heritage, how strongly, his own number for the European mix)
static void herDials(float *o) {
  for (int k = 0; k < NDIAL; k++) o[k] = 0;
  const uint32_t sh = g_hl.shape ? g_hl.shape : 0x5bd1e995u; auto hv = [&](uint32_t salt) { uint32_t h = (sh ^ salt) * 2654435761u; h ^= h >> 16; h *= 2246822519u; h ^= h >> 13; return (h % 1000) / 1000.0f; };
  float eu[NDIAL] = {};
  { const float r = hv(0x1234567u) * 100; const int a = r < 40 ? HP_W : r < 62 ? HP_NORD : r < 84 ? HP_SLAV : HP_MED;
    int b = (int)(hv(0x7654321u) * 4) % 4; if (b == a) b = (b + 1) % 4;   // (and a little of another)
    const float wa = .55f + .45f * hv(0x2468ACEu), wb = .15f + .25f * hv(0x13579BDu); const float *A = herProf(a), *B = herProf(b);
    for (int k = 0; k < NDIAL; k++) eu[k] = A[k] * wa + B[k] * wb; }
  static const int PRIM[NHER] = {HP_W, HP_NORD, HP_SLAV, HP_MED, HP_MIDE, HP_AFR, HP_EAS, HP_SEA, HP_SAS, HP_IND, HP_AFR, HP_EAS, HP_SEA, HP_IND};
  static const float PW[NHER] = {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, .55f, .5f, .5f, .5f};
  const int h = std::max(0, std::min(NHER - 1, g_hl.her)); const float a = PW[h] * clamp(g_hl.herW, 0, 100) / 100.f; const float *P = herProf(PRIM[h]);
  for (int k = 0; k < NDIAL; k++) o[k] = P[k] * a + eu[k] * (1 - a); }
static inline double hShape(int k) {
  // (dials 14 on shape only the sculpted head (Android): 14 eyes apart, 15 cheekbones, 16 brow ridge, 17 face length,
  // 18 nose hump, 19 nose tip up, 20 flat nose, 21 mouth width, 22 upper lip length, 23 forehead slope, 24 gaunt,
  // 25 chin cleft, 26 eye size, 27 fullness (weight: jowls, under the chin), 28 heavy jaw, 29 lip thickness; 30 on: the
  // heritage's, above)
  static const float BP[NBUILD][NDIAL] = {{0},
    //  size  jaw   chin  chk   nlen  nprm  nwid  ears  skL   skW   sq    chW   earO  hdW     eyeA  chB   brow  fLen  hump  tipU  flat  mthW  uLip  fhd   gnt   clft  eye   full  hJaw  lips
    {0,     .9f,  -.1f, 0,    0,    0,    0,    0,    0,    0,    1,    .7f,  0,    .2f,    0,    .2f,  .4f,  0,    0,    0,    0,    .1f,  0,    0,    0,    .2f,  0,    0,    .6f,  0},      // square
    {0,     -.8f, .2f,  -.5f, .2f,  0,    -.4f, 0,    0,    0,    -.4f, -.5f, 0,    -1,     -.5f, 0,    0,    .6f,  .2f,  0,    0,    -.3f, 0,    0,    .4f,  0,    0,    -.6f, 0,    -.2f},   // narrow
    {0,     .3f,  -.6f, 1,    -.4f, -.3f, .2f,  0,    0,    0,    -1,   .3f,  0,    .5f,    0,    -.4f, -.4f, -.6f, 0,    .4f,  0,    0,    0,    0,    -.8f, 0,    .2f,  .9f,  0,    .2f},    // round
    {.3f,   -.2f, 1,    -.3f, .8f,  .2f,  -.2f, 0,    0,    0,    0,    -.2f, 0,    -.6f,   0,    0,    0,    1.1f, 0,    0,    0,    0,    .5f,  .3f,  .3f,  0,    0,    -.3f, .3f,  0},      // long
    {.2f,   .7f,  0,    .4f,  0,    .2f,  .9f,  .4f,  0,    0,    .5f,  .4f,  .3f,  1,      .6f,  .5f,  0,    0,    0,    0,    .3f,  .6f,  0,    0,    0,    0,    0,    .2f,  .2f,  .3f},    // broad
    {0,     .5f,  .5f,  -.8f, .2f,  .6f,  0,    0,    0,    0,    .6f,  .1f,  0,    0,      0,    1.1f, .6f,  0,    0,    0,    0,    0,    0,    0,    .7f,  .7f,  0,    -.5f, .3f,  0},      // chiselled
    {0,     .4f,  0,    -.4f, 0,    .3f,  0,    0,    0,    0,    .7f,  .2f,  0,    -.2f,   0,    1,    .5f,  .1f,  .3f,  0,    0,    0,    0,    .4f,  1,    0,    -.2f, -.6f, 0,    -.2f},   // angular
    {-.1f,  -.3f, -.5f, .9f,  -.5f, -.5f, 0,    0,    0,    0,    -.7f, 0,    0,    .2f,    .3f,  -.5f, -.8f, -.7f, 0,    .8f,  0,    -.2f, -.4f, -.4f, -.7f, 0,    .9f,  .5f,  -.3f, .4f},    // babyface
    {.1f,   -.3f, .3f,  -.4f, .7f,  1.1f, -.3f, 0,    0,    0,    0,    -.2f, 0,    -.4f,   -.4f, .4f,  .5f,  .4f,  1.2f, -.5f, 0,    0,    .2f,  .5f,  .5f,  0,    -.2f, -.4f, 0,    -.4f},   // hawkish
    {.1f,   .8f,  0,    .2f,  -.2f, 0,    1,    .3f,  0,    0,    .8f,  .6f,  .5f,  .5f,    0,    .2f,  1.1f, 0,    0,    0,    1.2f, .3f,  0,    0,    0,    0,    -.5f, .2f,  .8f,  .3f},    // boxer
    {.2f,   1,    -.2f, 1,    0,    0,    .3f,  0,    0,    0,    .2f,  .4f,  0,    .6f,    0,    -.3f, .3f,  -.2f, 0,    0,    .2f,  .2f,  0,    0,    -1,   .3f,  0,    1.2f, .5f,  .3f}};   // heavyset
  if (k < 0 || k >= NDIAL) return 0;
  float hd[NDIAL]; herDials(hd);
  double v = BP[std::max(0, std::min(NBUILD - 1, g_hl.build))][k] + hd[k];
  if (g_hl.shape) { uint32_t h = (g_hl.shape ^ (uint32_t)(k * 0x9E3779B9u)) * 2246822519u; h ^= h >> 15; h *= 3266489917u; h ^= h >> 13;
    double amp = k == 8 || k == 9 ? 1 : k == 38 ? .12 : k >= 30 ? (k == 39 ? .35 : .45) : k == 4 || k == 5 || k == 18 ? .45 : k >= 14 ? .75 : .65;   // (the nose a little less: big noses read as cartoons)
    amp *= 1 - .35 * std::min(1.0, (double)std::fabs(hd[k]));   // (a family's own features held a little closer)
    v += ((h % 2001) / 1000.0 - 1) * amp; }   // (wide: every player his own face)
  if (k == 38) v = std::max(0.0, v);   // (a fold, or none)
  return clamp(v, -1.4, 1.4); }
// hair: a shell just outside the skull, cut along the hairline (low at the back, over the ears at the sides); FLOW and
// LONG hang down behind the neck. Under a helmet only what shows below it is drawn
static double hairLine(double th, int st) {
  double a = std::fabs(th), front = st == HAIR_BUZZ || st == HAIR_BRAIDS ? .84 : .82;
  double l = a < 58 ? front + .03 * std::cos(th / 58 * PI) : a < 82 ? front - (a - 58) / 24 * .25 : a < 104 ? front - .25 - (a - 82) / 22 * .3 : .26;
  if (st == HAIR_FLOW && a > 96) l = std::min(l, .26 - std::min(1.0, (a - 96) / 44) * .36);                  // down over the collar at the back
  if (st == HAIR_LONG) { if (a > 92) l = std::min(l, .2 - std::min(1.0, (a - 92) / 40) * .55); else if (a > 66) l = std::min(l, .6 - (a - 66) / 26 * .45); }
  if (st == HAIR_CURLY) l += a < 58 ? -.015 : 0;
  return l;
}
// hair: a shell over the skull, built vertex by vertex so its thickness runs out to nothing at the hairline (it sits on
// the scalp there - no floating rim). FLOW and LONG hang down behind the neck; DREADS hang as locks; BRAIDS are
// cornrows with two braids down the back. Under a helmet only what shows below it is drawn
static void drawHair(const M3 &f, double H, int seg, Col skin, bool helmet) {
  int st = g_hl.hair; if (st == HAIR_BALD) return;
  static const double HP[10][5] = {{0, .13, .09, .1, 2}, {.06, .1, .17, .17, 2}, {.16, .05, .25, .24, 2.1}, {.3, .02, .3, .285, 2.2}, {.45, 0, .335, .3, 2.2}, {.58, -.01, .355, .31, 2.2}, {.72, -.02, .36, .315, 2.2}, {.86, -.03, .32, .29, 2.1}, {.95, -.03, .22, .2, 2}, {1, -.03, .08, .07, 2}};
  auto prof = [&](double z, double *o) { z = clamp(z, 0, 1); int i = 0; while (i < 8 && HP[i + 1][0] < z) i++; double t = (z - HP[i][0]) / (HP[i + 1][0] - HP[i][0]); for (int k = 1; k < 5; k++) o[k] = HP[i][k] + (HP[i + 1][k] - HP[i][k]) * t; };
  // a point on the scalp at height z (head units), angle th (0 = the face, +-180 = the back), and its outward direction
  // (col: the mesh column this th falls on - its shape comes from the shared table, no pow; -1 for any other angle)
  auto scalp = [&](double z, double th, V3 *out, int col = -1) -> V3 { double p[5]; double zz = z; bool hang = z < .3; prof(hang ? .3 : z, p);
    if (hang) { double d = .3 - z; p[1] -= d * .22; p[2] *= 1 - d * .55; p[3] *= 1 - d * (st == HAIR_LONG ? .05 : .7); }
    double x, y;
    if (col >= 0) { const float *pr = ringTab(seg, p[4]); x = pr[col * 2]; y = pr[col * 2 + 1]; }
    else { double t = (th + 180) / 360 * 2 * PI, cs = std::cos(t), sn = std::sin(t), e = 2 / p[4];
      x = (cs < 0 ? -1 : 1) * std::pow(std::fabs(cs), e); y = (sn < 0 ? -1 : 1) * std::pow(std::fabs(sn), e); }
    V3 c = f.ap({p[1] * H, 0, zz * H}); V3 P = c + f.X * (-1.0 * p[2] * H * x) + f.Y * (p[3] * (1 + .05 * hShape(13)) * H * y);
    double up = clamp((z - .62) / .38, 0, 1); *out = norm(norm(P - c) * (1 - up * .8) + f.Z * (up * 1.2 + .05)); return P; };
  const double T = st == HAIR_BUZZ ? .01 : st == HAIR_BRAIDS ? .014 : st == HAIR_SHORT ? .032 : st == HAIR_FLOW ? .045 : st == HAIR_CURLY ? .08 : st == HAIR_DREADS ? .04 : .05;
  Col c = st == HAIR_BUZZ ? Col((float)(g_hl.hc.r * .6 + skin.r * .4), (float)(g_hl.hc.g * .6 + skin.g * .4), (float)(g_hl.hc.b * .6 + skin.b * .4), 1) : g_hl.hc;
  // rows run from each column's own hairline up to the crown, so the edge is a smooth line, not steps
  const double ztop = .995, zcap = helmet ? .5 : ztop; const int nr = g_hl.hiq ? 16 : g_lod > .8 && seg >= 16 ? 9 : 6, hs = seg;
  float g0 = g_gloss; g_gloss = st == HAIR_BUZZ || st == HAIR_BRAIDS ? .08f : .22f;
  {
    static std::vector<V3> P, N, O; static std::vector<double> ZZ; static std::vector<char> on; P.resize((size_t)nr * hs); N.resize((size_t)nr * hs); O.resize((size_t)nr * hs); ZZ.resize((size_t)nr * hs); on.resize(hs);
    for (int j = 0; j < hs; j++) { double th = (double)j / hs * 360 - 180, l = hairLine(th, st), zt = std::min(zcap, ztop); on[(size_t)j] = l < zt - .01;
      for (int i = 0; i < nr; i++) { double sI = (double)i / (nr - 1), z = l + (zt - l) * (helmet ? sI : 1 - (1 - sI) * (1 - sI) * .0 - 0) ; z = l + (zt - l) * sI;
        V3 o; V3 s0 = scalp(z, th, &o, j); double k = clamp((z - l) / .09, 0, 1); k = k * k * (3 - 2 * k);
        P[(size_t)i * hs + j] = s0 + o * ((.004 + (T - .004) * k) * H); ZZ[(size_t)i * hs + j] = z; O[(size_t)i * hs + j] = o; } }
    for (int i = 0; i < nr; i++) for (int j = 0; j < hs; j++) {
      V3 tj = P[(size_t)i * hs + (j + 1) % hs] - P[(size_t)i * hs + (j + hs - 1) % hs], ti = P[(size_t)std::min(nr - 1, i + 1) * hs + j] - P[(size_t)std::max(0, i - 1) * hs + j];
      V3 n = norm(cross(tj, ti)); if (dot(n, O[(size_t)i * hs + j]) < 0) n = n * -1; N[(size_t)i * hs + j] = n; }
    for (int i = 0; i + 1 < nr; i++) for (int j = 0; j < hs; j++) { int j2 = (j + 1) % hs; if (!on[(size_t)j] && !on[(size_t)j2]) continue;
      int a = i * hs + j, b = i * hs + j2, cc = (i + 1) * hs + j2, d = (i + 1) * hs + j;
      V3 nn = N[(size_t)a] + N[(size_t)b] + N[(size_t)cc] + N[(size_t)d]; if (!g_keep && dot(nn, P[(size_t)a] - C3.e) > 0 && dot(nn, P[(size_t)cc] - C3.e) > 0) continue;
      double zm = (ZZ[(size_t)a] + ZZ[(size_t)cc]) / 2;
      unsigned hsh = (unsigned)(i * 73 + j * 151) * 2654435761u >> 28; double v = ((int)(hsh % 7) - 3) * (st == HAIR_CURLY ? .05 : .02);
      if (st == HAIR_BRAIDS) v = (j % 2 ? -.2 : .05) + v * .5;   // cornrows: rows running front to back
      Col q = shade(c, v); float ao = zm < .3 ? .85f : 1;
      auto L = [&](int k) { Lt l = lightAt(N[(size_t)k]); l.k *= ao; l.s *= ao; return litV(q, l); };
      uint32_t ca = L(a), cb = L(b), c2 = L(cc), cd = L(d);
      striV(P[(size_t)a], P[(size_t)b], P[(size_t)cc], ca, cb, c2, nn); striV(P[(size_t)a], P[(size_t)cc], P[(size_t)d], ca, c2, cd, nn); }
    if (!helmet) {   // the crown: close the top
      V3 top = f.ap({-.03 * H, 0, (1 + T) * H});
      for (int j = 0; j < hs; j++) { int a = (nr - 1) * hs + j, b = (nr - 1) * hs + (j + 1) % hs; Col q = st == HAIR_BRAIDS ? shade(c, j % 2 ? -.2 : .05) : c;
        striV(P[(size_t)a], P[(size_t)b], top, litV(q, lightAt(N[(size_t)a])), litV(q, lightAt(N[(size_t)b])), litV(q, lightAt(f.Z)), N[(size_t)a] + N[(size_t)b] + f.Z); } }
  }
  if (st == HAIR_DREADS) {   // locks from the back and sides, hanging to the shoulders, swinging out a little
    int n = g_lod > .8 || g_hl.hiq ? 15 : 9;
    for (int k = 0; k < n; k++) { double th = -165 + 330.0 * k / (n - 1); if (std::fabs(th) < 80) continue;
      unsigned h = (unsigned)(k * 2654435761u) >> 20; double zr = helmet ? .4 : .55 + (h % 5) * .03, len = (helmet ? .55 : .72) + (h % 7) * .05;
      V3 o; V3 r0 = scalp(zr, th, &o) + o * (T * .6 * H); V3 out = norm(V3{o.x, o.y, 0}) ;
      V3 r1 = r0 + out * (.05 * H) - f.Z * (len * .45 * H), r2 = r1 + out * (.025 * H) - f.Z * (len * .55 * H);
      Col q = shade(c, ((int)(h % 5) - 2) * .04); double rr = .034 * H;
      tube(r0, r1, rr, rr * .95, q, 5, false); tube(r1, r2, rr * .95, rr * .8, q, 5, true); } }
  if (st == HAIR_BRAIDS) {   // two braids down the back: a chain of little beads of hair
    for (int sd = -1; sd <= 1; sd += 2) { double th = 180 - 26; V3 o; V3 p0 = scalp(.32, sd > 0 ? th : -th, &o) + o * (.03 * H);
      for (int k = 0; k < 11; k++) { V3 pk = p0 - f.Z * (k * .06 * H) + f.X * (-.012 * k * H); ball(pk, (.062 - k * .0025) * H, shade(c, k % 2 ? -.12 : 0), 3, 7); } } }
  g_gloss = g0;
}
// a goalie's mask art, set while his head is drawn (style < 0: a plain shell): the club's colours in one of the
// classic designs, its crest on both sides, the cage white or black
struct MaskArt { int style = -1, team = -1; Col base, a, b, line, cage; };
static MaskArt g_mask;
static void emblem3D(V3 c, V3 right, V3 up, V3 n, double r, int team, Col bg);
#include "gmesh.inc"
// BROWS AND MOUTH, laid on the head as their own pieces (so any brow style and any expression goes with any face):
// a point on the head's surface exactly as the mesh has it (between its rings and columns), and its outward normal.
// z, th as on the face picture: z 0 under the chin .. 1 the crown, th degrees round from the middle of the face
static std::vector<V3> g_hsV;   // the head's mesh points (ring by column), made once per head for headSurf
static V3 headSurf(const std::vector<Ring> &R, const std::vector<double> &RZ, int seg, double z, double th, V3 *nOut) {
  int k = 0, nr = (int)std::min(R.size(), RZ.size()); while (k + 2 < nr && RZ[(size_t)k + 1] < z) k++;
  double tz = clamp((z - RZ[(size_t)k]) / std::max(1e-6, RZ[(size_t)k + 1] - RZ[(size_t)k]), 0, 1);
  double fj = (PI + th * PI / 180) / (2 * PI) * seg; fj -= std::floor(fj / seg) * seg; int j0 = (int)fj % seg, j1 = (j0 + 1) % seg; double tj = fj - std::floor(fj);
  auto vtx = [&](int i, int j) { return g_hsV[(size_t)i * seg + j]; };
  V3 a = vtx(k, j0), b = vtx(k, j1), c = vtx(k + 1, j0), d = vtx(k + 1, j1);
  V3 P = (a * (1 - tj) + b * tj) * (1 - tz) + (c * (1 - tj) + d * tj) * tz;
  V3 n = norm(cross(b - a, c - a)); V3 cen = R[(size_t)k].c * (1 - tz) + R[(size_t)k + 1].c * tz; if (dot(n, P - cen) < 0) n = n * -1.0; *nOut = n; return P; }
static void headFeatures(const M3 &f, double H, const std::vector<Ring> &R, const std::vector<double> &RZ, int seg, Col skin, int kind) {
  (void)f; if (kind == 1) return;   // (a goalie's mask covers them)
  { size_t nr = std::min(R.size(), RZ.size()); g_hsV.resize(nr * seg);   // (the mesh's own points, as loftF made them)
    for (size_t i = 0; i < nr; i++) { const float *pr = ringTab(seg, R[i].n); V3 ua = R[i].u * R[i].a, vb = R[i].v * R[i].b; for (int j = 0; j < seg; j++) g_hsV[i * seg + j] = R[i].c + ua * pr[j * 2] + vb * pr[j * 2 + 1]; } }
  // a strip across the face: for each column (th, the middle line's height, the half heights above and below), coloured
  auto strip = [&](int n, double off, const std::function<void(int, double &, double &, double &, double &, Col &, Col &)> &col) {
    V3 pt[2], pb[2]; uint32_t ct[2], cb[2]; V3 nn[2];
    for (int i = 0; i < n; i++) { double th, zc, up, dn; Col c0, c1; col(i, th, zc, up, dn, c0, c1); V3 n1, n2;
      V3 t = headSurf(R, RZ, seg, zc + up, th, &n1), b = headSurf(R, RZ, seg, zc - dn, th, &n2); int q = i & 1;
      pt[q] = t + n1 * (off * H); pb[q] = b + n2 * (off * H); ct[q] = litV(c0, lightAt(n1)); cb[q] = litV(c1, lightAt(n2)); nn[q] = n1 + n2;
      if (i) { int o = q ^ 1; V3 nm = nn[0] + nn[1]; striV(pt[o], pt[q], pb[q], ct[o], ct[q], cb[q], nm); striV(pt[o], pb[q], pb[o], ct[o], cb[q], cb[o], nm); } } };
  const int e = std::max(0, std::min(NEXPR - 1, g_hl.expr)), bs = std::max(0, std::min(NBROW - 1, g_hl.brow));
  // ---- the eyes: shape (width, how open above and below, the tilt of the outer corner, a hooded or deep-set lid) and
  // colour, with the expression narrowing them (a smile lifts the lower lid, a scowl drops the upper one)
  { static const float ES[NEYE][6] = {{9, .024f, .017f, 0, 0, 0}, {8.4f, .029f, .022f, 0, 0, 0}, {9.4f, .016f, .012f, 0, 0, 0}, {9, .021f, .016f, 0, 1, 0},
                                       {8.6f, .021f, .016f, 0, 0, 1}, {9, .023f, .016f, .008f, 0, 0}, {9, .023f, .016f, -.007f, 0, 0}};
    static const float EQ[NEXPR][2] = {{0, 0}, {0, .005f}, {.001f, .003f}, {-.004f, 0}, {-.006f, .002f}, {-.002f, 0}};   // (upper lid, lower lid)
    const int es = std::max(0, std::min(NEYE - 1, g_hl.eye)); const float *S = ES[es]; const double ez = .5, hw = S[0];
    Col ic = eyeCol(g_hl.eyeC), wh = Col(226, 218, 210, 1), pk = Col(206, 160, 150, 1), lash = Col(28, 19, 16, 1);
    for (int sg = -1; sg <= 1; sg += 2) { const double ex = sg * 20;
      auto topZ = [&](double x) { return ez + S[3] * x + (S[1] + EQ[e][0]) * std::pow(std::max(0.0, 1 - x * x), .7) * (1 + .15 * -x); };
      auto botZ = [&](double x) { return ez + S[3] * x * .6 - (S[2] - EQ[e][1]) * std::pow(std::max(0.0, 1 - x * x), .8); };
      auto xOf = [&](double th) { return (th - ex) * sg / hw; };
      if (S[5] > 0) strip(9, .0035, [&](int i, double &th, double &zc, double &up, double &dn, Col &c0, Col &c1) {   // deep-set: the socket's shadow over the lid
        double x = -1.1 + i / 4.0 * 1.1; th = ex + sg * x * hw; zc = topZ(x); up = .03 * std::pow(std::max(0.0, 1 - x * x / 1.3), .5); dn = .002; c0 = shade(skin, -.05); c1 = shade(skin, -.38); });
      strip(11, .004, [&](int i, double &th, double &zc, double &up, double &dn, Col &c0, Col &c1) {   // the white
        double x = -1 + i / 5.0; th = ex + sg * x * hw; zc = (topZ(x) + botZ(x)) / 2; up = topZ(x) - zc; dn = zc - botZ(x);
        Col w = std::fabs(x) > .75 ? pk : wh; c0 = shade(w, -.22); c1 = w; });
      const double icx = -.05, irT = 3.9 / hw, irZ = .021 * (es == 1 ? 1.08 : es == 2 ? .92 : 1), zi = ez + .002 + S[3] * icx;
      for (int pass = 0; pass < 2; pass++) { double rk = pass ? .45 : 1;   // the iris, then the pupil; both tucked under the lids
        strip(9, pass ? .0062 : .0052, [&](int i, double &th, double &zc, double &up, double &dn, Col &c0, Col &c1) {
          double xr = -1 + i / 4.0, x = icx + xr * irT * rk; th = ex + sg * x * hw; double hh = irZ * rk * std::sqrt(std::max(0.0, 1 - xr * xr));
          double tz = std::min(zi + hh, topZ(x) - (S[4] > 0 ? .006 : .0015)), bz = std::max(zi - hh, botZ(x) + .001); if (tz < bz) tz = bz;
          zc = (tz + bz) / 2; up = tz - zc; dn = zc - bz;
          if (pass) { c0 = c1 = Col(10, 8, 7, 1); } else { c0 = shade(ic, -.45); c1 = shade(ic, std::fabs(xr) > .7 ? -.3 : .08); } }); }
      strip(3, .0072, [&](int i, double &th, double &zc, double &up, double &dn, Col &c0, Col &c1) {   // the catch-light
        th = ex + sg * (icx - 1.4 / hw + (i - 1) * .5 / hw) * hw; zc = zi + .009; up = dn = i == 1 ? .0035 : .0005; c0 = c1 = Col(255, 255, 255, 1); });
      if (S[4] > 0) strip(11, .0078, [&](int i, double &th, double &zc, double &up, double &dn, Col &c0, Col &c1) {   // hooded: the fold of skin over the lid
        double x = -1.05 + i / 5.0 * 1.05; th = ex + sg * x * hw; zc = topZ(x) + .002; up = .011 * std::pow(std::max(0.0, 1 - x * x), .4); dn = .003; c0 = shade(skin, -.04); c1 = shade(skin, -.25); });
      strip(11, .0085, [&](int i, double &th, double &zc, double &up, double &dn, Col &c0, Col &c1) {   // the lash line, heavier at the outer corner
        double x = -1.02 + i / 5.0 * 1.04; th = ex + sg * x * hw; zc = topZ(x); up = .0022 + .0016 * std::max(0.0, x); dn = .0026 + .001 * std::max(0.0, x); c0 = c1 = lash; });
      strip(9, .0076, [&](int i, double &th, double &zc, double &up, double &dn, Col &c0, Col &c1) {   // the lower lid's edge
        double x = -.9 + i / 4.0 * .9; th = ex + sg * x * hw; zc = botZ(x); up = .0012; dn = .0018; c0 = shade(skin, -.3); c1 = shade(skin, -.12); });
      (void)xOf; } }
  // ---- the brows: style (thickness at the inner end and the tail, arch, length, height, how ragged) and the expression's
  // pull on them (inner end up or down, the tail up or down; a smirk lifts one)
  static const float BS[NBROW][6] = {{.017f, .009f, .004f, 1, 0, 0}, {.014f, .006f, .016f, 1, .004f, 0}, {.009f, .004f, .009f, 1, .003f, 0},
                                     {.025f, .015f, .006f, 1.05f, -.002f, 1}, {.016f, .007f, .012f, 1, .002f, .2f}, {.024f, .013f, .002f, 1.08f, -.008f, .6f}, {.012f, .008f, .008f, .72f, 0, 0}};
  static const float EX[NEXPR][3] = {{0, 0, 0}, {.005f, .007f, 0}, {0, .002f, .016f}, {-.013f, .004f, 0}, {-.022f, .009f, 0}, {.01f, -.005f, 0}};
  const float *B = BS[bs]; Col hc = g_hl.hc, bc = Col(hc.r * .7f + 30 * .3f, hc.g * .7f + 22 * .3f, hc.b * .7f + 16 * .3f, 1), bt = shade(bc, .12);
  for (int sg = -1; sg <= 1; sg += 2) { const double ex = sg * 20, len = B[3];
    strip(9, .008, [&](int i, double &th, double &zc, double &up, double &dn, Col &c0, Col &c1) {
      double t = i / 8.0, v = -9.5 + t * (21 * len), w = B[0] + (B[1] - B[0]) * t;
      double arch = B[2] * (bs == 4 ? (t < .62 ? t / .62 : 1 - (t - .62) / .38 * .8) : std::sin(std::min(1.0, t * 1.05) * PI * .92));
      double pull = EX[e][0] * (1 - t) + EX[e][1] * t + (sg > 0 ? EX[e][2] : 0);
      double rag = B[5] > 0 ? ((int)((((unsigned)(i * 7 + (sg + 1) * 3 + bs) * 2654435761u) >> 28) % 5) - 2) * .0022 * B[5] : 0;
      double taper = std::pow(std::sin(clamp(t, 0, 1) * PI * .5 + .25), .6) * (t > .8 ? 1 - (t - .8) / .2 * .55 : 1);
      th = ex + sg * v; zc = .582 + B[4] + arch + pull; up = (w + rag) * taper; dn = w * taper; c0 = bt; c1 = bc; }); }
  // ---- the mouth: two lips and the line between, bent by the expression (corners up for a smile, down for a scowl, one
  // side for a smirk), fuller or thinner by face
  static const float LK[NFACE] = {1, 1.1f, .95f, 1, .92f, 1, .95f, 1.05f, .98f};
  static const float MX[NEXPR][4] = {{0, 1, 1, 1}, {.024f, 1.12f, .85f, .8f}, {0, 1.04f, .95f, .95f}, {-.005f, .94f, .68f, .72f}, {-.018f, .9f, .8f, .85f}, {.007f, 1, 1, 1.05f}};
  const double lk = LK[std::max(0, std::min(NFACE - 1, g_hl.face))], L = 13.5 * lk * MX[e][1], mz = .245;
  auto curve = [&](double x) { return e == 2 ? .028 * std::max(0.0, x) * std::max(0.0, x) - .003 * std::max(0.0, -x) : MX[e][0] * x * x; };
  Col lu = Col(skin.r * .74f, skin.g * .5f, skin.b * .52f, 1), ll = Col(skin.r * .85f, skin.g * .6f, skin.b * .6f, 1), lh = Col(std::min(255.f, skin.r * .95f), skin.g * .72f, skin.b * .7f, 1);
  Col ln = Col(skin.r * .36f, skin.g * .2f, skin.b * .19f, 1);
  strip(11, .005, [&](int i, double &th, double &zc, double &up, double &dn, Col &c0, Col &c1) { double x = -1 + i / 5.0; th = x * L; zc = mz + curve(x);
    up = .019 * lk * MX[e][2] * std::pow(std::max(0.0, 1 - x * x), .6) * (1 - .3 * std::exp(-(x * L / 3) * (x * L / 3))) + .001; dn = 0; c0 = lu; c1 = lu; });
  strip(11, .005, [&](int i, double &th, double &zc, double &up, double &dn, Col &c0, Col &c1) { double x = -1 + i / 5.0; th = x * L; zc = mz + curve(x);
    up = 0; dn = .026 * lk * MX[e][3] * std::pow(std::max(0.0, 1 - x * x), .7) + .001; c0 = ll; c1 = std::fabs(x) < .5 ? lh : ll; });
  strip(13, .0075, [&](int i, double &th, double &zc, double &up, double &dn, Col &c0, Col &c1) { double x = -1.06 + i / 6.0 * 1.06; th = x * L; zc = mz + curve(x);
    up = .0016; dn = .0026 * (1 - .4 * std::fabs(x)); c0 = ln; c1 = ln; });
}
#include "head3d.inc"
// the Godot app's head for this NatSk: the weights and the eyes as headHQ works them out for g_hl (his look)
// k: his size (the game's: s / SCL) - with his weight, how heavy he is for his height, which shows in his face too:
// fuller cheeks and jowls on a heavy man, a lean one's hollows under the cheekbones (as nat_skater.gd _build does his body)
static void natFace(NatSk &n, double k = 1) {
  float w[48]; headWeights(w); const EyeShape es = headEyeShape();
  // (as the Godot app's head has them: his own number's spread and his face's structure a little gentler than the
  // game's cartoon of them - real faces, no caricatures - his heritage's bones as they are, his expression nearly so)
  float hd[NDIAL]; herDials(hd);
  static const int DI[39] = {1, 2, 3, 4, 5, 6, 10, 11, 13, -1, -1, -1, -1, -1, -1, -1, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37};
  for (int q = 0; q < 39; q++) { const float hq = DI[q] >= 0 ? hd[DI[q]] : 0; n.fw[q] = q >= 9 && q <= 14 ? w[q] * .85f : (w[q] - hq) * .66f + hq; }
  const double ht = 72.6 * (1 + (k - 1) / 1.4), heavy = clamp((n.wt - (192 + (ht - 72.6) * 6.5)) / 22, -1.2, 1.4);
  n.fw[28] += (float)(heavy * (heavy > 0 ? .5 : .3)); n.fw[2] += (float)(heavy * .22); if (heavy < 0) n.fw[26] += (float)(-heavy * .25);
  n.eyeS[0] = es.hw; n.eyeS[1] = es.up; n.eyeS[2] = es.dn; n.eyeS[3] = es.tilt; n.eyeS[4] = es.hood; n.eyeS[5] = .011f * w[16]; n.eyeS[6] = es.fold; n.eyeS[7] = es.full;
  n.face = g_hl.face; n.brow = g_hl.brow; n.eyeC = g_hl.eyeC; n.hair = g_hl.hair; natC(n.hairC, g_hl.hc); }
// ... for someone the game doesn't draw a head for itself (the benches, the officials): his look from his name
static void natFaceOf(NatSk &n, const std::string &nm, double k = 1) {
  const HeadLook keep = g_hl; const Look L = lookOf(nm);
  g_hl = HeadLook(); g_hl.face = L.face; g_hl.hair = L.hair; g_hl.brow = L.brow; g_hl.build = L.build; g_hl.expr = L.expr; g_hl.eye = L.eye; g_hl.eyeC = L.eyeC; g_hl.her = L.her; g_hl.herW = L.herW;
  g_hl.hc = hairCol(L.hairC); g_hl.shape = skHash(nm + "#shape") | 1u; natFace(n, k); g_hl = keep; }
// (tests: chl_host facedump - a player's face as the Godot app gets it; her < 0: his own heritage)
void sk3FaceDump(FILE *o, const std::string &nm, int her, int herW, int skin, float wt, double k) {
  Look L = lookOf(nm); if (her >= 0) { L.her = her; L.herW = herW; } if (skin >= 0) L.skin = skin;
  if (her >= 4 || L.skin >= 2) { L.hairC = 0; L.eyeC = 1; }   // (a test's: dark hair and eyes with a darker skin, as lookOf gives them)
  lookOverride(nm, &L); NatSk n; n.wt = wt; natFaceOf(n, nm, k); lookOverride(nm, nullptr);
  const Col sk = skinTone(L.skin);
  fprintf(o, "{\"nm\": \"%s\", \"her\": %d, \"herW\": %d, \"skin\": [%d, %d, %d], \"wt\": %.1f, \"k\": %.3f, \"fw\": [", nm.c_str(), L.her, L.herW, (int)sk.r, (int)sk.g, (int)sk.b, wt, k);
  for (int q = 0; q < 39; q++) fprintf(o, "%s%.4f", q ? ", " : "", n.fw[q]);
  fprintf(o, "], \"eyeS\": ["); for (int q = 0; q < 8; q++) fprintf(o, "%s%.5f", q ? ", " : "", n.eyeS[q]);
  fprintf(o, "], \"look\": %d, \"hairC\": %d}\n", n.face + 16 * n.brow + 256 * n.eyeC + 4096 * n.hair, n.hairC[0] + 256 * n.hairC[1] + 65536 * n.hairC[2]); }
static void drawHead(const M3 &f, V3 neckBase, Col skin, int kind, Col helm, Col acc, Col acc2, double hk = 1) {
  const double H = HEADH * hk * (1 + .025 * hShape(0)); const bool fine = g_lod > .62; float g0 = g_gloss; const TexR *lt0 = g_limbTex; g_limbTex = nullptr; g_gloss = .1f;
  { double br = .05 * hShape(8), wm = .035 * hShape(9); skin = Col((float)std::min(255.0, skin.r * (1 + br + wm)), (float)std::min(255.0, skin.g * (1 + br)), (float)std::min(255.0, skin.b * (1 + br - wm)), skin.a); }
  Col tint = g_tex ? Col(std::min(255.f, skin.r / 242 * 255), std::min(255.f, skin.g / 199 * 255), std::min(255.f, skin.b / 155 * 255), 1) : skin;
  const double hpx = g_detK * H * C3.F / std::max(1.0, (double)dot(neckBase - C3.e, C3.f));   // (how tall the head is on screen, for its detail)
  const int seg = g_hl.hiq ? 40 : g_lod > .8 && (g_portrait || g_keep || hpx > 15) ? (g_hq ? (g_portrait || hpx > 40 ? 32 : 24) : 16) : g_lod > .55 ? (g_hq ? 14 : 10) : 8;   // a head is only 8-15 px tall in the broadcast view
  shCap(f.ap({-.02 * H, 0, .3 * H}), f.ap({-.02 * H, 0, .8 * H}), (kind == 1 ? .44 : .38) * H, (kind == 1 ? .4 : .36) * H);
  // the neck: from between the shoulders up into the skull, behind the jaw
  // (a real neck's taper: broad where it meets the shoulders, easing to a column about three quarters the head's width,
  // which runs on up into the skull behind the jaw - the jaw overhangs it, so it never seems to stop short)
  { V3 top = f.ap({-.07 * H, 0, .34 * H}), mid = lerp3(neckBase, f.ap({-.06 * H, 0, .08 * H}), .55); int ns = g_lod > .8 ? 12 : 8;
    limb({{neckBase, .27 * H, skin, .78f}, {lerp3(neckBase, mid, .5), .235 * H, skin, .84f}, {mid, .222 * H, skin, .9f}, {f.ap({-.065 * H, 0, .12 * H}), .215 * H, skin, .95f}, {top, .2 * H, skin}}, f.X, ns, false, false); }
  static std::vector<Ring> R; R.clear();
  static std::vector<double> RZ; RZ.clear();
  const bool sculpt = headHQ(f, H, skin, kind, kind != 1 && !g_hl.noHelm);   // (the pack's sculpted head, when it's big enough to show)
  auto ring = [&](double z, double cx, double a, double b, double n, Col c, float tv, float ao = 1) { RZ.push_back(z); Ring q; q.c = f.ap({cx * H, 0, z * H}); q.u = f.X * -1.0; q.v = f.Y; q.a = a * H; q.b = b * H; q.n = n; q.col = c; q.tv = .012f + tv * .976f; q.ao = ao; R.push_back(q); };   // (kept off the picture's top and bottom rows)
  if (!sculpt) {
  // the head itself: chin, jaw, mouth, cheeks, brow, forehead, crown (the seam of the face picture is at the back)
  static const double HR0[10][5] = {{0, .13, .095, .11, 2.1}, {.06, .1, .175, .185, 2.3}, {.16, .05, .25, .25, 2.45}, {.3, .02, .3, .29, 2.35}, {.45, 0, .335, .3, 2.2}, {.58, -.01, .355, .31, 2.2}, {.72, -.02, .36, .315, 2.2}, {.86, -.03, .32, .29, 2.1}, {.95, -.03, .22, .2, 2}, {1, -.03, .08, .07, 2}};
  // this player's build: a wider or narrower jaw, a longer, squarer or more pointed chin, fuller cheeks
  double HR[10][5]; std::memcpy(HR, HR0, sizeof HR);
  { double jw = .16 * hShape(1), ch = 1.6 * hShape(2), cf = .08 * hShape(3), sq = .4 * hShape(10), hw = 1 + .05 * hShape(13);
    HR[0][3] *= 1 + jw * .8 + .15 * hShape(11); HR[1][3] *= 1 + jw; HR[2][3] *= 1 + jw * .8; HR[3][3] *= 1 + jw * .3 + cf;
    HR[0][2] *= 1 + .1 * ch; HR[1][2] *= 1 + .06 * ch; HR[0][1] += .02 * ch; HR[1][1] += .012 * ch; HR[0][0] -= .025 * ch;
    HR[1][4] += sq; HR[2][4] += sq * .8; HR[3][2] *= 1 + cf * .5; for (auto &q : HR) q[3] *= hw; }   // (hw: the whole head broader or narrower - the hair follows)
  if (g_hl.hiq) { for (int k = 0; k < 9; k++) for (int m = 0; m < 3; m++) { double t = m / 3.0; const double *a = HR[k], *b = HR[k + 1]; ring(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t, a[3] + (b[3] - a[3]) * t, a[4] + (b[4] - a[4]) * t, tint, (float)(1 - (a[0] + (b[0] - a[0]) * t)), 1); }
    ring(HR[9][0], HR[9][1], HR[9][2], HR[9][3], HR[9][4], tint, 0, 1); }
  else for (auto &q : HR) ring(q[0], q[1], q[2], q[3], q[4], tint, (float)(1 - q[0]), q[0] < .1 ? .8f : 1);
  ring(1.006, -.03, .012, .011, 2, tint, 0, 1);   // close the crown with the picture itself (the cap is the tint colour, near white)
  static const TexR *HT[NFACE] = {&TP_HEAD, &TP_HEAD1, &TP_HEAD2, &TP_HEAD3, &TP_HEAD4, &TP_HEAD5, &TP_HEAD6, &TP_HEAD7, &TP_HEAD8};
  loftF(R, seg, true, true, [&](int, int, Col c) { return c; }, HT[std::max(0, std::min(NFACE - 1, g_hl.face))]);
#ifdef HOST_BUILD
  static const bool noFeat = getenv("CHL_NOFEAT") != nullptr; if (!noFeat)
#endif
  // (only where they'd show: a head at least ~20 px tall. Further off, the face picture's own faint eyes, brows and lips do)
  if (g_hl.hiq || g_portrait || (fine && H * C3.F / std::max(1.0, (double)dot(f.O - C3.e, C3.f)) > 20)) headFeatures(f, H, R, RZ, seg, skin, kind);
  }
  R.clear();
  const bool helmOn = kind != 1 && !g_hl.noHelm;
#ifdef HOST_BUILD
  static const bool noHair = getenv("CHL_NOHAIR") != nullptr; if (!noHair)
#endif
  if (kind != 1) { float gk = g_gloss; drawHair(f, H, seg, skin, helmOn); g_gloss = gk; }
  if (fine && !sculpt) {   // the nose, and his ears where a helmet leaves them showing
    // the nose, in planes: a narrow bridge from between the eyes, widening to the tip, the wings round the nostrils, the
    // underside (each facet lit on its own, so the light catches the bridge and the tip and the underside falls dark)
    { const double nk = g_hl.face == 1 ? 1.12 : g_hl.face == 4 ? 1.08 : g_hl.face == 2 ? .94 : 1.0;   // (as the face picture's nose)
      const double nl = 1 + .14 * hShape(4), np = 1 + .2 * hShape(5), nw = nk * (1 + .18 * hShape(6));   // (this player's nose: longer or shorter, more or less prominent, broader or finer)
      auto P = [&](double x, double y, double zz) { return f.ap({(.33 + (x - .33) * np) * H, y * nw * H, (.54 - (.54 - zz) * nl) * H}); };
      V3 T = P(.335, 0, .54), M = P(.372, 0, .46), Tp = P(.405, 0, .392), U = P(.352, 0, .352), hc = f.ap({0, 0, .45 * H});
      V3 Ms[2] = {P(.335, .05, .46), P(.335, -.05, .46)}, Ps[2] = {P(.39, .042, .382), P(.39, -.042, .382)}, Ws[2] = {P(.33, .075, .37), P(.33, -.075, .37)};
      // (smooth: each corner lit by a normal between the face's own and the way that part of a nose turns - so the light
      // rolls round it instead of splitting it into a bright side and a black one)
      auto vn = [&](V3 q) { V3 l = q - f.O; double y = dot(l, f.Y) / H, zz = dot(l, f.Z) / H; return norm(f.X + f.Y * (y * 7) + f.Z * (zz < .37 ? -.9 : .25)); };
      auto tri = [&](V3 a, V3 b, V3 c, Col col) { V3 n = norm(cross(b - a, c - a)); V3 cen = (a + b + c) * (1.0 / 3); if (dot(n, cen - hc) < 0) { n = n * -1.0; std::swap(b, c); }
        auto L = [&](V3 q) { return litV(col, lightAt(norm(vn(q) * .75 + n * .25))); }; striV(a, b, c, L(a), L(b), L(c), n); };
      Col sk1 = shade(skin, -.04), sk2 = shade(skin, -.1), und = shade(skin, -.32);
      for (int e = 0; e < 2; e++) { tri(T, Ms[e], M, sk1); tri(M, Ms[e], Ps[e], sk1); tri(M, Ps[e], Tp, sk1); tri(Ms[e], Ws[e], Ps[e], sk2); tri(Ps[e], Ws[e], U, und); tri(Tp, Ps[e], U, und); } }
    if (kind != 1) { double es = 1 + .18 * hShape(7), eo = (.3 + .012 * hShape(12)) * (1 + .05 * hShape(13)); for (int e = -1; e <= 1; e += 2) blob(f, {-.035 * H, e * eo * H, .47 * H}, {.06 * H * es, .032 * H, .1 * H * es}, shade(skin, -.06), 4, 8, .3f); } }
  g_gloss = .85f;
  if (kind != 1) { if (helmOn) {
    // a skater's helmet: down to just over the brows in front, over the ears at the sides, to the nape behind
    static const double HK[8][5] = {{.36, -.07, .375, .35, 2.3}, {.5, -.045, .4, .362, 2.3}, {.63, -.02, .417, .368, 2.3}, {.69, -.005, .434, .376, 2.4}, {.76, -.02, .42, .368, 2.3}, {.88, -.035, .375, .335, 2.2}, {.98, -.04, .27, .24, 2.1}, {1.06, -.04, .11, .09, 2}};
    if (!helmetHQ(f, H, helm)) {   // (the pack's sculpted helmet; else the rings)
      for (auto &q : HK) ring(q[0], q[1], q[2], q[3], q[4], helm, (float)((1.08 - q[0]) / .74), q[0] < .4 ? .8f : 1);
      const double open = seg * (68 / 360.0);
      loftF(R, seg, false, true, [&](int i, int j, Col c) { return i < 2 && std::fabs(j + .5 - seg / 2.0) < open ? Col(0, 0, 0, 0) : c; }, &TP_HELM2); }
    R.clear();
    if (fine) {
      g_gloss = .1f; Col strap = lum(helm) > .6 ? hex("#e8ebf0") : hex("#15181e"); V3 chin = f.ap({.13 * H, 0, -.015 * H});   // the chin strap, down from each ear guard to a cup under the chin
      for (int e = -1; e <= 1; e += 2) { V3 a = f.ap({.02 * H, e * .345 * H, .4 * H}), b = f.ap({.12 * H, e * .12 * H, -.01 * H}), w = f.X * (.035 * H); quad(a - w, a + w, b + w, b - w, strap, nullptr); }
      blob(f, {.13 * H, 0, -.01 * H}, {.07 * H, .1 * H, .03 * H}, strap, 3, 6); (void)chin;
      if (kind == 0) {   // the visor: clear, from the brim down to the tip of the nose, temple to temple
        Col vis = rgba(215, 236, 255, .14f), edge = rgba(235, 245, 255, .5f); /* (clear enough to see the face behind it) */ V3 pv[7][2];
        const double VB = g_hq && headLoad() ? .5 : .425, VT = g_hq && headLoad() ? .45 : .436;   // (the BaseHuman face stands further out than the old one: the visor angles out over his nose)
        for (int i = 0; i < 7; i++) { double a = (-66 + 22 * i) * PI / 180; pv[i][0] = f.ap({(-.01 + std::cos(a) * VB) * H, std::sin(a) * .372 * H, .34 * H}); pv[i][1] = f.ap({(-.01 + std::cos(a) * VT) * H, std::sin(a) * .378 * H, .645 * H}); }
        for (int i = 0; i < 6; i++) { quad(pv[i][0], pv[i + 1][0], pv[i + 1][1], pv[i][1], vis, nullptr, 1, false);
          V3 u = (pv[i][1] - pv[i][0]) * .06; quad(pv[i][0], pv[i + 1][0], pv[i + 1][0] + u, pv[i][0] + u, edge, nullptr, 1, false); } } } }
  } else {
    // a goalie's mask: one shell round the whole head, from over the crown to below the chin, open at the face
    gMaskShell(f, H, helm, acc, acc2); R.clear();
    // the cage: real wire, a cat-eye pattern bowed out in front of the opening - the frame round it, bars across and down
    if (g_lod <= .7 && g_tex) {   // (far off: the cage as its picture, a dozen quads; close up: real wire)
      auto cg = [&](double a, double z) { double k = (z - .42) / .32; return f.ap({(.03 + std::cos(a) * (.52 - .07 * k * k)) * H, std::sin(a) * .4 * H, z * H}); };
      const double A0 = -.9, A1 = .9, Z0 = .11, Z1 = .71; Col wire = g_mask.style >= 0 ? g_mask.cage : hex("#e9edf2");
      for (int c = 0; c < 4; c++) for (int r = 0; r < 3; r++) { double a0 = A0 + (A1 - A0) * c / 4, a1 = A0 + (A1 - A0) * (c + 1) / 4, z1 = Z1 - (Z1 - Z0) * r / 3, z0 = Z1 - (Z1 - Z0) * (r + 1) / 3, am = (a0 + a1) / 2;
        decal(cg(a0, z0), cg(a1, z0), cg(a1, z1), cg(a0, z1), cell(TP_CAGE, c / 4.0, r / 3.0, (c + 1) / 4.0, (r + 1) / 3.0), wire, f.X * std::cos(am) + f.Y * std::sin(am)); } }
    else { Col wire = g_mask.style >= 0 ? g_mask.cage : hex("#e9edf2"); const double wr = .011 * H; const int cs = g_lod > .85 ? 6 : 3;
      auto cg = [&](double a, double z) { double k = (z - .42) / .32; return f.ap({(.03 + std::cos(a) * (.52 - .07 * k * k)) * H, std::sin(a) * .4 * H, z * H}); };
      auto bar = [&](double a0, double z0, double a1, double z1, double r) { V3 pv = cg(a0, z0); for (int k = 1; k <= cs; k++) { double t = (double)k / cs; V3 pn = cg(a0 + (a1 - a0) * t, z0 + (z1 - z0) * t); tube(pv, pn, r, r, wire, 4, false); pv = pn; } };
      const double A0 = -.9, A1 = .9, Z0 = .11, ZB = .71, ZE = .5;   // (chin, brow, the line under the eyes)
      bar(A0, Z0 + .08, A0, ZB, wr * 1.6); bar(A1, Z0 + .08, A1, ZB, wr * 1.6);                   // the frame: its sides,
      bar(A0, ZB, A1, ZB, wr * 1.6); bar(A0, Z0 + .08, -.45, Z0, wr * 1.6); bar(-.45, Z0, .45, Z0, wr * 1.6); bar(.45, Z0, A1, Z0 + .08, wr * 1.6);   //  brow, and chin
      bar(0, Z0, 0, ZB, wr * 1.2);                                                                  // the centre bar, chin to brow
      for (int sd = -1; sd <= 1; sd += 2) {                                                         // each side: the cat's eye -
        bar(sd * .22, Z0, sd * .2, ZE, wr); bar(sd * .2, ZE, sd * .5, ZB, wr);                     //  a bar up from the chin that flares out round the eye,
        bar(sd * .52, Z0 + .03, sd * .55, ZE, wr); bar(sd * .55, ZE, sd * .72, ZB - .08, wr);      //  the one outside it,
        bar(sd * .02, ZE, sd * A1, ZE + .02, wr); bar(sd * .02, .31, sd * A1, .33, wr); } }         //  and across: under the eyes, the mouth
    // the throat guard (the dangler) hanging from under the chin, and the back plate with its strap
    // (clear polycarbonate, as they're made: you see his jersey through it, a dark edge round it and the clip at the chin)
    { M3 dg = pitch(moveTo(f, {.2 * H, 0, -.29 * H}), -.25); const double hw = .12 * H, hh = .08 * H; Col clr = rgba(225, 236, 248, .28f), edge = hex("#1d2129");
      quad(dg.ap({0, -hw, hh}), dg.ap({0, hw, hh}), dg.ap({0, hw, -hh}), dg.ap({0, -hw, -hh}), clr, nullptr, 1, false);
      rbox(dg, {0, 0, -hh}, {.006 * H, hw, .006 * H}, edge, .5); rbox(dg, {0, -hw, 0}, {.006 * H, .006 * H, hh}, edge, .5); rbox(dg, {0, hw, 0}, {.006 * H, .006 * H, hh}, edge, .5);
      rbox(dg, {0, 0, hh}, {.01 * H, .05 * H, .012 * H}, g_mask.style >= 0 ? g_mask.b : acc, .5); }
  }
  g_gloss = g0; g_limbTex = lt0;
}
// an eight-sided crest on a surface
static void crest(V3 c, V3 right, V3 up, V3 n, double r, Col outer, Col inner) {
  V3 q[8]; for (int pass = 0; pass < 2; pass++) { double rr = pass ? r * .62 : r; V3 cc = c + n * (pass * .02);
    for (int i = 0; i < 8; i++) { double a = PI / 8 + i * PI / 4; q[i] = cc + right * (std::cos(a) * rr) + up * (std::sin(a) * rr * 1.12); } patch(q, 8, pass ? inner : outer, n); }
}
// the team's emblem on a jersey (in the game; portraits keep the plain crest): its triangles laid flat on the cloth,
// each a hair further out than the one before so the layers never fight
// (lift: how far the cloth stands out from that plane at a point of it, x and y in units of r - so the crest follows
// the chest's curve and folds instead of sinking into it)
struct CrestLift { int n = 0; double x[16], y[16], h[16];
  double at(double px, double py) const { if (!n) return 0; double ws = 0, hs = 0; for (int i = 0; i < n; i++) { double dx = px - x[i], dy = py - y[i], w = 1 / (dx * dx + dy * dy + .02); ws += w; hs += w * h[i]; } return hs / ws; } };
static const CrestLift *g_crestLift = nullptr;
// (bg: the jersey it's on. A logo whose main colour is the jersey's own - Toronto's blue on the blue sweater, white on
// the white road one - swaps that colour with its most different one, so it reads: white on blue, blue on white)
static double crestColsCalc(const std::string &key, Col prim, Col sec, Col bg, Col *C);
double crestCols(const std::string &key, Col prim, Col sec, Col bg, Col *C) {   // (returns how much of it still sits close to the jersey: tests)
  struct E { Col c[ECN]; double r; }; static std::map<std::string, E> M;   // (worked out once per logo, colours and sweater)
  std::string k = key + "|" + std::to_string(prim.pack()) + "|" + std::to_string(sec.pack()) + "|" + std::to_string(bg.pack()); auto it = M.find(k);
  if (it == M.end()) { E e; e.r = crestColsCalc(key, prim, sec, bg, e.c); it = M.emplace(k, e).first; }
  for (int i = 0; i < ECN; i++) C[i] = it->second.c[i]; return it->second.r; }
static double crestColsCalc(const std::string &key, Col prim, Col sec, Col bg, Col *C) {
  emblemCols(key, prim, sec, C); const auto &tr = emblemTrisLite(key);
  auto dist = [](Col a, Col b) { return std::fabs(a.r - b.r) + std::fabs(a.g - b.g) + std::fabs(a.b - b.b); };
  auto close = [&](Col a, Col b) { double d = dist(a, b); return d < 130 || (d < 240 && std::fabs(lum(a) - lum(b)) < .18); };   // (or a different hue, but no lighter or darker)
  // (by how much of each colour actually shows: the logo painted, layer over layer, on a small grid - once per logo)
  static std::map<std::string, std::array<double, ECN>> cov; auto it = cov.find(key);
  if (it == cov.end()) { const int G = 48; static unsigned char px[G * G]; std::fill(px, px + G * G, 255);
    for (auto &t : tr) { float x0 = std::min({t.x[0], t.x[1], t.x[2]}), x1 = std::max({t.x[0], t.x[1], t.x[2]}), y0 = std::min({t.y[0], t.y[1], t.y[2]}), y1 = std::max({t.y[0], t.y[1], t.y[2]});
      for (int gy = std::max(0, (int)((y0 + 1) * G / 2)); gy <= std::min(G - 1, (int)((y1 + 1) * G / 2)); gy++) for (int gx = std::max(0, (int)((x0 + 1) * G / 2)); gx <= std::min(G - 1, (int)((x1 + 1) * G / 2)); gx++) {
        double px_ = (gx + .5) * 2.0 / G - 1, py_ = (gy + .5) * 2.0 / G - 1; double d0 = (t.x[1] - t.x[0]) * (py_ - t.y[0]) - (t.y[1] - t.y[0]) * (px_ - t.x[0]), d1 = (t.x[2] - t.x[1]) * (py_ - t.y[1]) - (t.y[2] - t.y[1]) * (px_ - t.x[1]), d2 = (t.x[0] - t.x[2]) * (py_ - t.y[2]) - (t.y[0] - t.y[2]) * (px_ - t.x[2]);
        if ((d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0)) px[gy * G + gx] = t.c; } }
    std::array<double, ECN> a{}; for (int q = 0; q < G * G; q++) if (px[q] < ECN) a[px[q]] += 1; it = cov.emplace(key, a).first; }
  double area[ECN]; for (int k = 0; k < ECN; k++) area[k] = it->second[k];
  double nearA = 0, all = 0; int farK = -1; double fd = -1; for (int k = 0; k < ECN; k++) { if (area[k] <= 0) continue; all += area[k]; double d = dist(C[k], bg); if (close(C[k], bg)) nearA += area[k]; if (d > fd) { fd = d; farK = k; } }
    if (all > 0 && nearA > all * .2 && emblemBare(key)) {   // (a badge carries its own field and ring: it reads on any sweater)   // the new fill: the logo's own colour (or the club's) furthest from the jersey
      Col fc = farK >= 0 ? C[farK] : prim; for (Col q : {prim, sec}) if (dist(q, bg) > dist(fc, bg)) fc = q;
      bool lightBg = lum(bg) > .55; if (dist(fc, bg) < 200) fc = lightBg ? hex("#16202e") : hex("#f4f6f9");
      // what was already that colour (lines, details) would now melt into the fill: a darker (or lighter) tone of it
      Col dc = lum(fc) > .6 ? shade(bg, -.55) : lightBg ? shade(fc, -.5) : shade(fc, .55);
      double nf = 0; for (int k = 0; k < ECN; k++) if (area[k] > 0 && !close(C[k], bg) && close(C[k], fc)) nf += area[k];
      if (nearA >= nf) for (int k = 0; k < ECN; k++) { if (close(C[k], bg)) C[k] = fc; else if (close(C[k], fc)) C[k] = dc; } }   // (only when it's the logo's body that matches the jersey, not lines on a fill that already stands out)
  double nr = 0; for (int k = 0; k < ECN; k++) if (area[k] > 0 && close(C[k], bg)) nr += area[k]; return all > 0 ? nr / all : 0;
}
// a team's crest as a picture, for the Godot app's jerseys (natworld.h crest): the logo its sweater wears - its own
// picture if it has one, else the league's emblem in the colours emblem3D gives it on that sweater - painted at four
// samples a side per pixel, layer over layer as emblem3D stacks them. Clear pixels take their neighbours' colour, so
// the texture's filtering and smaller copies never pull a dark fringe in round the edge
static std::shared_ptr<const std::vector<uint8_t>> natCrestPx(const std::string &key, Col prim, Col sec, Col bg) {
  const int S = 256, SS = 3, G = S * SS; auto out = std::make_shared<std::vector<uint8_t>>((size_t)S * S * 4, 0);
  if (customLogoPixels(key, S, *out)) return out;
  Col C[ECN]; crestCols(key, prim, sec, bg, C); const auto &tr = emblemTrisLite(key);
  std::vector<uint8_t> id((size_t)G * G, 255);
  for (auto &t : tr) {
    const float x0 = std::min({t.x[0], t.x[1], t.x[2]}), x1 = std::max({t.x[0], t.x[1], t.x[2]}), y0 = std::min({t.y[0], t.y[1], t.y[2]}), y1 = std::max({t.y[0], t.y[1], t.y[2]});
    const int gx0 = std::max(0, (int)((x0 + 1) * G / 2)), gx1 = std::min(G - 1, (int)((x1 + 1) * G / 2) + 1), gy0 = std::max(0, (int)((1 - y1) * G / 2)), gy1 = std::min(G - 1, (int)((1 - y0) * G / 2) + 1);
    for (int gy = gy0; gy <= gy1; gy++) for (int gx = gx0; gx <= gx1; gx++) {
      const float px = (gx + .5f) * 2.f / G - 1, py = 1 - (gy + .5f) * 2.f / G;
      const float d0 = (t.x[1] - t.x[0]) * (py - t.y[0]) - (t.y[1] - t.y[0]) * (px - t.x[0]), d1 = (t.x[2] - t.x[1]) * (py - t.y[1]) - (t.y[2] - t.y[1]) * (px - t.x[1]), d2 = (t.x[0] - t.x[2]) * (py - t.y[2]) - (t.y[0] - t.y[2]) * (px - t.x[2]);
      if ((d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0)) id[(size_t)gy * G + gx] = t.c; } }
  std::vector<uint8_t> &o = *out;
  for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { float v[3] = {0, 0, 0}; int n = 0;
    for (int j = 0; j < SS; j++) for (int i = 0; i < SS; i++) { const uint8_t k = id[(size_t)(y * SS + j) * G + x * SS + i]; if (k >= ECN) continue; v[0] += C[k].r; v[1] += C[k].g; v[2] += C[k].b; n++; }
    uint8_t *q = &o[((size_t)y * S + x) * 4]; if (n) for (int c = 0; c < 3; c++) q[c] = (uint8_t)std::lround(std::min(255.f, v[c] / n)); q[3] = (uint8_t)(n * 255 / (SS * SS)); }
  for (int pass = 0; pass < 8; pass++) { std::vector<uint8_t> b = o;
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { uint8_t *q = &o[((size_t)y * S + x) * 4]; if (q[3] || q[0] || q[1] || q[2]) continue; int s3[3] = {0, 0, 0}, n = 0;
      for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { const int xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= S || yy >= S) continue;
        const uint8_t *r = &b[((size_t)yy * S + xx) * 4]; if (r[3] || r[0] || r[1] || r[2]) { for (int c = 0; c < 3; c++) s3[c] += r[c]; n++; } }
      if (n) for (int c = 0; c < 3; c++) q[c] = (uint8_t)std::max(1, s3[c] / n); } }
  return out; }
std::shared_ptr<const std::vector<uint8_t>> teamCrestPx(const std::string &key, Col prim, Col sec, Col bg) { return natCrestPx(key, prim, sec, bg); }
// both teams' crests for this frame (worked out again only when a team or its sweater changes)
static void natCrests() {
  static std::string key[2]; static std::shared_ptr<const std::vector<uint8_t>> px[2]; static uint32_t ids[2] = {0, 0}, next = 1;
  for (int t = 0; t < 2; t++) { const Team &T = SK->T[t]; const std::string k = T.ab.empty() ? T.name : T.ab; const Kit K = kitOf(t);
    const std::string kk = k + "|" + std::to_string(T.col.pack()) + "|" + std::to_string(T.stripe.pack()) + "|" + std::to_string(K.jersey.pack()) + "|" + (customLogoHas(k) ? "L" : "");
    if (kk != key[t] || !px[t]) { key[t] = kk; px[t] = natCrestPx(k, T.col, T.stripe, K.jersey); ids[t] = next++; }
    g_natW.crest[t] = px[t]; g_natW.crestId[t] = ids[t]; } }
static void emblem3D(V3 c, V3 right, V3 up, V3 n, double r, int team, Col bg) {
  right = right * -1.0;   // (the kit hands us the wearer's right; a crest reads left-to-right to someone facing him)
  const Team &T = SK->T[team]; const std::string key = T.ab.empty() ? T.name : T.ab;
  { float uv[4]; int tx = 4; const double cpx = r * C3.F / std::max(1.0, (double)dot(c - C3.e, C3.f));   // (its size on screen: the sharp copy close up)
    if (g_tex && !g_portrait && customLogo(key, uv, 2 * cpx, tx)) {   // your own logo: the picture on a little grid that follows the cloth (not in the ice's reflection)
      if (dot(n, c - C3.e) > 0) return; const int G = 6; std::vector<V3c> &GLL = GL_LOGO[tx - 4]; V3 P[G + 1][G + 1]; uint32_t K[G + 1][G + 1];
      for (int j = 0; j <= G; j++) for (int i = 0; i <= G; i++) { double x = -1 + 2.0 * i / G, y = -1 + 2.0 * j / G;
        P[j][i] = c + right * (x * r) + up * (y * r) + n * (.007 + (g_crestLift ? std::max(0.0, g_crestLift->at(-x, y)) : 0)); K[j][i] = litV(Col(255, 255, 255, 1), lightAt(n)); }
      auto V = [&](int j, int i) { return vt(P[j][i], K[j][i], uv[0] + (uv[2] - uv[0]) * i / G, uv[3] - (uv[3] - uv[1]) * j / G); };
      for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) for (V3c v : {V(j, i), V(j, i + 1), V(j + 1, i + 1), V(j, i), V(j + 1, i + 1), V(j + 1, i)}) GLL.push_back(v);
      return; }
    if (const auto *Lt3 = g_portrait ? customLogoTris(key, 32, true) : nullptr) {   // a card portrait (drawn without textures): the picture as solid triangles
      for (auto &t : *Lt3) { V3 q[3]; uint32_t k[3]; for (int i = 0; i < 3; i++) { q[i] = c + right * (t.x[i] * r) + up * (t.y[i] * r) + n * (.006 + (g_crestLift ? std::max(0.0, g_crestLift->at(-t.x[i], t.y[i])) : 0)); k[i] = litV(t.c[i], lightAt(n)); }
        striV(q[0], q[1], q[2], k[0], k[1], k[2], n); }
      return; } } Col C[ECN]; crestCols(key, T.col, T.stripe, bg, C); const auto &tr = emblemTrisLite(key); double N = (double)tr.size(); int i = 0;
  for (auto &t : tr) { V3 q[3]; double off = .004 + .012 * i / N; for (int k = 0; k < 3; k++) q[k] = c + right * (t.x[k] * r) + up * (t.y[k] * r) + n * (off + (g_crestLift ? std::max(0.0, g_crestLift->at(-t.x[k], t.y[k])) : 0)); patch(q, 3, C[t.c], n); i++; }
}
// a card or menu portrait's crest when its team has a logo of your own (logos.h): the picture as solid triangles
std::string g_portTeam;
static bool portraitCrest(V3 c, V3 right, V3 up, V3 n, double r) {
  right = right * -1.0;
  if (!g_portrait || g_portTeam.empty()) return false; const auto *L = customLogoTris(g_portTeam, 32, true); if (!L) return false;
  for (auto &t : *L) { V3 q[3]; uint32_t k[3]; for (int i = 0; i < 3; i++) { q[i] = c + right * (t.x[i] * r) + up * (t.y[i] * r) + n * .006; k[i] = litV(t.c[i], lightAt(n)); } striV(q[0], q[1], q[2], k[0], k[1], k[2], n); }
  return true; }
// a skater: the pose comes from what he's doing (stride, lean, wind-up, poke, spin, falling, blocking)
// two bones from a to b (lengths l1, l2): where the joint between them goes, bending toward pole
static V3 ik2(V3 a, V3 &b, double l1, double l2, V3 pole) {
  V3 d = b - a; double L = std::sqrt((double)dot(d, d)); if (L < 1e-4) return a; V3 dn = d * (1 / L); double mx = (l1 + l2) * .985;
  if (L > mx) { L = mx; b = a + dn * L; }
  double x = (l1 * l1 - l2 * l2 + L * L) / (2 * L), h = std::sqrt(std::max(0.0, l1 * l1 - x * x)); V3 pp = pole - dn * dot(pole, dn); pp = dot(pp, pp) > 1e-6 ? norm(pp) : V3{0, 0, -1};
  return a + dn * x + pp * h;
}
// his number: two digits from the sheet (or painted bars when textures are off); c: centre, right: the reader's right
static void number(int num, V3 c, V3 right, V3 up, V3 n, double h, Col col) {
  if (!g_tex) { paintNum(num, c, right, up, n, h, col); return; }
  int d[2] = {num / 10 % 10, num % 10}, nd = num >= 10 ? 2 : 1; double w = h * .72, step = w * .86, tot = w + (nd - 1) * step;
  for (int k = 0; k < nd; k++) { int dg = nd == 2 ? d[k] : d[1]; V3 o = c + right * (-tot / 2 + k * step + w / 2);
    decal(o - right * (w / 2) - up * (h / 2), o + right * (w / 2) - up * (h / 2), o + right * (w / 2) + up * (h / 2), o - right * (w / 2) + up * (h / 2), cell(TP_DIGITS, (dg * 80 + 4) / 800.0, 0, (dg * 80 + 76) / 800.0, 1), col, n); }
}
// his name across the shoulders, in capitals from the letter sheet (last name only; nothing without textures)
static void nameBar(const std::string &nm, V3 c, V3 right, V3 up, V3 n, double h, Col col, double maxW) {
  if (!g_tex) return; size_t sp = nm.find_last_of(' '); char t[12]; int k = 0;
  for (size_t i = sp == std::string::npos ? 0 : sp + 1; i < nm.size() && k < 11; i++) { char ch = nm[i]; if (ch >= 'a' && ch <= 'z') ch -= 32; if (ch >= 'A' && ch <= 'Z') t[k++] = ch; }
  if (k == 0) return; double w = h * .72, step = w * .74, tot = w + (k - 1) * step; if (tot > maxW) { double f = maxW / tot; w *= f; step *= f; h *= std::max(.8, f); tot = maxW; }
  for (int i = 0; i < k; i++) { int li = t[i] - 'A'; V3 o = c + right * (-tot / 2 + i * step + w / 2); double u0 = ((li % 13) * 76 + 2) / 988.0, v0 = (li / 13) * .5;
    decal(o - right * (w / 2) - up * (h / 2), o + right * (w / 2) - up * (h / 2), o + right * (w / 2) + up * (h / 2), o - right * (w / 2) + up * (h / 2), cell(TP_LETTERS, u0, v0, u0 + 72 / 988.0, v0 + .5), col, n); }
}
// a skater, with a real player's proportions: the pose comes from what he's doing (stride, lean, wind-up, poke, spin,
// falling, blocking)
// a skater's jersey and sleeves are cloth (skater3d.inc): what they need to know of him
struct SJIn { const Skater *p = nullptr; M3 tor; double s = 1; Kit K; V3 H[2], Kn[2], sh[2], el[2], wr[2]; bool fine = true; };
#include "body3d.inc"
#include "skater3.inc"
static void sJersey(const SJIn &J);
static void sSleeve(V3 sh, V3 el, V3 wr, V3 fwd, V3 side, const Kit &K, double s, bool fine, int j, int num = -1);
// (the Godot app's sweaters: his last name in capitals, at most 11 letters; the outline round the number - the
// sweater's stripe or trim, whichever stands well off the number and off the sweater, else a dark tone of a dark
// number, or navy round a light one)
static void natName(char *o, const std::string &nm) { size_t sp = nm.find_last_of(' '); int k = 0;
  for (size_t i = sp == std::string::npos ? 0 : sp + 1; i < nm.size() && k < 11; i++) { char ch = nm[i]; if (ch >= 'a' && ch <= 'z') ch -= 32; if (ch >= 'A' && ch <= 'Z') o[k++] = ch; } o[k] = 0; }
static Col numLine(const Kit &K) {
  auto wellApart = [](Col a, Col b) { return std::fabs(lum(a) - lum(b)) > .22 || std::fabs(a.r - b.r) + std::fabs(a.g - b.g) + std::fabs(a.b - b.b) > 230; };   // (not "far": a macro on some compilers)
  return wellApart(K.stripe, K.num) && kitApart(K.stripe, K.jersey) ? K.stripe : wellApart(K.trim, K.num) && kitApart(K.trim, K.jersey) ? K.trim : lum(K.num) > .55 ? hex("#16202e") : shade(K.num, -.5); }
static void drawSkater3_(Skater *p);
static void drawSkater3(Skater *p) {   // (the Godot app casts the shadows of the players it draws: none from here)
  const bool sh = g_shOn; if (g_natW.on && !g_portrait && SK) g_shOn = false;
  drawSkater3_(p); g_shOn = sh; }
static void drawSkater3_(Skater *p) {
  if (!nearView(p->x, p->y, 3, 9)) return;
  Kit K = kitOf(p->team); K.skin = p->skin;
  g_natSk = nullptr;
  if (g_natW.on && (g_natPort || (!g_portrait && SK))) { g_natW.sk.emplace_back(); g_natSk = &g_natW.sk.back(); NatSk &n = *g_natSk;   // (Godot draws him: natworld.h)
    for (int i = 0; i < 31; i++) natC(n.col[i], K.mc[i]); natC(n.col[31], K.glove); natC(n.col[32], K.stripe); natC(n.col[33], K.trim); natC(n.col[34], K.helm); natC(n.col[35], K.skin);
    // what's on his sweater (Godot puts it there): his number, name and crest, the number's fill and outline
    n.num = skNum(p); n.team = p->team; natName(n.nm, p->nm);
    natC(n.numC, K.num); natC(n.numO, numLine(K)); natC(n.numSh, K.numSh); natC(n.lace, K.lace); }
  // the stride, matched to broadcast skating: a slow, long cycle (about two strides a second at full speed, not a
  // fast pedal), each leg pushing OUT to the side and back until it's nearly straight, then the foot comes back in
  // under his hips just off the ice; knees deep, hips low and back, chest well over the knees
  double sp = hyp(p->vx, p->vy), m = clamp(sp / 14, 0, 1), st = std::sin(p->ph * 1.05) * m;
  double yaw = p->ang; if (p->spin > 0) yaw += (1 - p->spin / SPIN_T) * 2 * PI;
  // carving: he leans into a turn (how much of his speed is sideways to where he faces)
  double carve = clamp((-std::sin(p->ang) * p->vx + std::cos(p->ang) * p->vy) / 26, -.32, .32);
  double cel = p->block > 0 || p->stun > 0 ? 0 : clamp(p->cel, 0, 1);   // celebrating: up tall, stick in the air
  // a shot's follow-through: fu 0..1 through it; fa how far out the stick is (up fast, held, then back down)
  double folDur = p->shK == 1 ? .42 : .32, fu = p->folT > 0 ? clamp(1 - p->folT / folDur, 0, 1) : -1, fa = fu < 0 ? 0 : std::sin(std::min(1.0, fu * 2.2) * PI / 2) * (fu > .62 ? 1 - (fu - .62) / .38 * .85 : 1);
  bool upright = p->block > 0 || p->stun > 0 || p->spin > 0 || p->wind > 0 || p->fakeA > 0 || cel > .3 || fa > .2;
  // (NHL stance: about 30 degrees forward gliding, nearly 50 in full stride)
  double lean = .55 + .3 * m + (p->dash > 0 ? .1 : 0); if (p->wind > 0 || p->fakeA > 0) lean = .3 + (p->wk ? -.06 : .1) * p->wind; lean += (.08 - lean) * cel;
  if (fa > 0) lean = .3 + .32 * fa;   // (leaning into the shot, weight onto the front foot)
  if (g_natSk && !g_portrait) lean += ((skHash(p->nm + "#lean") % 1000) / 1000.0 - .5) * .14 * (upright ? .3 : 1.0);   // (his own stance: some skate low and bent over, some up tall)
  // standing at ease for the camera (Be a Pro's player screen): up straight, one hand on the knob of his stick (planted
  // out in front of him), the other at his side; his weight goes slowly from one skate to the other, he breathes, looks round
  const bool idle = g_portrait && g_idleT >= 0; const double iT = idle ? g_idleT : 0;
  const double wS = idle ? std::tanh(2.2 * std::sin(iT * 2 * PI / 5.4)) / std::tanh(2.2) : 0;   // (-1 his right skate .. +1 his left: he settles on each a while)
  if (idle) { upright = true; lean = .07 + .015 * std::sin(iT * 1.5); }
  M3 base = frameAt(p->x, p->y, 0, yaw); if (p->block <= 0 && p->stun <= 0 && p->spin <= 0) base = roll(base, -carve);
  objAt(p->x, p->y, 2);
  if (p->block > 0) base = roll(base, (std::cos(p->blkA) > 0 ? 1 : -1) * 1.35 * std::min(1.0, p->block / .25));
  else if (p->stun > 0 && p->kd) {   // a ragdoll: knocked over the way the hit sent him, a twist, flat on the ice, then back up
    double t = p->rgT, left = p->stun, fall = 1 - std::exp(-t / .09), up = clamp(left / .35, 0, 1), a = 1.48 * std::min(fall, up), rel = p->rgA - yaw;
    base = frameAt(p->x, p->y, 0, yaw + p->rgSp * (1 - std::exp(-t / .2)));
    base = pitchF(base, a * std::cos(rel)); base = roll(base, -a * std::sin(rel)); base.O.z += .55 * SCL * std::sin(a) * .6; }
  else if (p->stun > 0) base = roll(base, (p->team ? 1 : -1) * .45);
  // a left shot carries the stick on his left. (Every camera here draws the world mirrored - its right is up x forward - so
  // a skater's local +y shows as HIS RIGHT on screen, as the goalie's frame and the backhand rule in sk_core both have it)
  // his size: drawn to his own height (the roster's: 5'7" to 6'7"), the game's own scale at 6'0" and a half - in the Godot
  // app, where his whole body, gear and head are drawn to it (nat_skater.gd); the blade stays where the game has the puck
  double s = SCL; bool lh = p->sh != 'R'; double side = lh ? -1 : 1; const double sb = SCL;
  float wtN = 195, bldN = .5;
  if (g_natSk) { const Size Z = skSize(p->src); s = SCL * clamp(1 + (Z.ht / 72.6 - 1) * 1.4, .88, 1.12); /* (a little more than life: a 6'5" man looks it on a broadcast) */ wtN = (float)Z.wt; bldN = (float)((skHash(p->nm + "#build") % 1000) / 1000.0); g_natSk->wt = wtN; g_natSk->bld = bldN; }
  double hipZ = (1.84 - .14 * m - (p->dash > 0 ? .06 : 0)) * s, hipX = -.12 * s * (1 + m);   // (knees bent till they're over his toes)
  const double hipY = idle ? .13 * s * wS : 0;   // (his hips go over the skate he's standing on)
  if (idle) { hipZ = 2.17 * s; hipX = -.02 * s; }
  const double LT = 1.0 * s, LS = 1.0 * s;   // thigh and shin
  const bool fine = g_lod > .62;              // close enough for the small things (bands, trim, face)
  g_gloss = .1f; g_limbTex = &TP_FABRIC;      // cloth
  // the sculpted body from the data pack (Android, close enough to show it): it replaces the jersey, sleeves, pants and
  // socks drawn below (the head, gloves, skates and stick stay)
  // the new skater (Android, from the data pack): his whole body and gear from skater3.bin, drawn by sk3Draw below
  const bool s3 = g_hq && sk3Load();
  const bool body = !s3 && g_hq && hqMul() > 1.05 && bodyLoad(g_skBody, "skater_body.bin");
  V3 legH[2], legK[2], legA[2]; M3 legF[2];
  for (int k = -1; k <= 1; k += 2) {
    double u = upright ? 0 : std::sin(p->ph * 1.05 + (k > 0 ? 0 : PI)) * m, e = std::max(0.0, u), r = std::max(0.0, -u);
    // push: out and back along the ice; recovery: back under him, lifted a touch
    V3 fl = e > 0 ? V3{-.12 * s - .95 * s * e, k * (.36 + .62 * e) * s, .3 * s} : V3{(-.12 + .32 * r) * s, k * (.36 - .05 * r) * s, (.3 + .32 * r) * s};
    if (idle) fl = V3{(.02 + .07 * std::max(0.0, -k * wS)) * s, k * .4 * s, .3 * s};   // (feet a shoulder's width apart; the free one eases forward)
    V3 H = base.ap({hipX, k * .25 * s + hipY, hipZ + (idle ? k * wS * .045 * s : 0)}), A = base.ap(fl);   // (standing on one leg, the other hip drops)
    V3 Kn = ik2(H, A, LT, LS, base.X * 1.0 + base.Y * (k * .22)), bend = norm(Kn - (H + A) * .5); legH[k > 0] = H; legK[k > 0] = Kn; legA[k > 0] = A;
    // hockey pants: wide and short, ending above the knee (dark inside the leg opening)
    shCap(H, Kn, .3 * s, .23 * s); shCap(Kn, A, .21 * s, .13 * s); shCap(A, A + base.X * (.4 * s), .12 * s, .1 * s);
    if (!body && !s3) limb({{H, .31 * s, K.pants, 1, 2.5}, {lerp3(H, Kn, .42), .315 * s, K.pants, 1, 2.5}, {lerp3(H, Kn, .72), .285 * s, K.pants, .72f, 2.5}}, base.X, 8, false, true);
    // the sock over the shin pad: the knee cap, the calf, down to the boot; two bands of the stripe colour
    V3 kc = Kn + bend * (.05 * s);
    if (body || s3) {}
    else if (fine) limb({{lerp3(H, Kn, .64), .2 * s, K.sock, .7f}, {lerp3(H, Kn, .88) + bend * (.03 * s), .215 * s, K.sock}, {kc, .225 * s, K.sock}, {lerp3(Kn, A, .14) + bend * (.02 * s), .205 * s, K.sock}, {lerp3(Kn, A, .3), .2 * s, K.stripe},
        {lerp3(Kn, A, .39), .195 * s, K.trim}, {lerp3(Kn, A, .45), .19 * s, K.stripe}, {lerp3(Kn, A, .55), .175 * s, K.sock}, {lerp3(Kn, A, .8), .14 * s, K.sock}, {A, .115 * s, K.sock, .8f}}, base.X, 8, false, false);
    else if (!s3) limb({{lerp3(H, Kn, .64), .2 * s, K.sock, .7f}, {kc, .225 * s, K.sock}, {lerp3(Kn, A, .3), .2 * s, K.stripe}, {lerp3(Kn, A, .52), .18 * s, K.sock}, {A, .115 * s, K.sock, .8f}}, base.X, 8, false, false);
    // the pushing skate turns its toe out
    double ta = idle ? k * .2 : k * (.12 + .5 * e), c = std::cos(ta), sn = std::sin(ta); M3 fb = base; fb.X = base.X * c + base.Y * sn; fb.Y = base.X * -sn + base.Y * c;
    legF[k > 0] = fb; legF[k > 0].O = A;
    if (!s3) { g_limbTex = nullptr; skate(fb, A, s * .86); g_limbTex = &TP_FABRIC; }
  }
  // the body, leaning over his knees
  M3 tor = pitch(moveTo(base, {hipX, hipY, hipZ + .05 * s}), lean);
  if (!upright) tor = roll(tor, -st * .1);   // the shoulders rock a little with each push
  if (idle) tor = roll(tor, .07 * wS);       // (his shoulders stay over his feet as his hips go across)
  const M3 torH = tor;                       // (his head's frame: kept square, whatever his shoulders do below)
  if (!upright && !idle) {   // two hands on the stick: the shoulders turn and dip toward his stick side, so the bottom hand reaches down the shaft
    const double a = -side * .3, c = std::cos(a), sn = std::sin(a); const V3 X = tor.X, Y = tor.Y; tor.X = X * c + Y * sn; tor.Y = Y * c - X * sn;
    tor = roll(tor, -side * .15); }
  { static std::vector<Ring> R; R.clear(); double zl = 0, zh = 1;
    auto ring = [&](double z, double x, double a, double b, double n, Col c, float ao = 1) { Ring q; q.c = tor.ap({x * s, 0, z * s}); q.u = tor.X; q.v = tor.Y; q.a = a * s; q.b = b * s; q.n = n; q.col = c; q.ao = ao; q.tv = (float)(1 - (z - zl) / (zh - zl)); R.push_back(q); };
    // the seat of the pants
    zl = -.22; zh = .38; ring(-.22, 0, .26, .34, 2.4, K.pants, .68f); ring(0, 0, .36, .47, 2.6, K.pants); ring(.25, 0, .36, .465, 2.6, K.pants); ring(.38, 0, .34, .44, 2.6, K.pants);
    if (!body && !s3) loft(R, hqN(std::max(8, (int)std::lround(12 * g_lod))), true, false, &TP_FABRIC); R.clear();
  }
  V3 shL = tor.ap({0, .5 * s, 1.22 * s}), shR = tor.ap({0, -.5 * s, 1.22 * s});
  shCap(tor.ap({0, 0, .05 * s}), tor.ap({0, 0, 1.1 * s}), .42 * s, .5 * s); shBlob(tor.ap({0, 0, 0}), 1.25 * s);
  // head: on a neck, held up and looking at the play however far he leans
  { M3 hf = pitch(moveTo(torH, {.03 * s, 0, (s3 ? 1.41 : 1.5) * s}), -lean * .7); hf.O = tor.ap({.03 * s, 0, (s3 ? 1.41 : 1.5) * s}); g_limbTex = nullptr;   // (the new skater: his head down on his shoulders, in the collar - no long bare neck)
    if (idle) { double a = .3 * std::sin(iT * .37) + .08 * std::sin(iT * 1.13), c = std::cos(a), sn = std::sin(a); V3 X = hf.X, Y = hf.Y; hf.X = X * c + Y * sn; hf.Y = Y * c - X * sn; }   // (looking round)
    g_hl.face = p->face; g_hl.hair = p->hair; g_hl.brow = p->brow; g_hl.build = p->build; g_hl.expr = p->expr; g_hl.eye = p->eye; g_hl.eyeC = p->eyeC; g_hl.her = p->her; g_hl.herW = p->herW; g_hl.hc = hairCol(p->hairC); g_hl.shape = g_prevBody ? g_previewShape : (g_meLookOn && SK && p == SK->user) ? 0u : skHash(p->nm + "#shape") | 1u; if (g_natSk) { natM3(g_natSk->head, hf); natFace(*g_natSk, s / SCL); } else drawHead(hf, tor.ap({0, 0, 1.36 * s}), K.skin, 0, K.helm, K.stripe, K.trim, SKHEAD); g_hl = HeadLook(); }
  g_gloss = .1f;
  // the stick: hands low on his stick side, the blade on the ice ahead (raised on a wind-up, out on a poke)
  // (a shot fake: the stick comes up and back like a real shot, then stops - fakeA runs .32 s)
  double fk = p->fakeA > 0 ? std::sin(PI * (1 - p->fakeA / .32)) * .8 : 0, wind = std::max(p->wind > 0 ? p->wind : 0, fk), poke = p->pokeA > 0 ? std::sin(PI * (1 - p->pokeA / .28)) : 0;
  V3 fwd = base.X, lat = base.Y * side;
  // a real grip: a LEFT shot (blade on his left) has his RIGHT hand on the knob and his left hand down the shaft (NHL: the
  // top hand at the knob in front of his belly, the bottom hand a forearm or more below it, about half way down)
  V3 top = tor.ap({.42 * s, -side * .1 * s, .52 * s}), hand = tor.ap({.6 * s, side * .2 * s, .3 * s});
  V3 blade = V3{p->x, p->y, 0} + fwd * ((2.3 + poke * 1.4) * sb) + lat * (.85 * sb); blade.z = .1;
  if (idle) {   // (the stick planted on the ice straight out in front; the knob in his top hand, at his belt)
    blade = V3{p->x, p->y, 0} + fwd * (2.75 * sb); blade.z = .1;   // (straight out in front of him)
    const V3 ht = base.ap({.62 * s, -side * .26 * s + hipY * .7, hipZ + .4 * s}); top = blade + norm(ht - blade) * (3.3 * s); }   // (the knob in front of his top hand's hip: no reaching across)
  // the wind-up: a WRIST shot pulls the puck back along the ice beside his back foot, blade cupped over it; a SLAP shot
  // is a big backswing - the blade up past his shoulder; a BACKHAND draws it across to the other side
  bool bhd = p->shK == 2 && fu >= 0; double bs = bhd ? -1 : 1;
  if (wind > 0) {
    if (p->wk == 0 && fk <= 0) { double w = clamp(wind / .3, 0, 1); blade = V3{p->x, p->y, 0} + fwd * ((1.6 - 2.3 * w) * sb) + lat * ((1.0 + .55 * w) * sb); blade.z = .1 + .25 * w * sb; }
    else { double w = wind; blade = V3{p->x, p->y, 0} + fwd * ((-.4 - 1.3 * w) * s) + lat * ((1.3 + .5 * w) * s); blade.z = (.2 + 3.1 * w) * s; } }
  // the follow-through: the blade sweeps through where the puck was and finishes out in front, pointing where it went -
  // a wrist shot finishes about waist high, a slap shot up past his shoulders, a backhand high on his other side
  if (fa > 0 && wind <= 0) { double up = p->shK == 1 ? 3.3 : p->shK == 2 ? 2.6 : 2.0;
    blade = V3{p->x, p->y, 0} + fwd * ((2.3 + .9 * fa) * sb) + lat * (bs * (.85 - .65 * fa) * sb); blade.z = .1 + up * fa * sb; }
  if (p->swOn && wind <= 0) { blade = V3{p->bx, p->by, .1}; }   // a poke-check sweep: the blade where the right stick puts it
  if (p->block > 0 || (p->stun > 0 && p->kd)) blade = hand + fwd * 2 + V3{0, 0, -1};
  if (!idle && wind <= 0 && fa <= 0 && cel <= 0 && !p->swOn && p->block <= 0 && !(p->stun > 0 && p->kd)) {   // skating: the stick its real length (about 56"), the knob in his top hand by his hip
    const V3 tt = tor.ap({.55 * s, -side * .05 * s, .32 * s}), tf = blade + norm(tt - blade) * (3.05 * s), sT = side > 0 ? shR : shL;
    top = hyp3(tf - sT) < 1.3 * s ? tf : tt; }
  const V3 shTop = side > 0 ? shR : shL, shBot = side > 0 ? shL : shR;   // (the top hand's shoulder: the side away from his stick)
  // the bottom hand: half way down the stick, or as far down it as his arm reaches (a forearm and more below the top hand)
  // (his shoulder blade can reach a couple of inches toward the stick: shReach)
  auto shReach = [&](V3 q) { V3 d = q - shBot; const double l = hyp3(d); return l > 1e-6 ? shBot + d * (std::min(.12 * s, l) / l) : shBot; };
  auto lowGrip = [&](V3 a, V3 b) { double t = .48; for (; t > .25; t -= .01) { V3 q = a + (b - a) * t; if (hyp3(q - shReach(q)) < 1.34 * s) break; } return a + (b - a) * t; };
  V3 sd = norm(blade - top), handLow = lowGrip(top, blade);
  V3 freeHand = handLow;   // (the bottom hand: on the stick, or - celebrating - around a teammate)
  if (idle) freeHand = shBot + (V3{0, 0, -1} * 1.2 + fwd * (.22 + .04 * std::sin(iT * 1.2)) + lat * .3) * s;   // (standing: the free arm hangs at his side, the glove clear of his pants)
  if (cel > 0) {   // THE CELEBRATION: the stick up in one hand, pumping it (the blade up in the air); the other arm round a teammate
    double pump = .5 + .5 * std::sin(p->celPh), lift = (1.6 + .5 * pump) * cel;
    V3 ct = tor.ap({.2 * s, -side * .4 * s, (.7 + lift) * s}), cb = ct + (V3{0, 0, 1} * 3.3 - lat * (.7 + .3 * pump) - fwd * (.15 + .2 * pump)) * s;   // (in his top hand)
    top = lerp3(top, ct, cel); blade = lerp3(blade, cb, cel); sd = norm(blade - top); handLow = lowGrip(top, blade);
    // the hug: the nearest teammate in the pile, this arm across his shoulders (reaching round to his far side)
    const Skater *mate = nullptr; double md = 3.4;
    if (SK) for (Skater *q : skAll()) if (q != p && q->team == p->team && q->cel > .3) { double d = hyp(q->x - p->x, q->y - p->y); if (d < md) { md = d; mate = q; } }
    V3 hugH = tor.ap({.3 * s, side * .45 * s, (1.5 + .4 * (1 - pump)) * s});   // nobody close yet: the free fist up too
    if (mate) { V3 to = norm(V3{mate->x - p->x, mate->y - p->y, 0}), sideOf = V3{-to.y, to.x, 0}; double sg = dot(sideOf, lat) < 0 ? -1 : 1;
      hugH = V3{mate->x, mate->y, 0} + to * (.35 * s) + sideOf * (sg * .45 * s) + V3{0, 0, 3.05 * s}; }
    freeHand = lerp3(handLow, hugH, cel); }
  const V3 shBotR = !idle && cel <= 0 ? shReach(freeHand) : shBot;   // (the bottom hand's shoulder, reaching down the stick)
  // arms: the shoulder, the sleeve with its elbow bands, then the glove: a flared cuff and the fist on the stick
  g_limbTex = &TP_FABRIC;
  auto arm = [&](V3 sh, V3 gl, double out) { V3 el = ik2(sh, gl, .68 * s, .7 * s, V3{0, 0, -1} + lat * out - fwd * .45); V3 fd = norm(gl - el), wr = gl - fd * (.3 * s);
    shCap(sh, el, .22 * s, .18 * s); shCap(el, gl, .17 * s, .19 * s);
    if (body) {}
    else if (fine) sSleeve(sh, el, wr, tor.X, norm(sh - tor.ap({0, 0, 1.22 * s})), K, s, fine, out > 0 ? 1 : -1, g_lod > .8 ? skNum(p) : -1);
    else limb({{sh, .23 * s, K.jersey}, {lerp3(sh, el, .55), .2 * s, K.jersey}, {el, .18 * s, K.stripe}, {wr, .14 * s, K.jersey, .75f}}, base.Z, 7, true, false);   // (far away: a plain loose tube)
    if (g_hq && fine && hqMul() > 1.4) {   // (the finer glove: the cuff, then the hand modelled round the stick)
      g_limbTex = &TP_GLOVE; limb({{wr - fd * (.03 * s), .165 * s, K.stripe, 1, 3.2}, {lerp3(wr, gl, .3), .195 * s, K.glove, 1, 3.2}, {lerp3(wr, gl, .55), .185 * s, K.glove, .85f, 3.2}}, base.Z, 7, true, true); g_limbTex = nullptr;
      const double off = hyp3(gl - (top + sd * dot(gl - top, sd)));   // (on the stick: wrap the shaft; off it - the hug - a fist)
      gloveHQ(gl, fd, off < .15 * s ? sd : norm(cross(fd, V3{0, 0, 1})), s, K); g_limbTex = &TP_FABRIC; return; }
    g_limbTex = &TP_GLOVE; limb({{wr - fd * (.03 * s), .165 * s, K.stripe, 1, 3.2}, {lerp3(wr, gl, .3), .195 * s, K.glove, 1, 3.2}, {lerp3(wr, gl, .8), .19 * s, K.glove, 1, 3.2}}, base.Z, 7, true, true); g_limbTex = &TP_FABRIC;
    ball(gl, .185 * s, K.glove, 4, 8); };
  { SJIn J; J.p = p; J.tor = tor; J.s = s; J.K = K; J.fine = fine; V3 shs[2] = {shTop, shBotR}, gls[2] = {top, freeHand}; double outs[2] = {-.9, .9};
    for (int k = 0; k < 2; k++) { J.H[k] = legH[k]; J.Kn[k] = legK[k]; J.sh[k] = shs[k]; J.el[k] = ik2(shs[k], gls[k], .68 * s, .7 * s, V3{0, 0, -1} + lat * outs[k] - fwd * .45); J.wr[k] = gls[k] - norm(gls[k] - J.el[k]) * (.3 * s); }
    g_limbTex = nullptr;
    if (s3) { Sk3Pose sp3; sp3.base = moveTo(base, {hipX, 0, hipZ}); sp3.tor = tor; sp3.lean = lean;
      for (int k = 0; k < 2; k++) { sp3.H[k] = legH[1 - k]; sp3.K[k] = legK[1 - k]; sp3.A[k] = legA[1 - k]; sp3.foot[k] = legF[1 - k]; }
      const int top_ = side > 0 ? 1 : 0; V3 grs[2]; grs[top_] = top; grs[1 - top_] = freeHand;   // ([0] is local +y: the top hand is on the side away from the stick)
      for (int k = 0; k < 2; k++) { const double out = k == top_ ? -.9 : .9; sp3.sh[k] = k == top_ ? shTop : shBotR; sp3.gr[k] = grs[k];
        sp3.el[k] = ik2(sp3.sh[k], grs[k], .68 * s, .7 * s, idle && k != top_ ? lat * .5 - fwd : V3{0, 0, -1} + lat * out - fwd * .45);   // (a hanging arm: the elbow back and a touch out)
        const V3 fd = norm(grs[k] - sp3.el[k]); const double off = hyp3(grs[k] - (top + sd * dot(grs[k] - top, sd)));
        const bool hang = idle && k != top_;   // (standing: his free hand hangs, its fist's turn forward, its back out)
        V3 ax = off < .15 * s && !hang ? sd : hang ? fwd : norm(cross(fd, V3{0, 0, 1}));
        V3 ay = ax - fd * dot(ax, fd); if (hyp3(ay) < .25) { ay = lat - fd * dot(lat, fd); }   // (a stick nearly along the forearm: turn round the side)
        M3 hf; hf.O = grs[k]; hf.X = fd; hf.Y = norm(ay); hf.Z = cross(hf.X, hf.Y);
        // (the back of the hand forward and up, as on a stick in a skating stance: where it isn't, the glove turns over - and is mirrored, so it stays a left or a right)
        sp3.handFlip[k] = dot(hf.Z, hang ? lat : fwd * 1.0 + V3{0, 0, .4f}) < 0; if (sp3.handFlip[k]) { hf.Y = hf.Y * -1.0; hf.Z = hf.Z * -1.0; }
        if (k == 1) sp3.handFlip[k] = !sp3.handFlip[k];
        sp3.hand[k] = hf; }
      sk3Draw(p, sp3, K, s, fine, 0); }
    else if (body) { BodyPose bp; bp.tor = tor; for (int k = 0; k < 2; k++) { bp.H[k] = legH[1 - k]; bp.Kn[k] = legK[1 - k]; bp.A[k] = legA[1 - k]; }   // (the pose's [0] is his left: legH[1])
      for (int k = 0; k < 2; k++) { const int sd = (k == 0) == (side > 0) ? 1 : 0; /* (J [0] is his top hand: on local -y when his stick is on +y) */ bp.sh[sd] = J.sh[k]; bp.el[sd] = J.el[k]; bp.wr[sd] = J.wr[k]; }
      bodySkater(p, bp, K, s, fine); }
    else sJersey(J);
    g_limbTex = &TP_FABRIC; }
  if (!s3) { arm(shTop, top, -.9); arm(shBotR, freeHand, .9); }
  g_limbTex = nullptr; g_gloss = .5f;
  shCap(top, blade, .05 * s, .06 * s);
  // (the knob in his top hand's palm: a couple of inches of taped butt end showing above his glove, capped - not a hollow end)
  if (g_natSk) { NatSk &n = *g_natSk; natV(n.top, top); natV(n.blade, blade); natV(n.sd, sd); n.side = (float)side; n.s = (float)s;   // (Godot draws the stick)
    V3 bd = norm(V3{fwd.x, fwd.y, 0}); n.bladeYaw = (float)(std::atan2(bd.y, bd.x) + side * .35); if (!n.ok) g_natW.sk.pop_back(); g_natSk = nullptr; g_gloss = .3f; return; }
  tube(top - sd * (.07 * s), blade, .042 * s, .038 * s, hex("#20252e"), 5, false);                                        // a carbon stick
  tube(top - sd * (.1 * s), top + sd * (.14 * s), .052 * s, .052 * s, hex("#e9edf2"), 5, false);                          // knob tape
  ball(top - sd * (.1 * s), .052 * s, hex("#e9edf2"), 3, 6);                                                              // the knob's end
  if (fine) tube(top + (blade - top) * .6, top + (blade - top) * .72, .045 * s, .044 * s, K.stripe, 5, false);            // the maker's band
  { V3 bd = norm(V3{fwd.x, fwd.y, 0}); double ba = std::atan2(bd.y, bd.x) + side * .35; M3 mb = frameAt(blade.x, blade.y, std::max(.08, (double)blade.z), ba);
    rbox(mb, {.16 * s, 0, .03}, {.21 * s, .034 * s, .09 * s}, hex("#14171d"), .5);
    M3 mt = frameAt(mb.ap({.35 * s, 0, 0}).x, mb.ap({.35 * s, 0, 0}).y, mb.O.z, ba - side * .28); rbox(mt, {.18 * s, 0, .035}, {.2 * s, .032 * s, .085 * s}, hex("#e9edf2"), .5); }   // the taped, curved toe
  g_gloss = .3f;
}
// ---------------------------------------------------------------- the goalie's body: one pose for the picture AND the physics
// Every joint of the goalie (pads, legs, torso, arms, trapper, blocker, stick) is worked out here once. drawGoalie3 draws
// it and skGoalieTouch tests the puck against the same shapes, so what you see is exactly what stops the puck: a gap you
// can see between the glove and the body, or between the pads, is a gap the puck can go through.
// The frame is mirrored (local +y is the goalie's LEFT: he catches left-handed, the glove on the same side the sim uses).
struct GBody {
  M3 base, base0; double s = GSCL, k = 1, low = 0, drop = 0, split = 0, flat = 0, lay = 0, aty = 0, atz = 0, side = 1; int sj = 1; bool aim = false, useHand = false, useG = true; Pose P = GP_NONE;
  V3 FX, UP; V3 ank[2], kn[2], hip[2], D[2], F[2], Wd[2], bot[2], top[2], Du[2]; double tk[2] = {.65, .65};   // (the pad: bot to the knee along D, then its thigh rise along Du to top; tk: the knee along it)
  V3 pel, neck, sp, SD, SF, SW, hc; V3 shL, shR, gH, bH, elG, elB; M3 gm, bm, hm; double yaw = 0; double wroll = 0; V3 wax{1, 0, 0};   // (wroll: his blocker wrist's turn about wax)   // hm: the mask's frame (drawn and hit the same)
  V3 heel, S, Bd, Hh; double HL = 0, pl = 0, shEnd = 0;
  V3 nb, nt;   // the neck: its base between the shoulders, its top where the head sits on it
};
// his skeleton, in GSCL units (1 = 16.5 inches): a 6'2" man. Upper arm 13", forearm to the middle of the hand 14",
// thigh 18", shin (knee to ankle) 19", hip joints to the base of the neck 22". Every pose keeps these lengths
static const double G_UA = .8, G_UF = .86, G_TH = 1.09, G_SH = 1.15, G_TL = 1.32;
// his gear, to NHL sizes: the trapper scaled to about 20" cuff to fingertips, 11" across; the blocker board 8" x 15"
static const double G_GLV = .8;
// what touches the ice doesn't grow with him: his skates' height and the pads' bottom edge stay where they were at the
// old size (GSCL 1.38) - drawn bigger, his pads would ride up off the ice and open a gap under them along the ice
static const double G_ICE = 1.38 / GSCL;

#include "goalie3d.inc"
#include "skater3d.inc"
#include "body3d_goalie.inc"
static V3 elbowOf(const GBody &B, V3 sh, V3 hd, double sgn) {   // two-bone arm: fixed lengths, the elbow bends down and out
  const double UA = G_UA * B.s, UF = G_UF * B.s; V3 dv = hd - sh; double dl = std::max(1e-3, std::sqrt(dot(dv, dv))); V3 dn = dv * (1 / dl); dl = std::min(dl, (UA + UF) * .99);
  V3 pole = B.UP * -1.0 + B.base.Y * (sgn * .7) - B.FX * .2, pp = pole - dn * dot(pole, dn); pp = dot(pp, pp) > 1e-6 ? norm(pp) : B.UP * -1.0;
  double a = (UA * UA - UF * UF + dl * dl) / (2 * dl);
  return sh + dn * a + pp * std::sqrt(std::max(0.0, UA * UA - a * a));
}
static void gBody(Goalie &g, int ti, GBody &B, bool gait = true) {
  // gait: skating strides on the way to his crease, shuffles / T-pushes around it. This is the body the physics uses
  // too (gBodyC), so every gap his skating opens - between the pads, under an arm - is a gap the puck can go through
  const double s = GSCL * g.ht / 74.0, yaw = (ti == 0 ? 0 : PI) + g.face + (gait ? g.gYaw : 0); B.s = s;   // (his size: a 6'2" goalie is GSCL)   // (face: turned square to the shooter)
  M3 base = frameAt(g.x, g.y, 0, yaw); base.Y = base.Y * -1.0;                       // mirrored: +y is his glove (left) hand
  Pose P = g.hasAn ? g.an.p : GP_NONE; double side = g.hasAn ? g.an.s : 1; if (ti == 0) side = -side;   // the puck's side, in his frame
  double k = 1; if (g.hasAn) { double t = g.an.t; k = t < g.an.i ? t / g.an.i : t < g.an.i + g.an.h ? 1 : std::max(0.0, 1 - (t - g.an.i - g.an.h) / g.an.o);
    if (t >= g.an.i + g.an.h) k = k * k * (3 - 2 * k); }   // (back to his stance eased, not at a constant speed)
  static const char *gpose = getenv("CHL_GPOSE");   // (tests, the Godot game too: every goalie held in one pose - l butterfly, k a pad kick, p a poke, s his stance)
  if (gpose) { P = gpose[0] == 'l' ? GP_LO : gpose[0] == 'p' ? GP_POKE : gpose[0] == 'k' ? GP_KICK : GP_NONE; k = 1; }
  // the save reaches for where he reads the puck going (aimY: offset from him, aimZ: height), within what a body can do:
  // an arm only reaches so far, so a low shot drops him to his knees (butterfly) and a low shot wide of him kicks that
  // pad out along the ice (half splits) with the glove or blocker down beside it; a shot wide and high leans him over
  M3 base0 = base;
  bool aim = g.hasAn && SK && SK->gt - g.aimT < 1.2 && P != GP_POKE && P != GP_COVER && P != GP_LOOK && P != GP_NONE && P != GP_SPRAWL && P != GP_SHOVE && P != GP_STACK;
  const double stkK = P == GP_STACK ? k : 0, padK = P == GP_PADDLE ? k : 0, stcK = P == GP_STICK ? k : 0;   // (the new saves: the stack, the paddle down, the stick save)
  double aty = 0, atz = 0; if (aim) { aty = -tdir(g.team) * (g.aimWY - g.y) / s;   // (the read is already measured across HIS body)
    atz = g.aimZ / s; }
#ifdef HOST_BUILD
  if (const char *fa = getenv("CHL_GAIM")) { double oy = 0, hh = 0; if (sscanf(fa, "%lf,%lf", &oy, &hh) == 2) { aim = true; k = 1; if (P == GP_NONE) P = GP_HI; aty = oy / s; atz = (std::min(1.3, std::max(0.0, hh)) * PZ * .94 + .1) * 1.7 / s; } }   // test shots
#endif
  int sj = aty > 0 ? 1 : -1;
  // he drops into his butterfly for anything below his shoulders (the pads take the bottom, his body and hands the
  // rest) - he stays up only for a shot headed for the top of the net
  static const bool oldBf = getenv("CHL_OLDBF") != nullptr;   // (tests: the goalie as he was, standing more)
  // (a weak goalie goes down on a high one too - his shoulders drop with him, and the top corners open up; a good one
  // stays on his feet for anything at the top of the net)
  const double egr = SK ? goalieEager(g) : .5;
  double drop = aim ? (oldBf ? clamp((2.15 - atz) / 1.15, 0, 1) : clamp((2.35 + .65 * egr - atz) / .85, 0, 1)) * k : 0;
  if (P == GP_STICK) drop *= .12;   // (a stick save: he stays on his feet)
  if (P == GP_PADDLE) drop = std::max(drop, k);
  double split = aim ? clamp((std::fabs(aty) - 1.2) / 1.2, 0, 1) * drop : 0;
  double low = std::max((P == GP_LO || P == GP_KICK) ? k : 0.0, drop);
#ifdef HOST_BUILD
  if (getenv("CHL_PDBG") && SK && ti == 0) fprintf(stderr, "GB t %.3f P %d k %.2f aim %d drop %.2f low %.2f\n", SK->gt, (int)P, k, (int)aim, drop, low);
  if (const char *e = getenv("CHL_GHUG")) { g.hugK = atof(e); g.hugS = 1; }   // test shots: sealing the post
#endif
  { double hug = aim ? 0 : g.hugK; if (hug > .01) { sj = dot(V3{0, g.hugS, 0}, base.Y) > 0 ? 1 : -1; low = std::max(low, .85 * hug); split = std::max(split, .7 * hug); }   // sealing the post
    low = std::max(low, .9 * g.slideK * (aim ? .5 : 1)); }                                                                                                  // a butterfly slide
  if (SK) low = std::max(low, .95 * g.dnK);   // (down on a rebound, square to it)
  if (stkK > 0) low *= 1 - stkK;   // (the stack: his legs straight out, together)
  // COVERING A LOOSE PUCK: down on his knees with his glove on it (going for it, or holding it there till the whistle)
  double covK = 0; if (SK) { if (P == GP_COVER) covK = k; if (SK->hold.on && SK->hold.g == &g && SK->hold.kind != 0) covK = 1; }
  if (covK > 0) low = std::max(low, .88 * covK);
  if (P == GP_DIVE) base = roll(base, -side * 1.15 * k);
  else if (P == GP_STACK) { // THE TWO-PAD STACK: he throws himself down on his side, feet first toward it - the pads one on top of the other, a wall along the ice
    const double ss = side > 0 ? 1 : -1; base = roll(base, ss * 1.42 * k); base.O = base0.O + base0.Y * (ss * 1.1 * s * k) + base0.Z * (.64 * s * k); }
  else if (P == GP_SPRAWL) { base = pitchF(base, 1.38 * k); base.O.z += .45 * s * k; }   // flat out on his chest, the gloves reaching out in front
  else if (aim) { double lean = clamp((std::fabs(aty) - 2.3) / 1.6, 0, 1) * (.45 - .25 * drop) * k; if (lean > 0) base = roll(base, -sj * lean); }
  double up = (P == GP_HI || P == GP_BODY) && !aim ? k : 0, gUp = side > 0 ? up : 0, bUp = side < 0 ? up : 0;
  auto L = [&](V3 p) { return base.ap(p * s); };
  auto J = [&](V3 a, V3 b) { return L(lerp3(a, b, low)); };
  V3 FX = base.X, UP = base.Z;
  B.base = base; B.base0 = base0; B.k = k; B.low = low; B.drop = drop; B.split = split; B.aty = aty; B.atz = atz; B.sj = sj; B.aim = aim; B.P = P; B.side = side; B.FX = FX; B.UP = UP;
  // the ready stance: feet wide and knees in (the pads make a V), the glove out and open at his side, the blocker out
  // on the other with the stick across to the five-hole: {ankle y, knee y, glove y, glove z, blocker y, blocker z}
  static double ST[6] = {1.35, .34, 1.38, 1.9, 1.02, 1.42};   // (a deep crouch: toes out toward the posts, knee blocks together, chest over the knees)
#ifdef HOST_BUILD
  static bool stInit = false; if (!stInit) { stInit = true; if (const char *e = getenv("CHL_GSTANCE")) sscanf(e, "%lf,%lf,%lf,%lf,%lf,%lf", &ST[0], &ST[1], &ST[2], &ST[3], &ST[4], &ST[5]); }
#endif
  // skating: which way he's going in his own frame, and how hard (0 standing still, 1 a full stride)
  double gSp = gait ? hyp(g.gvx, g.gvy) : 0, gAmt = gait && P == GP_NONE && !aim && low < .3 ? clamp((gSp - .45) / 3.0, 0, 1) : 0;   // (even a small adjustment shows: a little shuffle step)
  double gfx = 0, gfy = 0; if (gAmt > 0) { V3 v = {g.gvx, g.gvy, 0}; gfx = dot(v, base.X) / gSp; gfy = dot(v, base.Y) / gSp; }
  bool fwdSk = gSp > 9 && !(g.pushT > 0);   // (a push recovery is a big shuffle, square to the puck)   // a real skate (forwards, turned to where he's going) vs. a shuffle across the crease
  // THE SAVE THROUGH HIS WHOLE BODY (not a wall that slides about with a hand that moves): his hips shift toward the shot
  // off the far skate, his spine bends to it and his chest leans in, his shoulders turn so the reaching side comes
  // forward, the other arm swings out to balance, his head follows the puck. The body overshoots a little and settles
  // once the hand is there (it keeps going a moment after the hand stops). Between saves he stays alive: set on his
  // toes with a small bounce, his hands working, his eyes on the puck
#ifdef HOST_BUILD
  static const bool noLean = getenv("CHL_NOGLEAN") != nullptr;   // (tests: scoring without it)
#else
  const bool noLean = false;
#endif
  double aimK = aim && !noLean ? k : 0;
  if (aim && !noLean && g.hasAn && g.an.t > g.an.i) { double e = g.an.t - g.an.i; aimK *= 1 + .22 * std::exp(-e * 9) * std::cos(e * 22); }   // (the overshoot, settling)
  const double wide = clamp((std::fabs(aty) - .35) / 1.5, 0, 1), hiK = clamp((atz - 1.7) / 1.3, 0, 1);
  double shY = sj * .2 * wide * (1 - .7 * drop) * aimK;                                             // his hips, toward the shot
  double bendY = sj * (.3 + .32 * hiK) * wide * (1 - .45 * drop) * aimK;                            // his spine bending to it (more for a high one)
  double twist = sj * .36 * clamp(std::fabs(aty) / 1.3, 0, 1) * (1 - .35 * drop) * aimK;            // the reaching shoulder forward
  double leanIn = (.2 + .1 * drop) * aimK;                                                         // his chest into the shot
  // THE SET: a shooter in front of him winding up (or faking it) - he gets set: lower, chest over his knees, the hands
  // out in front, still (no bounce) - ready to go
  double setK = 0;
  if (SK && P == GP_NONE && !aim) { const Skater *c = SK->puck.owner;
    if (c && c->team != g.team && (c->wind > 0 || c->fakeA > 0)) { const double fx = dot(V3{c->x, c->y, 0} - base0.O, base0.X); if (fx > 2 && fx < 60) setK = clamp(std::max(c->wind * 3, c->fakeA > 0 ? 1.0 : 0.0), 0, 1); }
    if (g.hasRq && g.rq.p != GP_LOOK) setK = 1; }   // (the shot's on its way: set and still, till he moves into the save)
  low = std::max(low, .14 * setK); leanIn += .16 * setK + .3 * covK + .4 * padK;
  // HIS LEGS COME UP ONE AT A TIME: on the way up out of the butterfly the knee on the puck's side lifts first (that skate
  // plants under him), the other a beat later (skGoalieRest); his hips and hands come up with the pair of them. Going
  // down is never held back - the pads are on the ice when the puck gets there
  if (SK) g.lowRaw = low;
#ifdef HOST_BUILD
  static const bool noLh = getenv("CHL_NOLEGHOLD") != nullptr;
#else
  const bool noLh = false;
#endif
  const double lh[2] = {SK && !noLh ? std::max(low, g.legHold[0]) : low, SK && !noLh ? std::max(low, g.legHold[1]) : low}, lowP = std::max(low, .5 * (lh[0] + lh[1]));
  auto JL = [&](V3 a, V3 b, double l) { return L(lerp3(a, b, l)); };
  B.low = lowP;
  // A STOPPAGE: up out of his crouch (idleK), and what he does with the breather (idleA, idleT: skGoalieRest)
  const double rst = (SK && P == GP_NONE && !aim) ? g.idleK : 0; const int ia = rst > .01 ? g.idleA : -1; const double it = g.idleT;
  const double tapK = ia == 0 ? rst * std::max(0.0, std::sin(clamp(it / .55, 0, 3) * PI)) * (it < 1.65 ? 1 : 0) : 0;   // two taps of the stick on the ice
  const double strK = ia == 1 ? rst * std::sin(clamp(it / 1.9, 0, 1) * PI) : 0;                                         // a stretch to his blocker side
  const double fixK = ia == 2 ? rst * std::sin(clamp(it / 1.5, 0, 1) * PI) : 0;                                         // the glove fixed on his hand
  const double dejK = ia == 3 ? rst * clamp(it / .6, 0, 1) : 0;                                                         // a goal against: head down
  // THE SCREEN: he leans (hips and shoulders) to see round the man in front of him
  if (SK && P == GP_NONE && !aim) { shY += g.peek * .1; bendY += g.peek * .3; }
  if (strK > 0) bendY += -.38 * strK;
  // THE LANDING: dropping into the butterfly, the knees hit the ice and he settles (a small dip and back)
  double dip = 0; if (g.hasAn && (P == GP_LO || P == GP_KICK || drop > .6) && g.an.t > g.an.i) { const double e = g.an.t - g.an.i; dip = .07 * s * std::exp(-e * 11) * std::sin(e * 24) * k; }
  // THE SHOVE: the hand on that side into the man's chest, his shoulder behind it, leaning into him
  double shvK = 0, shvX = 0, shvY = 0;
  if (P == GP_SHOVE && g.shv && SK) { shvK = k; const V3 q = V3{g.shv->x, g.shv->y, 0} - base0.O; shvX = dot(q, base0.X) / s; shvY = dot(q, base0.Y) / s;
    const double sg = shvY > 0 ? 1 : -1; shY += sg * .12 * shvK; twist += sg * .42 * shvK; bendY += sg * .2 * shvK; leanIn += .3 * shvK; }
  const double idle = (P == GP_NONE && !aim && SK) ? (1 - clamp(gAmt * 3, 0, 1)) * (1 - clamp(low * 2, 0, 1)) * (1 - clamp(g.slideK, 0, 1)) * (1 - setK) : 0;
  const double iph = (SK ? SK->gt : 0) * 5.6 + ti * 2.3, bob = -idle * .03 * s * (.5 + .5 * std::sin(iph));   // a small bounce, set on his toes
  for (int li = 0; li < 2; li++) { int j = li ? 1 : -1;
    double sx = j == sj ? split : 0;   // this leg kicks out along the ice
    const double lw = lh[li];
    V3 ank = JL({.1, j * ST[0], .3 * G_ICE}, {-.15 + .4 * sx, j * (1.65 + 1.05 * sx), .3 * G_ICE}, lw), kn = JL({.72, j * ST[1], 1.3}, {.48 - .08 * sx, j * (.33 + .8 * sx), (.5 - .08 * sx) * G_ICE}, lw)   /* (butterfly: knees together - an 11" pad leaves no five-hole only if they touch) */, hip = JL({-.25, j * .3, 1.98}, {-.12, j * .32, 1.38}, lowP);
    hip = hip + base.Y * (shY * s) + base.Z * (bob + .26 * s * rst);   // (a stoppage: standing up straighter)
    // A HIGH SAVE WIDE: he drives off the far skate toward it - that leg pushes out along the ice
    if (aim && j == -sj) { const double drv = aimK * wide * hiK * (1 - drop); if (drv > 0) { ank = ank + base.Y * (j * .34 * s * drv) - FX * (.08 * s * drv); kn = kn + base.Y * (j * .16 * s * drv); } }   // (his hips shifting to the shot, the bounce: the knees follow)
    { V3 a2 = ank; V3 ik = ik2(hip, a2, G_TH * s, G_SH * s, FX * 1.0 - base.Y * (j * .55) + UP * .15);   /* standing: the knee where his bones put it - forward and in */
      kn = lerp3(ik, kn, lw); }
    if (stkK > 0) { ank = lerp3(ank, L({.32, j * .3, .25 * G_ICE}), stkK); kn = lerp3(kn, L({.5, j * .31, 1.18}), stkK); }   // (stacked: legs together and straight)
    if (gAmt > 0) {
      double ph = g.gPh + (li ? PI : 0), push = std::max(0.0, std::sin(ph)), rec = std::max(0.0, -std::sin(ph));   // this leg pushing, or coming back under him
      V3 off;
      if (fwdSk) off = V3{-gfx * .9 * push + gfx * .35 * rec, j * .45 * push, .22 * rec};   // a stride: drive back and out, then bring it through, lifted
      else { bool trail = gfy * j < 0;   // a shuffle: the trailing leg pushes out to the side, the lead leg steps along
        double big = g.pushT > 0 ? 1.7 : 1;   // the push off his skate: the trailing leg drives all the way out
        off = trail ? V3{-gfx * .3 * push, j * .55 * big * push, .05 * rec} : V3{gfx * .25 * push, j * .3 * push, .16 * push}; }
      ank = ank + base.X * (off.x * s * gAmt) + base.Y * (off.y * s * gAmt) + base.Z * (off.z * s * gAmt);
      kn = kn + base.X * (off.x * .5 * s * gAmt) + base.Y * (off.y * .45 * s * gAmt) + base.Z * (off.z * .6 * s * gAmt); }
    V3 D = norm(kn - ank), F = norm(FX - D * dot(FX, D)), Wd = norm(cross(D, F)); if (dot(Wd, base.Y * (double)j) < 0) Wd = Wd * -1;
    B.ank[li] = ank; B.kn[li] = kn; B.hip[li] = hip; B.D[li] = D; B.F[li] = F; B.Wd[li] = Wd; B.bot[li] = ank - D * ((.17 + .13 * lw) * s * G_ICE);   /* standing: the pad's bottom edge sits on the skate, about 2" up (the toe bridge lower still, the skate itself under it); down in the butterfly it's on the ice */
    // THE THIGH RISE (a 34" pad: it ends ten inches above the knee). The pad is one stiff piece strapped to his shin, not
    // his thigh, so above the knee it carries on along the shin's line: standing, it breaks back a little at the knee
    // and sits just in front of his lower thigh; down in the butterfly the whole pad lies out on the ice, its face to
    // the shooter, and the two rises cross in front of his knees (the glove side's in front of the other's, just
    // over it) - his thighs, in his padded pants, up behind them
    { const double lb = clamp(lw, 0, 1); const V3 th = norm(hip - kn), up0 = norm(D * .76 + th * .24);   // (standing: the knee break)
      V3 Dh = D - UP * dot(D, UP); Dh = dot(Dh, Dh) > 1e-6 ? norm(Dh) : D;
      const V3 fl = norm(Dh + (li ? FX * .8 + UP * .15 : UP * .12));   // (down: flat along the ice - the glove side's turned out in front)
      B.Du[li] = norm(up0 * (1 - lb) + fl * lb);
      const double Lk = std::sqrt(dot(kn - B.bot[li], kn - B.bot[li])); B.top[li] = kn + B.Du[li] * (.72 * s); B.tk[li] = Lk / (Lk + .72 * s); } }
  V3 pel = JL({-.27, 0, 2.07}, {-.12, 0, 1.45}, lowP), neck = JL({.55, 0, 3.15}, {.2, 0, 2.95}, lowP);
  pel = pel + base.Y * (shY * s) + base.Z * (bob - dip + .26 * s * rst); neck = neck + base.Y * ((shY + bendY) * s) + FX * ((leanIn - .22 * rst) * s) + base.Z * (bob - 1.2 * dip + .34 * s * rst);
  if (padK > 0) neck = neck - base.Z * (.6 * s * padK) + FX * (.15 * s * padK);   // (the paddle down: bent right over it, so the blocker hand gets to the ice)
  neck = pel + norm(neck - pel) * (G_TL * s);   // (the spine is one length: he leans, he doesn't stretch)
  if (gAmt > 0) { double bob = std::fabs(std::sin(g.gPh)) * .07 * s * gAmt; pel.z -= bob; neck.z -= bob; if (fwdSk) neck = neck + base.X * (.4 * s * gAmt) - base.Z * (.15 * s * gAmt); }   // skating: a little bob each push; leaning into a real stride
  V3 sp = neck - pel; V3 SD = norm(sp), SF = norm(FX - SD * dot(FX, SD)), SW = norm(cross(SD, SF)); if (dot(SW, base.Y) < 0) SW = SW * -1.0;   // (square to his spine, which can bend sideways now)
  if (twist != 0) { const double c = std::cos(twist), sn = std::sin(twist); V3 sw = SW * c + SF * sn, sf = SF * c - SW * sn; SW = sw; SF = sf; }   // his shoulders turning to the shot
  B.pel = pel; B.neck = neck; B.sp = sp; B.SD = SD; B.SF = SF; B.SW = SW;
  // the neck and head (the photos): leaning into his stance, his neck comes FORWARD and up out of the collar - between the
  // shoulders, not on top of them - and his head sits on the end of it, held up so his face is square to the shooter.
  // The head pivots on its atlas joint, a little behind and above the jaw line
  { const double Hh = HEADH * GHEAD * (s / GSCL); V3 ND = norm(SD * .5 + UP * .5);
    B.nb = pel + sp * .975 + SF * (.04 * s); B.nt = B.nb + ND * (.27 * s);
    // his eyes on the puck: the head turns to it and tips down to a puck on the ice (on a save: to where he reads it going)
    double hy = 0, hp = 0;
    if (SK) { V3 tgt = aim ? base0.ap(V3{1.4, aty, atz} * s) : V3{SK->puck.x, SK->puck.y, std::max(.05, SK->puck.bz * VZ)};
      V3 d = tgt - B.nt; const double dx = dot(d, base0.X), dy = dot(d, base0.Y), hd = std::sqrt(dx * dx + dy * dy);
      if (hd > .5 && dx > -.3 * hd) { hy = -clamp(std::atan2(dy, std::max(.3, dx)), -.85, .85) * (aim ? 1 : .8); hp = clamp(std::atan2(B.nt.z - tgt.z, hd) - .12, -.35, .55) * .75; } }
    M3 hf = pitch(yawFrame({0, 0, 0}, yaw + hy * (1 - dejK)), -.06 + hp * (1 - dejK) + .62 * dejK); hf.O = B.nt - hf.dir({-.07 * Hh, 0, .3 * Hh});
    B.yaw = yaw; B.hm = hf; B.hc = hf.ap({.02 * Hh, 0, .45 * Hh}); }
  V3 shL = pel + sp * .88 + SW * (.52 * s) - SF * (.04 * s), shR = pel + sp * .88 - SW * (.52 * s) - SF * (.04 * s);
  V3 gH = JL({1.1, ST[2], ST[3] + gUp * 1.35}, {.95, 1.42, 2.15 + gUp * 1.3}, lowP), bH = JL({1.0, -ST[4], ST[5] + bUp * 1.25}, {.92, -1.2, 1.75 + bUp * 1.2}, lowP);
  if (gAmt > 0) {   // skating: the arms swing with the stride (opposite arm to leg), hands in closer and lower; a shuffle keeps them set, just a little sway
    double sw = std::sin(g.gPh) * (fwdSk ? .75 : .15) * gAmt, in = (fwdSk ? .45 : .1) * gAmt;
    gH = gH + base.X * (-sw * s) - base.Z * (in * .8 * s) - base.Y * (in * .5 * s);
    bH = bH + base.X * (sw * s) - base.Z * (in * .6 * s) + base.Y * (in * .3 * s); }
  // the stick goes flat (blocker hand down by the ice) to seal the five-hole, on a poke, or to play / pass the puck
  double flat = std::max({P == GP_LO ? k : 0.0, P == GP_POKE ? k : 0.0, SK && g.fum > SK->gt ? std::min(1.0, (g.fum - SK->gt) / .25) : 0.0});
  // a low centred shot is the pads' and the stick's job: the paddle goes down to seal the five-hole
  bool useHand = aim && !(drop > .5 && std::fabs(aty) < .7) && P != GP_STICK && P != GP_PADDLE, useG = aty > -.35;
  if (aim && (!useHand || useG)) flat = std::max(flat, drop);
#ifdef HOST_BUILD
  static const bool noPad = getenv("CHL_NOPADDLE") != nullptr;
#else
  const bool noPad = false;
#endif
  if (!noPad) flat = std::max(flat, SK ? .85 * g.slideK * (aim ? 0 : 1) : 0.0);   // (sliding across in his butterfly: the paddle down along the ice)
  bH = lerp3(bH, L(lerp3(V3{1.15, -.95, .62}, V3{1.0, -1.05, .5}, lowP)), flat);
  // THE PADDLE DOWN: down in his butterfly, the blocker hand out low toward it and the stick laid flat along the ice across
  // the crease; THE STICK SAVE: on his feet, the blade put on the puck's line
  if (padK > 0) { flat = std::max(flat, padK); bH = lerp3(bH, base0.ap(V3{1.1, clamp(aty * .55 - .45, -1.5, .9), .22} * s), padK); }
  if (stcK > 0) { flat = std::max(flat, .45 * stcK); bH = lerp3(bH, base0.ap(V3{1.3, clamp(aty - 1.37, -2.4, .2), .7} * s), stcK); }   // (the blade's middle sits ~1.37 across from his hand: put it on the puck's line)
  if (idle > 0) {   // between saves: the hands working, the glove open and moving a little, everything riding the bounce
    gH = gH + (FX * (.025 * std::sin(iph * .5 + 1)) + base.Z * (.035 * std::sin(iph * .8)) + base.Y * (.02 * std::sin(iph * .37))) * (s * idle) + base.Z * bob;
    bH = bH + (base.Z * (.02 * std::sin(iph * .6 + 2)) + FX * (.015 * std::sin(iph * .45))) * (s * idle) + base.Z * bob; }
  if (useHand) {   // the reaching hand goes to the puck, no further than the arm allows
    V3 sh = useG ? shL : shR, tw = base0.ap(V3{1.2, aty, std::max(.3, atz)} * s), dv = tw - sh; double dl = std::sqrt(dot(dv, dv)), R = (G_UA + G_UF) * .98 * s;
    if (dl > R) tw = sh + dv * (R / dl);
    if (useG) gH = lerp3(gH, tw, k); else bH = lerp3(bH, tw, k);
    // the other arm swings out to balance him (not the stick hand when it's down sealing the ice)
    { const double bk = aimK * clamp(std::fabs(aty) / 1.2, 0, 1); V3 bal = base.Y * (-sj * .28 * s) - FX * (.12 * s) + base.Z * (.1 * s);
      if (useG) bH = bH + bal * (bk * (1 - flat)); else gH = gH + bal * bk; }
    // a glove save: once he has it, he pulls it in to his body (securing it)
    // (and see the flourish below, once it's really his)
    if (useG && g.hasAn && g.an.t > g.an.i) { const double e = clamp((g.an.t - g.an.i) / .3, 0, 1); gH = lerp3(gH, pel + sp * .7 + SF * (.6 * s) + SW * (.45 * s), .18 * e * e * (3 - 2 * e) * k); } }
  if (setK > 0) { gH = gH + FX * (.2 * s * setK) - base.Z * (.08 * s * setK); bH = bH + FX * (.12 * s * setK); }   // (set: the hands out in front of him)
  if (stkK > 0) { gH = lerp3(gH, L({1.05, .78, 1.75}), stkK); bH = lerp3(bH, L({1.2, -.78, 1.55}), stkK); gH.z = std::max(gH.z, (float)(.14 * s)); bH.z = std::max(bH.z, (float)(.14 * s)); }   // (stacked: the top hand up over the pads, the other down on the ice)
  // the stoppage's breather: the stick lifted and tapped on the ice, the glove arm up over his head for a stretch, the
  // glove fixed on his hand in front of his chest, or after a goal against the hands hanging
  if (tapK > 0) bH = bH + base.Z * (.34 * s * tapK) + FX * (.1 * s * tapK);
  if (strK > 0) gH = gH + base.Z * (1.25 * s * strK) - base.Y * (.35 * s * strK) - FX * (.25 * s * strK);
  if (fixK > 0) { const V3 tp = pel + sp * .62 + SF * (.62 * s); gH = lerp3(gH, tp + SW * (.12 * s), .85 * fixK); bH = lerp3(bH, tp - SW * (.18 * s), .7 * fixK); }
  if (dejK > 0) { gH = gH - base.Z * (.2 * s * dejK) - FX * (.15 * s * dejK); bH = bH - base.Z * (.15 * s * dejK); }
  if (covK > 0) { const V3 tg = {g.covX, g.covY, .26 * s}; gH = lerp3(gH, tg, covK); bH = lerp3(bH, tg + base.Y * (-.7 * s) - FX * (.15 * s) + base.Z * (.1 * s), .5 * covK); }   // (the glove over it, the blocker beside)
  // A BLOCKER SAVE: punched out, the board driven forward and turned out toward the corner
  if (SK && SK->gt - g.punchT >= 0 && SK->gt - g.punchT < .3) { const double pk = std::sin(PI * (SK->gt - g.punchT) / .3); bH = bH + FX * (.26 * s * pk) - base.Y * (.2 * s * pk) + base.Z * (.06 * s * pk); }
  if (shvK > 0) {   // the shove: the hand on his side goes into the man's chest
    const bool gl = shvY > 0; V3 sh = gl ? shL : shR, tw = base0.ap(V3{clamp(shvX, .9, 2.4), clamp(shvY, -2.2, 2.2), 2.5} * s);
    if (gl) gH = lerp3(gH, tw, shvK); else bH = lerp3(bH, tw, shvK); (void)sh; }
  // THE FLOURISH: a glove save he holds on to - the glove comes in to his chest, then up and out, showing it (the snag)
  if (SK && SK->gt >= g.flashT && SK->gt - g.flashT < 1.15) {
    const double e = SK->gt - g.flashT, in = clamp(e / .2, 0, 1), up = clamp((e - .22) / .28, 0, 1), out = clamp((e - .8) / .35, 0, 1);
    const V3 chest = pel + sp * .72 + SF * (.6 * s) + SW * (.35 * s), show = base0.ap(V3{1.2, 1.35, 3.35} * s);
    gH = lerp3(gH, lerp3(chest, show, up * up * (3 - 2 * up)), in * (1 - out * out * (3 - 2 * out))); }
  { auto reach = [&](V3 sh, V3 &h) { V3 d = h - sh; double l = std::sqrt(dot(d, d)), R = (G_UA + G_UF) * .98 * s; if (l > R) h = sh + d * (R / l); }; reach(shL, gH); reach(shR, bH); }   // (a hand only goes as far as the arm)
  B.shL = shL; B.shR = shR; B.gH = gH; B.bH = bH; B.flat = flat; B.useHand = useHand; B.useG = useG;
  B.elG = elbowOf(B, shL, gH, 1); B.elB = elbowOf(B, shR, bH, -1);
  { M3 gm = yawFrame(gH, yaw + .3); gm = pitch(gm, -.15);
    // the trapper follows the forearm (elbow to hand), the way a wrist holds it, not always fingers-up
    { V3 fa = gH - B.elG; double fl = std::sqrt(dot(fa, fa)), ext = std::sqrt(dot(gH - shL, gH - shL)) / ((G_UA + G_UF) * s), fw = clamp((ext - .9) / .08, 0, 1) * .55;
      if (fl > 1e-4) { V3 Zn = norm((gm.Z * .92 + base.Y * .34) * (1 - fw) + fa * (fw / fl));   /* (ready: the wrist cocked, fingers up and out; reaching: along the arm) */   /* (the wrist cocks it up a little from the forearm line) */ V3 Xn = gm.X - Zn * dot(gm.X, Zn);
        if (dot(Xn, Xn) > 1e-6) { Xn = norm(Xn); gm.Z = Zn; gm.X = Xn; gm.Y = cross(Zn, Xn); } } }
    gm.Y = gm.Y * -1.0; B.gm = gm;
    M3 bm = yawFrame(bH, yaw - .22); bm = pitch(bm, -.1); bm.Y = bm.Y * -1.0;
    // his blocker hand turns with his arm: as the arm comes up for a save, the forearm rolls (seen from the shooter) and
    // the hand with it - the board and the stick it holds turn together, the stick swinging out and the blade tipping
    // off level instead of the whole stick riding up flat. Measured from where the forearm is in his stance
    B.wroll = 0; B.wax = FX;
    { const V3 bH0 = J({1.0, -ST[4], ST[5]}, {.92, -1.2, 1.75}), el0 = elbowOf(B, shR, bH0, -1), Fh = norm(V3{FX.x, FX.y, 0});
      V3 a0 = bH0 - el0, a1 = bH - B.elB; a0 = a0 - Fh * dot(a0, Fh); a1 = a1 - Fh * dot(a1, Fh);
      if (dot(a0, a0) > 1e-6 && dot(a1, a1) > 1e-6) { const double ang = std::atan2(dot(Fh, cross(a0, a1)), dot(a0, a1)), lift = clamp((bH.z - bH0.z) / (.9 * s), 0, 1);
        B.wroll = ang * .7 * lift; B.wax = Fh; } }
    if (B.wroll != 0) { auto R = [&](V3 v) { const double c = std::cos(B.wroll), sn = std::sin(B.wroll); return v * c + cross(B.wax, v) * sn + B.wax * (dot(B.wax, v) * (1 - c)); }; bm.X = R(bm.X); bm.Y = R(bm.Y); bm.Z = R(bm.Z); }
    B.bm = bm; }
  // the stick: ONE rigid piece, as a real goalie stick is - a 26.5" paddle, the blade (15.5") off its heel at the stick's
  // lie (the paddle rises 58 degrees off a flat blade), the shaft on up to the knob, 62" from the heel. The blocker grips
  // it at the top of the paddle, and wherever his hand goes the whole stick goes with it. Held there, it tips back about
  // the blade's line (the paddle leaning back toward him) just as far as it must for the blade to rest on the ice: near
  // upright in his stance, leaned back as his hand comes down in the butterfly, and as the hand gets down to the ice it
  // turns along the ice too until it lies flat, the paddle across in front of his pads (a paddle-down). A hand higher than
  // the paddle is long lifts the whole stick off the ice (a high blocker save, skating)
  { const double LIE = 58 * PI / 180, CL = std::cos(LIE), SL = std::sin(LIE), HL = 1.7 * s;
    const V3 hand = bH, Fh = norm(V3{FX.x, FX.y, 0}), Yh = norm(V3{base0.Y.x, base0.Y.y, 0});   // (along the ice; +y his glove side - the frame is mirrored)
    const double ch = clamp(hand.z / (SL * HL), 0, 1), sn = std::sqrt(1 - ch * ch);   // how far it tips back: cos and sin
    double al = -1.01 * (1 - ch) * (1 - ch);                                           // its turn along the ice, as it goes flat
    if (P == GP_POKE) al += .45 * k;                                                    // (a poke: the blade out at the puck)
    if (SK && g.stkOff > SK->gt) al -= .8;                                              // (caught with it out of position: a misread five-hole shot)
    const V3 Bl = Yh * std::cos(al) + Fh * std::sin(al), Pf = Fh * std::cos(al) - Yh * std::sin(al);   // the blade, heel to toe; square to it along the ice, forward
    const V3 Up = V3{0, 0, 1} * ch - Pf * sn;                                           // the blade's height (its face's other way), tipped back
    V3 S = Bl * (-CL) + Up * SL;                                                        // the paddle, heel to hand: 122 degrees round from the blade
    V3 Blr = Bl, Upr = Up;
    if (B.wroll != 0) {   // turned in his hand with the blocker (as far as it can go without the blade going through the ice)
      double f = 1; for (int it = 0; it < 8; it++, f *= .7) { const double a = B.wroll * f, c = std::cos(a), sn = std::sin(a);
        auto R = [&](V3 v) { return v * c + cross(B.wax, v) * sn + B.wax * (dot(B.wax, v) * (1 - c)); };
        V3 s2 = R(S), b2 = R(Bl), u2 = R(Up), hl = hand - s2 * HL, toe = hl + b2 * (.94 * s);
        if (std::min({hl.z, toe.z, (hl + u2 * (.21 * s)).z, (toe + u2 * (.21 * s)).z}) > .02 * s) { S = s2; Blr = b2; Upr = u2; break; } } }
    const V3 Bl2 = Blr, Up2 = Upr;
    B.heel = hand - S * HL; B.S = S; B.Bd = Bl2; B.Hh = Up2; B.lay = 1 - ch; B.HL = HL; B.pl = 1.6 * s; B.shEnd = 3.76 * s;
#ifdef HOST_BUILD
    if (getenv("CHL_PDBG") && P == GP_STICK) { const V3 bc = B.heel + B.Bd * (.47 * s), toe = B.heel + B.Bd * (.94 * s); auto ly = [&](V3 q) { return dot(q - B.base0.O, B.base0.Y) / s; };
      fprintf(stderr, "STICK aty %.2f hand %.2f heel %.2f blade %.2f toe %.2f  bladeX %.2f z %.2f\n", B.aty, ly(hand), ly(B.heel), ly(bc), ly(toe), dot(bc - B.base0.O, B.base0.X) / s, bc.z / s); }
#endif
  }
}

// ---------------------------------------------------------------- the puck against the goalie (physics)
static bool capHit(V3 p, V3 a, V3 b, double rad, V3 &n) {
  V3 ab = b - a; double t = clamp(dot(p - a, ab) / std::max(1e-9, dot(ab, ab)), 0, 1); V3 d = p - (a + ab * t); double l2 = dot(d, d);
  if (l2 > rad * rad) return false; n = l2 > 1e-9 ? d * (1 / std::sqrt(l2)) : V3{1, 0, 0}; return true;
}
static bool boxHit(V3 p, V3 c, V3 ex, V3 ey, V3 ez, V3 h, double r, V3 &n) {
  V3 d = p - c; double a = dot(d, ex), b = dot(d, ey), e = dot(d, ez);
  if (std::fabs(a) > h.x + r || std::fabs(b) > h.y + r || std::fabs(e) > h.z + r) return false;
  double qa = std::fabs(a) / (h.x + r), qb = std::fabs(b) / (h.y + r), qe = std::fabs(e) / (h.z + r);
  n = qa >= qb && qa >= qe ? ex * (a < 0 ? -1.0 : 1.0) : qb >= qe ? ey * (b < 0 ? -1.0 : 1.0) : ez * (e < 0 ? -1.0 : 1.0); return true;
}
static bool ellHit(V3 p, const M3 &m, V3 c, V3 rr, double r, V3 &n) {
  V3 d = p - m.ap(c); double a = dot(d, m.X) / (rr.x + r), b = dot(d, m.Y) / (rr.y + r), e = dot(d, m.Z) / (rr.z + r);
  if (a * a + b * b + e * e > 1) return false; n = norm(m.X * (a / (rr.x + r)) + m.Y * (b / (rr.y + r)) + m.Z * (e / (rr.z + r))); return true;
}
// the leg pad exactly as drawGoalie3 lofts it: rounded-square sections (superellipse n 4.5) along the shin, each with its
// own width and depth (narrower at the boot, the knee block, tapering up the thigh rise), offset to the front of the leg
static void padSec(double t, double s, double &w, double &dpt, double &off) {
  static const double PT[] = {0, .06, .15, .17, .33, .49, .51, .63, .65, .8, .93, 1.0};
  int i = 0; for (int k = 0; k < 12; k++) if (std::fabs(PT[k] - t) < 1e-6) i = k;
  bool cz = i == 2 || i == 3 || i == 5 || i == 6 || i == 7 || i == 8; double kb = std::exp(-std::pow((t - .6) / .13, 2));
  double bt = std::max(0.0, 1 - t / .16);   // the boot: it cuts back over his instep and thins, so the skate's toe sticks out in front
  w = (t > .8 ? .333 - (t - .8) * .33 : t < .06 ? .3 + t * .55 : .333) * s; dpt = (.3 - .05 * t + .09 * kb - (cz ? .018 : 0) - (i == 11 ? .08 : 0) - .07 * bt * bt) * s; off = dpt * .62 + .05 * s * (1 - t) - .12 * s * bt; }
// where along the pad (t: 0 its bottom, 1 the top of the thigh rise) and which way it faces: along the shin to the knee,
// then up the thigh rise; the frame turns through the knee over a few inches, so the shell bends rather than kinks
static void padAxis(const GBody &B, int li, double t, V3 &c, V3 &Dr, V3 &Fr, V3 &Wr) {
  const V3 bot = B.bot[li], kn = B.kn[li], D = B.D[li], Du = B.Du[li]; const double tk = B.tk[li], Lk = std::sqrt(dot(kn - bot, kn - bot)), L = Lk / std::max(1e-6, tk), d = t * L;
  c = d <= Lk ? bot + D * d : kn + Du * (d - Lk);
  double u = clamp((d - (Lk - .14 * B.s)) / (.28 * B.s), 0, 1); u = u * u * (3 - 2 * u); Dr = norm(D * (1 - u) + Du * u);
  // (its width keeps the same hand as the shin's frame all the way round the bend - turned 90 degrees in the butterfly,
  // comparing it with the shin's width would flip it at random and turn the shell inside out)
  const double hs = dot(cross(D, B.F[li]), B.Wd[li]) > 0 ? 1 : -1;
  Fr = norm(B.F[li] - Dr * dot(B.F[li], Dr)); Wr = norm(cross(Dr, Fr)) * hs; }
static bool padHitSeg(V3 p, V3 bot, V3 top, double t0, double t1, V3 F, V3 Wd, double s, double r, V3 &n, double *edge);
// the pad as drawn, in its two pieces (the shin, the thigh rise): what the puck hits
static bool padHit(const GBody &B, int li, V3 p, double r, V3 &n, double *edge) {
  const double tk = B.tk[li], hs = dot(cross(B.D[li], B.F[li]), B.Wd[li]) > 0 ? 1 : -1; const V3 Fu = norm(B.F[li] - B.Du[li] * dot(B.F[li], B.Du[li])), Wu = norm(cross(B.Du[li], Fu)) * hs;
  return padHitSeg(p, B.bot[li], B.kn[li], 0, tk, B.F[li], B.Wd[li], B.s, r, n, edge) || padHitSeg(p, B.kn[li], B.top[li], tk, 1, Fu, Wu, B.s, r, n, edge); }
static bool padHitSeg(V3 p, V3 bot, V3 top, double t0, double t1, V3 F, V3 Wd, double s, double r, V3 &n, double *edge) {
  static const double PT[] = {0, .06, .15, .17, .33, .49, .51, .63, .65, .8, .93, 1.0};
  V3 ax = top - bot; double L = std::sqrt(dot(ax, ax)); if (L < 1e-6) return false; V3 A = ax * (1 / L);
  double tl = dot(p - bot, A) / L; if (tl < (t0 > 0 ? 0 : -r / L) || tl > (t1 < 1 ? 1 : 1 + r / L)) return false; double tlc = clamp(tl, 0, 1), tc = t0 + (t1 - t0) * tlc, t = t0 + (t1 - t0) * tl;
  int k = 0; while (k < 10 && PT[k + 1] < tc) k++; double u = (tc - PT[k]) / std::max(1e-6, PT[k + 1] - PT[k]);
  double w0, d0, o0, w1, d1, o1; padSec(PT[k], s, w0, d0, o0); padSec(PT[k + 1], s, w1, d1, o1);
  double w = w0 + (w1 - w0) * u + r, dp = d0 + (d1 - d0) * u + r, off = o0 + (o1 - o0) * u;
  V3 c = bot + A * (tlc * L) + F * off, q = p - c; double a = dot(q, F) / dp, b = dot(q, Wd) / w;
  double v = std::pow(std::fabs(a), 4.5) + std::pow(std::fabs(b), 4.5); if (v > 1) return false;
  n = norm(F * (sgn(a) * std::pow(std::fabs(a), 3.5) / dp) + Wd * (sgn(b) * std::pow(std::fabs(b), 3.5) / w)); if (t < 0) n = A * -1.0; else if (t > 1) n = A;
  if (edge) *edge = std::max(std::fabs(b), std::fabs(2 * tc - 1));
  return true; }
// which part of him (if any) the puck at (x, y, height zp, radius r) is touching, and the surface normal there
// the body is worked out once per frame and shared by the physics and the picture
static const GBody &gBodyC(Goalie &g, int ti) {
  // keyed on the update count, not the game clock: the clock stands still before the opening faceoff, which left
  // his body drawn by the bench while he (and his shadow) skated to the net
  extern unsigned g_skTick;
  static GBody C[2]; static double ct[2] = {-1, -1}; static unsigned ck[2] = {~0u, ~0u}; static const Goalie *cg[2] = {nullptr, nullptr}; static const Game *cs[2] = {nullptr, nullptr};
  if (!SK) { gBody(g, ti, C[ti], false); ct[ti] = -1; cg[ti] = nullptr; return C[ti]; }   // (a card portrait: no game)
  if (ct[ti] != SK->gt || ck[ti] != g_skTick || cg[ti] != &g || cs[ti] != SK) { gBody(g, ti, C[ti]); ct[ti] = SK->gt; ck[ti] = g_skTick; cg[ti] = &g; cs[ti] = SK; }
  return C[ti];
}
// every tick, drawn or not (the tests run without a picture): how low he is, his legs, come from his body
void skGoalieBody(Goalie &g) { if (SK && !g.out) (void)gBodyC(g, g.team & 1); }
// the pocket of his trapper, where a caught puck sits (and what a grab at a loose puck reaches with): x, y on the rink,
// z the puck's height (the physics' units)
void skGlovePocket(Goalie &g, double &x, double &y, double &z) {
  const GBody &B = gBodyC(g, g.team & 1); const double sg = B.s * G_GLV; const V3 p = B.gm.ap({.2 * sg, .05 * sg, .3 * sg});
  x = p.x; y = p.y; z = std::max(0.0, p.z / VZ); }
int skGoalieTouch(Goalie &g, double x, double y, double zp, double r, double *nrm, double *aux) {
  if (g.out) return -1;
  const GBody &B = gBodyC(g, g.team & 1); const double s = B.s; V3 p = {x, y, zp * VZ}, n = {0, 0, 1}; int part = -1;
  if (hyp(x - g.x, y - g.y) > 7.5 * s * .5 + 6) return -1;
  if (aux) *aux = 0;
  // the trapper: its big pocket and the cuff
  { const M3 &m = B.gm; const double s = B.s * G_GLV;   // (each piece as drawn: the stall, its top, the thumb, the palm, the binding rim, the cuff, the hand behind)
    if (part < 0 && (ellHit(p, m, {.22 * s, .3 * s, .3 * s}, {.18 * s, .23 * s, .58 * s}, r, n) || ellHit(p, m, {.2 * s, .14 * s, .78 * s}, {.15 * s, .3 * s, .15 * s}, r, n)
        || ellHit(p, m, {.24 * s, -.2 * s, .2 * s}, {.15 * s, .13 * s, .4 * s}, r, n) || ellHit(p, m, {.22 * s, .05 * s, -.1 * s}, {.17 * s, .34 * s, .25 * s}, r, n)
        || ellHit(p, m, {.08 * s, .07 * s, .26 * s}, {.12 * s, .45 * s, .66 * s}, r, n)
        || boxHit(p, m.ap({-.05 * s, .06 * s, -.12 * s}), m.X, m.Y, m.Z, {.3 * s, .2 * s, .14 * s}, r, n))) part = GT_GLOVE;
    if (part < 0) { V3 fa = B.gH - B.elG; double fl = std::sqrt(dot(fa, fa)); V3 fz = fl > 1e-4 ? fa * (1 / fl) : m.Z * -1.0, cx = norm(m.X - fz * dot(m.X, fz)), cy = cross(fz, cx);
      if (boxHit(p, B.gH - fz * (.24 * s), cx, cy, fz, {.155 * s, .205 * s, .17 * s}, r, n)) part = GT_GLOVE; }   // (the cuff round his wrist)
    // (the pocket between the thumb and the stall is inside the binding rim above: it catches)
  }
  // the blocker board and the hand behind it
  { const M3 &m = B.bm;   // the board with its binding, the side wall over the fingers, the glove behind it
    if (part < 0 && (boxHit(p, m.ap({.115 * s, -.08 * s, .06 * s}), m.X, m.Y, m.Z, {.065 * s, .243 * s, .455 * s}, r, n) || boxHit(p, m.ap({.04 * s, .15 * s, 0}), m.X, m.Y, m.Z, {.1 * s, .035 * s, .24 * s}, r, n)
        || ellHit(p, m, {-.07 * s, 0, 0}, {.15 * s, .13 * s, .17 * s}, r, n))) part = GT_BLOCKER; }
  // the stick: paddle and blade
  if (part < 0) {   // the paddle, the shaft up past his hand (it deflects pucks too) and the blade: each the box it's drawn as, off the same frames
    const V3 Wp = norm(B.Bd - B.S * dot(B.Bd, B.S)), Yp = cross(B.S, Wp), by = cross(B.Hh, B.Bd);
    if (boxHit(p, B.heel + B.S * (B.pl / 2), Wp, Yp, B.S, {.115 * s, .034 * s, B.pl / 2}, r, n)
        || boxHit(p, B.heel + B.S * ((B.pl + B.shEnd) / 2), Wp, Yp, B.S, {.04 * s, .03 * s, (B.shEnd - B.pl) / 2}, r, n)
        || boxHit(p, B.heel + B.Bd * (.47 * s) + B.Hh * (.105 * s), B.Bd, by, B.Hh, {.47 * s, .025 * s, .105 * s}, r, n)) part = GT_STICK; }
  // the leg pads (the walls): face, depth and width along each shin, from the boot to the thigh rise
  for (int li = 0; li < 2 && part < 0; li++) { double eg = 0;
    bool h = padHit(B, li, p, r, n, &eg);
    if (!h) { h = ellHit(p, frameAt(B.bot[li].x, B.bot[li].y, B.bot[li].z, B.yaw), {.16 * s, 0, .04 * s}, {.2 * s, .25 * s, .1 * s}, r, n); if (h) eg = .8; }   // the toe bridge over the boot
    if (!h && B.low < .5) { int j = li ? 1 : -1; V3 a = B.ank[li], d = norm(V3{B.FX.x, B.FX.y, 0}); M3 sk = frameAt(a.x, a.y, .0, std::atan2(d.y, d.x) - j * .25 * (1 - B.low));   // the skate under it: boot and cowling stop a puck too
      h = boxHit(p, sk.ap({.08 * s, 0, .2 * s}), sk.X, sk.Y, sk.Z, {.34 * s, .13 * s, .085 * s}, r, n) || boxHit(p, sk.ap({.12 * s, 0, .065 * s}), sk.X, sk.Y, sk.Z, {.44 * s, .1 * s, .065 * s}, r, n); if (h) eg = .5; }
    if (h) { part = GT_PAD; if (aux) *aux = eg;   // near an edge: > .7
      if (dot(n, B.F[li]) < .5 && dot(n, B.FX) > -.2) n = norm(n + B.F[li]); } }
  // the mask: the shell as drawn - crown to below the chin, a little narrower side to side, the cage bowed out in front
  { const double Hh = HEADH * GHEAD * (B.s / GSCL); if (part < 0 && ellHit(p, B.hm, {.03 * Hh, 0, .43 * Hh}, {.52 * Hh, .44 * Hh, .66 * Hh}, r, n)) part = GT_HEAD; }
  { auto arm = [&](V3 sh, V3 el, V3 hd) { V3 mid = (sh + el) * .5; V3 dn = B.UP * (-.05 * s); return capHit(p, sh + dn, mid + dn, .26 * s + r, n) || capHit(p, mid + dn, el + dn, .25 * s + r, n) || capHit(p, el + dn * .6, hd, .2 * s + r, n); };   // (the sleeves as built: ~.26 wide, the arm along the top and the cloth hanging below)
    if (part < 0 && (arm(B.shL, B.elG, B.gH) || arm(B.shR, B.elB, B.bH))) part = GT_ARM; }
  if (part < 0 && gTorsoHit(B, p, r, n)) part = GT_BODY;   // (the jersey and pants: the very sections they're drawn from)
  for (int li = 0; li < 2 && part < 0; li++) if (capHit(p, B.hip[li], B.kn[li], .3 * s + r, n)) part = GT_LEG;
  if (part >= 0 && nrm) { nrm[0] = n.x; nrm[1] = n.y; nrm[2] = n.z / VZ; double l = std::sqrt(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]); if (l > 1e-9) for (int i = 0; i < 3; i++) nrm[i] /= l; }
  return part;
}

// ---------------------------------------------------------------- the benches
// both benches on the far side, behind the boards either side of centre (home on the left), the players who are off
// the ice sitting on them: a little sway and fidget, leaning toward the play, and up on their feet with their arms in
// the air when their team scores
// ---------------------------------------------------------------- the Godot app: the benches and the linesman as people
// (natworld.h): the same skater from the data pack, posed here and written down for Godot - kind 1 on his bench, 2 the
// linesman. A pose from where his hips, knees, ankles and hands are (sk3Draw works out the bones from it).
static NatSk *natPerson(const Kit &K, int team, int num, const std::string &nm, int kind) {
  g_natW.sk.emplace_back(); NatSk &n = g_natW.sk.back(); g_natSk = &n;
  for (int i = 0; i < 31; i++) natC(n.col[i], K.mc[i]); natC(n.col[31], K.glove); natC(n.col[32], K.stripe); natC(n.col[33], K.trim); natC(n.col[34], K.helm); natC(n.col[35], K.skin);
  n.num = num; n.team = team; natName(n.nm, nm); natC(n.numC, K.num); natC(n.numO, numLine(K)); natC(n.numSh, K.numSh); natC(n.lace, K.lace); n.kind = (uint8_t)kind; return &n; }
// the pose: base (on the floor, his way), how high his hips, his lean, [0] his left / [1] his right: knees, ankles, hands
static void natPose(Sk3Pose &P, const M3 &base, double hipZ, double lean, const V3 *Kn, const V3 *An, V3 *gr, double s) {
  P.base = moveTo(base, {0, 0, hipZ}); P.lean = lean; P.tor = pitch(moveTo(base, {0, 0, hipZ + .05 * s}), lean);
  for (int k = 0; k < 2; k++) { const double sy = k == 0 ? 1 : -1;
    P.H[k] = base.ap({0, sy * .25 * s, hipZ}); P.K[k] = Kn[k]; P.A[k] = An[k]; P.foot[k] = base; P.foot[k].O = An[k];
    P.sh[k] = P.tor.ap({0, sy * .5 * s, 1.22 * s});
    P.el[k] = ik2(P.sh[k], gr[k], .68 * s, .7 * s, V3{0, 0, -1} + base.Y * (sy * .6) - base.X * .45); P.gr[k] = gr[k];
    const V3 fd = norm(gr[k] - P.el[k]); V3 ay = base.Y * sy - fd * dot(base.Y * sy, fd); if (hyp3(ay) < .25) ay = base.X - fd * dot(base.X, fd);
    M3 hf; hf.O = gr[k]; hf.X = fd; hf.Y = norm(ay); hf.Z = cross(hf.X, hf.Y);
    P.handFlip[k] = dot(hf.Z, base.X * 1.0 + V3{0, 0, .4f}) < 0; if (P.handFlip[k]) { hf.Y = hf.Y * -1.0; hf.Z = hf.Z * -1.0; }
    if (k == 1) P.handFlip[k] = !P.handFlip[k];
    P.hand[k] = hf; } }
// his head, looking toward the puck (as far as his neck turns)
static void natHead(NatSk &n, const Sk3Pose &P, double s, double turn) {
  M3 hf = pitch(moveTo(P.tor, {.03 * s, 0, 1.41 * s}), -P.lean * .7); hf.O = P.tor.ap({.03 * s, 0, 1.41 * s});
  const double c = std::cos(turn), sn = std::sin(turn); const V3 X = hf.X, Y = hf.Y; hf.X = X * c + Y * sn; hf.Y = Y * c - X * sn; natM3(n.head, hf); }
static double natLook(const M3 &tor, V3 at) { V3 d = at - tor.O; d.z = 0; const double l = hyp3(d); if (l < .1) return 0;
  d = d * (1 / l); return clamp(std::atan2(dot(d, tor.Y), dot(d, tor.X)), -1.1, 1.1); }
static void natBench() {
  const double now = plat_now_ms() / 1000, yb = RK.Wd; const Puck &Pk = SK->puck; const V3 puck{(float)Pk.x, (float)Pk.y, 1};
  for (int ti = 0; ti < 2; ti++) {
    Team &T = SK->T[ti]; double x0 = RK.L / 2 + (ti == 0 ? -40 : 10), len = 30;
    static const bool all = getenv("CHL_BENCHALL") != nullptr;   // (tests: both benches always, for a camera of the test's own)
    if (!all) { V3 c = {x0 + len / 2, yb + 3, 3}; double dz = dot(c - C3.e, C3.f); if (dz < 2) continue;   // (off the picture: nobody written down)
      Pt a = sk3Proj(x0, yb + 3, 3), b = sk3Proj(x0 + len, yb + 3, 3); if (std::max(a.x, b.x) < -40 || std::min(a.x, b.x) > W + 40 || std::max(a.y, b.y) < -60 || std::min(a.y, b.y) > H + 60) continue; }
    int n = std::min(9, (int)T.bench.size()); const bool cheer = SK->phase == PH_GOAL && SK->cel.team == ti;
    for (int k = 0; k < n; k++) { const Src *q = T.bench[(size_t)k]; if (!q) continue;
      const Size Z = skSize(q); const double s = SCL * clamp(1 + (Z.ht / 72.6 - 1) * 1.4, .88, 1.12);   // (his own size)
      const double ph = k * 1.93 + ti * .7, px = x0 + 2.2 + k * ((len - 4.4) / std::max(1, n - 1)), py = yb + 3.6;
      const double bob = cheer ? std::fabs(std::sin(now * 7 + ph)) * .45 * s : 0, sway = std::sin(now * .9 + ph) * .12, lean = cheer ? .05 : .22 + std::sin(now * .35 + ph * 2) * .08;
      Kit K = kitOf(ti); K.skin = skinOf(q->nm);
      NatSk &nk = *natPerson(K, ti, (int)(skHash(q->nm) % 98) + 1, q->nm, 1);
      nk.wt = (float)Z.wt; nk.bld = (float)((skHash(q->nm + "#build") % 1000) / 1000.0);   // (his own build)
      const M3 base = frameAt(px, py, 0, -PI / 2 + sway * .4);
      Sk3Pose P; V3 Kn[2], An[2], gr[2]; double hipZ;
      if (!cheer) {   // sitting: thighs out toward the boards, shins down, gloves on his knees
        hipZ = 1.34 * SCL;   // (on the bench, whatever his size)
        for (int j = 0; j < 2; j++) { const double sy = j == 0 ? 1 : -1; Kn[j] = base.ap({.95 * s, sy * .3 * s, hipZ - .06 * s}); An[j] = base.ap({1.0 * s, sy * .32 * s, .3 * s});
          gr[j] = base.ap({.78 * s, sy * .27 * s, hipZ + .14 * s + std::sin(now * 1.7 + ph + j) * .02 * s}); } }
      else {   // up on his feet for the goal, gloves in the air
        hipZ = 2.05 * s + bob;
        for (int j = 0; j < 2; j++) { const double sy = j == 0 ? 1 : -1; Kn[j] = base.ap({.08 * s, sy * .27 * s, .3 * s + (hipZ - .3 * s) * .5}); An[j] = base.ap({0, sy * .3 * s, .3 * s});
          gr[j] = base.ap({.25 * s, sy * .62 * s, hipZ + 2.35 * s + bob * .3}); } }
      natPose(P, base, hipZ, lean, Kn, An, gr, s);
      sk3Draw(nullptr, P, K, s, false, 0);
      natHead(nk, P, s, cheer ? 0.0 : natLook(P.tor, puck) * .8); natFaceOf(nk, q->nm, s / SCL);
      // his stick, leaning on the boards in front of him (the blade on the floor)
      const V3 top{(float)(px + .35 * s), (float)(yb + .35), (float)(SK_BH + .25)}, blade{(float)(px + .1 * s), (float)(yb + 1.9), .1f};
      natV(nk.top, top); natV(nk.blade, blade); natV(nk.sd, norm(blade - top)); nk.side = 1; nk.s = (float)s; nk.bladeYaw = (float)(-PI / 2 + .35);
      if (!nk.ok) g_natW.sk.pop_back(); g_natSk = nullptr; } }
}
// the officials (kind 2 a linesman, 4 a referee: Godot puts the orange bands on his sleeves), each his own number
static void natOffi(const Ref &r, int kind, int num);
static void natRef() {
  static const int nums[4] = {74, 59, 13, 27};
  natOffi(SK->ref, 2, nums[0]);
  for (int k = 0; k < 3; k++) natOffi(SK->offi[k], k == 0 ? 2 : 4, nums[k + 1]); }
static void natOffi(const Ref &r, int kind, int num) {
  if (!nearView(r.x, r.y, 3, 9)) return;
  const double s = SCL; const M3 b = frameAt(r.x, r.y, 0, r.ang);
  Kit K = kitOf(0); const Col blk = hex("#14171d"), wht = hex("#f4f6f9");
  for (int i = 0; i < 31; i++) K.mc[i] = wht;
  for (int i : {3, 4, 6, 26, 27, 28, 29, 30}) K.mc[i] = blk;
  K.glove = blk; K.stripe = blk; K.trim = blk; K.helm = blk; K.skin = hex("#e0a878"); K.num = blk; K.numSh = blk; K.lace = blk;
  NatSk &n = *natPerson(K, 0, num, "", kind);
  const double st = std::sin(r.ph * 1.05) * clamp(hyp(r.vx, r.vy) / 12, 0, 1), hipZ = 2.0 * s, up = r.arm > 0 ? r.arm : 0;
  Sk3Pose P; V3 Kn[2], An[2], gr[2];
  for (int j = 0; j < 2; j++) { const double k = j == 0 ? 1 : -1, u = st * k; const V3 Hp = b.ap({-.05 * s, k * .22 * s, hipZ});
    An[j] = b.ap({(-.1 - .5 * std::max(0.0, u)) * s, k * (.3 + .35 * std::max(0.0, u)) * s, .3 * s}); Kn[j] = ik2(Hp, An[j], 1.0 * s, 1.0 * s, b.X + b.Y * (k * .2)); }
  const M3 t = pitch(moveTo(b, {-.05 * s, 0, hipZ}), .16);
  gr[0] = t.ap({.15 * s, .62 * s, (.25 + up * 1.9) * s}); gr[1] = t.ap({.15 * s, -.6 * s, .25 * s});
  natPose(P, b, hipZ, .16, Kn, An, gr, s);
  sk3Draw(nullptr, P, K, s, false, 0);
  natHead(n, P, s, natLook(P.tor, V3{(float)SK->puck.x, (float)SK->puck.y, 1}) * .6); natFaceOf(n, "Official #" + std::to_string(num));
  natV(n.top, P.tor.O); natV(n.blade, P.tor.O); natV(n.sd, V3{0, 0, -1}); n.side = 1; n.s = (float)s; n.bladeYaw = 0;
  if (!n.ok) g_natW.sk.pop_back(); g_natSk = nullptr; }

static void drawBench3() {
  if (g_natW.on && !g_portrait) { natBench(); return; }   // (the Godot app: the benches themselves are its own - nat_arena.gd)
  double now = plat_now_ms() / 1000, yb = RK.Wd;
  Col wood = hex("#3b2f2a"), wall = hex("#1f2937"), floorC = hex("#111827");
  for (int ti = 0; ti < 2; ti++) {
    Team &T = SK->T[ti]; Kit K = kitOf(ti); double x0 = RK.L / 2 + (ti == 0 ? -40 : 10), len = 30;
    { // off screen (or behind the camera): skip it; on screen they're small, so low detail and no reflection
      V3 c = {x0 + len / 2, yb + 3, 3}; double dz = dot(c - C3.e, C3.f); if (dz < 2) continue;
      Pt a = sk3Proj(x0, yb + 3, 3), b = sk3Proj(x0 + len, yb + 3, 3); if (std::max(a.x, b.x) < -40 || std::min(a.x, b.x) > W + 40 || std::max(a.y, b.y) < -60 || std::min(a.y, b.y) > H + 60) continue; }
    g_lod = .5;
    objAt(x0 + len / 2, yb + 3, 2);
    quad({x0, yb + .4, .05}, {x0 + len, yb + .4, .05}, {x0 + len, yb + 6.5, .05}, {x0, yb + 6.5, .05}, floorC, nullptr);                  // the bench floor
    rbox(frameAt(x0 + len / 2, yb + 3.6, 0, 0), {0, 0, 1.25}, {len / 2, .9, 1.25}, wood, .4);                                                     // the seat
    rbox(frameAt(x0 + len / 2, yb + 5.4, 0, 0), {0, 0, 3.4}, {len / 2, .2, 3.4}, wall, .3);                                                     // the back wall
    rbox(frameAt(x0 + len / 2, yb + 5.2, 0, 0), {0, 0, 5.2}, {len / 2, .08, .45}, K.jersey, .3);                                              // a team-colour stripe
    int n = std::min(9, (int)T.bench.size()); bool cheer = SK->phase == PH_GOAL && SK->cel.team == ti;
    for (int k = 0; k < n; k++) {
      double ph = k * 1.93 + ti * .7, px = x0 + 2.2 + k * ((len - 4.4) / std::max(1, n - 1)), py = yb + 3.4;
      double bob = cheer ? std::fabs(std::sin(now * 7 + ph)) * .5 : 0, sway = std::sin(now * .9 + ph) * .12, lean = std::sin(now * .35 + ph * 2) * .1;
      double hz = (cheer ? 4.2 + bob : 2.6);                                   // the seat of the pants (standing up to cheer)
      M3 b = frameAt(px, py, 0, -PI / 2 + sway * .4); b = pitch(b, cheer ? -.05 : .25 + lean);
      V3 pel = {px, py, hz};
      // legs: seated (thighs forward to the boards, shins down) or standing
      for (int j = -1; j <= 1; j += 2) { V3 hip = pel + V3{j * .35, 0, 0}, kn = cheer ? hip + V3{0, -.1, -1.7} : hip + V3{j * .1, -1.5, -.1}, ft = cheer ? kn + V3{0, .1, -1.7} : kn + V3{0, -.2, -1.6};
        tube(hip, kn, .32, .28, K.pants, 5); tube(kn, ft, .26, .22, K.sock, 4, false); }
      M3 tor = frameAt(px, py, hz, -PI / 2 + sway * .4); tor = pitch(tor, cheer ? -.05 : .28 + lean);
      blob(tor, {0, 0, 1.1}, {.55, .75, .95}, K.jersey, 5, 9);
      V3 sh[2] = {tor.ap({0, .65, 1.75}), tor.ap({0, -.65, 1.75})}; V3 head = tor.ap({.05, 0, 2.55});
      ball(head, .42, K.helm);
      for (int j = 0; j < 2; j++) { V3 hand = cheer ? sh[j] + V3{(j ? -1 : 1) * .5, -.2, 1.8 + bob * .6} : tor.ap({.55, (j ? -.35 : .35), .9}) + V3{0, 0, std::sin(now * 1.7 + ph + j) * .05};
        tube(sh[j], hand, .22, .18, K.jersey, 4, false); }
    }
  }
}
// a goalie: the human model on the pose above. Big flat-faced leg pads with their knee rolls, boot break, outer roll
// and thigh rise; baggy pants; a chest-protector-wide jersey with hem and sleeve bands and a crest; the trapper held
// open to the shooter and the blocker with its board; a painted mask with a cage and a throat guard; the stick.
// (the Godot app: a goalie's pose and colours written down for it - natworld.h - in the order goalie.gd reads them)
static void natGoalie(int ti, const GBody &B, const Kit &K, Col acc, Col acc2, const GCols &GC, int num, const std::string &nm) {
  g_natW.gk.emplace_back(); NatGk &n = g_natW.gk.back();
  n.num = num; n.team = ti & 1; natName(n.nm, nm); natC(n.numC, K.num); natC(n.numO, numLine(K)); natC(n.lace, K.lace); natC(n.collar, K.collar); natC(n.vneck, K.vneck);
  const V3 q[19] = {B.pel, B.SF, B.SW, B.SD, B.FX, B.UP, B.shL, B.shR, B.elG, B.elB, B.gH, B.bH, B.heel, B.S, B.Bd, B.Hh, B.nb, B.nt, B.sp};
  for (int i = 0; i < 19; i++) natV(n.v[i], q[i]);
  for (int li = 0; li < 2; li++) { const V3 L[8] = {B.hip[li], B.kn[li], B.ank[li], B.bot[li], B.top[li], B.D[li], B.F[li], B.Du[li]}; for (int i = 0; i < 8; i++) natV(n.v[19 + li * 8 + i], L[i]); }
  natM3(n.gm, B.gm); natM3(n.bm, B.bm); natM3(n.hm, B.hm); n.low = (float)B.low; n.s = (float)B.s;
  Col MC[25] = {GC.jersey, GC.stripe, GC.sleeve2, GC.pants, GC.pants, GC.lining, K.yoke, K.collar, GC.pantsS, K.yedge, K.mc[13], K.forearm, K.cuff};
  for (int i = 0; i < 6; i++) { MC[13 + i] = K.mc[14 + i]; MC[19 + i] = K.mc[20 + i]; }
  for (int i = 0; i < 25; i++) natC(n.gmc[i], MC[i]);
  const Team *T = SK && !g_kitOv ? &SK->T[ti] : nullptr; const std::string ab = T ? T->ab : std::string("CHL"); const uint32_t h = kitHash(ab); const bool dark = (h >> 5) & 1;
  const Kit H = T ? kitFor(T->ab, T->col, T->stripe, false) : K; Col ma = H.jersey, mb = H.stripe; if (lum(ma) > .8) { ma = H.stripe; mb = H.trim; }
  if (!kitApart(mb, ma)) mb = kitApart(H.trim, ma) ? H.trim : shade(ma, lum(ma) > .5 ? -.4 : .4);
  Col ml = lum(ma) < .55 ? hex("#f4f6f9") : hex("#151a22"); if (!kitApart(ml, mb)) ml = lum(mb) > .5 ? hex("#151a22") : hex("#f4f6f9");
  const Col cage = lum(ma) < .35 && ((h >> 17) & 1) ? hex("#1d2026") : hex("#e9edf2");
  const Col R[12] = {acc, acc2, shade(acc, -.4), GC.pantsS, dark ? hex("#1a1d23") : hex("#eef2f6"), dark ? hex("#e5e7eb") : hex("#1b1f27"), ma, mb, ml, hex("#eef1f5"), cage, K.skin};
  for (int i = 0; i < 12; i++) natC(n.role[i], R[i]); n.mstyle = (int)((h >> 13) % 4); }
static void drawGoalie3(Goalie &g, int ti) {
  if (g.out) return; if (!nearView(g.x, g.y, 3, 12)) return; Kit K = kitOf(ti);
  const GBody &B = gBodyC(g, ti);
#ifdef HOST_BUILD
  if (getenv("CHL_GBIND") && ti == 0) {   // (tools/make_bodies.py: his ready stance, in the frame of his pelvis, in units of his size)
    auto L = [&](const char *nm, V3 v) { V3 d = v - B.pel; printf("GB %s %.4f %.4f %.4f\n", nm, dot(d, B.SF) / B.s, dot(d, B.SW) / B.s, dot(d, B.SD) / B.s); };
    printf("GB frame %.4f %.4f %.4f  splen %.4f hand %.3f\n", dot(B.SF, B.SW), dot(B.SF, B.SD), dot(B.SW, B.SD), std::sqrt(dot(B.sp, B.sp)) / B.s, dot(cross(B.SF, B.SW), B.SD));
    L("hipL", B.hip[1]); L("hipR", B.hip[0]); L("knL", B.kn[1]); L("knR", B.kn[0]); L("ankL", B.ank[1]); L("ankR", B.ank[0]); L("shL", B.shL); L("shR", B.shR); L("elG", B.elG); L("elB", B.elB);
    L("gH", B.gH); L("bH", B.bH); L("UP", B.pel + B.UP * B.s); L("FX", B.pel + B.FX * B.s); L("nb", B.nb); L("nt", B.nt); L("botL", B.bot[1]); L("topL", B.top[1]); L("botR", B.bot[0]); L("topR", B.top[0]); L("sp", B.pel + B.sp); }
#endif
  const double s = B.s, yaw = B.yaw; objAt(g.x, g.y, 2);   // (B.yaw: his turn while skating included)
  M3 base = B.base; V3 FX = B.FX, UP = B.UP; (void)base;
  const bool fine = g_lod > .62;
  // the sculpted body from the data pack (Android, close enough to show it): jersey, sleeves and pants (the pads, mask,
  // trapper, blocker and stick stay; the puck hits the same shapes either way)
  const bool gbody = g_hq && hqMul() > 1.05 && bodyLoad(g_gBody, "goalie_body.bin") && g_gBody.kind == 1;
  Col pad = hex("#f4f6f9"), padS = shade(pad, -.14);
  Col acc = lum(K.jersey) > .82 ? K.stripe : K.jersey, acc2 = lum(K.stripe) > .82 ? shade(K.jersey, -.3) : K.stripe;
  Col pants = K.pants, sleeve2 = lum(K.stripe) > .8 ? hex("#f8fafc") : K.stripe;
  GCols GC{K.jersey, K.stripe, sleeve2, kitApart(K.yoke, K.jersey) ? K.yoke : acc2, pants, shade(pants, -.25), hex("#15181e"), shade(K.jersey, -.42)};
  if (g_natW.on && (!g_portrait || g_natPort)) {   // (the Godot app draws him, and his shadows: only his pose here)
    natGoalie(ti, B, K, acc, acc2, GC, ti ? 35 : 31, g.nm);
    return; }
  g_gloss = .22f;
  for (int li = 0; li < 2; li++) { int j = li ? 1 : -1; CAPPART(0);
    V3 ank = B.ank[li], kn = B.kn[li], hip = B.hip[li], F = B.F[li], Wd = B.Wd[li], bot = B.bot[li], top = B.top[li];
    // the thigh (pants) down to the knee
    shCap(hip, kn, .34 * s, .28 * s); shCap(bot, kn, .4 * s, .4 * s); shCap(kn, top, .4 * s, .4 * s); (void)ank; (void)F; (void)Wd; (void)j; (void)yaw;
    if (!gbody) gPantLeg(B, li, GC);
    gPad(B, li, pad, padS, acc, acc2, GC);
  }
  // pelvis / pants and the jersey over the chest protector, leaning into the crouch
  V3 pel = B.pel, sp = B.sp, SD = B.SD, SF = B.SF, SW = B.SW; CAPPART(0);
  GDec dec[3]; if (gbody) bodyGoalie(&g, B, GC, ti, ti ? 35 : 31, g.nm, K, fine); else gTorso(B, GC, g_portrait ? -1 : (ti & 1), dec);
  // the crest on his chest
  if (fine && !gbody) { const GDec &E = dec[0]; V3 cc = E.c, R = E.r, Uu = E.u, Nn = E.n; double cr = .27 * s; Col ci = lum(K.jersey) > .6 ? acc : hex("#f4f6f9");   // (each laid on the cloth where it lies)
    if (!g_portrait && SK && !g_kitOv) { CrestLift lf; lf.n = 1; lf.x[0] = lf.y[0] = 0; lf.h[0] = .035 * s; g_crestLift = &lf; emblem3D(cc, R, Uu, Nn, cr, ti, K.jersey); g_crestLift = nullptr; }   // (a hair proud of the cloth: it bulges over his chest protector)
    else if (portraitCrest(cc, R, Uu, Nn, cr * 1.05)) {}
    else if (g_portrait || !decal(cc + R * cr - Uu * cr, cc - R * cr - Uu * cr, cc - R * cr + Uu * cr, cc + R * cr + Uu * cr, ti ? TP_CREST1 : TP_CREST0, ci, Nn)) crest(cc, R, Uu, Nn, cr, acc2, ci);
    number(ti ? 35 : 31, dec[1].c, dec[1].r, dec[1].u, dec[1].n, .5 * s, K.num);
    nameBar(g.nm, dec[2].c, dec[2].r, dec[2].u, dec[2].n, .17 * s, K.num, 1.05 * s); (void)SW; (void)SD; (void)SF; }
  // arms: shoulder - elbow - wrist, sleeve bands below the elbow
  V3 shL = B.shL, shR = B.shR, gH = B.gH, bH = B.bH;
  g_limbTex = &TP_FABRIC;
  shCap(pel, pel + sp * .85, .5 * s, .6 * s); shBlob(pel, 1.55 * s, 1.1); shCap(gH, gH + UP * (.3 * s), .42 * s, .42 * s); shCap(bH, bH + UP * (.1 * s), .38 * s, .38 * s);
#ifdef HOST_BUILD
  static const bool noSl = getenv("CHL_NOSLEEVE") != nullptr; if (!noSl)
#endif
  if (!gbody) { gSleeve(B, shL, B.elG, gH, 1, .3 * G_GLV, GC, g_portrait ? -1 : (ti & 1)); gSleeve(B, shR, B.elB, bH, -1, .16, GC, g_portrait ? -1 : (ti & 1)); } g_limbTex = nullptr;
  // the trapper, held open to the shooter, built like the real thing: a squared cuff at the wrist, the big rounded mitt
  // (finger side) with its binding, the thumb lobe, and between them the pocket: a laced net with the T of the web
  // across the top. (Modelled, not a picture: it reads the same from any angle, and on the menu cards.)
  { const double s = B.s * G_GLV; M3 gm = B.gm; Col bind = acc, net = shade(pad, -.2), lace = shade(pad, .08), webC = shade(pad, -.04), stitch = shade(pad, -.3);
    // a real trapper, seen from the shooter: taller than it is wide, the big finger stall curving over the top on the
    // outside, the thumb lobe on the inside, a deep pocket of the same leather between them laced into a T at the top,
    // and below it all the cuff: a rounded block over the wrist, with its strap
    CAPPART(5);
    { V3 fa = B.gH - B.elG; double fl = std::sqrt(dot(fa, fa)); V3 fz = fl > 1e-4 ? fa * (1 / fl) : gm.Z * -1.0;   // the cuff: round his wrist, along the forearm
      M3 cm; cm.Z = fz; cm.X = norm(gm.X - fz * dot(gm.X, fz)); cm.Y = cross(cm.Z, cm.X); cm.O = B.gH - fz * (.24 * s);
      rbox(cm, {0, 0, 0}, {.15 * s, .2 * s, .16 * s}, pad, .95);                                          //  the sleeve,
      rbox(cm, {0, 0, -.15 * s}, {.155 * s, .205 * s, .025 * s}, bind, .9);                               //  its binding at the arm end
      rbox(cm, {.15 * s, 0, -.03 * s}, {.012 * s, .16 * s, .028 * s}, acc2, .5); }                        //  and the strap across it
    CAPPART(6);
    blob(gm, {.22 * s, .05 * s, -.1 * s}, {.17 * s, .34 * s, .25 * s}, pad, 7, 14, .15f);                  // the palm, over the cuff,
    blob(gm, {.22 * s, .3 * s, .3 * s}, {.18 * s, .23 * s, .58 * s}, pad, 8, 16, .15f);                   //  the finger stall: big, tall, on the outside,
    blob(gm, {.2 * s, .14 * s, .78 * s}, {.15 * s, .3 * s, .15 * s}, pad, 6, 12, .15f);                   //  curving over the top,
    blob(gm, {.24 * s, -.2 * s, .2 * s}, {.15 * s, .13 * s, .4 * s}, pad, 7, 12, .15f);                   //  the thumb lobe on the inside,
    blob(gm, {.08 * s, .07 * s, .26 * s}, {.12 * s, .45 * s, .66 * s}, bind, 5, 12);                        //  the binding round its back edge
    rbox(gm, {-.05 * s, .06 * s, -.12 * s}, {.3 * s, .2 * s, .14 * s}, padS, .9);                         // and the hand inside, behind
    // the stall's stripes: two of his colours curving up its face (the maker's look)
    for (int k = 0; k < 2; k++) { double yo = .4 + k * .085, x = .395 * s; Col c = k ? acc : acc2;
      V3 a[4] = {gm.ap({x, (yo - .03) * s, -.05 * s}), gm.ap({x, (yo + .03) * s, -.05 * s}), gm.ap({x - .02 * s, (yo - .1) * s, .72 * s}), gm.ap({x - .02 * s, (yo - .16) * s, .72 * s})}; patch(a, 4, c, gm.X); }
    // the pocket: the same leather, set back between thumb and stall, with stitching round it; the T web across the top
    { double x = .33 * s, xt = .37 * s; auto P = [&](double y, double z, double xx) { return gm.ap({xx, y * s, z * s}); };
      V3 q[4] = {P(-.1, .05, x), P(.14, .05, x), P(.16, .66, x), P(-.14, .58, x)}; patch(q, 4, net, gm.X);
      tube(P(-.1, .05, x + .01 * s), P(-.14, .58, x + .01 * s), .008 * s, .008 * s, stitch, 4, false); tube(P(.14, .05, x + .01 * s), P(.16, .66, x + .01 * s), .008 * s, .008 * s, stitch, 4, false);
      tube(P(-.2, .6, xt), P(.2, .74, xt), .04 * s, .04 * s, webC, 6);                                  // the T: the strap across the top, thumb to stall,
      tube(P(0, .68, xt), P(.02, .22, xt), .036 * s, .03 * s, webC, 6);                                 //  its stem down the pocket,
      for (int k = 0; k < 5; k++) { double t = (k + .5) / 5; V3 c = lerp3(P(-.2, .6, xt + .035 * s), P(.2, .74, xt + .035 * s), t); tube(c - gm.Z * (.035 * s), c + gm.Z * (.035 * s), .007 * s, .007 * s, lace, 4, false); }   //  laced
      for (int k = 0; k < 4; k++) { double t = (k + .5) / 4; V3 c = lerp3(P(.02, .22, xt + .03 * s), P(0, .66, xt + .03 * s), t); tube(c - gm.Y * (.03 * s), c + gm.Y * (.03 * s), .007 * s, .007 * s, lace, 4, false); } } }
  // the blocker: the board facing the shooter (its face a picture: binding, panels, the maker's bars), the glove behind it
  CAPPART(7);
  { M3 bm = B.bm;   // (an NHL blocker: the board 8" wide, 15" tall - .485 x .91 of him - and a glove behind it the size of his hand)
    blob(bm, {-.07 * s, 0, 0}, {.15 * s, .13 * s, .17 * s}, padS, 4, 8);
    rbox(bm, {.1 * s, -.08 * s, .06 * s}, {.03 * s, .243 * s, .455 * s}, acc, .5);                         // the binding shows as a border
    rbox(bm, {.13 * s, -.08 * s, .06 * s}, {.05 * s, .215 * s, .425 * s}, pad, .85);
    rbox(bm, {.04 * s, .15 * s, .0 * s}, {.1 * s, .035 * s, .24 * s}, padS, .7);                             // the side wall over his fingers
    double x = .182 * s;
    if (g_portrait || !decal(bm.ap({x, -.3 * s, -.36 * s}), bm.ap({x, .14 * s, -.36 * s}), bm.ap({x, .14 * s, .48 * s}), bm.ap({x, -.3 * s, .48 * s}), TP_BLOCKER, hex("#ffffff"), bm.X)) {
      rbox(bm, {.18 * s, -.08 * s, .16 * s}, {.013 * s, .19 * s, .06 * s}, acc, .5); rbox(bm, {.18 * s, -.08 * s, .02 * s}, {.013 * s, .19 * s, .025 * s}, acc2, .5); }
    else rbox(bm, {.18 * s, -.08 * s, .32 * s}, {.011 * s, .18 * s, .03 * s}, acc, .5); }                  // a band of his colour across the top
  // the stick: one rigid piece (gBody) - the paddle, the shaft on through his hand to the knob, the blade off the heel.
  // Every part hangs off the same two frames, so it moves as one whatever his hand does. Dressed as the real ones: a
  // white or black stick, the maker's graphics up the paddle in his colours, the blade taped, the knob taped
  CAPPART(8);
  { const double pl = B.pl, sh = B.shEnd; const V3 heel = B.heel, S = B.S, Bl = B.Bd, Up = B.Hh;
    shCap(heel, heel + S * sh, .1 * s, .07 * s); shCap(heel, heel + Bl * (.94 * s), .1 * s, .1 * s);
    M3 st; st.Z = S; st.X = norm(Bl - S * dot(Bl, S)); st.Y = cross(st.Z, st.X); st.O = heel;   // the paddle's frame (x across it, toward the blade)
    M3 bl; bl.X = Bl; bl.Z = Up; bl.Y = cross(bl.Z, bl.X); bl.O = heel;                         // the blade's (z up its face)
    const bool dark = (kitHash(SK ? SK->T[ti].ab : std::string("CHL")) >> 5) & 1;
    Col stk = dark ? hex("#1a1d23") : hex("#eef2f6"), gfx = dark ? hex("#e5e7eb") : hex("#1b1f27"), tape = hex("#f1f3f5"), knob = hex("#111318");
#ifdef HOST_BUILD
    if (g_cap) { stk = Col(3, 251, 7, 1); gfx = Col(251, 3, 7, 1); }   // (the capture: stand-ins the tool recognises)
#endif
    g_gloss = .45f;
    rbox(st, {0, 0, pl / 2}, {.115 * s, .034 * s, pl / 2}, stk, .55);                                       // the paddle, heel to the top
    rbox(st, {0, 0, (pl + sh) / 2}, {.037 * s, .028 * s, (sh - pl) / 2}, stk, .55);                          // the shaft, through his hand to the knob
    rbox(st, {0, 0, sh - .1 * s}, {.042 * s, .033 * s, .1 * s}, knob, .5);                                   // the knob, taped
    if (fine) {   // the maker's look: a long panel up the paddle, his colour across it, a band at its foot
      for (int sd = -1; sd <= 1; sd += 2) { const double y = sd * .0345 * s;
        rbox(st, {0, y, pl * .58}, {.09 * s, .002 * s, pl * .3}, gfx, .4);
        rbox(st, {0, y * 1.01, pl * .58}, {.092 * s, .0022 * s, .045 * s}, acc, .4);
        rbox(st, {0, y, pl * .14}, {.112 * s, .002 * s, .04 * s}, acc2, .4); } }
    rbox(bl, {.47 * s, 0, .105 * s}, {.47 * s, .022 * s, .105 * s}, stk, .5);                               // the blade
    rbox(bl, {.5 * s, 0, .1 * s}, {.42 * s, .025 * s, .085 * s}, tape, .35);                                 //  taped white
    rbox(bl, {.02 * s, 0, .12 * s}, {.09 * s, .032 * s, .12 * s}, stk, .5); }                                // the heel, paddle into blade
  // the head: the same human head as everyone, inside his mask
  CAPPART(9); gNeck(B, hex("#1c2129")); CAPPART(10);
  { V3 nb = B.nb; M3 hd = B.hm; g_limbTex = nullptr;
    // his mask painted in the club's colours (its home colours, whichever sweater he's in): one of four designs, the
    // crest on each side, a white cage or (on some dark masks) a black one
    { const Team *T = SK && !g_kitOv ? &SK->T[ti] : nullptr; const std::string ab = T ? T->ab : std::string("CHL"); const uint32_t h = kitHash(ab);
      const Kit H = T ? kitFor(T->ab, T->col, T->stripe, false) : K; MaskArt M; M.style = (int)((h >> 13) % 4); M.team = T ? ti : -1;
      M.a = H.jersey; M.b = H.stripe; if (lum(M.a) > .8) { M.a = H.stripe; M.b = H.trim; }
      if (!kitApart(M.b, M.a)) M.b = kitApart(H.trim, M.a) ? H.trim : shade(M.a, lum(M.a) > .5 ? -.4 : .4);
      M.line = lum(M.a) < .55 ? hex("#f4f6f9") : hex("#151a22"); if (!kitApart(M.line, M.b)) M.line = lum(M.b) > .5 ? hex("#151a22") : hex("#f4f6f9");
      M.base = hex("#eef1f5"); M.cage = lum(M.a) < .35 && ((h >> 17) & 1) ? hex("#1d2026") : hex("#e9edf2"); g_mask = M;
#ifdef HOST_BUILD
      if (g_cap) { g_mask.style = g_capMask; g_mask.team = -1; g_mask.a = Col(7, 3, 251, 1); g_mask.b = Col(251, 251, 3, 1); g_mask.line = Col(3, 251, 251, 1); g_mask.base = Col(251, 3, 251, 1); g_mask.cage = Col(131, 7, 3, 1); }
#endif
    }
    drawHead(hd, nb, K.skin, 1, hex("#f1f5f9"), acc, acc2, GHEAD * (s / GSCL)); g_mask = MaskArt(); }
  g_gloss = .3f;
}
#ifdef HOST_BUILD
// (tools: the goalie's gear for the Godot build - chl_host goaliedump OUT.bin, read by tools/export_godot.py. Our goalie
// in his ready stance is drawn with every triangle captured instead of drawn: colours unlit (the baked shading in the
// alpha), in stand-in colours where his club's go, each piece tagged. Written in his own space (feet: x ahead of him,
// y across - his blocker side +y, as drawn - z up, his feet at the origin), with the frame each piece moves with)
void sk3GoalieDump(const char *path) {
  if (!SK) return; Goalie &g = SK->T[0].g; const GBody &B = gBodyC(g, 0); const double s = B.s, yaw = B.yaw;
  const V3 O0 = {B.base0.O.x, B.base0.O.y, 0}, AX = {(float)std::cos(yaw), (float)std::sin(yaw), 0}, AY = {(float)-std::sin(yaw), (float)std::cos(yaw), 0};
  auto P = [&](V3 p) { V3 d = p - O0; return V3{(float)dot(d, AX), (float)dot(d, AY), d.z}; };
  auto Dv = [&](V3 d) { return V3{(float)dot(d, AX), (float)dot(d, AY), d.z}; };
  // the sweater: stand-ins (dark enough that acc / acc2 are the jersey / stripe), so each of the club's colours can be told apart
  Kit K = kitOf(0); K.jersey = Col(9, 131, 201); K.stripe = Col(201, 9, 131); K.pants = Col(131, 201, 9); const Kit *kov = g_kitOv; g_kitOv = &K;
  auto C3s = C3; bool gg = g_gpu, gk = g_keep, gt = g_tex, gp = g_portrait, hq = g_hq; double ld = g_lod;
  g_gpu = true; g_keep = true; g_tex = false; g_portrait = false; g_hq = true; g_lod = 1;
  { V3 e = B.base0.ap({22, 0, 6}), t = B.base0.ap({0, 0, 2.5}); C3.e = e; C3.f = norm(t - e); C3.r = norm(cross({0, 0, 1}, C3.f)); C3.u = cross(C3.f, C3.r); C3.F = W * .9; C3.sx = W / 2; C3.sy = H * .5; }
  std::vector<CapTri> all, cap; g_cap = &cap;
  for (int st = 0; st < 4; st++) { cap.clear(); g_capMask = st; drawGoalie3(g, 0);
    for (CapTri &t : cap) { int pt = t.part % 100; if (st > 0 && pt != 10) continue; if (pt == 10) t.part += 1000 * st; all.push_back(t); } }
  g_cap = nullptr; g_kitOv = kov; C3 = C3s; g_gpu = gg; g_keep = gk; g_tex = gt; g_portrait = gp; g_hq = hq; g_lod = ld;
  FILE *o = fopen(path, "wb"); if (!o) return;
  auto W3 = [&](V3 v) { float f[3] = {v.x, v.y, v.z}; fwrite(f, 4, 3, o); };
  auto WF = [&](V3 Or, V3 X, V3 Y, V3 Z) { W3(P(Or)); W3(Dv(X)); W3(Dv(Y)); W3(Dv(Z)); };
  auto FR = [&](V3 Or, V3 Z, V3 Xh) { Z = norm(Z); V3 X = norm(Xh - Z * dot(Xh, Z)); WF(Or, X, cross(Z, X), Z); };   // (a frame from its z and a hint for its x)
  fwrite("CHLG", 1, 4, o); uint32_t ver = 1; fwrite(&ver, 4, 1, o); float hd[2] = {(float)s, (float)yaw}; fwrite(hd, 4, 2, o);
  // the frames: 0-3 the pads (each: below the knee, the thigh rise), 4-5 the skates, 6 the cuff, 7 the trapper, 8 the
  // blocker, 9 the stick, 10 the neck, 11 the mask
  for (int li = 0; li < 2; li++) { FR(B.kn[li], B.kn[li] - B.bot[li], B.F[li]); FR(B.kn[li], B.Du[li], B.F[li]); }
  for (int li = 0; li < 2; li++) { const int j = li ? 1 : -1; V3 dd = norm(V3{B.FX.x, B.FX.y, 0}); M3 sk = frameAt(B.ank[li].x, B.ank[li].y, 0, std::atan2(dd.y, dd.x) - j * .25 * (1 - B.low)); WF(sk.O, sk.X, sk.Y, sk.Z); }
  { const M3 &gm = B.gm; V3 fa = B.gH - B.elG; double fl = std::sqrt(dot(fa, fa)); V3 fz = fl > 1e-4 ? fa * (1 / fl) : gm.Z * -1.0; V3 cx = norm(gm.X - fz * dot(gm.X, fz));
    WF(B.gH - fz * (.24 * s * G_GLV), cx, cross(fz, cx), fz); WF(gm.O, gm.X, gm.Y * -1.0, gm.Z); }
  WF(B.bm.O, B.bm.X, B.bm.Y * -1.0, B.bm.Z);
  FR(B.heel, B.S, B.Bd);
  FR(B.nb, B.nt - B.nb, B.SF);
  WF(B.hm.O, B.hm.X, B.hm.Y, B.hm.Z);
  for (int li = 0; li < 2; li++) { W3(P(B.bot[li])); W3(P(B.kn[li])); W3(P(B.top[li])); W3(P(B.ank[li])); W3(P(B.hip[li])); }
  { V3 q[] = {B.pel, B.neck, B.shL, B.shR, B.elG, B.elB, B.gH, B.bH, B.nb, B.nt}; for (V3 v : q) W3(P(v)); }
  // the stand-ins, so the tool knows which colours are the club's
  { const Col acc = K.jersey, acc2 = K.stripe; struct R { const char *n; Col c; } RL[] = {{"acc", acc}, {"acc2", acc2}, {"lin", shade(acc, -.4)}, {"pantsS", shade(K.pants, -.25)},
      {"stk", Col(3, 251, 7)}, {"gfx", Col(251, 3, 7)}, {"ma", Col(7, 3, 251)}, {"mb", Col(251, 251, 3)}, {"mline", Col(3, 251, 251)}, {"mbase", Col(251, 3, 251)}, {"mcage", Col(131, 7, 3)}, {"skin", K.skin}};
    uint32_t n = sizeof(RL) / sizeof(RL[0]); fwrite(&n, 4, 1, o); for (auto &r : RL) { char nm[16] = {0}; strncpy(nm, r.n, 15); fwrite(nm, 1, 16, o); uint32_t k = r.c.pack() & 0xffffff; fwrite(&k, 4, 1, o); } }
  uint32_t nt = (uint32_t)all.size(); fwrite(&nt, 4, 1, o);
  for (const CapTri &t : all) { int32_t pt = t.part; fwrite(&pt, 4, 1, o); for (int k = 0; k < 3; k++) W3(P(t.p[k])); W3(Dv(t.n)); fwrite(t.c, 4, 3, o); }
  fclose(o); printf("goalie dump: %u triangles, s %.3f, yaw %.3f -> %s\n", nt, s, yaw, path); }
#endif
// the referee: black trousers and helmet, the striped sweater (the stripes are the jersey's own panels) with orange
// bands on the arms; one arm goes up when he signals
static void drawRef3() {
  if (g_natW.on && !g_portrait) { natRef(); return; }
  const Ref &r = SK->ref; if (!nearView(r.x, r.y, 3, 9)) return;
  double s = SCL; M3 b = frameAt(r.x, r.y, 0, r.ang); objAt(r.x, r.y, 2);
  Col blk = hex("#14171d"), wht = hex("#f4f6f9"), org = hex("#f97316"), skin = hex("#e0a878");
  g_gloss = .1f; g_limbTex = &TP_FABRIC;
  double st = std::sin(r.ph * 1.05) * clamp(hyp(r.vx, r.vy) / 12, 0, 1), hipZ = 2.0 * s;
  for (int k = -1; k <= 1; k += 2) { double u = st * k; V3 H = b.ap({-.05 * s, k * .22 * s, hipZ}), A = b.ap({(-.1 - .5 * std::max(0.0, u)) * s, k * (.3 + .35 * std::max(0.0, u)) * s, .3 * s});
    V3 Kn = ik2(H, A, 1.0 * s, 1.0 * s, b.X + b.Y * (k * .2));
    shCap(H, Kn, .25 * s, .19 * s); shCap(Kn, A, .18 * s, .12 * s);
    limb({{H, .27 * s, blk}, {lerp3(H, Kn, .5), .24 * s, blk}, {Kn, .19 * s, blk}, {lerp3(Kn, A, .5), .165 * s, blk}, {A, .115 * s, blk, .8f}}, b.X, 8, false, false);
    g_limbTex = nullptr; skate(b, A, s * .86); g_limbTex = &TP_FABRIC; }
  M3 t = pitch(moveTo(b, {-.05 * s, 0, hipZ}), .16);
  { static std::vector<Ring> R; R.clear();
    auto ring = [&](double z, double a, double w, double n, float ao = 1) { Ring q; q.c = t.ap({0, 0, z * s}); q.u = t.X; q.v = t.Y; q.a = a * s; q.b = w * s; q.n = n; q.col = wht; q.ao = ao; q.tv = (float)(1 - z / 1.5); R.push_back(q); };
    ring(-.15, .28, .36, 2.4, .7f); ring(.1, .34, .44, 2.5); ring(.6, .33, .44, 2.4); ring(.98, .35, .5, 2.4); ring(1.18, .34, .56, 2.7); ring(1.3, .28, .52, 2.9); ring(1.38, .18, .26, 2.2, .9f); ring(1.45, .12, .14, 2, .8f);
    const int SEG = 16; loftF(R, SEG, true, false, [&](int i, int jj, Col c) { return i == 0 ? blk : i >= 6 ? (i == 6 ? blk : skin) : (jj % 2 ? blk : c); }, &TP_FABRIC); }
  double up = r.arm > 0 ? r.arm : 0; shCap(t.ap({0, 0, .05 * s}), t.ap({0, 0, 1.1 * s}), .38 * s, .46 * s); shBlob(t.ap({0, 0, 0}), 1.15 * s);
  for (int k = -1; k <= 1; k += 2) { V3 sh = t.ap({0, k * .48 * s, 1.22 * s}), hd = k > 0 ? t.ap({.15 * s, k * .62 * s, (.25 + up * 1.9) * s}) : t.ap({.15 * s, k * .6 * s, .25 * s});
    V3 el = ik2(sh, hd, .68 * s, .66 * s, V3{0, 0, -1} + t.Y * (k * .8) - t.X * .4);
    shCap(sh, el, .19 * s, .16 * s); shCap(el, hd, .15 * s, .14 * s);
    limb({{sh, .2 * s, blk}, {lerp3(sh, el, .5), .175 * s, org}, {lerp3(sh, el, .75), .165 * s, wht}, {el, .16 * s, blk}, {lerp3(el, hd, .5), .145 * s, wht}, {hd, .13 * s, wht, .8f}}, b.Z, 8, true, false);
    g_limbTex = nullptr; ball(hd, .14 * s, skin, 4, 7); g_limbTex = &TP_FABRIC; }
  g_limbTex = nullptr;
  { M3 nk = pitch(moveTo(t, {.02 * s, 0, 1.5 * s}), -.12); g_hl = HeadLook(); drawHead(nk, t.ap({0, 0, 1.36 * s}), skin, 2, blk, blk, blk); }
  g_gloss = .3f;
}
static void drawPuck3() {
  Puck &P = SK->puck; double z = (P.bz > 0 ? P.bz : 0) * VZ;
  // a small puck (an NHL puck is 3 inches across, 1 thick), tilting as it flutters
  shadow(P.x, P.y, .38 + std::min(z, 6.0) * .05);
  objAt(P.x, P.y, z + .1); prism({P.x, P.y, z + .02}, PUCK_R * 1.15, .19, 12, hex("#0b0b0b"), hex("#2a2a2a"));
}

// ---------------------------------------------------------------- on the ice: rings and aids (drawn under the players)
static void ringOn(double x, double y, double r, double w, double f, Col c, Col rest, float fill = 0) {
  if (g_natW.on) { NatRing R; R.x = (float)x; R.y = (float)y; R.r = (float)r; R.w = (float)w; R.f = (float)f; R.fill = fill;   // (the Godot app paints it: nat_fx.gd)
    auto pk = [](uint8_t *o, Col k) { o[0] = (uint8_t)k.r; o[1] = (uint8_t)k.g; o[2] = (uint8_t)k.b; o[3] = (uint8_t)std::lround(clamp(k.a, 0, 1) * 255); };
    pk(R.c, c); pk(R.rest, rest); g_natW.fx.ring.push_back(R); return; }
  if (f > 0) iceArc(x, y, r, r + w, -PI / 2, -PI / 2 + f * 2 * PI, c, std::max(3, (int)(16 * f)), .05);
  if (f < 1) iceArc(x, y, r, r + w, -PI / 2 + f * 2 * PI, 1.5 * PI, rest, std::max(3, (int)(16 * (1 - f))), .05);
}
static void drawIceAids() {
  Puck &P = SK->puck; Skater *u = SK->user;
  if (!g_shOn && !g_natW.on) { for (Skater *p : skAll()) shadow(p->x, p->y, 1.5);
    for (int ti = 0; ti < 2; ti++) if (!SK->T[ti].g.out) shadow(SK->T[ti].g.x, SK->T[ti].g.y, 2); }
  if (SK->phase != PH_GOAL) for (Skater *p : skAll()) { double f = std::round(clamp(p->st / 100, 0, 1) * 16) / 16; bool low = f <= .25 && std::sin(now() / 170) > 0;
    ringOn(p->x, p->y, 1.9, .3, f, (p->tired || p->st <= 0) ? hex("#ef4444") : low ? rgba(239, 68, 68, .85) : rgba(34, 197, 94, .85), rgba(0, 0, 0, .35)); }
  if (u && onTeam(0, u)) ringOn(u->x, u->y, 2.3, .35, 1, hex("#ffd54a"), hex("#ffd54a"));
  if (P.owner && P.owner != u) ringOn(P.owner->x, P.owner->y, 2.3, .25, 1, P.owner->team == 0 ? hex("#93c5fd") : hex("#fca5a5"), hex("#fff"));
  if (skBenchOpen()) { BenchSpot B = skBench(); double k = .5 + .5 * std::sin(now() / 170);
    if (g_natW.on) ringOn(B.x, B.y, B.r - .3, .4, 1, hex("#22c55e"), hex("#22c55e"), (float)(.15 + .12 * k));
    else { iceDisc(B.x, B.y, B.r, rgba(34, 197, 94, (float)(.15 + .12 * k)), 20, .03); ringOn(B.x, B.y, B.r - .3, .4, 1, hex("#22c55e"), hex("#22c55e")); } }
}

// ---------------------------------------------------------------- the frame
// ---------------------------------------------------------------- record and replay (the Vita's CPU budget)
// Building a player's mesh is the most expensive thing in a frame. Players away from the action are rebuilt every
// other frame; in between, the last mesh is re-sent, moved to where he is now (the GPU doesn't care, and at 30 fps a
// pose that's one frame old on a small far-away player can't be seen). The bench crowd is rebuilt 6 times a second.
struct GeoRec { std::vector<V3c> b[6]; std::vector<ATri> a; double x = 0, y = 0; bool ok = false; unsigned used = 0; };
struct GeoMark { size_t b[6], a; };
static GeoMark geoMark() { GeoMark m; for (int i = 0; i < 6; i++) m.b[i] = GB[i].size(); m.a = GA.size(); return m; }
static void geoKeep(GeoRec &R, const GeoMark &m, double x, double y) {
  for (int i = 0; i < 6; i++) R.b[i].assign(GB[i].begin() + m.b[i], GB[i].end()); R.a.assign(GA.begin() + m.a, GA.end()); R.x = x; R.y = y; R.ok = true;
}
static void geoReplay(const GeoRec &R, double x, double y) {
  float dx = (float)(x - R.x), dy = (float)(y - R.y);
  for (int i = 0; i < 6; i++) { const std::vector<V3c> &s = R.b[i]; if (s.empty()) continue; std::vector<V3c> &d = GB[i]; size_t o = d.size(); d.resize(o + s.size());
    for (size_t k = 0; k < s.size(); k++) { V3c v = s[k]; v.x += dx; v.y += dy; d[o + k] = v; } }
  for (ATri t : R.a) { for (auto &v : t.v) { v.x += dx; v.y += dy; } V3 c = {(t.v[0].x + t.v[1].x + t.v[2].x) / 3, (t.v[0].y + t.v[1].y + t.v[2].y) / 3, (t.v[0].z + t.v[1].z + t.v[2].z) / 3}; t.d = (float)dot(c - C3.e, C3.f); GA.push_back(t); }
}
// ---------------------------------------------------------------- light and life: glows, the goal lamps, camera flashes
// in the crowd, snow off the skates, the vignette. All picture only: its own random numbers (the game's never move)
static uint32_t g_fxSeed = 12345u;
static inline float fxR() { g_fxSeed = g_fxSeed * 1664525u + 1013904223u; return (g_fxSeed >> 8) * (1.f / 16777216.f); }
static double g_fxDt = 0;   // seconds since the last frame (picture time)
// a soft round glow facing the camera, bright in the middle and fading to nothing (added on: light)
static void glowAt(V3 p, double r, Col c, float a, int n = 10) {
  if (a <= .003f || dot(p - C3.e, C3.f) < NEARZ + r) return;
  uint32_t ci = withA(c, a).pack(), co = withA(c, 0).pack(); V3 R = C3.r * r, Uu = C3.u * r;
  for (int i = 0; i < n; i++) { double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
    GL_ADD.push_back(vc(p, ci)); GL_ADD.push_back(vc(p + R * std::cos(a0) + Uu * std::sin(a0), co)); GL_ADD.push_back(vc(p + R * std::cos(a1) + Uu * std::sin(a1), co)); }
}
// a four-pointed glint (a camera flash, a lamp): two thin streaks across each other
static void starAt(V3 p, double r, Col c, float a) {
  if (a <= .003f || dot(p - C3.e, C3.f) < NEARZ + r) return;
  uint32_t ci = withA(c, a).pack(), co = withA(c, 0).pack();
  for (int k = 0; k < 2; k++) { V3 L = (k ? C3.u : C3.r) * r, Wd = (k ? C3.r : C3.u) * (r * .07);
    V3 q[4] = {p + L, p + Wd, p - L, p - Wd}; for (int i = 0; i < 4; i++) { GL_ADD.push_back(vc(p, ci)); GL_ADD.push_back(vc(q[i], co)); GL_ADD.push_back(vc(q[(i + 1) % 4], co)); } }
}
// a soft see-through puff facing the camera (snow, mist): sorted with the other see-through things
// (rim: the colour at the edge - a touch darker, so white snow still reads over white ice)
static void puffAt(V3 p, double r, Col c, float a, int n = 6, Col rim = Col(0, 0, 0, -1)) {
  if (a <= .01f) return; double d = dot(p - C3.e, C3.f); if (d < NEARZ + r) return;
  uint32_t ci = withA(c, a).pack(), co = rim.a < 0 ? withA(c, a * .15f).pack() : withA(rim, a * rim.a).pack(); V3 R = C3.r * r, Uu = C3.u * r;
  for (int i = 0; i < n; i++) { double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n; ATri t;
    t.v[0] = vc(p, ci); t.v[1] = vc(p + R * std::cos(a0) + Uu * std::sin(a0), co); t.v[2] = vc(p + R * std::cos(a1) + Uu * std::sin(a1), co); t.d = (float)d; GA.push_back(t); }
}
// light lying on the ice: an ellipse along ua (half-lengths a, b), fading out from the middle
static void iceGlow(V3 p, double a, double b, V3 ua, Col c, float al, int n = 14) {
  if (al <= .003f) return; V3 ub = {-ua.y, ua.x, 0}; p.z = .05; uint32_t ci = withA(c, al).pack(), co = withA(c, 0).pack();
  for (int i = 0; i < n; i++) { double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
    GL_ADD.push_back(vc(p, ci)); GL_ADD.push_back(vc(p + ua * (std::cos(a0) * a) + ub * (std::sin(a0) * b), co)); GL_ADD.push_back(vc(p + ua * (std::cos(a1) * a) + ub * (std::sin(a1) * b), co)); }
}
// THE GOAL LAMPS: a red dome on a black housing on top of the glass behind each net. Dark until a goal; then it
// pulses, throws a glow round itself, sweeps two beams and lights the ice and glass red behind the net
static void drawGoalLamps() {
  bool kr = g_refl; g_refl = false; int kb = g_buf; g_buf = 0;
  for (int e = 0; e < 2; e++) {
    double x = e == 0 ? -1.1 : RK.L + 1.1, y = RK.cy, z = SK_BH + 5.5 + .5;
    bool on = SK && SK->phase == PH_GOAL && SK->hasNetIn && ((SK->netIn.gx < RK.L / 2) == (e == 0));
    double k = on ? .5 + .5 * std::sin(now() / 90) : 0, t = on ? SK->goalT : 0, fade = on ? clamp(t / .15, 0, 1) : 0;
    if (nearView(x, y, z, 4)) { objAt(x, y, z);
      prism({x, y, z - .55}, .95, .5, 10, hex("#1b2230"), hex("#0d121b"));
      blob(frameAt(x, y, z + .2, 0), {0, 0, 0}, {.8, .8, .85}, on ? (k > .5 ? hex("#ffe4e0") : hex("#ff6a5a")) : hex("#5a1414"), 5, 10);
      if (on) { V3 c = {x, y, z + .3}; Col red = Col(255, 40, 30, 1);
        glowAt(c, 1.1, Col(255, 235, 225, 1), (float)((.8 + .2 * k) * fade));   // (the dome itself, lit from inside)
        glowAt(c, 2.2 + 1.0 * k, Col(255, 120, 100, 1), (float)((.65 + .35 * k) * fade));
        glowAt(c, 5.5 + 2 * k, red, (float)((.30 + .2 * k) * fade), 14);
        glowAt(c, 16, red, (float)(.10 * fade), 16);
        starAt(c, 4 + 2 * k, Col(255, 120, 110, 1), (float)(.5 * k * fade));
        double th = now() / 260.0; uint32_t bi = withA(red, (float)(.28 * fade)).pack(), bo = withA(red, 0).pack();   // the beacon's two beams, sweeping round
        for (int b = 0; b < 2; b++) { double a = th + b * PI; V3 dir = {std::cos(a), std::sin(a), .18}, side = norm(cross(dir, C3.f)) * 1.6;
          V3 tip = c + dir * 18; GL_ADD.push_back(vc(c, bi)); GL_ADD.push_back(vc(tip + side, bo)); GL_ADD.push_back(vc(tip - side, bo)); } } }
    if (on) { double nx = e == 0 ? RK.gl : RK.L - RK.gl, dirx = e == 0 ? -1 : 1;     // red light on the ice behind the net (and its reflection of the lamp)
      iceGlow({nx + dirx * 3, y, 0}, 11, 16, {1, 0, 0}, Col(255, 40, 30, 1), (float)((.10 + .10 * k) * fade));
      iceGlow({nx - dirx * 4, y, 0}, 5, 3, {1, 0, 0}, Col(255, 60, 40, 1), (float)((.10 + .14 * k) * fade)); }
  }
  g_refl = kr; g_buf = kb;
}
// CAMERA FLASHES in the stands: a few all game, a storm when a goal goes in (more when it's the home team's) or after a
// big hit. Spots on the lower and upper bowl, picked once
struct FxFlash { V3 p; float t, l, s; };
static void drawCrowdFlashes() {
  static std::vector<V3> SP; static std::vector<FxFlash> F; static double acc = 0;
  if (SP.empty()) { const auto &O = rinkOutline(); size_t n = O.size(); double cx = RK.L / 2, cy = RK.cy; uint32_t sd = 77u;
    auto R = [&]() { sd = sd * 1664525u + 1013904223u; return (sd >> 8) * (1.0 / 16777216.0); };
    for (int i = 0; i < 700; i++) { size_t j = (size_t)(R() * n) % n; Pt a = O[j], b = O[(j + 1) % n]; double ex = (a.x + b.x) / 2 - cx, ey = (a.y + b.y) / 2 - cy;
      double ox = b.y - a.y, oy = -(b.x - a.x), ol = hyp(ox, oy); ox /= ol; oy /= ol; if (ox * ex + oy * ey < 0) { ox = -ox; oy = -oy; }
      double t = R(), f = .06 + R() * .9; bool up = R() < .35; double d = up ? 27 + 25 * f : 1.3 + 25.7 * f, z = up ? 24.1 + 17.9 * f : SK_BH + .4 + (21.5 - SK_BH - .4) * f;
      if (g_natW.on) { d = up ? 28 + 26 * f : 1.3 + 23.7 * f; z = up ? 28.6 + 16.9 * f : 4 + 16.2 * f; }   // (the Godot app's stands: nat_arena.gd LOWER / UPPER)
      bool bench = oy > .9 && (a.x + b.x) / 2 > RK.L / 2 - 43 && (a.x + b.x) / 2 < RK.L / 2 + 43; if (bench && !up && f < .3) continue;
      SP.push_back({a.x + (b.x - a.x) * t + ox * d, a.y + (b.y - a.y) * t + oy * d, z + 1.2}); } }
  double rate = 6;   // flashes a second
  if (SK) { if (SK->phase == PH_GOAL && SK->hasCel) { double g = SK->goalT; rate += (SK->cel.team == SK->homeTi ? 240 : 80) * clamp(1.4 - g / 4.5, 0, 1); }
    if (SK->hitFl > 0) rate += 40 * std::min(1.0, (double)SK->hitFl);
    if (SK->phase == PH_INTRO || SK->phase == PH_PREVIEW) rate += 25; }
  acc += rate * g_fxDt; while (acc >= 1) { acc -= 1; if (F.size() < 130) F.push_back({SP[(size_t)(fxR() * SP.size()) % SP.size()], 0, .08f + fxR() * .1f, 1.f + fxR() * .8f}); }
  for (size_t i = 0; i < F.size();) { FxFlash &f = F[i]; f.t += (float)g_fxDt; if (f.t > f.l) { F[i] = F.back(); F.pop_back(); continue; }
    float k = 1 - f.t / f.l; V3 p = f.p + norm(C3.e - f.p) * 1.5; Col w = Col(255, 250, 240, 1);
    glowAt(p, 1.6 * f.s, w, 1.f * k, 6); glowAt(p, 4.5 * f.s, Col(200, 215, 255, 1), .22f * k, 6); starAt(p, 3.6 * f.s, w, .7f * k); i++; }
}
// SNOW off the skates: the game's own spray from hard stops (as soft white puffs, with a little mist), and more from
// hard turns, kicked out to the outside of the turn (that part picture only)
static void drawSpray3() {
  static std::vector<Spray> V;
  if (!SK || SK->phase != PH_PLAY) { V.clear(); return; }
  for (Skater *p : skAll()) { double sp = hyp(p->vx, p->vy); if (!p->turnHard || sp < 14 || p->benchGhost) continue;
    double ux = p->vx / sp, uy = p->vy / sp, fx = std::cos(p->ang), fy = std::sin(p->ang), sg = ux * fy - uy * fx > 0 ? 1 : -1;   // (the outside of the turn)
    double nn = 40 * g_fxDt * std::min(1.5, sp / 22); int n = (int)nn + (fxR() < nn - (int)nn ? 1 : 0);
    for (int i = 0; i < n && V.size() < 140; i++) { double j = fxR() * 2 - 1, v = sp * (.25 + .25 * fxR());
      V.push_back({p->x - uy * sg * .6 + ux * j * .5, p->y + ux * sg * .6 + uy * j * .5, .12, ux * v * .5 - uy * sg * v * (.4 + .3 * fxR()), uy * v * .5 + ux * sg * v * (.4 + .3 * fxR()), 2.5 + 4 * fxR(), 0, .25f + .2f * fxR()}); } }
  double f = std::exp(-4 * g_fxDt);
  for (size_t i = 0; i < V.size();) { Spray &q = V[i]; q.t += g_fxDt; if (q.t > q.l) { V[i] = V.back(); V.pop_back(); continue; }
    q.x += q.vx * g_fxDt; q.y += q.vy * g_fxDt; q.vx *= f; q.vy *= f; q.vz -= PG * g_fxDt; q.z += q.vz * g_fxDt; if (q.z < 0) { q.z = 0; q.vz = 0; } i++; }
  Col snow = Col(252, 253, 255, 1), rim = Col(120, 140, 172, .6f), mist = Col(170, 186, 210, 1);
  auto draw = [&](const Spray &q, double sz) { double k = 1 - q.t / q.l; V3 p = {q.x, q.y, .1 + q.z * VZ};
    if (g_natW.on) { std::vector<float> &o = g_natW.fx.spray; if (o.size() < 5 * 400) for (float f : {(float)q.x, (float)q.y, (float)(.1 + q.z * VZ), (float)sz, (float)k}) o.push_back(f); return; }
    puffAt({q.x, q.y, .3 + q.z * VZ * .5}, sz * (3.0 - 1.3 * k), mist, (float)(.22 * k), 7); puffAt(p, sz * (.6 + .4 * k), snow, (float)(.95 * k), 6, rim); };
  for (const Spray &q : SK->spr) draw(q, 1.0); for (const Spray &q : V) draw(q, .8);
#ifdef HOST_BUILD
  if (getenv("CHL_FXDBG")) fprintf(stderr, "spray game %zu pic %zu\n", SK->spr.size(), V.size());
#endif
}
// THE VIGNETTE: the corners darken a little (the eye goes to the middle, like a broadcast); a red pulse round the edges
// while the goal lamp is on
static void drawVignette() {
  double dd = NEARZ + .6; auto S = [&](double sx, double sy) { return C3.e + C3.f * dd + C3.r * ((sx - C3.sx) / C3.F * dd) + C3.u * (-(sy - C3.sy) / C3.F * dd); };
  float al = .26f; Col c = Col(6, 10, 24, 1);
  if (SK && SK->phase == PH_GOAL && SK->hasNetIn) { double k = .5 + .5 * std::sin(now() / 90), f = clamp(1.6 - SK->goalT / 2.5, 0, 1); al += (float)(.10 * k * f); { float m = (float)(.5 * f); c = Col(c.r + (110 - c.r) * m, c.g + (4 - c.g) * m, c.b + (6 - c.b) * m, 1); } }
  uint32_t ci = withA(c, 0).pack(), co = withA(c, al).pack(); const int N = 24;
  for (int i = 0; i < N; i++) { double a0 = 2 * PI * i / N, a1 = 2 * PI * (i + 1) / N;
    V3 i0 = S(W * (.5 + .42 * std::cos(a0)), H * (.5 + .40 * std::sin(a0))), i1 = S(W * (.5 + .42 * std::cos(a1)), H * (.5 + .40 * std::sin(a1)));
    V3 o0 = S(W * (.5 + .78 * std::cos(a0)), H * (.5 + .78 * std::sin(a0))), o1 = S(W * (.5 + .78 * std::cos(a1)), H * (.5 + .78 * std::sin(a1)));
    for (V3c v : {vc(i0, ci), vc(o0, co), vc(o1, co), vc(i0, ci), vc(o1, co), vc(i1, ci)}) GL_POST.push_back(v); }
}
void skDraw3D() {
  cam3Update(); g_gpu = plat_gpu3d(); g_half = norm(LIGHT - C3.f);
  { static double last = -1; double t = now(); g_fxDt = last < 0 ? 0 : clamp((t - last) / 1000, 0, .1); last = t; }
  if (g_gpu && g_texOn) texInit();
  g_tex = g_gpu && g_texOn; g_buf = 0; g_shOn = g_gpu;
  g_natW.clear(); g_natW.on = g_natOn && g_gpu && SK;   // (the Godot app: the players' poses written down for it, their meshes not built)
  if (g_natW.on) { NatArena &A = g_natW.ar; natV(A.eye, C3.e); const Puck &P = SK->puck; A.puck[0] = (float)P.x; A.puck[1] = (float)P.y; A.puck[2] = (float)(P.bz * VZ);
    const Team &Hm = SK->T[SK->homeTi], &Aw = SK->T[1 - SK->homeTi]; natC(A.home, Hm.col); natC(A.homeS, Hm.stripe); natC(A.away, Aw.col); natC(A.awayS, Aw.stripe);
    A.phase = (int)SK->phase; A.cel = SK->phase == PH_GOAL && SK->hasCel ? (SK->cel.team == SK->homeTi ? 0 : 1) : -1; A.goalT = (float)SK->goalT; A.hitFl = (float)SK->hitFl; A.empty = SK->drill ? 1 : 0; A.homeTi = SK->homeTi;
    for (int k = 0; k < 2; k++) { const NetBulge &o = SK->nb[k]; A.nb[k][0] = o.on; A.nb[k][1] = (float)o.y; A.nb[k][2] = (float)o.a; A.nb[k][3] = (float)o.t;
      const Bottle &b = SK->btl[k]; A.bt[k][0] = (float)b.s; A.bt[k][1] = (float)b.x; A.bt[k][2] = (float)b.y; A.bt[k][3] = (float)b.z; A.bt[k][4] = (float)b.a; }
    auto caps = [](char *o, const std::string &n) { int k = 0; for (char c : n) { if (k >= 15) break; int u = toupper((unsigned char)c);
      if ((u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == ' ' || u == '.' || u == '&' || u == '-' || u == '\'' || u == '!') o[k++] = (char)u; } o[k] = 0; };
    caps(A.hn, Hm.name); caps(A.an, Aw.name); natCrests();
    A.score[0] = (float)Hm.score; A.score[1] = (float)Aw.score; A.clock = (float)SK->clock; A.per = SK->per; }
  { // which size of the people's textures: about 1.5 texels per screen pixel on a jersey
    V3 tc = C3.e + C3.f * 1.0; (void)tc; double dist = std::max(8.0, (double)(C3.e.z / std::max(.15, -(double)C3.f.z))), ppf = C3.F / dist;
    g_plod = ppf > 20 ? 0 : ppf > 13 ? 1 : 2; }
#ifdef HOST_BUILD
  static const bool prof = getenv("CHL_PROF") != nullptr; static double acc[9] = {0}; static int frames = 0, tri[4] = {0};
  auto T0 = std::chrono::steady_clock::now(); int st = 0;
  auto lap = [&]() { auto t = std::chrono::steady_clock::now(); acc[st++] += std::chrono::duration<double, std::milli>(t - T0).count(); T0 = t; };
#define LAP() if (prof) lap()
#else
#define LAP()
#endif
  drawArena(); LAP();
  drawIceAids(); LAP();
  g_refl = g_gpu;
  static unsigned frameN = 0; static unsigned recG = 0; static std::map<const void *, GeoRec> REC; frameN++;
  // KEEPING 30: how long building the 3D picture has been taking (smoothed). When it runs long - a crowded scramble on
  // the Vita - the players far from the camera and away from the puck get their poses refreshed a little less often
  // (moved along smoothly in between); nothing near the puck or close to the camera ever changes
  static double drawMs = 0; static int load = 0; const double tDraw0 = plat_now_ms();   // (the real clock: now() is the frame's)
  struct DrawTimer { double t0; ~DrawTimer() { double d = plat_now_ms() - t0; drawMs = drawMs * .9 + d * .1; load = drawMs > 21 ? 2 : drawMs > 16 ? (load == 2 && drawMs > 19 ? 2 : 1) : (load >= 1 && drawMs > 14 ? 1 : 0); } } drawTimer_{tDraw0};
  if (!SK || recG != SK->serial || REC.size() > 48) { REC.clear(); recG = SK ? SK->serial : 0; }
  if (frameN % 60 == 0) for (auto it = REC.begin(); it != REC.end();) { if (frameN - it->second.used > 30) it = REC.erase(it); else ++it; }   // players gone from the ice
  auto replayOr = [&](const void *key, bool fresh, double x, double y, const std::function<void()> &build) {
    if (!g_gpu) { build(); return; } GeoRec &R = REC[key]; R.used = frameN;
    if (fresh || !R.ok) { GeoMark m = geoMark(); build(); geoKeep(R, m, x, y); } else geoReplay(R, x, y); };
  if (!g_natW.on) drawBoards();   // (the Godot app: its own boards, glass and nets)
  if (SK) { g_buf = 3; replayOr(&REC, g_natW.on || frameN % 5 == 0 || SK->phase == PH_GOAL, 0, 0, [] { drawBench3(); }); g_lod = 1; g_buf = 0; } LAP();   // (the Godot app: the people on them written down every frame)
  drawNet(0); drawNet(1); LAP();
  g_buf = 3;
  for (int ti = 0; ti < 2; ti++) { Goalie &g = SK->T[ti].g; g_lod = lodFor(g.x, g.y, 3);
    // (rebuilt every frame whenever his pose can change - a save, skating, a push - so the picture never lags the body the
    // puck is tested against; only a goalie standing still in his stance reuses the last frame's mesh)
    bool pose = g.hasAn || g.hasRq || g.sv > 0 || SK->phase != PH_PLAY || g.pushT > 0 || g.hugK > .02 || g.slideK > .02;
    { double gs = hyp(g.gvx, g.gvy); Puck &P = SK->puck;   // (just shuffling across to follow the puck, with it well away: every other frame, slid along in between)
      if (gs > .3 && (gs > (load >= 2 ? 7 : 4) || hyp(P.x - g.x, P.y - g.y) < (load >= 2 ? 12 : 18) || (frameN + ti) % 2 == 0)) pose = true; }
    bool busy = pose || (gClothMoving(ti) && (frameN + ti) % 2 == 0);   // (only his jersey still settling: every other frame keeps up with it)
#ifdef HOST_BUILD
    if (getenv("CHL_GDBG")) { static long cnt[8] = {0}; cnt[0]++; if (g.hasAn) cnt[1]++; if (g.hasRq) cnt[2]++; if (g.sv > 0) cnt[3]++; if (SK->phase != PH_PLAY) cnt[4]++; if (hyp(g.gvx, g.gvy) > .3) cnt[5]++; if (gClothMoving(ti)) cnt[6]++; if (busy) cnt[7]++;
      if (cnt[0] % 2000 == 0) fprintf(stderr, "goalie frames %ld: anim %ld rq %ld sv %ld notplay %ld moving %ld cloth %ld -> busy %ld (lod %.2f)\n", cnt[0], cnt[1], cnt[2], cnt[3], cnt[4], cnt[5], cnt[6], cnt[7], g_lod); }
#endif
#ifdef HOST_BUILD
    if (g_hideGoalies) continue;
    if (g_noUpdate) busy = true;
#endif
    // (the far goalie with the play at the other end - small on screen, nothing sudden: every other frame is plenty)
    { Puck &P = SK->puck; if (busy && g_lod < .75 && !g.hasRq && g.sv <= 0 && SK->phase == PH_PLAY && hyp(P.x - g.x, P.y - g.y) > (load ? 30 : 45) && (frameN + ti) % 2) busy = false; }
    replayOr(&g, g_natW.on || busy || (frameN + ti) % 3 == 0, g.x, g.y, [&] { drawGoalie3(g, ti); }); } LAP();
  { int k = 0; for (Skater *p : skAll()) { g_lod = lodFor(p->x, p->y, 3); Puck &P = SK->puck;
      bool fresh = p == SK->user || P.owner == p || g_lod > .92 || hyp(P.x - p->x, P.y - p->y) < 7 || p->stun > 0 || p->spin > 0 || p->hasDk || SK->phase == PH_GOAL || (frameN + k) % (load >= 2 && g_lod < .7 ? 6 : 4) == 0;   // (the rest: rebuilt every 4th frame, moved along in between)
      replayOr(p, fresh || g_natW.on, p->x, p->y, [&] { drawSkater3(p); }); k++;
#ifdef HOST_BUILD
      { static long nf = 0, nr = 0; if (fresh) nf++; else nr++; if (getenv("CHL_RECDBG") && (nf + nr) % 500 == 0) fprintf(stderr, "skaters fresh %ld replay %ld\n", nf, nr); }
#endif
    } } LAP();
  if (SK->hasRef) { g_lod = lodFor(SK->ref.x, SK->ref.y, 3);   // (the linesman: rebuilt every other frame, moved along in between - he never does anything quick)
    g_buf = 3; replayOr(&SK->ref, g_natW.on || g_lod > .92 || SK->phase != PH_PLAY || frameN % 2 == 0, SK->ref.x, SK->ref.y, [] { drawRef3(); }); }
  g_lod = 1; g_buf = 0;
#ifdef HOST_BUILD
  if (prof) { tri[0] += (int)(GB[0].size() + GB[3].size()) / 3; tri[1] += (int)GB[1].size() / 3; tri[2] += (int)GB[2].size() / 3; tri[3] += (int)GA.size(); }
#endif
  // the shot target, standing in the net mouth where the held shot is going: a solid ring, so if the goalie's body is
  // in front of it you see him covering it (a likely save); out in the open net it's blue (a likely goal)
  { Skater *u = SK->user; Puck &P = SK->puck;
    if (u && P.owner == u && (SK->rs.dn || (QO.shotB && SK->rs.aim)) && SK->phase == PH_PLAY && skInZone(u)) { Pt T = skAimTarget(u); double o = skShotOpen(u, T.y);
      Col c = o > 0 ? hex("#3b5bff") : o == 0 ? hex("#ff5c7a") : hex("#94a3b8"); double z = .45 * PZ * VZ, r = .95, x = T.x - tdir(u->team) * .2;
      if (g_natW.on) { NatFx &F = g_natW.fx; F.tgt = true; F.tg[0] = (float)x; F.tg[1] = (float)T.y; F.tg[2] = (float)z; F.tgK = o > 0 ? 1 : o == 0 ? 0 : -1; }
      else { objAt(x, T.y, z);
      bool kk = g_keep; g_keep = true;
      for (int i = 0; i < 16; i++) { double a0 = i * PI / 8, a1 = (i + 1) * PI / 8; tube({x, T.y + std::cos(a0) * r, z + std::sin(a0) * r}, {x, T.y + std::cos(a1) * r, z + std::sin(a1) * r}, .11, .11, c, 4, false); }
      blob(frameAt(x, T.y, z, 0), {0, 0, 0}, {.18, .18, .18}, c, 3, 6); g_keep = kk; } } }
  { double fx, fy, R, Rt, hb, rg;   // the faceoff rings: painted on the ice (over the logo), so the players stand on them
    if (skFoRings(fx, fy, R, Rt, hb, rg) && g_natW.on) { NatFx &F = g_natW.fx; F.fo = true; double v[6] = {fx, fy, R, Rt, hb, rg}; for (int i = 0; i < 6; i++) F.foR[i] = (float)v[i]; }
    else if (skFoRings(fx, fy, R, Rt, hb, rg)) { iceArc(fx, fy, 0, R, 0, 2 * PI, rgba(220, 38, 38, .55), 40, .036); iceArc(fx, fy, R, R + .25, 0, 2 * PI, rgba(8, 12, 24, .45), 40, .036);
      iceArc(fx, fy, std::max(0.0, Rt - hb), Rt + hb, 0, 2 * PI, rgba(37, 99, 235, .92), 32, .04); iceArc(fx, fy, std::max(0.0, rg - .38), rg + .38, 0, 2 * PI, rgba(8, 12, 24, .5), 40, .042);
      iceArc(fx, fy, std::max(0.0, rg - .26), rg + .26, 0, 2 * PI, hex("#22c55e"), 40, .044); iceArc(fx, fy, 0, .3, 0, 2 * PI, rgba(255, 255, 255, .9), 10, .046); } }
  if (!g_natW.on) drawPuck3();   // (the Godot app: its own puck, where the arena's record says)
  g_refl = false;
#ifdef HOST_BUILD
  static const bool noFx = getenv("CHL_NOFX") != nullptr; if (!noFx)
#endif
  if (g_natW.on) { NatFx &F = g_natW.fx;   // (the Godot app: its own lamps, flashes and vignette - nat_fx.gd, broadcast.gd; the snow as points)
    if (SK->phase == PH_GOAL && SK->hasNetIn) F.lamp = SK->netIn.gx < RK.L / 2 ? 0 : 1;
    drawSpray3(); }
  else if (g_gpu) { drawGoalLamps(); drawCrowdFlashes(); drawSpray3(); drawVignette(); }
  LAP();
  if (g_gpu) flushGPU(); else flushQ();
#ifdef HOST_BUILD
  LAP(); if (prof && ++frames % 300 == 0) { const char *nm[] = {"arena", "iceaids", "boards", "nets", "goalies", "skaters", "puck/aim", "flush"};
    fprintf(stderr, "PROF ms/frame:"); for (int i = 0; i < 8; i++) fprintf(stderr, " %s %.3f", nm[i], acc[i] / 300); fprintf(stderr, " | tris solid %d ice %d refl %d alpha %d\n", tri[0] / 300, tri[1] / 300, tri[2] / 300, tri[3] / 300);
    for (double &x : acc) x = 0; for (int &x : tri) x = 0; }
#endif
  // the NHL aim cone: from the puck to where the held shot is going, as wide as the shooter's accuracy allows,
  // BLUE where it would find open net, PINK where his body is in the way (traced against the goalie's real body)
  { Skater *u = SK->user; Puck &P = SK->puck;
    if (u && P.owner == u && (SK->rs.dn || (QO.shotB && SK->rs.aim)) && SK->phase == PH_PLAY) { Pt T = skAimTarget(u); bool zone = skInZone(u);
      double dx = T.x - P.x, dy = T.y - P.y, L = hyp(dx, dy);
      if (L > 2 && g_natW.on) { NatFx &F = g_natW.fx; double nx = -dy / L, ny = dx / L, w = std::max(.6, L * std::tan(skAimSpread(u))); (void)nx;   // (the Godot app: painted on the ice)
        F.aim = true; F.aimP[0] = (float)P.x; F.aimP[1] = (float)P.y; F.aimT[0] = (float)T.x; F.aimT[1] = (float)T.y; F.aimW = (float)w; F.aimZone = zone ? 1 : 0;
        for (int i = 0; i < 14; i++) { double s0 = -1 + 2.0 * i / 14, s1 = -1 + 2.0 * (i + 1) / 14, ym = T.y + ny * w * (s0 + s1) / 2; F.aimO[i] = (float)(zone ? skShotOpen(u, ym) : 1); } }
      else if (L > 2) { double nx = -dy / L, ny = dx / L, w = std::max(.6, L * std::tan(skAimSpread(u))); const int N = 14; Pt a = sk3Proj(P.x, P.y, .05);
        ctx.alpha(.45);
        for (int i = 0; i < N; i++) { double s0 = -1 + 2.0 * i / N, s1 = -1 + 2.0 * (i + 1) / N, ym = T.y + ny * w * (s0 + s1) / 2;
          double o = zone ? skShotOpen(u, ym) : 1; ctx.fill(!zone ? hex("#facc15") : o > 0 ? hex("#5b6cff") : o == 0 ? hex("#ff8fa3") : hex("#94a3b8"));
          Pt b = sk3Proj(T.x + nx * w * s0, T.y + ny * w * s0, .05), c = sk3Proj(T.x + nx * w * s1, T.y + ny * w * s1, .05); ctx.quad(a.x, a.y, b.x, b.y, c.x, c.y, c.x, c.y); }
        ctx.alpha(1); } } }
  // a goal: the red light over the net
  if (!g_gpu && SK->phase == PH_GOAL && SK->hasNetIn) { double gx = SK->netIn.gx; Pt q = sk3Proj(gx < RK.L / 2 ? RK.gl - RK.netD * 1.3 : RK.L - RK.gl + RK.netD * 1.3, RK.cy, (PZ + .2) * VZ + 2.5); double k = .5 + .5 * std::sin(now() / 90), r = .012 * U;
    ctx.alpha(.3 + .35 * k); ctx.fill("#ff2d2d"); ctx.disc(q.x, q.y, r * (2.2 + k)); ctx.alpha(1); ctx.fill(k > .5 ? "#ff6b6b" : "#dc2626"); ctx.fillRect(q.x - r, q.y - r * .8, r * 2, r * 1.6); }
}
#ifdef HOST_BUILD
void skGoalieDbg(Goalie &g, char *buf, int n) {   // test builds: where his hands are (lateral offset from him, physics height)
  GBody B; gBody(g, g.team & 1, B);
  snprintf(buf, n, "glove %.2f,%.2f blocker %.2f,%.2f head %.2f,%.2f low %.2f drop %.2f useHand %d useG %d aty %.2f atz %.2f k %.2f",
    B.gH.y - g.y, B.gH.z / VZ, B.bH.y - g.y, B.bH.z / VZ, B.hc.y - g.y, B.hc.z / VZ, B.low, B.drop, (int)B.useHand, (int)B.useG, B.aty, B.atz, B.k);
  { V3 pc = B.gm.ap({.28 * B.s, .12 * B.s, .22 * B.s}); double d = g.team == 0 ? 1 : -1; int a1 = skGoalieTouch(g, pc.x, pc.y, pc.z / VZ, PUCK_R, nullptr, nullptr);
    int a2 = skGoalieTouch(g, g.x + d * 1.9, g.y + g.aimY, g.aimZ / 1.7, PUCK_R, nullptr, nullptr);
    double gx = (B.gH.x - g.x) * d; int L = (int)strlen(buf); snprintf(buf + L, n - L, " | probe pocket %d aim %d gloveX %.2f pocketX %.2f", a1, a2, gx, (pc.x - g.x) * d); }
}
#endif

// ---------------------------------------------------------------- card portraits (Ultimate Franchise)
// The real 3D player - same model, kit and texture as on the ice - posed, lit and projected flat for a card. Each
// triangle keeps its lit colour times the texture under each corner (sampled from a small CPU copy of the people's
// atlas), sorted far to near, so the 2D card renderer can draw (and cache) it like any other shape.
static std::vector<unsigned char> g_ptex; static int g_ptW = 0, g_ptH = 0;
static void portTexInit() {
  if (g_ptW) return; g_ptW = -1; std::vector<unsigned char> a((size_t)TEXP_W * TEXP_H * 4); uLongf len = (uLongf)a.size();
  if (uncompress(a.data(), &len, TEXP_Z, TEXP_Z_LEN) != Z_OK) return;
  const int k = 4, w = TEXP_W / k, h = TEXP_H / k; g_ptex.assign((size_t)w * h * 4, 255);
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float acc[4] = {0, 0, 0, 0};
    for (int j = 0; j < k; j++) for (int i = 0; i < k; i++) { const unsigned char *q = &a[((size_t)(y * k + j) * TEXP_W + x * k + i) * 4]; float al = q[3] + 1; acc[0] += q[0] * al; acc[1] += q[1] * al; acc[2] += q[2] * al; acc[3] += al; }
    unsigned char *o = &g_ptex[((size_t)y * w + x) * 4]; for (int c = 0; c < 3; c++) o[c] = (unsigned char)(acc[c] / acc[3]); }
  g_ptW = w; g_ptH = h;
}
static uint32_t portShade(uint32_t c, float u, float v) {
  float r = (c & 255) / 255.f, g = (c >> 8 & 255) / 255.f, b = (c >> 16 & 255) / 255.f;
  if (g_ptW > 0 && u >= 0 && v >= 0 && u <= 1 && v <= 1) { int x = std::min(g_ptW - 1, (int)(u * g_ptW)), y = std::min(g_ptH - 1, (int)(v * g_ptH)); const unsigned char *t = &g_ptex[((size_t)y * g_ptW + x) * 4]; r *= t[0] / 255.f; g *= t[1] / 255.f; b *= t[2] / 255.f; }
  auto q = [](float f) { return (uint32_t)std::max(0.f, std::min(255.f, std::pow(f, .85f) * 290.f)); };   // (a touch brighter: a card is lit for the photo)
  return 0xff000000u | q(b) << 16 | q(g) << 8 | q(r);
}
float g_portGround = 0;
// a portrait's kit: the jersey and its stripe; pants, helmet and gloves as on the ice (the club's dark colour if it has one)
static Kit portKit(Col jersey, Col stripe, Col skin, int style = -1) {
  Kit K; double lj = lum(jersey); K.jersey = jersey; K.stripe = stripe; Col pal[4]; const bool hasPal = teamPalByCols(jersey, stripe, pal); K.trim = kitTrim(jersey, stripe, hasPal ? pal : nullptr);
  Col dk = lj > .78 ? shade(stripe, -.3) : shade(jersey, -.1); if (hasPal) { double best = .2; for (int i = 0; i < 4; i++) { double l = lum(pal[i]); if (l < best) { best = l; dk = pal[i]; } } }
  if (lum(dk) < .06) dk = hex("#15181f");
  K.pants = dk; K.helm = shade(dk, .06); K.skin = skin; K.sock = jersey; K.glove = dk; K.num = lj > .6 ? hex("#16202e") : hex("#f8fafc");
  if (style < 0) { uint32_t h = (uint32_t)(jersey.r * 7 + jersey.g * 13 + stripe.b * 29 + stripe.r * 3); style = (int)(h % NSTYLES); }
  kitDesign(K, style); return K;
}
void sk3Portrait(std::vector<PortTri> &out, Col jersey, Col stripe, Col skin, bool goalie, int pose, bool rightShot, const std::string &nm, float turn) {
  out.clear(); portTexInit();
  Kit K = portKit(jersey, stripe, skin);
  for (auto &b : GB) b.clear();
  double yaw = PI * .5 + turn;   // facing the camera, turned a little
  // the camera: in front of him, a little low (heroic), looking at his chest (culling and the near plane go by it)
  double ca = goalie ? turn * .6 : yaw; V3 e = {(float)(std::cos(ca) * 15), (float)(std::sin(ca) * 15), 2.4f}, t = {0, 0, 2.6f}, f = norm(t - e), r = norm(cross({0, 0, 1}, f)), u = cross(f, r);
  { V3 d0 = V3{0, 0, 0} - e; g_portGround = (float)(-dot(d0, u) / dot(d0, f)); }
  auto C3s = C3; bool gg = g_gpu, gt = g_tex; C3.e = e; C3.f = f; C3.r = r; C3.u = u; g_gpu = true; g_tex = true;
  bool pr = g_portrait, rf = g_refl; int bf = g_buf; double ld = g_lod; g_portrait = true; g_refl = false; g_buf = 3; g_lod = 1; g_kitOv = &K;
  if (goalie) { Goalie g; g.x = 0; g.y = 0; g.face = 0; g.out = false;
    static const Pose GPOSE[4] = {GP_NONE, GP_LO, GP_HI, GP_DIVE};
    int pp = pose % 4; if (pp) { g.hasAn = true; g.an.p = GPOSE[pp]; g.an.s = (pose / 4) % 2 ? 1 : -1; g.an.t = .3; g.an.i = .2; g.an.h = 5; g.an.o = .3; }
    drawGoalie3(g, 0); }
  else { Skater p; p.team = 0; p.x = 0; p.y = 0; p.ang = yaw; p.nm = nm; p.sh = rightShot ? 'R' : 'L'; p.skin = skin; { Look L = lookOf(nm); p.face = L.face; p.hair = L.hair; p.hairC = L.hairC; p.brow = L.brow; p.build = L.build; p.expr = L.expr; p.eye = L.eye; p.eyeC = L.eyeC; p.her = L.her; p.herW = L.herW; }
    switch (pose % 5) { case 0: p.vx = std::cos(yaw) * 26; p.vy = std::sin(yaw) * 26; p.ph = 1.2; break;   // flying up the ice
      case 1: p.wind = .85; p.windT = .6; break;                                                       // loading up a slapper
      case 2: p.vx = std::cos(yaw) * 18; p.vy = std::sin(yaw) * 18; p.ph = 3.0; p.dash = .3; break;    // the first explosive strides
      case 3: p.pokeA = .14; p.vx = std::cos(yaw) * 6; p.vy = std::sin(yaw) * 6; break;                // reaching out with the stick
      default: p.vx = std::cos(yaw) * 12; p.vy = std::sin(yaw) * 12; p.ph = 5.0; break; }              // gliding, head up
    drawSkater3(&p); }
  g_portrait = pr; g_refl = rf; g_buf = bf; g_lod = ld; g_kitOv = nullptr; C3 = C3s; g_gpu = gg; g_tex = gt;
  for (int src : {3, 4}) { const auto &G = GB[src];
    for (size_t i = 0; i + 2 < G.size(); i += 3) { PortTri pt; float zs = 0; bool ok = true;
      for (int k = 0; k < 3; k++) { const V3c &q = G[i + k]; V3 d = V3{q.x, q.y, q.z} - e; double cz = dot(d, f); if (cz < .5) { ok = false; break; }
        pt.x[k] = (float)(dot(d, r) / cz); pt.y[k] = (float)(-dot(d, u) / cz); zs += (float)cz; pt.c[k] = portShade(q.c, q.u, q.v); }
      if (!ok) continue; pt.z = zs / 3; out.push_back(pt); } }
  for (auto &b : GB) b.clear();
  std::sort(out.begin(), out.end(), [](const PortTri &a, const PortTri &b) { return a.z > b.z; });
}

// THE MAIN MENU'S HERO, for the Godot app: him (or a goalie) on the ice at centre, in his kit, cycling through the
// portrait's poses and turning slowly (as hero3D), the camera low in front of him and aimed a little to his right
// so he stands at the right of the picture, over the menu. The arena round him is Godot's (natives.gd, as a game's:
// the crowd in his colours, the puck put away); kind 3 says he's what the camera's on (the stands behind him soft).
// (a still of him or a goalie in the portrait's poses, written into g_natW: at, his spot on the ice; ca the way the
// camera looks at him from, dist how far, aim what it looks at (from his feet), shift how far to his right it aims)
static void natStill(const HeroSpec &hs, int pose, float turn, double hx, double hy, double dist, double ez, double az, double shift) {
  const bool goalie = hs.goalie;
  Kit K = portKit(hs.j, hs.s, hs.skin); g_natW.clear(); g_natW.on = true;
  double yaw = PI * .5 + turn, ca = goalie ? turn * .6 : yaw;
  const V3 H0 = {(float)hx, (float)hy, 0};
  V3 e = H0 + V3{(float)(std::cos(ca) * dist), (float)(std::sin(ca) * dist), (float)ez}, tg = H0 + V3{0, 0, (float)az};
  if (shift != 0) { V3 f0 = norm(tg - e), r0 = norm(cross({0, 0, 1}, f0)); tg = tg - r0 * shift; }
  auto C3s = C3; bool gg = g_gpu, gt = g_tex, pr = g_portrait, rf = g_refl; int bf = g_buf; double ld = g_lod;
  C3.e = e; C3.f = norm(tg - e); C3.r = norm(cross({0, 0, 1}, C3.f)); C3.u = cross(C3.f, C3.r); C3.F = W * 1.02; C3.sx = W / 2; C3.sy = H * .5;
  g_gpu = true; g_tex = true; g_portrait = true; g_natPort = true; g_refl = false; g_buf = 3; g_lod = 1; g_kitOv = &K;
  GeoMark m0 = geoMark(); size_t ga0 = GA.size();
  if (goalie) { Goalie g; g.x = hx; g.y = hy; g.face = 0; g.out = false; g.team = 0;
    static const Pose GPOSE[4] = {GP_NONE, GP_LO, GP_HI, GP_DIVE};
    int pp = pose % 4; if (pp) { g.hasAn = true; g.an.p = GPOSE[pp]; g.an.s = (pose / 4) % 2 ? 1 : -1; g.an.t = .3; g.an.i = .2; g.an.h = 5; g.an.o = .3; }
    drawGoalie3(g, 0); }
  else { Skater p; p.team = 0; p.x = hx; p.y = hy; p.ang = yaw; p.nm = hs.nm; p.sh = hs.right ? 'R' : 'L'; p.skin = hs.skin; p.num = hs.num >= 0 ? hs.num : -1;
    { Look L = lookOf(hs.nm); p.face = L.face; p.hair = L.hair; p.hairC = L.hairC; p.brow = L.brow; p.build = L.build; p.expr = L.expr; p.eye = L.eye; p.eyeC = L.eyeC; p.her = L.her; p.herW = L.herW; }
    switch (pose % 5) { case 0: p.vx = std::cos(yaw) * 26; p.vy = std::sin(yaw) * 26; p.ph = 1.2; break;
      case 1: p.wind = .85; p.windT = .6; break;
      case 2: p.vx = std::cos(yaw) * 18; p.vy = std::sin(yaw) * 18; p.ph = 3.0; p.dash = .3; break;
      case 3: p.pokeA = .14; p.vx = std::cos(yaw) * 6; p.vy = std::sin(yaw) * 6; break;
      default: p.vx = std::cos(yaw) * 12; p.vy = std::sin(yaw) * 12; p.ph = 5.0; break; }
    drawSkater3(&p); }
  for (int i = 0; i < 6; i++) GB[i].resize(m0.b[i]); GA.resize(std::min(GA.size(), ga0));   // (his mesh isn't wanted: Godot has its own)
  for (NatSk &n : g_natW.sk) n.kind = 3;
  g_half = norm(LIGHT - C3.f); float M[16]; clipMatrix(M); memcpy(g_natW.m16, M, sizeof M); natV(g_natW.camF, C3.f); natV(g_natW.half, g_half);
  NatArena &A = g_natW.ar; natV(A.eye, C3.e); A.puck[0] = (float)hx; A.puck[1] = (float)hy; A.puck[2] = -40;
  natC(A.home, hs.j); natC(A.homeS, hs.s); natC(A.away, hs.j); natC(A.awayS, hs.s); A.phase = 3; A.cel = -1; A.empty = 0; A.homeTi = 0;
  snprintf(A.hn, sizeof A.hn, "CHL 2026"); snprintf(A.an, sizeof A.an, "CHL 2026");
  { static std::map<std::string, std::pair<std::shared_ptr<const std::vector<uint8_t>>, uint32_t>> cache; static uint32_t id = 1000;   // (the crest on his chest: his club's)
    const std::string tk = hs.team.empty() ? std::string("CHL") : hs.team, k = tk + "|" + colHex(hs.j) + colHex(hs.s);
    auto it = cache.find(k); if (it == cache.end()) { if (cache.size() > 64) cache.clear(); it = cache.emplace(k, std::make_pair(natCrestPx(tk, hs.j, hs.s, K.jersey), ++id)).first; }
    g_natW.crest[0] = g_natW.crest[1] = it->second.first; g_natW.crestId[0] = g_natW.crestId[1] = it->second.second; }
  g_portrait = pr; g_natPort = false; g_refl = rf; g_buf = bf; g_lod = ld; g_kitOv = nullptr; C3 = C3s; g_gpu = gg; g_tex = gt;
}
void sk3HeroNat(const HeroSpec &hs, double t) {
  const int pose = hs.goalie ? ((int)(t / 7) % 2) : (int)(t / 6) % 5; const float turn = (float)(std::sin(t * .45) * .55);   // (a goalie: his stance or the butterfly, no dives)
  if (hs.goalie) natStill(hs, pose, turn, RK.L / 2, RK.cy, 27, 3.4, 2.4, 5.2);   // (a goalie's bigger and wider: further back)
  else natStill(hs, pose, turn, RK.L / 2, RK.cy, 19, 2.6, 1.75, 3.6);   // (aimed to his right and below him: he stands at the right of the picture, over the band)
}
// a still of a player for a card or a panel (the Godot app's portrait studio: scripts/gui/studio.gd): him at the
// origin in the portrait's pose, written into out as a game's players are (the camera's way in out.camF)
void sk3PortraitNat(NatWorld &out, const HeroSpec &hs, int pose, float turn) {
  NatWorld keep; std::swap(keep, g_natW);
  natStill(hs, pose, turn, 0, 0, 15, 2.4, 2.6, 0);
  std::swap(out, g_natW); std::swap(keep, g_natW);
}

// Be a Pro's player screen: the whole skater, in full kit and his own look, standing at ease (t: the idle's clock,
// seconds), turned yaw from facing the camera; hgt: how tall he stands on screen, his skates at (cx, by)
static const Kit *g_prevKit = nullptr;   // (sk3TeamPreview: a club's kit for the preview, not your sweater)
#ifdef HOST_BUILD
#include "data.h"
#include "league.h"
// (tools: every club's kits - home and away - as JSON, for the Godot build's sweaters: CHL2026-Godot/data/kits.json)
void sk3KitDump(FILE *o) {
  auto C = [&](Col c) { fprintf(o, "[%d,%d,%d]", (int)std::lround(c.r), (int)std::lround(c.g), (int)std::lround(c.b)); };
  fprintf(o, "{\n");
  for (int t = 0; t < 2 * NT; t++) { const TeamDef &T = teamDef(t);
    fprintf(o, "%s\"%s\": {\"city\": \"%s\", \"name\": \"%s\", \"ahl\": %s", t ? ",\n" : "", T.ab.c_str(), T.city.c_str(), T.n.c_str(), t >= NT ? "true" : "false");
    for (int aw = 0; aw < 2; aw++) { const Kit K = kitFor(T.ab, hex(T.col.c_str()), hex(T.st.c_str()), aw == 1);
      fprintf(o, ", \"%s\": {\"style\": %d, \"mc\": [", aw ? "away" : "home", K.style); for (int i = 0; i < 31; i++) { if (i) fprintf(o, ","); C(K.mc[i]); }
      fprintf(o, "]"); const char *nm[] = {"jersey", "stripe", "trim", "pants", "helm", "sock", "glove", "num", "numSh", "collar", "vneck", "lace"}; const Col cs[] = {K.jersey, K.stripe, K.trim, K.pants, K.helm, K.sock, K.glove, K.num, K.numSh, K.collar, K.vneck, K.lace};
      for (int i = 0; i < 12; i++) { fprintf(o, ", \"%s\": ", nm[i]); C(cs[i]); }
      // the goalie in this sweater (drawGoalie3, bodyGoalie): his gear's colours, his body's 25 parts, his stick, his
      // mask (always painted in the club's home colours)
      { const Col acc = lum(K.jersey) > .82 ? K.stripe : K.jersey, acc2 = lum(K.stripe) > .82 ? shade(K.jersey, -.3) : K.stripe, pants = K.pants, pantsS = shade(pants, -.25);
        const Col sleeve2 = lum(K.stripe) > .8 ? hex("#f8fafc") : K.stripe, lining = shade(K.jersey, -.42);
        Col MC[25] = {K.jersey, K.stripe, sleeve2, pants, pants, lining, K.yoke, K.collar, pantsS, K.yedge, K.mc[13], K.forearm, K.cuff};
        for (int i = 0; i < 6; i++) { MC[13 + i] = K.mc[14 + i]; MC[19 + i] = K.mc[20 + i]; }
        const uint32_t h = kitHash(T.ab); const bool dark = (h >> 5) & 1; const Kit H = kitFor(T.ab, hex(T.col.c_str()), hex(T.st.c_str()), false);
        Col ma = H.jersey, mb = H.stripe; if (lum(ma) > .8) { ma = H.stripe; mb = H.trim; }
        if (!kitApart(mb, ma)) mb = kitApart(H.trim, ma) ? H.trim : shade(ma, lum(ma) > .5 ? -.4 : .4);
        Col ml = lum(ma) < .55 ? hex("#f4f6f9") : hex("#151a22"); if (!kitApart(ml, mb)) ml = lum(mb) > .5 ? hex("#151a22") : hex("#f4f6f9");
        const Col mcage = lum(ma) < .35 && ((h >> 17) & 1) ? hex("#1d2026") : hex("#e9edf2");
        fprintf(o, ", \"goalie\": {\"mstyle\": %d, \"gmc\": [", (int)((h >> 13) % 4)); for (int i = 0; i < 25; i++) { if (i) fprintf(o, ","); C(MC[i]); } fprintf(o, "]");
        const char *gn[] = {"acc", "acc2", "lin", "pantsS", "stk", "gfx", "ma", "mb", "mline", "mbase", "mcage"};
        const Col gc[] = {acc, acc2, shade(acc, -.4), pantsS, dark ? hex("#1a1d23") : hex("#eef2f6"), dark ? hex("#e5e7eb") : hex("#1b1f27"), ma, mb, ml, hex("#eef1f5"), mcage};
        for (int i = 0; i < 11; i++) { fprintf(o, ", \"%s\": ", gn[i]); C(gc[i]); } fprintf(o, "}"); }
      fprintf(o, "}"); }
    fprintf(o, "}"); }
  fprintf(o, "\n}\n"); }
#endif
void sk3SkaterPreview(double cx, double by, double hgt, const Look &L, Col jersey, Col stripe, int num, const std::string &nm, bool rightShot, float yaw, double t, const float *clip) {
  texInit(); portTexInit();
  auto C3s = C3; bool gg = g_gpu, gt = g_tex, pr = g_portrait, rf = g_refl; int bf = g_buf; double ld = g_lod;
  const double D = 26, top = 6.9;   // (he stands about 6.6 ft in his skates and helmet)
  V3 e = {(float)D, 0, 3.7f}, tg = {0, 0, 3.2f}, f = norm(tg - e), r = norm(cross({0, 0, 1}, f)), u = cross(f, r);
  C3.e = e; C3.f = f; C3.r = r; C3.u = u; C3.F = hgt * D / top;
  { V3 d0 = V3{0, 0, 0} - e; double cz = dot(d0, f); C3.sx = cx; C3.sy = by + dot(d0, u) / cz * C3.F; }   // (his skates on by)
  bool gpu = plat_gpu3d(); g_gpu = true; g_tex = true; g_portrait = true; g_refl = false; g_buf = 3; g_lod = 1;
  for (auto &b : GB) b.clear(); GA.clear(); GL_HEAD.clear(); GL_HEADO.clear();
  Col skin = skinTone(L.skin); Kit K = g_prevKit ? *g_prevKit : portKit(jersey, stripe, skin, 1); K.skin = skin; g_kitOv = &K;   // (your sweater: the yoke cut)
  Skater p; p.team = 0; p.x = 0; p.y = 0; p.ang = yaw; p.nm = nm; p.sh = rightShot ? 'R' : 'L'; p.skin = skin; p.num = num;
  p.face = L.face; p.hair = L.hair; p.hairC = L.hairC; p.brow = L.brow; p.build = L.build; p.expr = L.expr; p.eye = L.eye; p.eyeC = L.eyeC; p.her = L.her; p.herW = L.herW;
  double it0 = g_idleT; g_idleT = t; g_prevBody = true; drawSkater3(&p); g_prevBody = false; g_idleT = it0; g_kitOv = nullptr;
  GB[5].clear();   // (no ice under him here)
  if (gpu) { ctx.flush(); float M[16]; clipMatrix(M); int tp = 1 + g_plod; if (clip) plat_clip3d(clip[0], clip[1], clip[2], clip[3]);
    for (int b : {0, 2}) if (!GB[b].empty()) plat_draw3d(M, GB[b].data(), (int)GB[b].size(), 0, 0);
    if (!GB[3].empty()) plat_draw3d(M, GB[3].data(), (int)GB[3].size(), 0, tp);
    if (!GL_HEAD.empty()) plat_draw3d(M, GL_HEAD.data(), (int)GL_HEAD.size(), 0, HEAD_TEX);
    if (!GB[1].empty()) plat_draw3d(M, GB[1].data(), (int)GB[1].size(), 1, 0);
    if (!GB[4].empty()) plat_draw3d(M, GB[4].data(), (int)GB[4].size(), 1, tp);
    if (!GL_HEADO.empty()) plat_draw3d(M, GL_HEADO.data(), (int)GL_HEADO.size(), 1, HEAD_OVER);
    if (!GA.empty()) { std::sort(GA.begin(), GA.end(), [](const ATri &a, const ATri &b) { return a.d > b.d; });
      std::vector<V3c> v; for (auto &a : GA) for (int i = 0; i < 3; i++) v.push_back(a.v[i]); plat_draw3d(M, v.data(), (int)v.size(), 2, 0); }
    for (int k = 0; k < 2; k++) if (!GL_LOGO[k].empty()) plat_draw3d(M, GL_LOGO[k].data(), (int)GL_LOGO[k].size(), 2, 4 + k);
    if (clip) plat_clip3d(0, 0, 0, 0); }
  else { struct PT { float x[3], y[3], z; uint32_t c[3]; }; std::vector<PT> out;
    for (int src : {3, 4}) { const auto &G = GB[src];
      for (size_t i = 0; i + 2 < G.size(); i += 3) { PT pt; float zs = 0; bool ok = true;
        for (int k = 0; k < 3; k++) { const V3c &q = G[i + k]; V3 d = V3{q.x, q.y, q.z} - e; double cz = dot(d, f); if (cz < .5) { ok = false; break; }
          pt.x[k] = (float)(C3.sx + dot(d, r) / cz * C3.F); pt.y[k] = (float)(C3.sy - dot(d, u) / cz * C3.F); zs += (float)cz; pt.c[k] = portShade(q.c, q.u, q.v); }
        if (ok) { pt.z = zs / 3; out.push_back(pt); } } }
    std::sort(out.begin(), out.end(), [](const PT &a, const PT &b) { return a.z > b.z; });
    for (auto &q : out) ctx.rawTri3(q.x[0], q.y[0], q.c[0], q.x[1], q.y[1], q.c[1], q.x[2], q.y[2], q.c[2]); }
  for (auto &b : GB) b.clear(); GA.clear(); GL_HEAD.clear(); GL_HEADO.clear(); for (int k = 0; k < 2; k++) { GL_LOGO[k].clear(); GL_ICELOGO[k].clear(); } GL_ADD.clear(); GL_POST.clear();
  g_portrait = pr; g_refl = rf; g_buf = bf; g_lod = ld; C3 = C3s; g_gpu = gg; g_tex = gt;
}

// a club's skater, standing at ease in its home or road sweater (tests: every club's kit side by side). Returns its style's name
const char *sk3TeamPreview(double cx, double by, double hgt, const std::string &ab, bool away, float yaw, int num, double t) {
  Col pal[4]; if (!teamPal(ab, pal)) return "";
  Kit K = kitFor(ab, pal[0], pal[1], away); g_prevKit = &K;
  Look L; L.face = (int)(kitHash(ab) % 6); L.skin = (int)(kitHash(ab) >> 4) % 4;
  sk3SkaterPreview(cx, by, hgt, L, K.jersey, K.stripe, num, ab, (kitHash(ab) >> 7) & 1, yaw, t, nullptr); g_prevKit = nullptr;
  return STYLES[K.style].nm; }

// the Be a Pro creator's bust: his head (the full face picture, hair, no helmet unless asked) on a jersey's shoulders,
// turning on a stand. Drawn straight to the GPU over the 2D under it (the vita build); elsewhere sorted and drawn in 2D
uint32_t g_previewShape = 0;   // (tests: a player's build for the preview head; 0 the plain one)
void sk3HeadPreview(double cx, double cy, double hgt, const Look &L, float yaw, bool helmet, Col jersey, const float *clip) {
  texInit(); portTexInit();
  auto C3s = C3; bool gg = g_gpu, gt = g_tex, pr = g_portrait; int bf = g_buf; double ld = g_lod;
  const double H = HEADH, D = 9; V3 e = {(float)D, 0, (float)(.4 * H)}, t = {0, 0, (float)(.22 * H)}, f = norm(t - e), r = norm(cross({0, 0, 1}, f)), u = cross(f, r);
  C3.e = e; C3.f = f; C3.r = r; C3.u = u; C3.F = hgt * D / (2.05 * H); C3.sx = cx; C3.sy = cy;
  bool gpu = plat_gpu3d(); g_gpu = true; g_tex = true; g_portrait = true; g_buf = 3; g_lod = 1;
  for (auto &b : GB) b.clear(); GA.clear(); GL_HEAD.clear(); GL_HEADO.clear();
  Col skin = skinTone(L.skin); M3 hf = frameAt(0, 0, 0, yaw);
  { M3 tor = frameAt(0, 0, -1.14 * H, yaw); float g0 = g_gloss; g_gloss = .15f;   // the shoulders and the top of the chest, in his jersey
    const Kit KB = portKit(jersey, hex("#ffffff"), hex("#e0a878"), 1);   // (the creator's sweater, as on the next screen: his shoulders are its yoke)
    blob(tor, {-.05 * H, 0, .74 * H}, {.36 * H, .9 * H, .34 * H}, KB.yoke, 6, 14, .7f);
    blob(tor, {.0, 0, 1.04 * H}, {.2 * H, .25 * H, .07 * H}, shade(KB.collar, -.3), 4, 10); g_gloss = g0; }
  g_hl = HeadLook(); g_hl.face = L.face; g_hl.hair = L.hair; g_hl.brow = L.brow; g_hl.build = L.build; g_hl.expr = L.expr; g_hl.eye = L.eye; g_hl.eyeC = L.eyeC; g_hl.her = L.her; g_hl.herW = L.herW; g_hl.hc = hairCol(L.hairC); g_hl.noHelm = !helmet; g_hl.hiq = true; g_hl.shape = g_previewShape;
  Col hc = lum(jersey) > .78 ? hex("#f1f4f8") : shade(jersey, -.12);
  drawHead(hf, hf.ap({-.06 * H, 0, -.3 * H}), skin, 0, hc, jersey, jersey);
  g_hl = HeadLook();
  if (gpu) { ctx.flush(); float M[16]; clipMatrix(M); if (clip) plat_clip3d(clip[0], clip[1], clip[2], clip[3]);
    if (!GB[3].empty()) plat_draw3d(M, GB[3].data(), (int)GB[3].size(), 0, 1);
    if (!GL_HEAD.empty()) plat_draw3d(M, GL_HEAD.data(), (int)GL_HEAD.size(), 0, HEAD_TEX);
    if (!GB[4].empty()) plat_draw3d(M, GB[4].data(), (int)GB[4].size(), 1, 1);
    if (!GL_HEADO.empty()) plat_draw3d(M, GL_HEADO.data(), (int)GL_HEADO.size(), 1, HEAD_OVER);
    if (!GA.empty()) { std::vector<V3c> v; for (auto &a : GA) for (int i = 0; i < 3; i++) v.push_back(a.v[i]); plat_draw3d(M, v.data(), (int)v.size(), 2, -1); }
    if (clip) plat_clip3d(0, 0, 0, 0); }
  else { struct PT { float x[3], y[3], z; uint32_t c[3]; }; std::vector<PT> out;
    for (int src : {3, 4}) { const auto &G = GB[src];
      for (size_t i = 0; i + 2 < G.size(); i += 3) { PT pt; float zs = 0; bool ok = true;
        for (int k = 0; k < 3; k++) { const V3c &q = G[i + k]; V3 d = V3{q.x, q.y, q.z} - e; double cz = dot(d, f); if (cz < .5) { ok = false; break; }
          pt.x[k] = (float)(cx + dot(d, r) / cz * C3.F); pt.y[k] = (float)(cy - dot(d, u) / cz * C3.F); zs += (float)cz; pt.c[k] = portShade(q.c, q.u, q.v); }
        if (ok) { pt.z = zs / 3; out.push_back(pt); } } }
    std::sort(out.begin(), out.end(), [](const PT &a, const PT &b) { return a.z > b.z; });
    for (auto &q : out) ctx.rawTri3(q.x[0], q.y[0], q.c[0], q.x[1], q.y[1], q.c[1], q.x[2], q.y[2], q.c[2]); }
  for (auto &b : GB) b.clear(); GA.clear(); GL_HEAD.clear(); GL_HEADO.clear();
  g_portrait = pr; g_buf = bf; g_lod = ld; C3 = C3s; g_gpu = gg; g_tex = gt;
}
