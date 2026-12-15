// emblem.cpp - team emblems built from triangles (see emblem.h). Every NHL and AHL club gets an original symbol drawn
// for its city or region - a landmark, a local industry, a state emblem - on a badge, in the club's real colours.
// None of them is (or is meant to look like) a club's actual logo or mark.
#include "logos.h"
#include "emblem.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>

extern Canvas ctx;
namespace {
const double PI_ = 3.14159265358979;
// colour slots (emblem.h): the club's four colours, then light, dark, shadow
enum { J = 0, S = 1, T = 2, A = 3, L = 4, D = 5, SH = 6 };
struct V2 { double x, y; };
inline V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.y + b.y}; }
inline V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.y - b.y}; }
inline V2 operator*(V2 a, double k) { return {a.x * k, a.y * k}; }
inline double cr2(V2 a, V2 b) { return a.x * b.y - a.y * b.x; }
inline double len(V2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
typedef std::vector<V2> Poly;
// how finely curves are cut: 1 for menus and centre ice, less for the small crest on a jersey (drawn for every player)
double g_det = 1;
inline int dn(int n, int lo = 5) { return std::max(lo, (int)std::lround(n * g_det)); }

// ---- shapes (polygons, in the symbol's own space) ----
Poly circ(double cx, double cy, double r, int n = 28) { n = dn(n, 8); Poly p; for (int i = 0; i < n; i++) { double a = 2 * PI_ * i / n; p.push_back({cx + r * std::cos(a), cy + r * std::sin(a)}); } return p; }
Poly ell(double cx, double cy, double rx, double ry, double rot = 0, int n = 24) {
  n = dn(n, 7); Poly p; double c = std::cos(rot), s = std::sin(rot);
  for (int i = 0; i < n; i++) { double a = 2 * PI_ * i / n, x = rx * std::cos(a), y = ry * std::sin(a); p.push_back({cx + x * c - y * s, cy + x * s + y * c}); } return p; }
Poly rrect(double x0, double y0, double x1, double y1, double r = 0, int n = 4) {
  if (r <= 0) return {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
  r = std::min(r, std::min(x1 - x0, y1 - y0) * .5); n = dn(n, 1); Poly p; const double cx[4] = {x1 - r, x1 - r, x0 + r, x0 + r}, cy[4] = {y0 + r, y1 - r, y1 - r, y0 + r};
  for (int q = 0; q < 4; q++) for (int i = 0; i <= n; i++) { double a = -PI_ / 2 + q * PI_ / 2 + PI_ / 2 * i / n; p.push_back({cx[q] + r * std::cos(a), cy[q] + r * std::sin(a)}); }
  return p; }
Poly starP(double cx, double cy, double ro, double ri, int k, double rot = 0) { Poly p; for (int i = 0; i < 2 * k; i++) { double a = rot + PI_ / 2 + PI_ * i / k, r = i % 2 ? ri : ro; p.push_back({cx + r * std::cos(a), cy + r * std::sin(a)}); } return p; }
Poly sector(double cx, double cy, double r, double a0, double a1, int n = 16) { n = dn(n, 5); Poly p{{cx, cy}}; for (int i = 0; i <= n; i++) { double a = a0 + (a1 - a0) * i / n; p.push_back({cx + r * std::cos(a), cy + r * std::sin(a)}); } return p; }
// a half outline (from the top of the axis, down the right side, to the bottom of the axis) made whole
Poly mirror(const Poly &h) { Poly p = h; for (int i = (int)h.size() - 2; i >= 1; i--) p.push_back({-h[(size_t)i].x, h[(size_t)i].y}); return p; }
Poly mirrorX(Poly p) { for (auto &v : p) v.x = -v.x; std::reverse(p.begin(), p.end()); return p; }
Poly moved(Poly p, double dx, double dy) { for (auto &v : p) { v.x += dx; v.y += dy; } return p; }
// a leaf, petal, flame or blade: along a curve from a to b (bent sideways by bend, as a share of its length),
// w its half-width at the widest; tip: 0 pointed at both ends, 1 round at a (a frond from a stem), 2 even (a band),
// 3 even with a rounded end (a feather)
Poly leafP(V2 a, V2 b, double bend, double w, int tip = 0, int n = 12) {
  n = dn(n, 4);
  V2 d = b - a; double L = len(d); if (L < 1e-9) return {}; V2 nn = {-d.y / L, d.x / L}, c = (a + b) * .5 + nn * (bend * L);
  Poly l, r;
  for (int i = 0; i <= n; i++) { double t = (double)i / n; V2 p = a * ((1 - t) * (1 - t)) + c * (2 * t * (1 - t)) + b * (t * t), tg = (c - a) * (2 * (1 - t)) + (b - c) * (2 * t);
    double tl = len(tg); V2 nr = tl > 1e-9 ? V2{-tg.y / tl, tg.x / tl} : nn;
    double hw = tip == 3 ? w * std::sqrt(std::max(0.0, std::min(1.0, (1 - t) * 3.2))) * std::min(1.0, .6 + t * 3) : tip == 2 ? w : tip == 1 ? w * std::pow(std::max(0.0, 1 - t), .7) * std::min(1.0, .45 + t * 3) : w * std::pow(std::max(0.0, std::sin(PI_ * t)), .75);
    l.push_back(p + nr * hw); r.push_back(p - nr * hw); }
  Poly p = l; for (int i = (int)r.size() - 1; i >= 0; i--) p.push_back(r[(size_t)i]);
  return p; }
// a point on a quadratic curve
V2 qb(V2 a, V2 c, V2 b, double t) { return a * ((1 - t) * (1 - t)) + c * (2 * t * (1 - t)) + b * (t * t); }

// ---- the builder: polygons cut into triangles, under a transform ----
struct B {
  std::vector<ETri> t; unsigned char c = L; double m[6] = {1, 0, 0, 1, 0, 0}; std::vector<std::array<double, 6>> st;
  V2 X(V2 p) const { return {m[0] * p.x + m[1] * p.y + m[4], m[2] * p.x + m[3] * p.y + m[5]}; }
  void push() { std::array<double, 6> a; for (int i = 0; i < 6; i++) a[(size_t)i] = m[i]; st.push_back(a); }
  void pop() { if (st.empty()) return; for (int i = 0; i < 6; i++) m[i] = st.back()[(size_t)i]; st.pop_back(); }
  void tr(double x, double y) { m[4] += m[0] * x + m[1] * y; m[5] += m[2] * x + m[3] * y; }
  void rot(double a) { double c0 = std::cos(a), s0 = std::sin(a), n0 = m[0] * c0 + m[1] * s0, n1 = -m[0] * s0 + m[1] * c0, n2 = m[2] * c0 + m[3] * s0, n3 = -m[2] * s0 + m[3] * c0; m[0] = n0; m[1] = n1; m[2] = n2; m[3] = n3; }
  void sc(double sx, double sy) { m[0] *= sx; m[2] *= sx; m[1] *= sy; m[3] *= sy; }
  void tri(V2 a, V2 b, V2 d) { a = X(a); b = X(b); d = X(d); ETri e; e.x[0] = (float)a.x; e.y[0] = (float)a.y; e.x[1] = (float)b.x; e.y[1] = (float)b.y; e.x[2] = (float)d.x; e.y[2] = (float)d.y; e.c = c; t.push_back(e); }
  // any simple polygon (concave is fine): ear clipping
  void poly(const Poly &in) {
    Poly p; for (auto &v : in) if (p.empty() || len(v - p.back()) > 1e-6) p.push_back(v);
    while (p.size() > 2 && len(p.front() - p.back()) < 1e-6) p.pop_back();
    if (p.size() < 3) return; double ar = 0; for (size_t i = 0; i < p.size(); i++) ar += cr2(p[i], p[(i + 1) % p.size()]); if (ar < 0) std::reverse(p.begin(), p.end());
    std::vector<int> ix; for (int i = 0; i < (int)p.size(); i++) ix.push_back(i);
    auto inTri = [](V2 q, V2 a, V2 b, V2 d) { return cr2(b - a, q - a) > 1e-12 && cr2(d - b, q - b) > 1e-12 && cr2(a - d, q - d) > 1e-12; };
    int guard = 0;
    while (ix.size() > 3 && guard++ < 4000) {
      size_t n = ix.size(); bool cut = false;
      for (size_t i = 0; i < n; i++) { int a = ix[(i + n - 1) % n], b = ix[i], d = ix[(i + 1) % n]; V2 pa = p[(size_t)a], pb = p[(size_t)b], pd = p[(size_t)d];
        if (cr2(pb - pa, pd - pb) <= 1e-12) continue; bool in = false;
        for (int j : ix) if (j != a && j != b && j != d && inTri(p[(size_t)j], pa, pb, pd)) { in = true; break; }
        if (in) continue; tri(pa, pb, pd); ix.erase(ix.begin() + (long)i); cut = true; break; }
      if (!cut) { size_t best = 0; double bv = 1e9; for (size_t i = 0; i < n; i++) { double v = std::fabs(cr2(p[(size_t)ix[i]] - p[(size_t)ix[(i + n - 1) % n]], p[(size_t)ix[(i + 1) % n]] - p[(size_t)ix[i]])); if (v < bv) { bv = v; best = i; } }
        ix.erase(ix.begin() + (long)best); } }
    if (ix.size() == 3) tri(p[(size_t)ix[0]], p[(size_t)ix[1]], p[(size_t)ix[2]]); }
  void disc(double cx, double cy, double r, int n = 24) { poly(circ(cx, cy, r, n)); }
  void rect(double x0, double y0, double x1, double y1) { poly(rrect(x0, y0, x1, y1)); }
  void bar(double x0, double y0, double x1, double y1, double w) { V2 a{x0, y0}, b{x1, y1}, d = b - a; double l = len(d); if (l < 1e-9) return; V2 nn = V2{-d.y, d.x} * (w * .5 / l); poly({a + nn, b + nn, b - nn, a - nn}); }
  // a line through points, w wide (tapering to w1 at the end, if given)
  void band(const Poly &pts, double w, double w1 = -1) { if (w1 < 0) w1 = w; size_t n = pts.size(); if (n < 2) return;
    std::vector<V2> nr(n); for (size_t i = 0; i < n; i++) { V2 d = pts[std::min(n - 1, i + 1)] - pts[i ? i - 1 : 0]; double l = len(d); nr[i] = l > 1e-9 ? V2{-d.y / l, d.x / l} : V2{0, 1}; }
    for (size_t i = 0; i + 1 < n; i++) { double wa = (w + (w1 - w) * i / (n - 1)) * .5, wb = (w + (w1 - w) * (i + 1) / (n - 1)) * .5;
      poly({pts[i] + nr[i] * wa, pts[i + 1] + nr[i + 1] * wb, pts[i + 1] - nr[i + 1] * wb, pts[i] - nr[i] * wa}); } }
  // a ring (r0 to r1), or a piece of one from angle a0 to a1
  void ring(double cx, double cy, double r0, double r1, double a0 = 0, double a1 = 2 * PI_, int n = 28) {
    n = dn(n, std::max(3, (int)std::ceil((a1 - a0) / 1.2)));
    for (int i = 0; i < n; i++) { double u = a0 + (a1 - a0) * i / n, v = a0 + (a1 - a0) * (i + 1) / n;
      poly({{cx + r0 * std::cos(u), cy + r0 * std::sin(u)}, {cx + r1 * std::cos(u), cy + r1 * std::sin(u)}, {cx + r1 * std::cos(v), cy + r1 * std::sin(v)}, {cx + r0 * std::cos(v), cy + r0 * std::sin(v)}}); } }
  // rows of waves (water), between x0 and x1, from y down
  void waves(double x0, double x1, double y, int rows, double gap = .1, double w = .045, double amp = .03, double fr = 9) {
    for (int k = 0; k < rows; k++) { Poly pts; int n = dn(16, 6); double yy = y - k * gap, sh = k * .7; for (int i = 0; i <= n; i++) { double x = x0 + (x1 - x0) * i / n; pts.push_back({x, yy + amp * std::sin(x * fr + sh)}); } band(pts, w); } }
};

// ---- a team's emblem: which symbol, on which badge, in which of its colours ----
struct Def;
typedef void (*SymFn)(B &, const Def &);
enum Bdg { B_ROUND, B_SHIELD, B_HEX, B_DIAMOND, B_RSQ, B_PENTA, B_OCT, B_NBDG, B_NONE = B_NBDG };   // B_NONE: no badge, the symbol alone (as most clubs wear it)
struct Def { const char *ab; SymFn fn; int bdg; unsigned char field, ring, m, s, a; float z = -1.45f; };   // z > 0: the symbol's size as drawn; < 0: centred and grown to that size
#define SYM(nm) void nm(B &b, const Def &d)
// ---- the symbols (each drawn in about -.7..7, y up) ----
// Anaheim: an orange from the groves, a deco sunset cut through it
SYM(sCitrus) {
  b.c = d.m; b.disc(0, -.08, .5, 36);
  b.c = d.field; for (int k = 0; k < 3; k++) { double y = -.25 - k * .11, h = .035 + k * .008, dy = y + .08, hw = std::sqrt(std::max(0.0, .25 - dy * dy)) + .02; b.rect(-hw, y - h, hw, y + h); }
  b.c = L; b.poly(ell(-.2, .1, .07, .15, -.6, 14));
  b.c = d.s; b.bar(.0, .38, .05, .54, .07);
  b.c = d.a; b.poly(leafP({.04, .45}, {.52, .64}, .18, .13));
}
// Boston: the church-steeple lantern
SYM(sLantern) {
  b.c = d.m; b.ring(0, .62, .055, .1, 0, 2 * PI_, 18); b.rect(-.03, .5, .03, .56);
  b.poly({{-.3, .36}, {.3, .36}, {.14, .52}, {-.14, .52}}); b.rect(-.25, -.37, .25, .38); b.poly({{-.32, -.37}, {.32, -.37}, {.22, -.5}, {-.22, -.5}});
  b.c = d.a; b.rect(-.18, -.3, .18, .31);
  b.c = d.m; b.rect(-.022, -.3, .022, .31); b.rect(-.18, .04, .18, .08);
  b.c = d.s; b.poly(leafP({0, -.24}, {0, .02}, 0, .085)); b.poly(leafP({0, .1}, {0, .27}, 0, .05));
}
// Buffalo: lake-effect snow
SYM(sSnow) {
  b.c = d.m; for (int i = 0; i < 6; i++) { double a = PI_ / 2 + PI_ / 3 * i, c = std::cos(a), s = std::sin(a); b.bar(0, 0, .6 * c, .6 * s, .09);
    for (int sd = -1; sd <= 1; sd += 2) { double ab = a + sd * .8; b.bar(.3 * c, .3 * s, .3 * c + .19 * std::cos(ab), .3 * s + .19 * std::sin(ab), .065); b.bar(.47 * c, .47 * s, .47 * c + .12 * std::cos(ab), .47 * s + .12 * std::sin(ab), .055); }
    b.poly({{.6 * c + .06 * std::cos(a + PI_ / 2), .6 * s + .06 * std::sin(a + PI_ / 2)}, {.7 * c, .7 * s}, {.6 * c - .06 * std::cos(a + PI_ / 2), .6 * s - .06 * std::sin(a + PI_ / 2)}, {.54 * c, .54 * s}}); }
  b.c = d.s; Poly h; for (int i = 0; i < 6; i++) { double a = PI_ / 6 + PI_ / 3 * i; h.push_back({.17 * std::cos(a), .17 * std::sin(a)}); } b.poly(h);
  b.c = d.m; b.disc(0, 0, .06, 12);
}
// Calgary: the Rockies at sunrise
SYM(sPeaks) {
  b.c = d.s; b.poly(sector(0, -.2, .4, 0, PI_, 20)); for (int i = 0; i < 9; i++) { double a = PI_ * (i + .5) / 9, a1 = a - .07, a2 = a + .07; b.poly({{.46 * std::cos(a1), -.2 + .46 * std::sin(a1)}, {.66 * std::cos(a), -.2 + .66 * std::sin(a)}, {.46 * std::cos(a2), -.2 + .46 * std::sin(a2)}}); }
  b.c = d.a; b.poly({{-.72, -.36}, {-.34, .16}, {-.18, -.02}, {.02, -.36}});
  b.c = d.m; b.poly({{-.42, -.36}, {.12, .4}, {.66, -.36}});
  b.c = d.a; b.poly({{.12, .4}, {.66, -.36}, {.34, -.36}, {.2, .04}, {.26, .2}});
  b.c = d.m; b.rect(-.74, -.46, .74, -.36);
}
// Raleigh, the City of Oaks: an acorn
SYM(sAcorn) {
  Poly nut; for (int i = 0; i < 32; i++) { double t = 2 * PI_ * i / 32, c = std::cos(t), x = .28 * std::sin(t), y = -.16 + .36 * c; if (c < 0) { double k = -c; y = -.16 - .36 * k - .1 * std::pow(k, 6); x *= 1 - .35 * k * k; } nut.push_back({x, y}); }
  b.c = d.m; b.poly(nut);
  b.c = d.a; b.poly(ell(-.12, -.2, .05, .15, .1, 12));
  Poly cap; for (int i = 0; i <= 18; i++) { double a = PI_ * i / 18; cap.push_back({.38 * std::cos(a), .06 + .26 * std::sin(a)}); }
  for (int i = 0; i <= 14; i++) { double x = -.38 + .76 * i / 14; cap.push_back({x, .06 - .05 * std::fabs(std::sin((x + .38) * PI_ * 9.2 / 1.52))}); }
  b.c = d.s; b.poly(cap); b.bar(0, .3, .07, .48, .075);
  b.c = d.field; for (int k = 0; k < 2; k++) b.ring(0, .06, .13 + k * .1, .15 + k * .1, PI_ * .12, PI_ * .88, 12);
  for (int k = -2; k <= 2; k++) b.bar(k * .1, .08, k * .12, .3 - std::fabs(k) * .05, .02);
}
// Chicago: the skyline on the lake
SYM(sSkyline) {
  b.c = d.s; b.rect(-.62, -.4, -.44, .02); b.rect(.42, -.4, .62, .08); b.rect(-.3, -.4, -.18, .3);
  b.c = d.m; b.rect(-.16, -.4, .16, .3); b.rect(-.11, .3, .11, .44); b.bar(-.05, .44, -.05, .7, .03); b.bar(.05, .44, .05, .64, .03);
  b.rect(-.42, -.4, -.24, .14); b.poly({{-.42, .14}, {-.24, .14}, {-.33, .24}});
  b.poly({{.2, -.4}, {.42, -.4}, {.38, .26}, {.24, .26}}); b.bar(.27, .26, .27, .44, .025); b.bar(.35, .26, .35, .4, .025);
  b.c = d.field; for (int k = -1; k <= 1; k++) b.rect(k * .07 - .012, -.34, k * .07 + .012, .24);
  b.c = d.m; b.rect(-.68, -.48, .68, -.4); b.waves(-.62, .62, -.55, 2, .09, .04);
}
// Denver: the columbine
SYM(sColumbine) {
  for (int k = 0; k < 5; k++) { double a = PI_ / 2 + 2 * PI_ * k / 5 + PI_ / 5; V2 dd{std::cos(a), std::sin(a)}; b.c = d.s; b.poly(leafP(dd * .16, dd * .68, .12, .075)); }
  for (int k = 0; k < 5; k++) { double a = PI_ / 2 + 2 * PI_ * k / 5; V2 dd{std::cos(a), std::sin(a)}; b.c = d.m; b.poly(leafP(dd * .04, dd * .58, 0, .19)); }
  b.c = d.field; for (int k = 0; k < 5; k++) { double a = PI_ / 2 + 2 * PI_ * k / 5; V2 dd{std::cos(a), std::sin(a)}; b.poly(leafP(dd * .12, dd * .36, 0, .035)); }
  b.c = d.a; b.disc(0, 0, .13, 18); b.c = d.m; for (int k = 0; k < 6; k++) { double a = 2 * PI_ * k / 6; b.disc(.07 * std::cos(a), .07 * std::sin(a), .025, 8); }
}
// Columbus, named for the navigator: his ship under full sail
SYM(sShip) {
  b.c = L; b.waves(-.72, .72, -.42, 2, .11, .05);
  b.c = d.a; for (double x : {-.28, .05, .36}) b.rect(x - .018, -.1, x + .018, x == .05 ? .7 : x < 0 ? .56 : .6);
  b.c = d.m; auto sail = [&](double x, double y0, double y1, double w0, double w1) { Poly p; for (int i = 0; i <= 6; i++) { double t = i / 6.0; p.push_back({x - w0 + (w0 - w1) * t - .03 * std::sin(PI_ * t), y0 + (y1 - y0) * t}); }
      for (int i = 6; i >= 0; i--) { double t = i / 6.0; p.push_back({x + w0 - (w0 - w1) * t + .05 * std::sin(PI_ * t), y0 + (y1 - y0) * t}); } b.poly(p); };
  sail(.05, .08, .32, .2, .17); sail(.05, .38, .6, .16, .12); sail(.36, .08, .3, .15, .13); sail(.36, .35, .52, .12, .09); sail(-.28, .08, .3, .14, .12); sail(-.28, .35, .48, .1, .08);
  b.poly({{.42, .0}, {.72, .02}, {.4, .26}});
  b.c = d.s; for (double x : {-.28, .05, .36}) { double top = x == .05 ? .7 : x < 0 ? .56 : .6; b.poly({{x, top}, {x + .16, top - .04}, {x, top - .08}}); }
  b.poly({{-.64, .06}, {-.48, .08}, {-.44, -.06}, {.42, -.06}, {.7, .06}, {.52, -.16}, {.38, -.3}, {-.42, -.3}, {-.58, -.12}});
  b.c = L; b.poly({{-.56, -.04}, {.5, -.04}, {.46, -.1}, {-.52, -.1}}); b.c = d.field; for (int i = 0; i < 5; i++) b.disc(-.3 + i * .16, -.18, .028, 8);
}
// Dallas: the tower with the ball of lights, among the downtown towers
SYM(sReunion) {
  b.c = d.s; b.rect(-.58, -.66, -.32, .02); b.poly({{-.58, .02}, {-.32, .02}, {-.45, .14}}); b.rect(.3, -.66, .56, .2); b.poly({{.3, .2}, {.56, .2}, {.56, .34}});
  b.rect(-.74, -.66, -.56, -.2); b.rect(.54, -.66, .72, -.28);
  b.c = d.field; for (int r = 0; r < 6; r++) { b.rect(-.54, -.56 + r * .1, -.36, -.53 + r * .1); b.rect(.34, -.56 + r * .12, .52, -.53 + r * .12); }
  b.c = d.m; b.poly({{-.08, -.66}, {.08, -.66}, {.05, .2}, {-.05, .2}}); b.poly({{-.2, -.7}, {.2, -.7}, {.11, -.6}, {-.11, -.6}});
  b.disc(0, .4, .24, 30); b.rect(-.02, .62, .02, .74);
  b.c = d.a; for (double o : {-.14, -.07, 0.0, .07, .14}) { double h = std::sqrt(std::max(0.0, .0576 - o * o)) - .02; b.rect(-h, .4 + o - .009, h, .4 + o + .009); }
}
// Detroit: the suspension bridge over the river
SYM(sBridge) {
  auto cy = [](double x) { double ax = std::fabs(x); return ax <= .37 ? -.08 + .56 * (ax / .37) * (ax / .37) : .48 - (ax - .37) * 1.3; };
  b.c = d.m; for (double x = -.3; x <= .301; x += .075) b.bar(x, -.16, x, cy(x), .018);
  Poly cab; for (int i = 0; i <= 40; i++) { double x = -.72 + 1.44 * i / 40; cab.push_back({x, cy(x)}); } b.band(cab, .04);
  for (int sd = -1; sd <= 1; sd += 2) { double x = sd * .37; b.rect(x - .05, -.3, x + .05, .52); b.c = d.field; b.rect(x - .02, .3, x + .02, .44); b.rect(x - .02, .06, x + .02, .2); b.c = d.m; }
  b.rect(-.74, -.24, .74, -.16);
  b.c = d.s; b.waves(-.62, .62, -.38, 2, .1, .045);
}
// Edmonton: northern lights over the spruce
SYM(sAurora) {
  for (int k = 0; k < 3; k++) { Poly pts; for (int i = 0; i <= 20; i++) { double x = -.62 + 1.24 * i / 20; pts.push_back({x, -.12 + k * .2 + .3 * x + .07 * std::sin(x * 5 + k)}); }
    b.c = k == 1 ? d.s : d.m; double w = k == 1 ? .1 : .07; for (size_t i = 0; i + 1 < pts.size(); i++) { double t = (double)i / 20, ww = w * (.4 + std::sin(PI_ * t)); b.band({pts[i], pts[i + 1]}, ww, w * (.4 + std::sin(PI_ * (t + .05)))); } }
  b.c = d.m; b.poly(starP(-.36, .46, .13, .035, 4));
  b.c = d.a; b.rect(-.7, -.6, .7, -.5); for (int i = 0; i < 7; i++) { double x = -.6 + i * .2, h = .18 + .08 * ((i * 37) % 3); b.poly({{x - .08, -.5}, {x + .08, -.5}, {x, -.5 + h}}); }
}
// Florida: a palm on the shore
SYM(sPalm) {
  b.c = d.s; b.waves(-.62, .62, -.42, 2, .11, .05);
  Poly tk; for (int i = 0; i <= 10; i++) { double t = i / 10.0; tk.push_back(qb({.1, -.5}, {.14, -.05}, {-.06, .3}, t)); }
  b.c = d.a; b.band(tk, .12, .07);
  b.c = d.field; for (int i = 1; i < 10; i += 2) { V2 p = tk[(size_t)i]; b.bar(p.x - .06, p.y, p.x + .06, p.y + .02, .018); }
  V2 cr{-.06, .32}; const double tips[6][3] = {{-.66, .14, -.2}, {-.52, .56, -.12}, {-.08, .7, .1}, {.34, .62, .15}, {.62, .3, .2}, {.5, -.02, .15}};
  b.c = d.m; for (auto &t : tips) b.poly(leafP(cr, {t[0], t[1]}, t[2], .11, 1));
  b.c = d.s; b.disc(-.02, .26, .05, 10); b.disc(-.12, .25, .05, 10);
}
// Los Angeles, where the movies are made: a clapperboard
SYM(sClapper) {
  auto stick = [&](double y0) { b.c = d.m; b.rect(-.52, y0, .52, y0 + .13); b.c = d.field; for (int i = 0; i < 5; i++) { double x = -.44 + i * .2; b.poly({{x, y0 + .015}, {x + .09, y0 + .015}, {x + .15, y0 + .115}, {x + .06, y0 + .115}}); } };
  b.c = d.m; b.poly(rrect(-.52, -.56, .52, .1, .04));
  b.c = d.field; b.rect(-.46, -.1, .46, -.075); b.rect(-.46, -.3, .46, -.275); b.rect(-.02, -.5, .005, -.1); b.rect(-.46, -.5, .46, -.475);
  stick(.12); b.push(); b.tr(-.52, .25); b.rot(.34); b.tr(.52, -.25); stick(.25); b.pop();
  b.c = d.s; b.disc(-.47, .25, .045, 10);
}
// Minnesota: a loon on the lake
SYM(sLoon) {
  b.c = d.s; b.waves(-.62, .5, -.3, 3, .1, .035, .025, 7);
  Poly ln = {{-.62, -.04}, {-.42, .07}, {-.15, .12}, {.05, .12}, {.17, .17}, {.21, .3}, {.27, .4}, {.36, .44}, {.45, .41}, {.5, .37}, {.7, .32}, {.5, .3}, {.43, .27}, {.33, .22}, {.3, .12}, {.32, .0}, {.25, -.1}, {.08, -.15}, {-.3, -.14}, {-.56, -.09}};
  b.c = d.m; b.poly(ln);
  b.c = d.field; for (int i = 0; i < 4; i++) for (int j = 0; j < 2; j++) b.rect(-.38 + i * .12, .0 + j * .05, -.33 + i * .12, .025 + j * .05);
  b.rect(.2, .2, .31, .235);
  b.c = d.a; b.disc(.38, .375, .028, 10);
}
// Montreal: the geodesic sphere on the island
SYM(sSphere) {
  const double R = .5, cy0 = .06; b.c = d.m; b.disc(0, cy0, R, 36);
  b.c = d.s; for (int k = 0; k < 3; k++) { double a = k * PI_ / 3, c = std::cos(a), s = std::sin(a); for (double o = -.4; o <= .401; o += .2) { double h = std::sqrt(std::max(0.0, R * R - o * o)) - .015;
      V2 p0{-s * o - c * h, cy0 + c * o - s * h}, p1{-s * o + c * h, cy0 + c * o + s * h}; b.bar(p0.x, p0.y, p1.x, p1.y, .035); } }
  b.ring(0, cy0, R - .03, R + .015, 0, 2 * PI_, 36);
  b.c = d.m; b.rect(-.36, -.6, .36, -.5);
}
// Nashville: a guitar
SYM(sGuitar) {
  b.push(); b.tr(.02, -.02); b.rot(-.55);
  b.c = d.m; b.disc(0, -.3, .3, 30); b.disc(0, .05, .23, 26); b.rect(-.2, -.2, .2, .02);
  b.rect(-.045, .2, .045, .66); b.poly(rrect(-.08, .64, .08, .82, .03));
  b.c = d.s; b.ring(0, -.05, .085, .115, 0, 2 * PI_, 18); b.c = d.field; b.disc(0, -.05, .085, 16);
  b.c = d.s; for (int i = 0; i < 4; i++) b.rect(-.045, .3 + i * .09, .045, .312 + i * .09); b.rect(-.12, -.4, .12, -.35);
  for (int i = 0; i < 3; i++) { b.disc(-.1, .68 + i * .05, .022, 8); b.disc(.1, .68 + i * .05, .022, 8); }
  b.pop();
}
// Newark and the Garden State, where the light bulb was born
SYM(sBulb) {
  b.c = d.m; for (int i = 0; i < 7; i++) { double a = PI_ * (.08 + .84 * i / 6); b.bar(.47 * std::cos(a), .15 + .47 * std::sin(a), .62 * std::cos(a), .15 + .62 * std::sin(a), .055); }
  Poly gl; for (int i = 0; i <= 26; i++) { double a = -PI_ * .28 + (PI_ * 1.56) * i / 26; gl.push_back({.33 * std::cos(a), .15 + .33 * std::sin(a)}); }
  gl.push_back({-.15, -.12}); gl.push_back({-.15, -.24}); gl.push_back({.15, -.24}); gl.push_back({.15, -.12}); b.poly(gl);
  b.c = d.s; b.band({{-.1, -.16}, {-.1, .1}, {-.05, .2}, {0, .1}, {.05, .2}, {.1, .1}, {.1, -.16}}, .035);
  b.poly(rrect(-.16, -.42, .16, -.24, .04)); b.c = d.m; b.rect(-.16, -.315, .16, -.295); b.rect(-.16, -.375, .16, -.355);
  b.c = d.s; b.poly({{-.08, -.42}, {.08, -.42}, {.03, -.5}, {-.03, -.5}});
}
// Long Island: the lighthouse at the point
SYM(sLighthouse) {
  b.c = d.m; b.poly({{-.04, .42}, {-.7, .62}, {-.7, .3}}); b.poly({{.04, .42}, {.7, .62}, {.7, .3}});
  auto hw = [](double y) { return .19 - (y + .5) * .1; };
  b.poly({{-.19, -.5}, {.19, -.5}, {hw(.3), .3}, {-hw(.3), .3}});
  b.c = d.s; for (double y0 : {-.32, -.04}) { double y1 = y0 + .13; b.poly({{-hw(y0), y0}, {hw(y0), y0}, {hw(y1), y1}, {-hw(y1), y1}}); }
  b.rect(-.17, .3, .17, .35); b.c = d.a; b.rect(-.09, .35, .09, .48); b.c = d.m; b.rect(-.015, .35, .015, .48);
  b.c = d.s; b.poly({{-.12, .48}, {.12, .48}, {0, .6}});
  b.c = d.m; b.waves(-.66, .66, -.56, 1, .1, .06);
}
// New York: the tall tower and its spire
SYM(sEmpire) {
  b.c = d.s; b.rect(-.58, -.56, -.34, -.08); b.rect(.34, -.56, .6, -.18); b.rect(-.66, -.56, -.5, -.26);
  b.c = d.m; b.rect(-.3, -.56, .3, -.22); b.rect(-.22, -.22, .22, .12); b.rect(-.15, .12, .15, .32); b.rect(-.1, .32, .1, .42);
  b.poly({{-.07, .42}, {.07, .42}, {.04, .52}, {-.04, .52}}); b.poly({{-.025, .52}, {.025, .52}, {0, .8}});
  b.c = d.field; for (double x : {-.12, -.04, .04, .12}) b.rect(x - .012, -.5, x + .012, .06); for (double x : {-.06, .06}) b.rect(x - .01, .15, x + .01, .3);
}
// Ottawa: a tulip from the spring festival
SYM(sTulip) {
  b.c = d.a; b.band({{0, -.64}, {.02, -.4}, {0, -.1}}, .06); b.poly(leafP({0, -.52}, {-.46, -.06}, -.12, .1)); b.poly(leafP({.01, -.46}, {.4, -.12}, .1, .09));
  b.c = d.m; b.poly(leafP({-.04, -.06}, {-.34, .48}, -.1, .17)); b.poly(leafP({.04, -.06}, {.34, .48}, .1, .17));
  b.c = d.field; b.poly(leafP({0, -.13}, {0, .58}, 0, .23));
  b.c = d.m; b.poly(leafP({0, -.1}, {0, .54}, 0, .2));
  b.c = d.s; b.poly(leafP({0, .0}, {0, .4}, 0, .05));
}
// Philadelphia: the cracked bell
SYM(sBell) {
  b.c = d.s; b.poly(rrect(-.38, .44, .38, .56, .03));
  b.c = d.m; b.poly(mirror({{0, .46}, {.14, .45}, {.2, .38}, {.23, .2}, {.27, .0}, {.33, -.2}, {.41, -.31}, {.47, -.37}, {.46, -.44}, {0, -.44}}));
  b.c = d.s; b.poly({{-.42, -.33}, {.42, -.33}, {.36, -.27}, {-.36, -.27}}); b.poly({{-.24, .17}, {.24, .17}, {.23, .2}, {-.23, .2}});
  b.c = d.field; b.band({{.06, -.44}, {.02, -.32}, {.08, -.2}, {.03, -.08}, {.07, .02}}, .04, .012);
}
// Pittsburgh: a steel arch bridge over the rivers
SYM(sArchBridge) {
  auto ay = [](double x) { return -.1 + .62 * (1 - (x / .64) * (x / .64)); };
  b.c = d.s; for (double x = -.48; x <= .481; x += .12) b.bar(x, 0, x, ay(x), .025);
  b.c = d.m; Poly a; for (int i = 0; i <= 30; i++) { double x = -.64 + 1.28 * i / 30; a.push_back({x, ay(x)}); } b.band(a, .09);
  b.c = d.s; b.rect(-.74, -.06, .74, .02); b.c = d.m; b.rect(-.7, -.4, -.58, -.06); b.rect(.58, -.4, .7, -.06);
  b.c = d.s; b.waves(-.55, .55, -.26, 2, .1, .045);
}
// San Jose, the valley of the chip
SYM(sChip) {
  b.c = d.s; for (int k = 0; k < 5; k++) { double o = -.24 + k * .12; b.rect(o - .03, .34, o + .03, .5); b.rect(o - .03, -.5, o + .03, -.34); b.rect(.34, o - .03, .5, o + .03); b.rect(-.5, o - .03, -.34, o + .03); }
  b.c = d.m; b.poly(rrect(-.36, -.36, .36, .36, .06));
  b.c = d.s; b.band({{.16, .1}, {.26, .1}, {.26, .26}}, .025); b.band({{-.16, -.08}, {-.26, -.08}, {-.26, -.26}}, .025); b.band({{.05, -.16}, {.05, -.28}}, .025); b.disc(-.25, .25, .035, 10);
  b.c = d.a; b.poly(rrect(-.16, -.16, .16, .16, .03)); b.c = d.m; b.poly(starP(0, 0, .1, .03, 4));
}
// Seattle: the needle
SYM(sNeedle) {
  b.c = d.m; b.rect(-.46, -.66, .46, -.6);
  Poly lg = {{-.34, -.6}, {-.25, -.6}, {-.05, -.06}, {-.12, .28}, {-.18, .28}, {-.1, -.06}}; b.poly(lg); b.poly(mirrorX(lg)); b.rect(-.025, -.6, .025, .28);
  b.c = d.s; b.poly({{-.4, .27}, {.4, .27}, {.3, .36}, {-.3, .36}});
  b.c = d.m; b.poly({{-.3, .36}, {.3, .36}, {.2, .43}, {-.2, .43}}); b.poly({{-.03, .43}, {.03, .43}, {0, .74}});
  b.c = d.a; b.disc(0, .755, .035, 10); b.rect(-.34, .33, .34, .345);
}
// St. Louis: the gateway arch on the river
SYM(sGateway) {
  Poly a; for (int i = 0; i <= 24; i++) { double t = -1 + 2.0 * i / 24; a.push_back({.56 * t, -.42 + 1.06 * (1 - std::pow(std::fabs(t), 1.9))}); }
  for (int i = 24; i >= 0; i--) { double t = -1 + 2.0 * i / 24; a.push_back({.43 * t, -.42 + .95 * (1 - std::pow(std::fabs(t), 2.1))}); }
  b.c = d.m; b.poly(a);
  b.c = d.s; b.waves(-.64, .64, -.48, 2, .1, .05);
}
// Tampa Bay: the sun coming up over the bay
SYM(sSunrise) {
  b.c = d.m; for (int i = 0; i < 11; i++) { double a = PI_ * (i + .5) / 11, a1 = a - .06, a2 = a + .06; b.poly({{.4 * std::cos(a1), -.06 + .4 * std::sin(a1)}, {.68 * std::cos(a), -.06 + .68 * std::sin(a)}, {.4 * std::cos(a2), -.06 + .4 * std::sin(a2)}}); }
  b.poly(sector(0, -.06, .33, 0, PI_, 22));
  b.waves(-.66, .66, -.17, 4, .11, .05, .025, 8);
}
// Toronto: the tower on the lakeshore
SYM(sCNTower) {
  b.c = d.s; b.rect(-.6, -.62, -.36, -.3); b.rect(-.34, -.62, -.2, -.38); b.rect(.22, -.62, .4, -.26); b.rect(.42, -.62, .6, -.4);
  b.c = d.m; b.poly({{-.12, -.62}, {.12, -.62}, {.035, .18}, {-.035, .18}});
  b.poly({{-.21, -.62}, {-.12, -.62}, {-.03, -.1}, {-.05, -.1}}); b.poly(mirrorX({{-.21, -.62}, {-.12, -.62}, {-.03, -.1}, {-.05, -.1}}));
  b.poly({{-.18, .16}, {.18, .16}, {.21, .22}, {.15, .3}, {-.15, .3}, {-.21, .22}});
  b.c = d.field; b.rect(-.18, .205, .18, .235);
  b.c = d.m; b.poly({{-.03, .3}, {.03, .3}, {.02, .48}, {-.02, .48}}); b.poly(rrect(-.05, .47, .05, .53, .02)); b.poly({{-.014, .53}, {.014, .53}, {0, .8}});
}
// Utah, the Beehive State
SYM(sHive) {
  const double hw[5] = {.52, .5, .44, .34, .21};
  b.c = d.m; for (int k = 0; k < 5; k++) { double y0 = -.52 + k * .19; b.poly(rrect(-hw[k], y0, hw[k], y0 + .2, .09, 5)); } b.disc(0, .48, .08, 14);
  b.c = d.field; for (int k = 1; k < 5; k++) { double y = -.52 + k * .19; b.rect(-hw[k] + .04, y - .012, hw[k] - .04, y + .012); }
  b.rect(-.09, -.52, .09, -.38); b.disc(0, -.38, .09, 14);
  b.push(); b.tr(.48, .4); b.rot(.3); b.c = d.s; b.poly(ell(0, 0, .08, .05, 0, 14)); b.c = d.field; b.rect(-.01, -.05, .02, .05); b.c = d.s; b.poly(ell(-.03, .07, .04, .06, -.5, 10)); b.poly(ell(.03, .07, .04, .06, .5, 10)); b.pop();
}
// Vancouver: a fir between the mountains and the water
SYM(sFir) {
  b.c = d.s; b.poly({{-.7, -.24}, {-.38, .26}, {-.16, -.04}, {.06, .3}, {.36, -.04}, {.5, .14}, {.7, -.24}});
  b.c = d.field; b.poly({{-.38, .26}, {-.3, .14}, {-.34, .14}, {-.38, .1}, {-.43, .16}}); b.poly({{.06, .3}, {.14, .18}, {.09, .19}, {.05, .14}, {.0, .2}});
  b.c = d.m; b.rect(-.05, -.42, .05, -.24); for (int k = 0; k < 4; k++) { double y = -.3 + k * .19, w = .3 - k * .06; b.poly({{-w, y}, {w, y}, {0, y + .3}}); }
  b.c = d.a; b.waves(-.62, .62, -.46, 2, .1, .045);
}
// Las Vegas: a pair of dice
SYM(sDice) {
  auto die = [&](double cx, double cy, double r, double rot, int n) {
    b.push(); b.tr(cx, cy); b.rot(rot); b.c = d.s; b.poly(rrect(-r + .06, -r - .06, r + .06, r - .06, .07)); b.c = d.m; b.poly(rrect(-r, -r, r, r, .07));
    b.c = d.a; const double q = r * .52; std::vector<V2> pp; if (n % 2) pp.push_back({0, 0}); if (n >= 2) { pp.push_back({-q, q}); pp.push_back({q, -q}); } if (n >= 4) { pp.push_back({q, q}); pp.push_back({-q, -q}); } if (n == 6) { pp.push_back({-q, 0}); pp.push_back({q, 0}); }
    for (auto &p : pp) b.disc(p.x, p.y, r * .15, 12); b.pop(); };
  die(.22, .17, .22, -.32, 3); die(-.18, -.12, .27, .22, 5);
}
// Washington: a cherry blossom
SYM(sBlossom) {
  for (int k = 0; k < 5; k++) { double a = PI_ / 2 + 2 * PI_ * k / 5; V2 dd{std::cos(a), std::sin(a)}, p = dd * .33;
    b.c = d.m; b.poly(ell(p.x, p.y, .22, .26, a - PI_ / 2, 22)); b.c = d.field; V2 tip = dd * .59, nn{-dd.y, dd.x}; b.poly({tip + nn * .07, tip - dd * .1, tip - nn * .07, tip + dd * .05}); }
  b.c = d.s; b.disc(0, 0, .13, 18); b.c = d.m; for (int k = 0; k < 8; k++) { double a = 2 * PI_ * k / 8; b.bar(0, 0, .2 * std::cos(a), .2 * std::sin(a), .018); b.disc(.21 * std::cos(a), .21 * std::sin(a), .025, 8); }
  b.c = d.s; b.disc(0, 0, .07, 12);
}
// Winnipeg and the prairie: a sheaf of wheat
SYM(sWheat) {
  const V2 bp{0, -.24};
  b.c = d.m; b.poly(leafP({-.04, -.5}, {-.42, -.12}, -.15, .06)); b.poly(leafP({.04, -.46}, {.4, -.06}, .15, .055));
  for (int k = -1; k <= 1; k++) { double a = PI_ / 2 + k * .38; V2 dir{std::cos(a), std::sin(a)}, nn{-dir.y, dir.x}, h0 = bp + dir * .3, h1 = h0 + dir * .4;
    b.c = d.m; b.bar(k * .07, -.64, bp.x, bp.y, .04); b.bar(bp.x, bp.y, h0.x, h0.y, .04);
    auto grain = [&](V2 a0, V2 a1) { V2 m = (a0 + a1) * .5, dd = a1 - a0, pn = V2{-dd.y, dd.x} * (.034 / len(dd)); b.poly({a0, m + pn, a1, m - pn}); };
    for (int g = 0; g < 7; g++) { V2 c = h0 + dir * (.05 * g + .01); grain(c + nn * .012, c + dir * .11 + nn * .042); grain(c + dir * .025 - nn * .012, c + dir * .135 - nn * .042); }
    b.poly(leafP(h1 - dir * .06, h1 + dir * .06, 0, .03)); b.bar(h1.x, h1.y, h1.x + dir.x * .12, h1.y + dir.y * .12, .012); }
  b.c = d.s; b.poly(rrect(-.14, -.32, .14, -.2, .03));
}
// Providence and the Ocean State: an anchor
SYM(sAnchor) {
  b.c = d.m; b.ring(0, .55, .07, .125, 0, 2 * PI_, 18); b.poly(rrect(-.3, .3, .3, .38, .035)); b.rect(-.05, -.48, .05, .44);
  b.ring(0, -.12, .36, .46, PI_ * 1.06, PI_ * 1.94, 22);
  for (int sd = -1; sd <= 1; sd += 2) { double a = sd < 0 ? PI_ * 1.06 : PI_ * 1.94; V2 p{.41 * std::cos(a), -.12 + .41 * std::sin(a)}; b.poly({{p.x - .11, p.y + .03}, {p.x + .11, p.y + .03}, {p.x + sd * .11, p.y + .24}}); }
  b.disc(0, -.52, .07, 12);
  b.c = d.s; b.rect(-.3, .325, .3, .355);
}
// Rochester: a camera's iris
SYM(sAperture) {
  const double R = .56; b.c = d.m; b.disc(0, 0, R, 36);
  b.c = d.s; for (int k = 0; k < 6; k++) { double a = PI_ / 6 + k * PI_ / 3; V2 v{.2 * std::cos(a), .2 * std::sin(a)}, dir{std::cos(a + PI_ / 2 + .35), std::sin(a + PI_ / 2 + .35)};
    double bb = v.x * dir.x + v.y * dir.y, cc = v.x * v.x + v.y * v.y - (R - .02) * (R - .02), t = -bb + std::sqrt(std::max(0.0, bb * bb - cc)); b.bar(v.x, v.y, v.x + dir.x * t, v.y + dir.y * t, .035); }
  b.ring(0, 0, R - .02, R + .03, 0, 2 * PI_, 36);
  b.c = d.a; Poly h; for (int k = 0; k < 6; k++) { double a = PI_ / 6 + k * PI_ / 3; h.push_back({.21 * std::cos(a), .21 * std::sin(a)}); } b.poly(h);
  b.c = d.m; b.poly(ell(-.06, .07, .05, .03, .6, 10));
}
// Grand Rapids: a salmon leaping the rapids
SYM(sFish) {
  b.c = d.s; b.waves(-.72, .72, -.4, 3, .1, .045);
  V2 p0{-.56, -.2}, p1{-.04, .78}, p2{.58, -.08}; Poly l, r;
  for (int i = 0; i <= 24; i++) { double t = .05 + .95 * i / 24; V2 p = qb(p0, p1, p2, t), tg = (p1 - p0) * (2 * (1 - t)) + (p2 - p1) * (2 * t); double tl = len(tg); V2 nn{-tg.y / tl, tg.x / tl};
    double w = .2 * std::pow(std::sin(PI_ * std::min(.98, .1 + t * .95)), .9) + .03; l.push_back(p + nn * w); r.push_back(p - nn * (w * .8)); }
  Poly f = l; for (int i = (int)r.size() - 1; i >= 0; i--) f.push_back(r[(size_t)i]);
  V2 tp = qb(p0, p1, p2, .05), u = p1 - p0; u = u * (1 / len(u)); V2 nn{-u.y, u.x};
  b.c = d.m; b.poly({tp + nn * .03, tp - u * .24 + nn * .2, tp - u * .12, tp - u * .24 - nn * .18, tp - nn * .03});
  V2 fp = qb(p0, p1, p2, .45); b.poly({fp + V2{-.08, .16}, fp + V2{.1, .3}, fp + V2{.12, .16}});
  b.poly(f);
  V2 ep = qb(p0, p1, p2, .9); b.c = d.field; b.disc(ep.x - .01, ep.y + .05, .03, 10); b.band({qb(p0, p1, p2, .8) + V2{.0, .1}, qb(p0, p1, p2, .82) + V2{-.04, -.06}}, .02);
  b.c = d.a; for (double t : {.3, .42, .54, .66}) { V2 q = qb(p0, p1, p2, t); b.disc(q.x + .01, q.y - .01, .025, 8); }
}
// Charlotte and the first gold rush: a miner's pick and a nugget
SYM(sPick) {
  b.push(); b.tr(-.04, .04); b.rot(-.62);
  b.c = d.s; b.poly(rrect(-.05, -.62, .05, .36, .03));
  b.c = d.a; b.poly(leafP({-.6, .26}, {.6, .26}, .13, .1));
  b.c = d.m; b.poly(rrect(-.08, .24, .08, .42, .02));
  b.pop();
  b.c = d.m; b.poly({{.18, -.42}, {.26, -.3}, {.42, -.28}, {.52, -.38}, {.48, -.52}, {.32, -.58}, {.2, -.54}});
  b.c = d.field; b.poly({{.3, -.36}, {.38, -.34}, {.34, -.42}});
}
// Laval, in Quebec: a fleur-de-lis
SYM(sFleur) {
  b.c = d.m; b.poly(mirror({{0, .72}, {.06, .64}, {.12, .52}, {.17, .38}, {.18, .24}, {.15, .11}, {.09, .01}, {0, -.04}}));
  Poly sp = {{.1, -.02}, {.25, .0}, {.4, .08}, {.52, .2}, {.58, .34}, {.56, .46}, {.5, .53}, {.42, .51}, {.39, .43}, {.43, .35}, {.41, .25}, {.33, .16}, {.21, .1}, {.12, .08}};
  b.poly(sp); b.poly(mirrorX(sp));
  b.poly(mirror({{0, -.14}, {.06, -.22}, {.08, -.32}, {.04, -.42}, {0, -.45}}));
  Poly ls = {{.1, -.14}, {.25, -.18}, {.35, -.27}, {.36, -.38}, {.3, -.44}, {.24, -.4}, {.24, -.32}, {.17, -.25}, {.1, -.22}}; b.poly(ls); b.poly(mirrorX(ls));
  b.c = d.s; b.poly(rrect(-.36, -.16, .36, -.04, .03));
}
// Belleville, on the Bay of Quinte: a sailboat
SYM(sSail) {
  b.c = d.m; Poly ms{{-.03, .64}}; for (int i = 0; i <= 8; i++) { double t = i / 8.0; ms.push_back(qb({-.03, .64}, {-.32, .3}, {-.52, -.18}, t)); } ms.push_back({-.03, -.18}); b.poly(ms);
  b.poly({{.05, .52}, {.05, -.18}, {.44, -.18}});
  b.c = d.s; b.bar(0, -.2, 0, .68, .035); b.poly({{-.58, -.24}, {.58, -.24}, {.44, -.4}, {-.44, -.4}});
  b.c = d.m; b.waves(-.64, .64, -.48, 2, .1, .045);
}
// Syracuse, the Salt City: a salt crystal
SYM(sCrystal) {
  b.c = d.m; b.poly({{0, -.06}, {-.38, .16}, {0, .38}, {.38, .16}});
  b.c = d.s; b.poly({{0, -.06}, {-.38, .16}, {-.38, -.28}, {0, -.5}});
  b.c = d.a; b.poly({{0, -.06}, {.38, .16}, {.38, -.28}, {0, -.5}});
  b.c = d.m; b.poly(starP(.46, .5, .14, .035, 4)); b.poly(starP(-.5, .44, .09, .025, 4)); b.poly(starP(.52, -.36, .07, .02, 4));
}
// Toronto's harbour: a ship's wheel
SYM(sHelm) {
  b.c = d.m; for (int k = 0; k < 8; k++) { double a = k * PI_ / 4, c = std::cos(a), s = std::sin(a); b.bar(0, 0, .56 * c, .56 * s, .06); b.poly(ell(.62 * c, .62 * s, .085, .05, a, 12)); }
  b.ring(0, 0, .32, .43, 0, 2 * PI_, 32); b.disc(0, 0, .14, 18);
  b.c = d.s; b.disc(0, 0, .06, 12);
}
// Chicago: the old water tower
SYM(sWaterTower) {
  b.c = d.s; b.rect(-.28, -.56, .28, -.24);
  b.c = d.m; b.rect(-.13, -.56, .13, .2); b.rect(-.09, .2, .09, .36); b.poly({{-.08, .36}, {.08, .36}, {0, .68}});
  for (int i = 0; i < 3; i++) b.rect(-.13 + i * .1, .2, -.09 + i * .1, .25);
  for (int sd = -1; sd <= 1; sd += 2) { double x = sd * .34; b.rect(x - .09, -.56, x + .09, -.04); b.poly({{x - .09, -.04}, {x + .09, -.04}, {x, .14}}); b.bar(x - .09, -.04, x - .09, .06, .025); b.bar(x + .09, -.04, x + .09, .06, .025); }
  b.c = d.a; b.rect(-.05, -.02, .05, .1); b.disc(0, .1, .05, 10); b.rect(-.035, .24, .035, .32);
  for (int sd = -1; sd <= 1; sd += 2) { double x = sd * .34; b.rect(x - .035, -.24, x + .035, -.12); b.disc(x, -.12, .035, 8); }
  b.c = d.field; b.rect(-.06, -.56, .06, -.4); b.disc(0, -.4, .06, 10);
}
// Cleveland, the home of rock and roll: a record
SYM(sRecord) {
  b.c = d.m; b.disc(0, 0, .6, 40);
  b.c = d.field; for (double r : {.5, .42, .34}) b.ring(0, 0, r, r + .012, 0, 2 * PI_, 36);
  b.c = d.s; b.ring(0, 0, .26, .55, PI_ * .15, PI_ * .3, 8); b.ring(0, 0, .26, .55, PI_ * 1.15, PI_ * 1.3, 8);
  b.c = d.a; b.disc(0, 0, .21, 24); b.c = d.m; b.ring(0, 0, .13, .145, 0, 2 * PI_, 20);
  b.c = d.field; b.disc(0, 0, .035, 10);
}
// Utica and the Mohawk Valley: a canoe and its paddle
SYM(sCanoe) {
  b.c = d.m; b.waves(-.62, .62, -.36, 2, .1, .045);
  b.poly({{-.7, .1}, {-.56, -.0}, {-.3, -.05}, {0, -.07}, {.3, -.05}, {.56, -.0}, {.7, .1}, {.58, -.1}, {.32, -.2}, {0, -.24}, {-.32, -.2}, {-.58, -.1}});
  b.c = d.s; b.band({{-.68, .08}, {-.56, -.0}, {-.3, -.05}, {0, -.07}, {.3, -.05}, {.56, -.0}, {.68, .08}}, .03);
  b.push(); b.tr(.12, .2); b.rot(-.5); b.c = d.s; b.rect(-.025, -.12, .025, .5); b.poly(rrect(-.07, .46, .07, .52, .02)); b.poly(ell(0, -.3, .09, .21, 0, 18)); b.pop();
}
// Hamilton, the city of waterfalls
SYM(sFalls) {
  b.c = d.s; b.poly({{-.7, .42}, {-.18, .42}, {-.22, .18}, {-.28, -.26}, {-.7, -.26}}); b.poly({{.7, .42}, {.18, .42}, {.22, .2}, {.26, -.26}, {.7, -.26}});
  b.c = d.a; b.poly({{-.7, -.1}, {-.4, .05}, {-.3, -.26}, {-.7, -.26}}); b.poly({{.7, .06}, {.42, .14}, {.3, -.26}, {.7, -.26}});
  b.c = d.m; b.rect(-.7, .42, .7, .5);
  for (int k = 0; k < 5; k++) { double x0 = -.16 + k * .08; Poly st; for (int i = 0; i <= 10; i++) { double y = .44 - .74 * i / 10.0; st.push_back({x0 + .012 * std::sin(y * 14 + k), y}); } b.band(st, .055); }
  b.waves(-.62, .62, -.36, 2, .1, .05); for (int k = -2; k <= 2; k++) b.disc(k * .1, -.28 + (k % 2 ? .04 : .07), .03, 8);
}
// Hartford: the great oak of the charter
SYM(sOak) {
  b.c = d.a; b.poly({{-.13, -.56}, {.13, -.56}, {.07, -.36}, {.07, -.12}, {-.07, -.12}, {-.07, -.36}}); b.poly({{-.3, -.6}, {.3, -.6}, {.12, -.5}, {-.12, -.5}});
  b.band({{0, -.2}, {-.2, -.02}, {-.38, .12}}, .08, .05); b.band({{0, -.16}, {.22, .0}, {.42, .14}}, .08, .05); b.band({{0, -.14}, {-.06, .1}, {-.14, .3}}, .07, .05); b.band({{0, -.14}, {.08, .12}, {.16, .32}}, .07, .05);
  b.c = d.m; const double cl[11][3] = {{-.5, .16, .16}, {-.38, .32, .18}, {-.16, .42, .2}, {.1, .44, .2}, {.33, .36, .19}, {.5, .2, .16}, {-.26, .18, .15}, {.26, .2, .15}, {0, .26, .19}, {-.08, .5, .14}, {.22, .52, .12}};
  for (auto &c : cl) b.disc(c[0], c[1], c[2], 20);
  b.c = d.field; for (auto &c : {V2{-.3, .1}, V2{.32, .12}, V2{.0, .14}}) b.disc(c.x, c.y, .05, 10);
  b.c = d.a; b.band({{-.04, .0}, {-.1, .14}}, .05); b.band({{.04, .0}, {.12, .16}}, .05);
}
// the Lehigh Valley and Bethlehem, the Christmas City: the star
SYM(sStar8) {
  b.c = d.m; Poly st; for (int i = 0; i < 16; i++) { double a = PI_ / 2 + PI_ * i / 8, r = i % 4 == 0 ? .7 : i % 2 == 0 ? .4 : .12; st.push_back({r * std::cos(a), r * std::sin(a)}); } b.poly(st);
  b.c = d.field; for (int i = 0; i < 4; i++) { double a = PI_ / 2 + PI_ * i / 2; b.bar(0, 0, .55 * std::cos(a), .55 * std::sin(a), .018); }
  b.c = d.s; b.poly(starP(0, 0, .15, .05, 4, PI_ / 4));
}
// Wilkes-Barre/Scranton and the coal mines: a mine cart on its rails
SYM(sCart) {
  b.c = d.a; for (int i = 0; i < 6; i++) { double x = -.36 + i * .145, y = .18 + .06 * ((i * 7) % 3); b.poly(ell(x, y, .11, .09, i * .7, 7)); } b.poly(ell(0, .3, .12, .1, .3, 7));
  b.c = d.m; b.poly({{-.5, .2}, {.5, .2}, {.4, -.3}, {-.4, -.3}}); b.c = d.field; b.rect(-.42, .06, .42, .09); b.rect(-.36, -.16, .36, -.13);
  b.c = d.m; b.rect(-.56, .2, .56, .26);
  b.c = d.s; for (int sd = -1; sd <= 1; sd += 2) { b.disc(sd * .26, -.34, .13, 18); b.c = d.field; b.disc(sd * .26, -.34, .045, 10); b.c = d.s; }
  b.rect(-.7, -.5, .7, -.46); for (int i = 0; i < 7; i++) b.rect(-.66 + i * .22, -.56, -.6 + i * .22, -.5);
}
// Hershey, the chocolate town: a cocoa pod
SYM(sCocoa) {
  b.push(); b.rot(-.5); b.c = d.m; b.poly(leafP({0, -.6}, {0, .58}, 0, .27, 0, 16));
  b.c = d.a; for (int k = -2; k <= 2; k++) { if (!k) continue; Poly rg; for (int i = 0; i <= 12; i++) { double t = .1 + .8 * i / 12.0, y = -.6 + 1.18 * t, w = .27 * std::pow(std::sin(PI_ * t), .75); rg.push_back({w * k * .38, y}); } b.band(rg, .025); }
  b.c = d.s; b.bar(0, .56, 0, .7, .05); b.pop();
  b.c = d.s; b.poly(leafP({.3, .56}, {.66, .4}, .15, .11));
}
// Rockford, the stone ford on the river: a cairn
SYM(sCairn) {
  b.c = d.s; b.waves(-.62, .62, -.5, 2, .09, .04);
  const double st[5][4] = {{0, -.34, .46, .13}, {.03, -.12, .35, .12}, {-.03, .08, .27, .11}, {.02, .26, .19, .09}, {0, .41, .11, .07}};
  for (auto &s0 : st) { b.c = d.a; b.poly(ell(s0[0], s0[1] - .03, s0[2], s0[3], 0, 22)); b.c = d.m; b.poly(ell(s0[0], s0[1], s0[2] * .97, s0[3] * .85, 0, 22)); }
}
// Loveland, the Sweetheart City, under the Rockies
SYM(sHeart) {
  Poly h; for (int i = 0; i < 40; i++) { double t = 2 * PI_ * i / 40, x = 16 * std::pow(std::sin(t), 3), y = 13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t); h.push_back({x * .038, y * .038 + .06}); }
  b.c = d.m; b.poly(h);
  b.c = d.s; b.poly({{-.4, -.14}, {-.17, .14}, {-.05, .02}, {.12, .22}, {.4, -.14}, {.2, -.36}, {0, -.48}, {-.2, -.36}});
  b.c = d.m; b.poly({{-.17, .14}, {-.12, .08}, {-.15, .06}, {-.2, .1}}); b.poly({{.12, .22}, {.2, .12}, {.14, .13}, {.1, .1}, {.06, .14}});
  b.c = d.a; b.disc(.28, .36, .07, 14);
}
// Cedar Park, in Texas: a cowboy boot with its spur
SYM(sBoot) {
  b.c = d.m; b.poly({{-.26, .62}, {-.1, .62}, {-.02, .52}, {.06, .62}, {.2, .62}, {.17, .2}, {.2, .0}, {.32, -.12}, {.5, -.2}, {.66, -.25}, {.76, -.28}, {.76, -.34}, {.66, -.39}, {.3, -.39}, {.1, -.36}, {-.04, -.3}, {-.08, -.38}, {-.32, -.38}, {-.33, -.1}, {-.3, .3}});
  b.c = d.s; b.poly({{-.32, -.38}, {-.06, -.38}, {-.1, -.52}, {-.3, -.52}}); b.band({{.66, -.39}, {.3, -.39}, {.1, -.36}, {-.04, -.3}}, .035);
  b.band({{-.2, .48}, {-.06, .36}, {.06, .46}, {.0, .28}, {-.12, .2}, {-.22, .28}}, .028); b.band({{-.24, .06}, {.1, .06}}, .028);
  b.c = d.a; b.bar(-.33, -.4, -.5, -.42, .035); b.poly(starP(-.56, -.42, .12, .045, 6));
}
// Des Moines and Iowa: an ear of corn
SYM(sCorn) {
  b.push(); b.rot(-.35);
  b.c = d.s; b.poly(leafP({0, -.58}, {-.38, .26}, -.12, .12)); b.poly(leafP({0, -.58}, {.36, .3}, .14, .12));
  b.c = d.m; b.poly(ell(0, .08, .19, .5, 0, 26));
  b.c = d.a; for (double y = -.34; y <= .5; y += .085) { double dy = (y - .08) / .5, hw = .19 * std::sqrt(std::max(0.0, 1 - dy * dy)) - .01; if (hw > .02) b.rect(-hw, y - .008, hw, y + .008); }
  for (double x : {-.065, .065}) b.rect(x - .008, -.36, x + .008, .52);
  b.c = d.s; b.poly(leafP({0, -.6}, {-.1, .02}, -.06, .07)); b.pop();
}
// Milwaukee: hops on the vine
SYM(sHops) {
  b.c = d.s; b.bar(0, .38, 0, .52, .04); b.poly(leafP({0, .5}, {-.4, .66}, .1, .1)); b.poly(leafP({0, .5}, {.4, .66}, -.1, .1)); b.poly(leafP({0, .5}, {0, .78}, 0, .09));
  const int rows = 6; for (int r = rows - 1; r >= 0; r--) { double y = .3 - r * .15, hw = .32 * std::sin(PI_ * (r + .6) / (rows + .2)); int n = std::max(1, (int)std::round(hw / .11));
    for (int i = 0; i < n; i++) { double x = n == 1 ? 0 : -hw + .11 + (2 * hw - .22) * i / (n - 1); Poly sc; sc.push_back({x - .11, y}); for (int k = 0; k <= 8; k++) { double a = PI_ + PI_ * k / 8; sc.push_back({x + .11 * std::cos(a), y - .02 + .16 * std::sin(a)}); } sc.push_back({x + .11, y});
      b.c = d.field; b.poly(moved(sc, 0, -.015)); b.c = d.m; b.poly(sc); } }
}
// Springfield: a fountain (a spring)
SYM(sFountain) {
  b.c = d.m; b.poly(leafP({0, .1}, {0, .68}, 0, .05));
  for (int sd = -1; sd <= 1; sd += 2) { Poly a, c; for (int i = 0; i <= 10; i++) { double t = i / 10.0; a.push_back(qb({sd * .3, -.04}, {sd * .52, .06}, {sd * .54, -.38}, t)); c.push_back(qb({0, .62}, {sd * .2, .7}, {sd * .2, .02}, t)); } b.band(a, .045, .02); b.band(c, .035, .015); }
  b.c = d.s; b.poly({{-.34, -.05}, {.34, -.05}, {.24, -.15}, {.0, -.2}, {-.24, -.15}}); b.rect(-.05, -.42, .05, -.15); b.rect(-.035, -.05, .035, .1);
  b.poly({{-.58, -.42}, {.58, -.42}, {.48, -.58}, {-.48, -.58}});
  b.c = d.m; b.waves(-.5, .5, -.47, 1, .1, .03, .015, 12);
}
// Tucson: a saguaro against the desert sun
SYM(sSaguaro) {
  b.c = d.a; b.disc(0, .06, .46, 34);
  b.c = d.m; b.poly(rrect(-.11, -.58, .11, .56, .11, 5));
  b.poly(rrect(-.42, -.14, -.05, -.02, .06, 3)); b.poly(rrect(-.42, -.14, -.3, .3, .06, 4));
  b.poly(rrect(.05, .04, .38, .16, .06, 3)); b.poly(rrect(.26, .04, .38, .44, .06, 4));
  b.c = d.field; b.rect(-.012, -.5, .012, .48); b.rect(-.372, -.06, -.348, .24); b.rect(.308, .1, .332, .38);
  b.c = d.s; b.rect(-.64, -.66, .64, -.56);
}
// Manitoba: a bison on the prairie
SYM(sBison) {
  b.c = d.s; b.rect(-.72, -.64, .72, -.56);
  b.c = d.m; b.poly({{-.66, -.12}, {-.64, -.2}, {-.54, -.38}, {-.44, -.3}, {-.36, -.34}, {-.36, -.58}, {-.25, -.58}, {-.23, -.34}, {0, -.3}, {.14, -.3}, {.18, -.58}, {.29, -.58}, {.33, -.3},
    {.44, -.24}, {.54, -.08}, {.62, -.12}, {.64, -.04}, {.56, .0}, {.5, .06}, {.36, .12}, {.2, .16}, {.02, .3}, {-.12, .38}, {-.26, .38}, {-.38, .3}, {-.48, .18}, {-.58, .08}, {-.65, -.02}});
  b.c = d.a; b.poly(leafP({-.5, .16}, {-.44, .3}, -.35, .035));
  b.c = d.field; b.disc(-.55, .02, .025, 8); b.band({{-.36, .0}, {-.3, -.14}, {-.34, -.26}}, .02);
}
// San Diego: a curling wave
SYM(sWave) {
  b.c = d.m; b.poly({{-.66, -.46}, {-.56, -.14}, {-.4, .2}, {-.12, .46}, {.2, .54}, {.44, .44}, {.54, .24}, {.46, .06}, {.28, .02}, {.3, .16}, {.22, .26}, {.08, .24}, {-.02, .1}, {.0, -.1}, {.16, -.3}, {.42, -.42}, {.66, -.46}});
  b.c = d.s; b.poly({{-.46, -.46}, {-.38, -.18}, {-.24, .1}, {-.04, .3}, {-.12, .1}, {-.16, -.1}, {-.06, -.32}, {.14, -.46}});
  b.c = d.m; for (int i = 0; i < 4; i++) { double a = PI_ * (.15 + .2 * i); V2 p{.32 + .2 * std::cos(a), .3 + .22 * std::sin(a)}; b.poly(leafP(p, p + V2{.08 + .03 * i, .1 - .05 * i}, .2, .03)); }
  b.c = d.a; b.waves(-.62, .62, -.55, 1, .1, .04);
}
// Calgary, the Stampede city: a lucky horseshoe
SYM(sHorseshoe) {
  const double cy0 = .02, r0 = .3, r1 = .52, a0 = -PI_ * .22, a1 = PI_ * 1.22;   // open at the top: the luck stays in
  Poly hs; const int n = 30; for (int i = 0; i <= n; i++) { double a = a0 + (a1 - a0) * i / n; hs.push_back({r1 * std::cos(a + PI_), cy0 + r1 * std::sin(a + PI_) * 1.08}); }
  for (int i = n; i >= 0; i--) { double a = a0 + (a1 - a0) * i / n; hs.push_back({r0 * std::cos(a + PI_), cy0 + r0 * std::sin(a + PI_) * 1.08}); }
  for (auto &v : hs) v.y = -v.y + .04;
  b.push(); b.tr(0, .06); b.sc(1, -1); b.c = d.m; b.poly(hs);
  for (int sd = -1; sd <= 1; sd += 2) { double a = sd < 0 ? a1 : a0; V2 p{(r0 + r1) * .5 * std::cos(a + PI_), -(cy0 + (r0 + r1) * .5 * std::sin(a + PI_) * 1.08) + .04}; b.poly(rrect(p.x - .13, p.y - .04, p.x + .13, p.y + .05, .02)); }
  b.c = d.a; for (int i = 0; i < 8; i++) { double a = a0 + .3 + (a1 - a0 - .6) * i / 7, r = (r0 + r1) * .5; b.poly(rrect(r * std::cos(a + PI_) - .025, -(cy0 + r * std::sin(a + PI_) * 1.08) + .04 - .035, r * std::cos(a + PI_) + .025, -(cy0 + r * std::sin(a + PI_) * 1.08) + .04 + .035, .01)); }
  b.pop(); b.c = d.s; b.poly(starP(0, .02, .17, .07, 5));
}
// Bakersfield and the Kern County oil fields: a derrick
SYM(sDerrick) {
  b.c = d.m; b.bar(-.38, -.55, -.07, .5, .055); b.bar(.38, -.55, .07, .5, .055);
  for (int k = 0; k < 5; k++) { double y0 = -.55 + k * .21, y1 = y0 + .21, w0 = .38 - (y0 + .55) * .29, w1 = .38 - (y1 + .55) * .29; b.bar(-w0, y0, w0, y0, .035); b.bar(-w0, y0, w1, y1, .022); b.bar(w0, y0, -w1, y1, .022); }
  b.rect(-.11, .5, .11, .6); b.bar(0, .6, 0, .7, .03);
  b.c = d.s; b.poly({{0, .7}, {.18, .65}, {0, .6}}); b.rect(-.56, -.62, .56, -.54);
}
// Ontario, in the vineyards of the Inland Empire: grapes
SYM(sGrapes) {
  b.c = d.s; b.bar(0, .3, .04, .5, .045); b.poly(leafP({.04, .42}, {-.44, .56}, .12, .14)); b.poly(leafP({.04, .42}, {.48, .62}, -.1, .12));
  b.band({{.06, .46}, {.2, .42}, {.26, .32}, {.2, .26}, {.14, .3}}, .025);
  const double gp[10][2] = {{-.24, .2}, {-.08, .22}, {.08, .22}, {.24, .2}, {-.16, .04}, {0, .05}, {.16, .04}, {-.08, -.12}, {.08, -.12}, {0, -.28}};
  for (int i = 9; i >= 0; i--) { b.c = d.field; b.disc(gp[i][0], gp[i][1], .105, 18); b.c = d.m; b.disc(gp[i][0], gp[i][1], .088, 18); b.c = d.a; b.disc(gp[i][0] - .03, gp[i][1] + .03, .02, 8); }
}
// San Jose and the old mission road: a mission bell on its post
SYM(sMissionBell) {
  b.c = d.m; b.rect(-.4, -.6, -.31, .36); b.ring(-.08, .36, .23, .32, 0, PI_, 18); b.rect(.15, .24, .24, .36); b.rect(-.52, -.66, -.2, -.58);
  b.c = d.a; b.poly(moved(mirror({{0, .24}, {.08, .23}, {.11, .18}, {.12, .06}, {.15, -.08}, {.21, -.16}, {.2, -.2}, {0, -.2}}), .195, 0));
  b.c = d.s; b.disc(.195, -.24, .04, 10);
}
// the Coachella Valley: wind turbines in the pass
SYM(sTurbine) {
  auto tb = [&](double x, double y, double s0, double sp, unsigned char col) {
    b.push(); b.tr(x, y); b.sc(s0, s0); b.c = col; b.poly({{-.05, -.62}, {.05, -.62}, {.025, .16}, {-.025, .16}}); b.disc(0, .2, .05, 12);
    for (int k = 0; k < 3; k++) { double a = sp + k * 2 * PI_ / 3; V2 dd{std::cos(a), std::sin(a)}; b.poly(leafP(V2{0, .2} + dd * .03, V2{0, .2} + dd * .6, .06, .05, 1)); } b.pop(); };
  b.c = d.a; b.poly(sector(.26, -.48, .3, 0, PI_, 18));
  tb(-.36, -.12, .55, .9, d.s); tb(.08, .0, 1, .3, d.m);
  b.c = d.m; b.rect(-.66, -.62, .66, -.54);
}
// Abbotsford, the city in the country: a barn and its silo
SYM(sBarn) {
  b.c = d.a; b.poly(rrect(.4, -.52, .62, .28, .02)); b.disc(.51, .28, .11, 16); b.c = d.field; for (int i = 0; i < 4; i++) b.rect(.4, -.4 + i * .18, .62, -.385 + i * .18);
  b.c = d.m; b.poly({{-.44, -.52}, {.36, -.52}, {.36, .08}, {.26, .3}, {-.04, .46}, {-.34, .3}, {-.44, .08}});
  b.c = d.s; b.band({{-.48, .06}, {-.36, .32}, {-.04, .5}, {.28, .32}, {.4, .06}}, .05);
  b.rect(-.24, -.52, .16, -.1); b.c = d.m; b.bar(-.22, -.5, .14, -.12, .03); b.bar(.14, -.5, -.22, -.12, .03); b.rect(-.045, -.52, -.035, -.1);
  b.c = d.s; b.rect(-.12, .12, .04, .26); b.rect(-.66, -.6, .66, -.52);
}
// Henderson, in the Mojave: a Joshua tree
SYM(sJoshua) {
  b.c = d.m; b.band({{0, -.6}, {.01, -.3}, {0, -.08}}, .15, .12);
  const Poly br[4] = {{{0, -.1}, {-.2, .06}, {-.3, .3}}, {{0, -.06}, {.2, .12}, {.38, .2}, {.46, .4}}, {{0, -.08}, {.04, .2}, {-.02, .46}}, {{-.2, .06}, {-.44, .12}, {-.52, .02}}};
  for (auto &p : br) b.band(p, .1, .07);
  b.c = d.s; for (auto &p : br) { V2 e = p.back(); b.poly(starP(e.x, e.y, .19, .07, 9)); }
  b.c = d.m; b.rect(-.6, -.66, .6, -.58);
}
// Buffalo: a cavalry sabre
SYM(sSabre) {
  b.push(); b.tr(.02, -.02); b.rot(-.62);
  Poly bl; const int n = 14; V2 a{0, -.16}, c{.1, .3}, e{.02, .74};
  for (int i = 0; i <= n; i++) { double t = (double)i / n; V2 p = qb(a, c, e, t), tg = (c - a) * (2 * (1 - t)) + (e - c) * (2 * t); double tl = len(tg); V2 nn{-tg.y / tl, tg.x / tl}; double w = .085 * (1 - std::pow(t, 4)); bl.push_back(p + nn * w); }
  for (int i = n; i >= 0; i--) { double t = (double)i / n; V2 p = qb(a, c, e, t), tg = (c - a) * (2 * (1 - t)) + (e - c) * (2 * t); double tl = len(tg); V2 nn{-tg.y / tl, tg.x / tl}; double w = .065 * (1 - std::pow(t, 2.2)); bl.push_back(p - nn * w); }
  b.c = d.m; b.poly(bl);
  Poly fu; for (int i = 0; i <= 8; i++) { double t = .04 + .55 * i / 8; fu.push_back(qb(a, c, e, t) + V2{.012, 0}); } b.c = d.a; b.band(fu, .022, .008);
  b.c = d.s; b.band({{.16, -.17}, {.24, -.32}, {.17, -.48}, {.04, -.54}}, .04);
  b.poly(rrect(-.19, -.2, .19, -.14, .03)); b.disc(-.19, -.17, .04, 10);
  b.c = d.a; b.poly(rrect(-.045, -.5, .045, -.2, .02)); b.c = d.s; for (int i = 0; i < 4; i++) b.bar(-.045, -.46 + i * .07, .045, -.42 + i * .07, .016);
  b.disc(0, -.54, .06, 12);
  b.pop();
}
// Detroit: an angel's wing, raised
SYM(sWing) {
  const V2 O{-.46, -.48};
  // the long feathers, fanned from the shoulder: the lower ones first, each upper one laid over the one below
  for (int k = 0; k < 7; k++) { double ang = -.2 + k * .29, l = .66 + k * .06; V2 dir{std::cos(ang), std::sin(ang)}, a = O + dir * .1, tp = O + dir * l;
    b.c = d.field; b.poly(leafP(a - dir * .02, tp + dir * .03, .06, .15, 3)); b.c = d.m; b.poly(leafP(a, tp, .06, .125, 3));
    b.c = d.field; b.band({O + dir * (l * .5), O + dir * (l * .9)}, .014, .006); }
  // the coverts over their roots: two rows of rounded feathers, then the shoulder
  for (int row = 0; row < 2; row++) { const double r = row ? .22 : .4; const int n = row ? 4 : 6;
    for (int i = n - 1; i >= 0; i--) { double ang = -.1 + (1.5 + .1) * i / (n - 1); V2 c = O + V2{std::cos(ang), std::sin(ang)} * r;
      b.c = d.field; b.disc(c.x, c.y, row ? .12 : .11, 16); b.c = d.m; b.disc(c.x, c.y, row ? .1 : .09, 16); } }
  b.c = d.field; b.disc(O.x + .05, O.y + .05, .13, 16); b.c = d.m; b.disc(O.x + .05, O.y + .05, .11, 16);
}
// ---- the name-themed set: each symbol ties to the club's name, and none is the club's own mark ----
SYM(nPaw) { b.c = d.m; b.poly(mirror({{0, .08}, {.18, .04}, {.3, -.12}, {.28, -.32}, {.12, -.42}, {0, -.38}})); const double t[4][3] = {{-.36, .16, .12}, {-.13, .36, .13}, {.13, .36, .13}, {.36, .16, .12}};
  for (auto &q : t) b.poly(ell(q[0], q[1], q[2] * .85, q[2], q[0] * -.6, 18)); b.c = d.s; for (auto &q : t) b.poly(leafP({q[0] * 1.05, q[1] + q[2] * .7}, {q[0] * 1.2, q[1] + q[2] * 1.5}, 0, .035)); }
SYM(nClaws) { for (int k = -1; k <= 1; k++) { b.c = d.m; b.poly(leafP({k * .26 - .16, .6}, {k * .26 + .16, -.6}, .08 * k + .06, .09)); } }
SYM(nCatEye) { b.c = d.m; b.poly(leafP({-.66, 0}, {.66, 0}, 0, .36, 0, 20)); b.c = d.s; b.disc(0, 0, .3, 26); b.c = d.a; b.disc(0, 0, .22, 22); b.c = D; b.poly(leafP({0, -.3}, {0, .3}, 0, .06)); b.c = L; b.disc(.09, .1, .04, 8); }
SYM(nTuque) { b.c = d.m; Poly p; for (int i = 0; i <= 16; i++) { double a = PI_ * i / 16; p.push_back({.42 * std::cos(a), -.05 + .5 * std::sin(a)}); } b.poly(p); b.poly(leafP({.15, .38}, {.62, .1}, -.2, .14, 1));
  b.c = d.s; b.poly(rrect(-.5, -.4, .5, -.05, .05)); b.c = d.a; for (int i = 0; i < 6; i++) b.rect(-.46 + i * .16, -.33, -.4 + i * .16, -.12); b.c = L; b.disc(.66, .06, .1, 14); }
SYM(nLaurel) { for (int sd = -1; sd <= 1; sd += 2) { b.c = d.m; Poly st; for (int i = 0; i <= 12; i++) { double a = -PI_ * .45 + PI_ * .9 * i / 12; st.push_back({sd * .5 * std::cos(a), .5 * std::sin(a) - .02}); } b.band(st, .035);
    for (int i = 1; i < 12; i++) { V2 p = st[(size_t)i], q = st[(size_t)i + 1], u = q - p; u = u * (1 / len(u)); V2 n{-u.y * sd, u.x * sd}; b.poly(leafP(p, p + u * .1 + n * .14, 0, .045, 0, 6)); b.poly(leafP(p, p + u * .1 - n * .14, 0, .045, 0, 6)); } }
  b.c = d.s; b.poly({{-.12, -.5}, {.12, -.5}, {.18, -.62}, {0, -.54}, {-.18, -.62}}); }
SYM(nStorm) { b.c = d.m; for (auto &c : {V2{-.3, .2}, V2{-.05, .34}, V2{.25, .26}, V2{.42, .12}, V2{-.46, .06}}) b.disc(c.x, c.y, c.x == -.05 ? .27 : .2, 22); b.poly(rrect(-.6, -.06, .6, .14, .1));
  b.c = d.s; for (int i = 0; i < 6; i++) { double x = -.42 + i * .17; b.poly(leafP({x, -.14}, {x - .06, -.5 + (i % 2) * .1}, 0, .03)); } }
SYM(nSamara) { for (int sd = -1; sd <= 1; sd += 2) { b.c = d.m; b.poly(leafP({0, -.3}, {sd * .62, .48}, sd * -.12, .17)); b.c = d.field; b.band({{sd * .05, -.2}, {sd * .5, .42}}, .015, .005); }
  b.c = d.s; b.poly(ell(-.1, -.36, .12, .09, .4, 14)); b.poly(ell(.1, -.36, .12, .09, -.4, 14)); b.bar(0, -.4, 0, -.62, .03); }
SYM(nWindsock) { b.c = d.s; b.rect(-.56, -.66, -.5, .5); b.disc(-.53, .52, .05, 10); b.c = d.m; Poly s0; for (int i = 0; i <= 10; i++) { double t = i / 10.0; s0.push_back({-.5 + 1.15 * t, .36 - .14 * t + .04 * std::sin(t * 9)}); } b.band(s0, .34, .16);
  b.c = d.a; for (int k = 1; k < 5; k += 2) { double t0 = k / 5.0, t1 = (k + 1) / 5.0; Poly sg; for (int i = 0; i <= 4; i++) { double t = t0 + (t1 - t0) * i / 4; sg.push_back({-.5 + 1.15 * t, .36 - .14 * t + .04 * std::sin(t * 9)}); } b.band(sg, .34 - .18 * t0, .34 - .18 * t1); }
  b.c = d.m; for (int i = 0; i < 3; i++) b.bar(-.2 + i * .25, -.3 - i * .06, .2 + i * .25, -.3 - i * .06, .03); }
SYM(nBugle) { b.c = d.m; b.rect(-.4, .14, .3, .24); b.ring(.3, -.01, .15, .25, -PI_ / 2, PI_ / 2, 14); b.rect(-.28, -.26, .3, -.16); b.poly({{-.28, -.27}, {-.28, -.15}, {-.66, .04}, {-.66, -.46}});
  b.poly(rrect(-.5, .12, -.4, .26, .02)); b.c = d.s; b.rect(.02, -.26, .08, .24); b.band({{-.1, -.26}, {-.04, -.46}, {.12, -.5}, {.2, -.4}}, .03); b.poly(leafP({.2, -.42}, {.24, -.66}, 0, .06)); }
SYM(nTrident) { b.c = d.m; b.bar(0, -.66, 0, .3, .08); b.poly(rrect(-.36, .18, .36, .28, .04)); for (int k = -1; k <= 1; k++) { double x = k * .3; b.rect(x - .04, .24, x + .04, .5); b.poly({{x - .1, .48}, {x + .1, .48}, {x, .7}}); }
  b.c = d.m; b.poly({{-.04, -.62}, {.04, -.62}, {0, -.74}}); }
SYM(nIsland) { b.c = d.s; b.poly(ell(0, -.3, .6, .16, 0, 24)); b.c = d.m; b.waves(-.7, .7, -.48, 2, .1, .05); Poly tk; for (int i = 0; i <= 8; i++) tk.push_back(qb({.08, -.24}, {.16, .05}, {-.02, .34}, i / 8.0)); b.band(tk, .08, .05);
  for (auto &t : {V2{-.46, .2}, V2{-.34, .58}, V2{.06, .62}, V2{.42, .48}, V2{.5, .18}}) b.poly(leafP({-.02, .36}, t, -.12, .09, 1)); }
SYM(nRangerHat) { b.c = d.m; b.poly(ell(0, -.18, .7, .16, 0, 30)); b.poly({{-.36, -.16}, {.36, -.16}, {.26, .26}, {.1, .4}, {0, .32}, {-.1, .4}, {-.26, .26}}); b.c = d.s; b.poly({{-.35, -.14}, {.35, -.14}, {.33, -.04}, {-.33, -.04}});
  b.c = d.field; b.poly(leafP({0, .34}, {0, .06}, 0, .04)); b.c = d.a; b.poly(starP(.2, -.09, .05, .02, 5)); }
SYM(nPlane) { b.c = d.m; b.poly({{-.62, -.08}, {.66, .42}, {-.12, -.18}}); b.c = d.s; b.poly({{-.12, -.18}, {.66, .42}, {-.02, -.48}}); b.c = d.a; b.poly({{-.12, -.18}, {.66, .42}, {-.2, -.34}});
  b.c = d.m; for (int i = 0; i < 3; i++) b.band({{-.66 + i * .05, -.36 - i * .1}, {-.4 + i * .06, -.34 - i * .1}}, .03); }
SYM(nIceberg) { b.c = d.s; b.poly({{-.62, -.12}, {-.4, -.1}, {-.28, .38}, {-.08, .2}, {.08, .58}, {.32, .1}, {.48, -.1}, {.64, -.12}, {.4, -.62}, {-.3, -.62}}); b.c = d.m; b.poly({{-.4, -.1}, {-.28, .38}, {-.08, .2}, {.08, .58}, {.32, .1}, {.48, -.1}});
  b.c = d.a; b.poly({{.08, .58}, {.32, .1}, {.48, -.1}, {.16, -.1}}); b.c = d.m; b.waves(-.7, .7, -.12, 1, .1, .04); }
SYM(nCapStar) { b.c = d.m; Poly p; for (int i = 0; i <= 24; i++) { double a = -PI_ * .2 + PI_ * 1.4 * i / 24; p.push_back({.42 * std::cos(a), .14 + .42 * std::sin(a)}); } p.push_back({0, -.66}); b.poly(p);
  b.c = d.s; b.disc(0, .14, .3, 26); b.c = d.m; b.poly(starP(0, .13, .25, .1, 5)); }
SYM(nHawk) { b.c = d.m; b.poly({{0, .3}, {.14, .2}, {.5, .3}, {.72, .22}, {.5, .06}, {.24, .0}, {.12, -.26}, {.2, -.5}, {0, -.42}, {-.2, -.5}, {-.12, -.26}, {-.24, .0}, {-.5, .06}, {-.72, .22}, {-.5, .3}, {-.14, .2}});
  b.poly(ell(0, .34, .09, .1, 0, 14)); b.c = d.a; b.poly({{-.03, .3}, {.03, .3}, {0, .22}}); b.c = d.field; for (int sd = -1; sd <= 1; sd += 2) for (int i = 0; i < 3; i++) b.bar(sd * (.36 + i * .1), .2, sd * (.4 + i * .1), .08, .02); }
SYM(nAvalanche) { b.c = d.m; b.poly({{-.7, -.5}, {-.05, .58}, {.7, -.5}}); b.c = d.s; b.poly({{-.05, .58}, {.7, -.5}, {.2, -.5}, {.12, .1}});
  b.c = L; b.poly({{-.05, .58}, {-.22, .3}, {-.1, .34}, {.02, .26}, {.1, .36}}); for (auto &c : {V2{-.34, -.1}, V2{-.2, -.28}, V2{-.42, -.34}, V2{-.06, -.42}, V2{-.3, -.46}}) b.disc(c.x, c.y, .08, 12); }
SYM(nDipper) { const V2 st[7] = {{-.6, .3}, {-.34, .36}, {-.1, .24}, {.1, .1}, {.12, -.22}, {.56, -.26}, {.58, .06}}; b.c = d.s; for (int i = 0; i < 6; i++) b.bar(st[i].x, st[i].y, st[i + 1].x, st[i + 1].y, .025); b.bar(st[3].x, st[3].y, st[6].x, st[6].y, .025);
  b.c = d.m; for (int i = 0; i < 7; i++) b.poly(starP(st[i].x, st[i].y, i == 6 ? .14 : .1, .035, 4)); b.poly(starP(-.3, -.36, .07, .025, 4)); }
SYM(nForest) { b.c = d.s; b.disc(.36, .36, .16, 20); b.c = d.field; b.disc(.42, .4, .14, 20); for (int k = -2; k <= 2; k++) { double x = k * .28, h = k == 0 ? .78 : std::abs(k) == 1 ? .62 : .48; b.c = k % 2 ? d.a : d.m; for (int t = 0; t < 3; t++) { double y = -.5 + t * h / 3.5, w = .19 - t * .04; b.poly({{x - w, y}, {x + w, y}, {x, y + h * .42}}); } b.rect(x - .03, -.6, x + .03, -.5); } }
SYM(nFang) { b.c = d.s; b.poly(rrect(-.56, .22, .56, .5, .12)); b.c = d.m; b.poly(leafP({-.24, .24}, {-.1, -.6}, -.08, .13, 1)); b.poly(leafP({.24, .24}, {.1, -.6}, .08, .13, 1)); for (int i = -2; i <= 2; i++) b.poly({{i * .1 - .04, .24}, {i * .1 + .04, .24}, {i * .1, .14}}); }
SYM(nSax) { b.push(); b.rot(-.35); b.c = d.m; b.band({{-.06, .66}, {.0, .4}, {.0, -.22}}, .08, .12); b.ring(.14, -.22, .06, .2, PI_, 2 * PI_, 14); b.band({{.28, -.22}, {.34, .14}}, .14, .2); b.poly(ell(.34, .18, .14, .05, 0, 14));
  b.c = d.s; for (int i = 0; i < 4; i++) b.disc(-.08, .26 - i * .13, .045, 10); b.band({{-.08, .66}, {-.2, .72}}, .04); b.pop(); }
SYM(nTrack) { b.c = d.m; b.poly(ell(0, -.18, .4, .46, 0, 26)); const double t[4][2] = {{-.36, .38}, {-.12, .52}, {.12, .52}, {.36, .38}}; for (auto &q : t) b.disc(q[0], q[1], .12, 16); b.c = d.s; b.disc(0, -.22, .14, 14); }
SYM(nTurbine) { b.c = d.m; b.disc(0, 0, .62, 36); b.c = d.field; b.disc(0, 0, .54, 34); b.c = d.m; for (int k = 0; k < 10; k++) { double a = k * 2 * PI_ / 10; b.poly(leafP({.12 * std::cos(a), .12 * std::sin(a)}, {.52 * std::cos(a + .5), .52 * std::sin(a + .5)}, .2, .07)); } b.c = d.s; b.disc(0, 0, .14, 16); b.c = d.a; b.disc(0, 0, .05, 10); }
SYM(nCattail) { b.c = d.s; b.waves(-.7, .7, -.42, 2, .11, .05); b.c = d.a; b.poly(ell(-.36, -.26, .26, .1, .1, 18)); b.c = d.field; b.poly(leafP({-.36, -.26}, {-.18, -.32}, 0, .03));
  for (int k = 0; k < 3; k++) { double x = .02 + k * .2, h = .62 - k * .12; b.c = d.m; b.bar(x, -.36, x + .02, h, .03); b.c = d.s; b.poly(rrect(x - .05, h - .36, x + .07, h - .06, .05)); b.c = d.m; b.poly(leafP({x, -.36}, {x - .2 + k * .2, .1}, .1, .04)); } }
SYM(nCampfire) { b.c = d.s; b.poly(rrect(-.5, -.5, .5, -.38, .05)); b.push(); b.rot(.35); b.poly(rrect(-.5, -.42, .5, -.3, .05)); b.pop(); b.push(); b.rot(-.35); b.poly(rrect(-.5, -.42, .5, -.3, .05)); b.pop();
  b.c = d.m; b.poly({{0, .66}, {.18, .4}, {.34, .1}, {.3, -.2}, {.12, -.34}, {-.12, -.34}, {-.3, -.2}, {-.32, .06}, {-.22, .3}, {-.1, .2}, {-.06, .44}}); b.c = d.a; b.poly({{.0, .3}, {.14, .06}, {.12, -.2}, {-.1, -.2}, {-.14, .0}, {-.06, .08}}); }
SYM(nBarrel) { b.c = d.m; Poly p; for (int i = 0; i <= 12; i++) { double t = i / 12.0, y = -.56 + 1.12 * t; p.push_back({.36 + .08 * std::sin(PI_ * t), y}); } for (int i = 12; i >= 0; i--) { double t = i / 12.0, y = -.56 + 1.12 * t; p.push_back({-.36 - .08 * std::sin(PI_ * t), y}); } b.poly(p);
  b.c = d.s; for (double y : {-.38, .32}) b.poly(rrect(-.42, y, .42, y + .08, .03)); b.c = d.field; for (double x : {-.2, 0.0, .2}) b.rect(x - .01, -.5, x + .01, .5); b.c = d.a; b.poly(ell(0, .56, .36, .07, 0, 20)); }
SYM(nChessKing) { b.c = d.m; b.poly(rrect(-.4, -.64, .4, -.5, .03)); b.poly({{-.32, -.5}, {.32, -.5}, {.2, -.4}, {-.2, -.4}}); b.poly({{-.16, -.4}, {.16, -.4}, {.1, .12}, {-.1, .12}}); b.poly(rrect(-.24, .1, .24, .18, .03)); b.poly(ell(0, .28, .2, .12, 0, 18));
  b.rect(-.04, .38, .04, .68); b.rect(-.12, .5, .12, .58); b.c = d.s; b.rect(-.16, -.2, .16, -.16); }
SYM(nFin) { b.c = d.m; b.poly({{-.4, -.16}, {.0, .62}, {.12, .36}, {.24, .1}, {.4, -.16}}); b.c = d.s; b.poly({{.0, .62}, {.12, .36}, {.24, .1}, {.4, -.16}, {.16, -.16}});
  b.c = d.m; b.waves(-.7, .7, -.22, 4, .12, .05); }
SYM(nWhirl) { for (int k = 0; k < 3; k++) { Poly s0; for (int i = 0; i <= 30; i++) { double t = i / 30.0, a = k * 2 * PI_ / 3 + t * 3.6, r = .06 + .6 * t; s0.push_back({r * std::cos(a), r * std::sin(a) * .9}); } b.c = k == 1 ? d.s : d.m; b.band(s0, .04, .13); } b.c = d.a; b.disc(0, 0, .08, 12); }
SYM(nAxe) { b.push(); b.tr(-.08, -.04); b.rot(.55); b.c = d.s; b.poly(rrect(-.05, -.7, .05, .7, .03));
  b.c = d.m; b.poly({{-.06, .66}, {-.06, .38}, {.16, .36}, {.34, .24}, {.46, .34}, {.5, .52}, {.46, .7}, {.34, .8}, {.16, .68}}); b.c = d.a; b.band({{.34, .24}, {.46, .34}, {.5, .52}, {.46, .7}, {.34, .8}}, .045); b.pop(); }
SYM(nShield) { b.c = d.m; Poly p{{-.46, .56}, {.46, .56}, {.46, .1}}; for (int i = 1; i <= 10; i++) { double a = PI_ / 2 * i / 10; p.push_back({.46 * std::cos(a), .1 - .7 * std::sin(a)}); } for (int i = 9; i >= 0; i--) { double a = PI_ / 2 * i / 10; p.push_back({-.46 * std::cos(a), .1 - .7 * std::sin(a)}); } b.poly(p);
  b.c = d.s; b.rect(-.07, -.56, .07, .52); b.rect(-.42, .14, .42, .28); b.c = d.a; b.poly(starP(0, .21, .1, .04, 4)); }
SYM(nTorch) { b.c = d.s; b.poly({{-.16, .06}, {.16, .06}, {.06, -.62}, {-.06, -.62}}); b.poly(rrect(-.22, .04, .22, .14, .03)); b.c = d.m; b.poly({{0, .72}, {.16, .5}, {.2, .3}, {.1, .16}, {-.1, .16}, {-.2, .3}, {-.14, .48}, {-.06, .4}});
  b.c = d.a; b.poly(leafP({0, .2}, {.02, .52}, .1, .07)); for (int i = 0; i < 3; i++) b.rect(-.1 + i * .01, -.1 - i * .16, .1 - i * .01, -.06 - i * .16); }
SYM(nTalon) { b.c = d.m; b.poly(rrect(-.12, .1, .12, .7, .08)); for (int k = -1; k <= 1; k++) b.poly(leafP({k * .1, .12}, {k * .5, -.56}, -.15 * k - (k == 0 ? .1 : 0), .1, 1)); b.poly(leafP({0, .2}, {.42, .3}, .25, .07, 1));
  b.c = d.s; for (int k = -1; k <= 1; k++) b.poly(leafP({k * .44, -.42}, {k * .52, -.62}, k ? -.3 * k : .3, .04)); b.c = d.field; for (int i = 0; i < 4; i++) b.rect(-.12, .55 - i * .1, .12, .565 - i * .1); }
SYM(nCheckers) { b.c = d.s; b.poly(ell(0, -.4, .5, .14, 0, 26)); b.rect(-.5, -.4, .5, -.22); b.poly(ell(0, -.22, .5, .14, 0, 26)); b.c = d.m; b.poly(ell(0, -.02, .5, .14, 0, 26)); b.rect(-.5, -.02, .5, .16); b.poly(ell(0, .16, .5, .14, 0, 26));
  b.c = d.field; b.poly(ell(0, .16, .38, .1, 0, 22)); b.c = d.a; b.poly({{-.3, .26}, {.3, .26}, {.36, .56}, {.18, .4}, {0, .62}, {-.18, .4}, {-.36, .56}}); }
SYM(nPlanet) { b.c = d.s; b.push(); b.rot(.35); b.poly(ell(0, 0, .7, .2, 0, 30)); b.c = d.field; b.poly(ell(0, 0, .58, .13, 0, 30)); b.pop(); b.c = d.m; b.disc(0, 0, .38, 30); b.c = d.a; b.ring(0, 0, .3, .33, PI_ * .6, PI_ * .9, 8);
  b.c = d.s; b.push(); b.rot(.35); Poly f; for (int i = 0; i <= 14; i++) { double a = PI_ * i / 14; f.push_back({.7 * std::cos(a + PI_), .2 * std::sin(a + PI_)}); } for (int i = 14; i >= 0; i--) { double a = PI_ * i / 14; f.push_back({.58 * std::cos(a + PI_), .13 * std::sin(a + PI_)}); } b.poly(f); b.pop();
  b.c = d.m; b.poly(starP(.48, .5, .1, .03, 4)); b.poly(starP(-.52, -.48, .07, .02, 4)); }
SYM(nColumn) { b.c = d.m; b.poly(rrect(-.42, .46, .42, .58, .02)); b.poly({{-.34, .46}, {.34, .46}, {.26, .36}, {-.26, .36}}); b.rect(-.22, -.46, .22, .36); b.poly(rrect(-.36, -.58, .36, -.46, .02));
  b.disc(-.34, .4, .08, 12); b.disc(.34, .4, .08, 12); b.c = d.field; for (int i = -2; i <= 2; i++) b.rect(i * .085 - .015, -.42, i * .085 + .015, .32); b.c = d.s; b.poly({{-.48, .58}, {.48, .58}, {0, .72}}); }
SYM(nCracked) { b.c = d.m; b.poly({{0, -.06}, {-.42, .18}, {0, .42}, {.42, .18}}); b.c = d.s; b.poly({{0, -.06}, {-.42, .18}, {-.42, -.32}, {0, -.56}}); b.c = d.a; b.poly({{0, -.06}, {.42, .18}, {.42, -.32}, {0, -.56}});
  b.c = d.field; b.band({{0, .42}, {.06, .26}, {-.04, .14}, {.04, -.06}, {-.02, -.26}, {.06, -.56}}, .035, .015); b.band({{-.04, .14}, {-.24, .2}}, .025, .01); b.band({{-.02, -.26}, {.22, -.2}}, .025, .01);
  b.c = d.m; b.poly(leafP({.5, .44}, {.66, .62}, 0, .03)); b.poly(leafP({-.52, .46}, {-.66, .56}, 0, .025)); }
SYM(nMarlin) { b.c = d.s; b.waves(-.7, .7, -.44, 2, .11, .05); b.c = d.m; Poly f; V2 p0{-.5, -.2}, p1{0, .56}, p2{.48, -.02}; for (int i = 0; i <= 16; i++) { double t = .05 + .9 * i / 16; V2 p = qb(p0, p1, p2, t); f.push_back(p + V2{0, .13 * std::sin(PI_ * t)}); }
  for (int i = 16; i >= 0; i--) { double t = .05 + .9 * i / 16; V2 p = qb(p0, p1, p2, t); f.push_back(p - V2{0, .06 * std::sin(PI_ * t)}); } b.poly(f); V2 h = qb(p0, p1, p2, .95); b.bar(h.x, h.y, h.x + .26, h.y - .3, .03);
  V2 t0 = qb(p0, p1, p2, .05); b.poly({t0, t0 + V2{-.22, .06}, t0 + V2{-.06, -.04}, t0 + V2{-.1, -.24}}); b.c = d.a; b.poly({qb(p0, p1, p2, .25) + V2{0, .1}, qb(p0, p1, p2, .4) + V2{0, .44}, qb(p0, p1, p2, .62) + V2{0, .14}}); }
SYM(nMoon) { b.c = d.m; b.disc(0, .12, .44, 32); b.c = d.a; for (auto &c : {V2{-.14, .24}, V2{.16, .04}, V2{.06, .34}}) b.disc(c.x, c.y, .07, 12); b.c = d.s; b.poly({{-.72, -.6}, {-.4, -.1}, {-.2, -.32}, {.1, .02}, {.42, -.36}, {.56, -.2}, {.72, -.6}}); }
SYM(nPaws) { for (int k = 0; k < 3; k++) { b.push(); b.tr(-.4 + k * .4, -.4 + k * .4 + (k == 1 ? -.08 : 0)); b.sc(.42, .42); b.rot(-.5); b.c = d.m; b.poly(mirror({{0, .08}, {.18, .04}, {.3, -.12}, {.28, -.32}, {.12, -.42}, {0, -.38}}));
    const double t[4][3] = {{-.36, .16, .12}, {-.13, .36, .13}, {.13, .36, .13}, {.36, .16, .12}}; for (auto &q : t) b.disc(q[0], q[1], q[2], 14); b.pop(); } }
SYM(nAnvil) { b.c = d.m; b.poly({{-.62, .32}, {.5, .32}, {.5, .12}, {.22, .04}, {.18, -.2}, {.36, -.38}, {-.36, -.38}, {-.18, -.2}, {-.22, .04}, {-.4, .14}, {-.62, .22}});
  b.c = d.s; b.poly(rrect(-.42, -.52, .42, -.38, .03)); b.c = d.a; b.rect(-.58, .26, .46, .32); for (int i = 0; i < 4; i++) { double a = PI_ * (.25 + .17 * i); b.bar(.1 + .26 * std::cos(a), .38 + .26 * std::sin(a), .1 + .4 * std::cos(a), .38 + .4 * std::sin(a), .035); } }
SYM(nMask) { b.c = d.m; b.poly({{-.6, .26}, {-.3, .4}, {0, .3}, {.3, .4}, {.6, .26}, {.56, -.06}, {.36, -.24}, {.12, -.18}, {0, -.06}, {-.12, -.18}, {-.36, -.24}, {-.56, -.06}});
  b.c = d.field; b.poly(ell(-.28, .06, .14, .08, .15, 16)); b.poly(ell(.28, .06, .14, .08, -.15, 16)); b.c = d.s; b.band({{-.6, .18}, {-.72, .2}, {-.7, -.5}}, .03); }
SYM(nIgloo) { b.c = d.m; b.poly(sector(0, -.4, .56, 0, PI_, 24)); b.c = d.field; for (int r = 1; r < 4; r++) { double y = -.4 + r * .14, hw = std::sqrt(std::max(0.0, .3136 - (y + .4) * (y + .4))); b.rect(-hw, y - .012, hw, y + .012); for (int i = 0; i < 4; i++) { double x = -hw + (i + .5 + (r % 2) * .5) * hw / 2.2; if (std::fabs(x) < hw - .03) b.rect(x - .01, y, x + .01, y + .14); } }
  b.c = d.s; b.poly(sector(.38, -.4, .2, 0, PI_, 12)); b.c = D; b.poly(sector(.38, -.4, .13, 0, PI_, 10)); b.c = d.m; b.rect(-.7, -.5, .7, -.4); }
SYM(nDipperHoney) { b.c = d.s; b.push(); b.rot(-.6); b.poly(rrect(-.04, 0, .04, .74, .03)); b.c = d.m; for (int i = 0; i < 5; i++) b.poly(ell(0, -.06 - i * .1, .2 - std::fabs(i - 2) * .03, .05, 0, 16)); b.pop();
  b.c = d.a; b.poly(leafP({.34, -.36}, {.3, -.66}, .1, .06)); b.disc(.3, -.64, .06, 10); }
SYM(nSnout) { b.c = d.a; b.poly(ell(0, 0, .7, .44, 0, 34)); b.c = d.m; b.poly(ell(0, 0, .62, .37, 0, 34));
  b.c = d.s; b.poly(ell(-.2, 0, .1, .18, .2, 16)); b.poly(ell(.2, 0, .1, .18, -.2, 16)); }
SYM(nNest) { b.c = d.m; b.poly(ell(-.18, .1, .16, .22, -.2, 18)); b.poly(ell(.12, .14, .17, .23, .15, 18)); b.c = d.s; b.poly(ell(0, -.18, .62, .26, 0, 28)); b.c = d.field; for (int i = 0; i < 6; i++) b.band({{-.56 + i * .2, -.3}, {-.4 + i * .2, -.06}}, .02); b.band({{-.58, -.12}, {.58, -.2}}, .02); }
SYM(nShooting) { b.c = d.s; for (int k = 0; k < 3; k++) b.poly(leafP({-.66 + k * .06, -.5 + k * .16}, {.24, .24}, 0, .05 + k * .015, 1)); b.c = d.m; b.poly(starP(.3, .3, .32, .13, 5, .2)); }
SYM(nHoof) { for (int sd = -1; sd <= 1; sd += 2) { b.c = d.m; Poly h; for (int i = 0; i <= 14; i++) { double t = i / 14.0; h.push_back({sd * (.06 + .26 * std::sin(PI_ * t) * (1 - .3 * t)), .6 - 1.05 * t}); } h.push_back({sd * .06, -.45}); b.poly(h); }
  b.c = d.s; b.disc(-.26, -.6, .06, 10); b.disc(.26, -.6, .06, 10); }
SYM(nBicorne) { b.c = d.m; b.poly({{-.72, .02}, {-.5, .18}, {-.25, .38}, {0, .46}, {.25, .38}, {.5, .18}, {.72, .02}, {.4, -.06}, {0, -.12}, {-.4, -.06}}); b.c = d.s; b.band({{-.68, .02}, {-.4, -.02}, {0, -.08}, {.4, -.02}, {.68, .02}}, .06);
  b.c = d.a; b.disc(.18, .2, .1, 16); b.c = d.m; b.disc(.18, .2, .05, 12); b.c = d.s; b.poly(leafP({.2, .26}, {.34, .52}, .2, .05)); }
SYM(nBolt) { b.c = d.m; b.poly({{.18, .7}, {-.32, .02}, {-.02, .02}, {-.22, -.7}, {.34, .1}, {.04, .1}}); b.c = d.s; for (int sd = -1; sd <= 1; sd += 2) for (int k = 0; k < 3; k++) b.bar(sd * (.32 + k * .07), .3 - k * .14, sd * (.5 + k * .07), .38 - k * .14, .04); }
SYM(nRunnerTrack) { for (int k = 0; k < 3; k++) { b.push(); b.tr(-.36 + k * .36, -.42 + k * .42); b.rot(.6); b.c = d.m; b.bar(0, -.24, 0, .24, .07); for (int sd = -1; sd <= 1; sd += 2) b.bar(0, .02, sd * .18, .24, .07); b.pop(); } }
SYM(nAntlers) { for (int sd = -1; sd <= 1; sd += 2) { b.c = d.m; Poly p{{.1, -.3}, {.26, -.12}, {.44, -.06}, {.62, .02}, {.72, .22}, {.6, .18}, {.66, .4}, {.54, .3}, {.54, .52}, {.44, .34}, {.4, .54}, {.32, .32}, {.24, .42}, {.2, .18}, {.14, -.06}, {.06, -.2}};
    for (auto &v : p) v.x *= sd; b.poly(p); } b.c = d.s; b.poly(ell(0, -.42, .16, .22, 0, 18)); b.c = d.m; b.disc(-.07, -.36, .03, 8); b.disc(.07, -.36, .03, 8); }
SYM(nShell) { b.c = d.m; Poly p{{0, -.5}}; for (int i = 0; i <= 18; i++) { double a = PI_ * .1 + PI_ * .8 * i / 18; p.push_back({.62 * std::cos(a) * (1 + .04 * std::sin(i * 1.7)), -.5 + .95 * std::sin(a)}); } b.poly(p); b.poly(rrect(-.18, -.62, .18, -.44, .04));
  b.c = d.field; for (int k = -3; k <= 3; k++) { double a = PI_ / 2 - k * .2; b.band({{0, -.46}, {.58 * std::cos(a), -.5 + .9 * std::sin(a)}}, .01, .03); } }
SYM(nFeather) { b.push(); b.rot(-.5); b.c = d.m; b.poly(leafP({0, -.5}, {0, .7}, .05, .2, 0, 20)); b.c = d.field; b.band({{0, -.62}, {0, .62}}, .025, .01); for (int i = 0; i < 4; i++) b.bar(0, -.1 + i * .2, (i % 2 ? .18 : -.18), -.02 + i * .2, .02); b.c = d.s; b.bar(0, -.5, 0, -.7, .04); b.pop(); }
SYM(nScepter) { b.push(); b.rot(-.6); b.c = d.s; b.poly(rrect(-.04, -.66, .04, .4, .03)); b.c = d.m; b.disc(0, .5, .13, 18); b.poly(starP(0, .5, .26, .08, 4)); b.c = d.a; b.disc(0, .5, .06, 10); b.c = d.m; for (double y : {-.2, .2}) b.poly(rrect(-.08, y, .08, y + .06, .02)); b.pop(); }
SYM(nLure) { b.c = d.s; b.bar(0, .7, 0, .36, .02); b.ring(0, .3, .04, .07, 0, 2 * PI_, 10); b.c = d.m; b.poly(leafP({0, .26}, {0, -.36}, 0, .2, 0, 16)); b.c = d.a; b.poly(leafP({0, .2}, {0, -.1}, 0, .12)); b.c = d.field; b.disc(-.04, .14, .035, 8);
  b.c = d.s; b.band({{0, -.36}, {0, -.56}, {.12, -.6}, {.16, -.48}}, .025); b.band({{0, -.56}, {-.12, -.6}, {-.16, -.48}}, .025); }
SYM(nFlameFeather) { b.c = d.s; b.poly(leafP({-.2, -.62}, {.06, .72}, .22, .22, 0, 18)); b.c = d.m; b.poly(leafP({-.16, -.5}, {.04, .56}, .2, .15, 0, 16)); b.c = d.a; b.poly(leafP({-.1, -.36}, {.0, .3}, .15, .07)); b.c = d.field; b.band({{-.2, -.62}, {.0, .36}}, .02, .008); }
SYM(nSaw) { b.c = d.m; b.poly({{-.6, .12}, {.62, .3}, {.6, -.06}, {-.58, -.18}}); b.c = d.field; for (int i = 0; i < 12; i++) { double x = -.56 + i * .1, y = -.18 + (x + .58) * .1; b.poly({{x, y - .01}, {x + .1, y + .01}, {x + .05, y + .08}}); }
  b.c = d.s; for (int sd = -1; sd <= 1; sd += 2) { b.push(); b.tr(sd * .66, .1 + sd * .1); b.poly(rrect(-.07, -.22, .07, .22, .05)); b.pop(); } }
SYM(nSwordStone) { b.c = d.s; b.poly({{-.6, -.62}, {-.5, -.3}, {-.2, -.14}, {.24, -.16}, {.5, -.28}, {.62, -.62}}); b.c = d.m; b.poly({{-.06, -.2}, {.06, -.2}, {.06, .32}, {0, .4}, {-.06, .32}}); b.poly(rrect(-.26, .38, .26, .46, .03)); b.rect(-.04, .46, .04, .66); b.disc(0, .69, .06, 10);
  b.c = d.a; b.poly(starP(.36, .5, .1, .03, 4)); }
SYM(nSerpent) { b.c = d.s; b.waves(-.7, .7, -.3, 3, .11, .05); b.c = d.m; for (int k = 0; k < 2; k++) b.ring(-.42 + k * .36, -.26, .08, .2, 0, PI_, 14);
  b.band({{.22, -.26}, {.3, .1}, {.38, .34}, {.5, .44}}, .13, .1); b.poly(ell(.56, .44, .14, .09, -.2, 16)); b.c = d.a; b.disc(.58, .48, .03, 8); b.c = d.m; b.poly({{.34, .42}, {.26, .62}, {.42, .5}}); }
SYM(nTelescope) { b.push(); b.tr(0, .06); b.rot(.5); b.c = d.m; b.poly({{-.56, -.1}, {.3, -.16}, {.3, .16}, {-.56, .1}}); b.poly(rrect(.28, -.2, .46, .2, .03)); b.c = d.s; b.rect(-.2, -.13, -.12, .13); b.rect(.12, -.15, .2, .15); b.pop();
  b.c = d.s; b.bar(-.02, -.02, -.32, -.64, .04); b.bar(-.02, -.02, .26, -.64, .04); b.bar(-.02, -.02, -.02, -.62, .04); b.c = d.a; b.poly(starP(.42, .58, .1, .03, 4)); b.poly(starP(-.5, .5, .07, .02, 4)); }
SYM(nMapleTree) { b.c = d.s; b.poly({{-.1, -.62}, {.1, -.62}, {.06, -.2}, {.24, .02}, {.18, .06}, {.03, -.08}, {.0, .12}, {-.05, .12}, {-.05, -.08}, {-.22, .06}, {-.27, .02}, {-.07, -.2}}); b.poly({{-.3, -.66}, {.3, -.66}, {.12, -.56}, {-.12, -.56}});
  b.c = d.m; Poly cr; for (int i = 0; i < 56; i++) { double a = 2 * PI_ * i / 56; double r = .5 + .07 * std::cos(a * 9) + .03 * std::cos(a * 4); cr.push_back({r * std::cos(a) * 1.12, .2 + r * std::sin(a) * .84}); } b.poly(cr);
  b.c = d.field; b.band({{0, -.1}, {-.04, .1}, {-.18, .26}}, .03, .015); b.band({{0, -.06}, {.06, .14}, {.22, .28}}, .03, .015); b.band({{0, .0}, {0, .34}}, .03, .012);
  for (auto &c : {V2{-.32, .38}, V2{.3, .44}, V2{-.42, .06}, V2{.42, .1}}) b.disc(c.x, c.y, .035, 8); }
SYM(nKepi) { b.c = d.m; b.poly({{-.36, -.2}, {.3, -.2}, {.22, .34}, {-.42, .42}});
  b.c = d.s; b.poly({{-.36, -.2}, {.3, -.2}, {.28, -.06}, {-.37, -.06}}); b.c = d.m; b.poly({{.26, -.2}, {.66, -.32}, {.62, -.38}, {.22, -.28}});
  b.c = d.a; b.band({{-.3, -.12}, {.0, -.28}, {.28, -.2}}, .025); b.poly(starP(-.04, .14, .12, .05, 5)); b.c = d.s; b.poly(ell(-.4, .41, .05, .02, 0, 10)); }
SYM(nJacket) { b.c = d.m; b.poly(mirror({{0, .38}, {.14, .46}, {.32, .42}, {.5, .3}, {.62, -.12}, {.5, -.16}, {.42, .1}, {.38, -.52}, {0, -.54}}));
  b.c = d.s; b.poly({{-.14, .46}, {0, .2}, {.14, .46}, {.06, .48}, {0, .36}, {-.06, .48}}); b.rect(-.38, -.22, .38, -.14); b.rect(.5, -.14, .62, -.08); b.rect(-.62, -.14, -.5, -.08);
  b.c = d.field; b.rect(-.012, -.54, .012, .2); for (int i = 0; i < 4; i++) for (int sd = -1; sd <= 1; sd += 2) b.disc(sd * .1, .1 - i * .16, .03, 8); b.c = d.a; b.rect(-.05, -.22, .05, -.14); }

// ---- who gets what: symbol, badge, and which of its colours go where (field, ring, symbol, second, third) ----
const Def DEFS[] = {
  // the NHL
  {"ANA", nCattail, B_ROUND, J, S, L, S, A}, {"BOS", nPaw, B_NONE, J, S, S, L, L}, {"BUF", sSabre, B_NONE, J, S, L, S, A},
  {"CGY", nCampfire, B_NONE, J, S, S, T, L}, {"CAR", nWindsock, B_OCT, J, S, S, L, L, .92f}, {"CHI", nHawk, B_NONE, J, S, S, L, L},
  {"COL", nAvalanche, B_ROUND, J, S, L, S, A}, {"CBJ", nJacket, B_SHIELD, J, S, L, S, A}, {"DAL", nDipper, B_DIAMOND, J, T, L, A, T},
  {"DET", sWing, B_NONE, J, S, L, L, D}, {"EDM", nBarrel, B_ROUND, J, S, S, L, L}, {"FLA", nCatEye, B_NONE, J, S, L, S, T},
  {"LAK", nChessKing, B_NONE, J, T, L, T, L}, {"MIN", nForest, B_ROUND, J, S, S, A, L}, {"MTL", nTuque, B_ROUND, S, J, J, L, J},
  {"NSH", nFang, B_NONE, J, S, L, S, L}, {"NJD", nTrident, B_NONE, J, S, S, L, L}, {"NYI", nIsland, B_ROUND, J, S, L, S, S},
  {"NYR", nRangerHat, B_DIAMOND, J, S, L, S, L}, {"OTT", nLaurel, B_NONE, J, S, A, S, L}, {"PHI", nPlane, B_NONE, J, S, L, S, D},
  {"PIT", nIceberg, B_NONE, J, S, L, D, S}, {"SJS", nFin, B_RSQ, J, S, L, A, L}, {"SEA", nWhirl, B_NONE, J, S, S, T, L},
  {"STL", nSax, B_NONE, J, T, T, S, L}, {"TBL", nStorm, B_NONE, J, L, L, L, L}, {"TOR", nMapleTree, B_NONE, J, L, L, L, L},
  {"UTA", nTrack, B_NONE, J, S, S, L, L}, {"VAN", nAxe, B_NONE, J, S, L, S, A}, {"VGK", nShield, B_NONE, J, S, S, T, A},
  {"WSH", nCapStar, B_NONE, J, S, L, S, L}, {"WPG", nTurbine, B_ROUND, J, S, L, S, A},
  // the AHL
  {"PRO", nClaws, B_NONE, J, S, S, L, L}, {"ROC", nTorch, B_NONE, J, S, S, L, T}, {"GR", nTalon, B_NONE, J, S, S, L, L},
  {"CLT", nCheckers, B_HEX, J, S, L, S, A}, {"LAV", nPlanet, B_NONE, J, S, L, S, A}, {"BEL", nColumn, B_ROUND, J, S, L, S, L},
  {"SYR", nCracked, B_HEX, J, S, L, S, D}, {"TRM", nMarlin, B_ROUND, J, L, L, L, D}, {"CHW", nMoon, B_SHIELD, J, S, L, S, S},
  {"CLE", nSerpent, B_ROUND, J, S, S, L, T}, {"UTI", nTelescope, B_DIAMOND, J, S, L, S, L}, {"HAM", nAnvil, B_SHIELD, J, S, L, S, S},
  {"HFD", nPaws, B_NONE, J, S, L, S, A}, {"LV", nMask, B_NONE, J, S, L, S, L}, {"WBS", nIgloo, B_RSQ, J, S, L, S, D},
  {"HER", nDipperHoney, B_ROUND, J, S, S, L, A}, {"RFD", nSnout, B_HEX, J, S, L, S, S}, {"COE", nNest, B_ROUND, J, S, L, T, L},
  {"TEX", nShooting, B_NONE, J, S, L, A, L}, {"IOW", nHoof, B_NONE, J, S, S, L, L}, {"MIL", sHelm, B_HEX, J, S, L, S, L},
  {"SPR", nBolt, B_NONE, J, S, S, L, L}, {"TUC", nRunnerTrack, B_NONE, J, S, T, L, L}, {"MB", nAntlers, B_NONE, J, S, L, S, A},
  {"SDG", sWave, B_ROUND, J, S, L, A, S}, {"CGW", sHorseshoe, B_NONE, J, S, S, L, D}, {"BAK", nFeather, B_NONE, J, S, L, S, L},
  {"ONT", nScepter, B_NONE, J, S, L, S, S}, {"SJB", nLure, B_NONE, J, S, A, L, L}, {"CV", nFlameFeather, B_NONE, J, S, T, S, L},
  {"ABB", nSaw, B_RSQ, J, S, L, S, A}, {"HSK", nSwordStone, B_NONE, J, S, S, D, A}};
const SymFn POOL[] = {nPaw, nClaws, nCatEye, nTuque, nLaurel, nStorm, nSamara, nWindsock, nBugle, nTrident, nIsland, nRangerHat, nPlane, nIceberg, nCapStar, nHawk, nAvalanche, nDipper, nForest, nFang, nSax, nTrack,
  nTurbine, nCattail, nCampfire, nBarrel, nChessKing, nFin, nWhirl, nAxe, nShield, nTorch, nTalon, nCheckers, nPlanet, nColumn, nCracked, nMarlin, nMoon, nPaws, nAnvil, nMask, nIgloo, nDipperHoney, nSnout,
  nNest, nShooting, nHoof, nBicorne, nBolt, nRunnerTrack, nAntlers, nShell, nFeather, nScepter, nLure, nFlameFeather, nSaw, nSwordStone, nSerpent, nTelescope, sSabre, sWing, nMapleTree, nKepi, nJacket,
  sCitrus, sLantern, sSnow, sPeaks, sAcorn, sSkyline, sColumbine, sShip, sReunion, sBridge, sAurora, sPalm, sClapper, sLoon, sSphere, sGuitar, sBulb,
  sLighthouse, sEmpire, sTulip, sBell, sArchBridge, sChip, sNeedle, sGateway, sSunrise, sCNTower, sHive, sFir, sDice, sBlossom, sWheat, sAnchor, sAperture, sFish, sPick,
  sFleur, sSail, sCrystal, sHelm, sWaterTower, sRecord, sCanoe, sFalls, sOak, sStar8, sCart, sCocoa, sCairn, sHeart, sBoot, sCorn, sHops, sFountain, sSaguaro, sBison,
  sWave, sHorseshoe, sDerrick, sGrapes, sMissionBell, sTurbine, sBarn, sJoshua};
// any other club: a symbol and badge picked from its name, in its own two colours
Def defFor(const std::string &key) {
  for (auto &d : DEFS) if (key == d.ab) return d;
  unsigned h = 2166136261u; for (unsigned char c : key) h = (h ^ c) * 16777619u;
  const int np = (int)(sizeof(POOL) / sizeof(POOL[0])); Def d{"", POOL[h % (unsigned)np], (int)(h / (unsigned)np % B_NBDG), J, S, L, S, S}; return d;
}

struct PalE { const char *ab, *c[4]; };
const PalE PAL[] = {
  {"ANA", "#FC4C02", "#111111", "#FFFFFF", "#B9975B"}, {"BOS", "#111111", "#FFB81C", "#FFFFFF", "#FFB81C"},
  {"BUF", "#003087", "#FFB81C", "#FFFFFF", "#A2AAAD"}, {"CGY", "#C8102E", "#F1BE48", "#111111", "#FFFFFF"},
  {"CAR", "#111111", "#CE1126", "#FFFFFF", "#A2AAAD"}, {"CHI", "#CF0A2C", "#111111", "#FFFFFF", "#111111"},
  {"COL", "#6F263D", "#236192", "#FFFFFF", "#A2AAAD"}, {"CBJ", "#002654", "#CE1126", "#FFFFFF", "#A4A9AD"},
  {"DAL", "#006847", "#FFFFFF", "#111111", "#8F8F8C"}, {"DET", "#CE1126", "#FFFFFF", "#FFFFFF", "#CE1126"},
  {"EDM", "#00369F", "#FF4C00", "#FFFFFF", "#041E42"}, {"FLA", "#C8102E", "#041E42", "#B9975B", "#FFFFFF"},
  {"LAK", "#111111", "#FFFFFF", "#A2AAAD", "#A2AAAD"}, {"MIN", "#154734", "#DDCBA4", "#A6192E", "#EAAA00"},
  {"MTL", "#AF1E2D", "#192168", "#FFFFFF", "#192168"}, {"NSH", "#FFB81C", "#041E42", "#FFFFFF", "#041E42"},
  {"NJD", "#CE1126", "#111111", "#FFFFFF", "#111111"}, {"NYI", "#00539B", "#F47D30", "#FFFFFF", "#F47D30"},
  {"NYR", "#0038A8", "#CE1126", "#FFFFFF", "#CE1126"}, {"OTT", "#111111", "#C52032", "#FFFFFF", "#C2912C"},
  {"PHI", "#F74902", "#111111", "#FFFFFF", "#111111"}, {"PIT", "#111111", "#FCB514", "#FFFFFF", "#FCB514"},
  {"SJS", "#006D75", "#111111", "#FFFFFF", "#EA7200"}, {"SEA", "#001628", "#99D9D9", "#E9072B", "#68A2B9"},
  {"STL", "#002F87", "#041E42", "#FCB514", "#FFFFFF"}, {"TBL", "#002868", "#FFFFFF", "#FFFFFF", "#002868"},
  {"TOR", "#00205B", "#FFFFFF", "#FFFFFF", "#00205B"}, {"UTA", "#111111", "#6CACE4", "#FFFFFF", "#6CACE4"},
  {"VAN", "#00205B", "#00843D", "#FFFFFF", "#041C2C"}, {"VGK", "#B4975A", "#333F42", "#111111", "#C8102E"},
  {"WSH", "#C8102E", "#041E42", "#FFFFFF", "#041E42"}, {"WPG", "#041E42", "#004C97", "#FFFFFF", "#A2AAAD"},
  {"PRO", "#111111", "#FBB337", "#FFFFFF", "#FBB337"}, {"ROC", "#1E3A8A", "#DE2944", "#FFFFFF", "#DE2944"},
  {"GR", "#E51636", "#111111", "#866C3F", "#B0AFAF"}, {"CLT", "#E51A38", "#111111", "#FFFFFF", "#A8A9AE"},
  {"LAV", "#001E61", "#C8102E", "#FFFFFF", "#C8102E"}, {"BEL", "#E3173E", "#111111", "#FFFFFF", "#111111"},
  {"SYR", "#1D427C", "#AAA9AC", "#FFFFFF", "#AAA9AC"}, {"TRM", "#003E7E", "#FFFFFF", "#FFFFFF", "#003E7E"},
  {"CHW", "#111111", "#939283", "#E03A3E", "#FFFFFF"}, {"CLE", "#005695", "#111111", "#FDBB30", "#FFFFFF"},
  {"UTI", "#CF2031", "#111111", "#FFFFFF", "#111111"}, {"HAM", "#00539B", "#F47D30", "#FFFFFF", "#F47D30"},
  {"HFD", "#00548E", "#EF3E42", "#FFFFFF", "#CED8DD"}, {"LV", "#F58220", "#111111", "#FFFFFF", "#DE2821"},
  {"WBS", "#111111", "#FEC23D", "#FFFFFF", "#E31837"}, {"HER", "#472A2B", "#E7D2AD", "#FFFFFF", "#7E543A"},
  {"RFD", "#DB1931", "#111111", "#FFFFFF", "#94959A"}, {"COE", "#19398A", "#C8102E", "#FFD457", "#FFFFFF"},
  {"TEX", "#1B6031", "#111111", "#FFFFFF", "#A5A6A8"}, {"IOW", "#144733", "#DFCAA3", "#FFFFFF", "#DFCAA3"},
  {"MIL", "#0E2B58", "#83C2EC", "#FFFFFF", "#CAC9C9"}, {"SPR", "#005CB9", "#FFC425", "#FFFFFF", "#041E41"},
  {"TUC", "#8E0A26", "#111111", "#EEE2BE", "#AB724B"}, {"MB", "#041E41", "#004A97", "#FFFFFF", "#A4A9AD"},
  {"SDG", "#FF4C00", "#111111", "#FFFFFF", "#0083BF"}, {"CGW", "#C2273D", "#F3BD48", "#FFFFFF", "#F3BD48"},
  {"BAK", "#152342", "#DF4E10", "#FFFFFF", "#8C8E8F"}, {"ONT", "#111111", "#A4A9AD", "#FFFFFF", "#A4A9AD"},
  {"SJB", "#266B73", "#111111", "#FFFFFF", "#DD8943"}, {"CV", "#001425", "#C8102E", "#FF681D", "#FFFFFF"},
  {"ABB", "#047835", "#0E1C2C", "#FFFFFF", "#1C407B"}, {"HSK", "#111111", "#C2C6C8", "#FFFFFF", "#B4975B"},
};

// the badge's outline, scaled by s
Poly badgePts(int bdg, double s) {
  Poly p; auto P = [&](double x, double y) { p.push_back({x * s, y * s}); };
  switch (bdg) {
    case B_SHIELD: P(0, .9); P(.42, .97); P(.86, .88); P(.86, .1); for (int i = 1; i <= 10; i++) { double a = i / 10.0 * PI_ / 2; P(.86 * std::cos(a), .1 - 1.1 * std::sin(a)); }
      for (int i = 9; i >= 0; i--) { double a = i / 10.0 * PI_ / 2; P(-.86 * std::cos(a), .1 - 1.1 * std::sin(a)); } P(-.86, .88); P(-.42, .97); break;
    case B_HEX: for (int i = 0; i < 6; i++) { double a = PI_ / 6 + PI_ / 3 * i; P(std::cos(a), std::sin(a)); } break;
    case B_DIAMOND: P(0, 1.04); P(.94, 0); P(0, -1.04); P(-.94, 0); break;
    case B_RSQ: for (auto &v : rrect(-.86, -.86, .86, .86, .22, 4)) P(v.x, v.y); break;
    case B_PENTA: for (auto &v : rrect(-.86, -.2, .86, .9, .18, 3)) if (v.y > -.1) P(v.x, v.y); P(-.86, -.3); P(0, -1.0); P(.86, -.3); break;
    case B_OCT: for (int i = 0; i < 8; i++) { double a = PI_ / 8 + PI_ / 4 * i; P(std::cos(a), std::sin(a)); } break;
    default: { const int n = dn(36, 16); for (int i = 0; i < n; i++) { double a = 2 * PI_ * i / n; P(std::cos(a), std::sin(a)); } }
  }
  return p;
}
// the convex hull of a polygon (anticlockwise), and a polygon cut down to what lies inside a convex one
Poly hull(Poly p) { std::sort(p.begin(), p.end(), [](V2 a, V2 b) { return a.x < b.x || (a.x == b.x && a.y < b.y); }); Poly h(2 * p.size()); size_t k = 0;
  for (size_t i = 0; i < p.size(); i++) { while (k >= 2 && cr2(h[k - 1] - h[k - 2], p[i] - h[k - 2]) <= 0) k--; h[k++] = p[i]; }
  for (size_t i = p.size() - 1, t = k + 1; i > 0; i--) { while (k >= t && cr2(h[k - 1] - h[k - 2], p[i - 1] - h[k - 2]) <= 0) k--; h[k++] = p[i - 1]; }
  h.resize(k > 1 ? k - 1 : k); return h; }
Poly clip(Poly s, const Poly &c) {
  for (size_t e = 0; e < c.size() && !s.empty(); e++) { V2 a = c[e], b = c[(e + 1) % c.size()]; Poly o; auto in = [&](V2 p) { return cr2(b - a, p - a) >= 0; };
    for (size_t i = 0; i < s.size(); i++) { V2 p = s[i], q = s[(i + 1) % s.size()]; bool ip = in(p), iq = in(q);
      if (ip) o.push_back(p); if (ip != iq) { double t = cr2(b - a, p - a) / (cr2(b - a, p - a) - cr2(b - a, q - a)); o.push_back(p + (q - p) * t); } }
    s = o; }
  return s; }
std::map<std::string, std::vector<ETri>> &cache() { static std::map<std::string, std::vector<ETri>> m; return m; }
bool near(Col a, Col b) { return std::fabs(a.r - b.r) < 3 && std::fabs(a.g - b.g) < 3 && std::fabs(a.b - b.b) < 3; }

std::vector<ETri> build(const std::string &key, bool lite) {
  const Def d = defFor(key); const int bd = d.bdg; const double cyB = bd == B_SHIELD || bd == B_PENTA ? .08 : 0;
  B b; const bool bare = bd == B_NONE;
  if (!bare) {
  b.c = D; b.poly(badgePts(bd, 1));                    // the rim
  b.c = d.ring; b.poly(badgePts(bd, .93));              // the band in the club's second colour
  b.c = d.ring == L ? D : L; b.poly(badgePts(bd, .835));   // a hairline inside it
  b.c = d.field; b.poly(badgePts(bd, .81));             // the field
  }
  B s; d.fn(s, d);
  if (d.z < 0) {   // centred and grown to fill the field
    double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9; for (auto &t : s.t) for (int i = 0; i < 3; i++) { x0 = std::min(x0, (double)t.x[i]); x1 = std::max(x1, (double)t.x[i]); y0 = std::min(y0, (double)t.y[i]); y1 = std::max(y1, (double)t.y[i]); }
    double cx = (x0 + x1) * .5, cy = (y0 + y1) * .5, f = -d.z * (bare ? 1.3 : 1) / std::max(x1 - x0, y1 - y0);
    for (auto &t : s.t) for (int i = 0; i < 3; i++) { t.x[i] = (float)((t.x[i] - cx) * f); t.y[i] = (float)((t.y[i] - cy) * f); } }
  const double k = (d.z < 0 ? 1 : d.z) * (bare ? 1 : bd == B_DIAMOND ? .82 : bd == B_SHIELD || bd == B_PENTA ? .92 : bd == B_RSQ ? .95 : bd == B_HEX ? .95 : .98), oy = bd == B_SHIELD || bd == B_PENTA ? cyB : 0;
  // the symbol (and a shadow under it) kept inside the field: what reaches its edge - water, the ground - is cut off there
  Poly cl = hull(badgePts(bare ? B_ROUND : bd, bare ? 1.2 : .81));
  // with no badge (menus, the scorebug: on any background) a dark stroke round it instead of the shadow
  static const double OX[8] = {1, .71, 0, -.71, -1, -.71, 0, .71}, OY[8] = {0, .71, 1, .71, 0, -.71, -1, -.71};
  if (bare && !lite) for (int o = 0; o < 8; o++) for (auto &t : s.t) { ETri e = t; for (int i = 0; i < 3; i++) { e.x[i] = (float)(t.x[i] * k + OX[o] * .045); e.y[i] = (float)(t.y[i] * k + oy + OY[o] * .045); } e.c = D; b.t.push_back(e); }
  for (int pass = lite || bare ? 1 : 0; pass < 2; pass++) for (auto &t : s.t) { Poly q; for (int i = 0; i < 3; i++) q.push_back({t.x[i] * k + (pass ? 0 : .026), t.y[i] * k + oy - (pass ? 0 : .034)});
    bool allIn = true; for (auto &v : q) { for (size_t e = 0; e < cl.size(); e++) if (cr2(cl[(e + 1) % cl.size()] - cl[e], v - cl[e]) < 0) { allIn = false; break; } if (!allIn) break; }
    if (!allIn) q = clip(q, cl); for (size_t i = 1; i + 1 < q.size(); i++) { ETri e; e.x[0] = (float)q[0].x; e.y[0] = (float)q[0].y; e.x[1] = (float)q[i].x; e.y[1] = (float)q[i].y; e.x[2] = (float)q[i + 1].x; e.y[2] = (float)q[i + 1].y; e.c = pass ? t.c : (unsigned char)SH; b.t.push_back(e); } }
  return b.t;
}
}
bool teamPal(const std::string &ab, Col out[4]) {
  for (auto &e : PAL) if (ab == e.ab) { for (int i = 0; i < 4; i++) out[i] = hex(e.c[i]); return true; }
  return false;
}
bool emblemBare(const std::string &key) { return defFor(key).bdg == B_NONE; }
bool teamPalByCols(Col jersey, Col stripe, Col out[4]) {
  for (auto &e : PAL) if (near(hex(e.c[0]), jersey) && near(hex(e.c[1]), stripe)) { for (int i = 0; i < 4; i++) out[i] = hex(e.c[i]); return true; }
  return false;
}
const std::vector<ETri> &emblemTris(const std::string &key) { auto it = cache().find(key); if (it != cache().end()) return it->second; return cache().emplace(key, build(key, false)).first->second; }
const std::vector<ETri> &emblemTrisLite(const std::string &key) {
  static std::map<std::string, std::vector<ETri>> m; auto it = m.find(key); if (it != m.end()) return it->second;
  g_det = .45; std::vector<ETri> t = build(key, true); g_det = 1; return m.emplace(key, std::move(t)).first->second; }
void emblemCols(const std::string &key, Col prim, Col sec, Col out[ECN]) {
  Col P[4]; if (!teamPal(key, P)) { P[0] = prim; P[1] = std::fabs(lum(prim) - lum(sec)) < .12 ? (lum(prim) > .5 ? shade(prim, -.45) : hex("#e5e7eb")) : sec; P[2] = hex("#f8fafc"); P[3] = P[1]; }
  for (int i = 0; i < 4; i++) out[i] = P[i];
  const Def d = defFor(key); Col F = d.field < 4 ? P[d.field] : P[0]; double lf = lum(F);
  out[L] = lf > .72 ? hex("#141a24") : hex("#f8fafc");
  out[D] = lf > .2 ? shade(F, -.62) : hex("#3b4452");
  out[SH] = lf > .1 ? shade(F, -.42) : F;
}
void drawEmblem(const std::string &key, double cx, double cy, double r, Col prim, Col sec, double alpha) {
  // your own logo (logos.h): the picture as shaded triangles, finer the bigger it's drawn
  { float uv[4]; int tx; const double s = r * .96;   // your own logo (logos.h): the picture itself, from a copy sized to how big it's drawn
    const double sc = std::sqrt(std::fabs(ctx.S.a * ctx.S.d - ctx.S.b * ctx.S.c));
    if (customLogo2D(key, 2 * s * (sc > 0 ? sc : 1), uv, tx, !ctx.recording())) { const uint32_t w = Col(255, 255, 255).pack((float)alpha), c3[3] = {w, w, w};
      const float x0 = (float)(cx - s), x1 = (float)(cx + s), y0 = (float)(cy - s), y1 = (float)(cy + s);
      const float X1[3] = {x0, x1, x1}, Y1[3] = {y0, y0, y1}, U1[3] = {uv[0], uv[2], uv[2]}, V1[3] = {uv[1], uv[1], uv[3]};
      const float X2[3] = {x0, x1, x0}, Y2[3] = {y0, y1, y1}, U2[3] = {uv[0], uv[2], uv[0]}, V2[3] = {uv[1], uv[3], uv[3]};
      ctx.texTri(X1, Y1, U1, V1, c3, tx); ctx.texTri(X2, Y2, U2, V2, c3, tx); return; } }
  Col C[ECN]; emblemCols(key, prim, sec, C); uint32_t pc[ECN]; for (int i = 0; i < ECN; i++) pc[i] = C[i].pack((float)alpha);
  for (auto &t : r < 24 ? emblemTrisLite(key) : emblemTris(key)) ctx.rawTri((float)(cx + t.x[0] * r), (float)(cy - t.y[0] * r), (float)(cx + t.x[1] * r), (float)(cy - t.y[1] * r), (float)(cx + t.x[2] * r), (float)(cy - t.y[2] * r), pc[t.c]);
}
