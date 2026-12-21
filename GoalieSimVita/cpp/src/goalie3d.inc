// goalie3d.inc - the goalie, modelled from photographs of NHL goalies in their stance (included by sk_draw3d.cpp).
//
// Nothing here is a tube. Each piece is a SURFACE laid out on a grid: rows along the body part, columns round it,
// every point placed by a cross-section that can be flat-fronted, squared, deeper behind than in front, wider than
// deep, hanging lower on one side - and rippled with the folds of a loose jersey. A chest protector under a big goalie
// jersey gives the torso its square shoulders and boxy chest; the sleeves hang off the arm floaters; the pads are a
// hollow U shell with the leg strapped into the channel behind the face, the way they really are built.

// a cap over one row of a grid (a ring of cols points): a fan to its centre, facing nrm. Closes an open end, so you
// can never look into a garment and out the other side
static void gCap(const V3 *ring, int cols, V3 ctr, V3 nrm, Col c) {
  nrm = norm(nrm); if (!g_keep && dot(nrm, ctr - C3.e) > 0) return; uint32_t k = litV(c, lightAt(nrm));
  for (int i = 0; i < cols; i++) { V3 a = ring[i], b = ring[(i + 1) % cols]; if (dot(cross(b - a, ctr - a), nrm) >= 0) striV(a, b, ctr, k, k, k, nrm); else striV(b, a, ctr, k, k, k, nrm); } }
struct GCols { Col jersey, stripe, sleeve2, yoke, pants, pantsS, collar, lining; };
static void gTorsoSec(double h, double &F, double &Bk, double &W, double &n);

// ----------------------------------------------------------------- the torso: chest protector under the jersey
// h runs up his spine: 0 at the pelvis, 1 at the base of the neck. F / Bk: depth ahead / behind, W: half-width (all in
// units of his size). Real numbers: a goalie in his chest protector is ~22" across the chest, ~25" over the arm floaters,
// ~14" deep; the jersey hangs to the top of his thighs, loose, three stripes at the hem, the yoke over the shoulders.
struct TKey { double h, F, Bk, W, n, fold; int c; float ao; };
static const TKey G_TK[] = {
  {-.1, .57, .54, .79, 2.15, 1.0, 0, .6f}, {-.07, .565, .535, .78, 2.15, .95, 1, .8f}, {-.03, .56, .53, .77, 2.2, .9, 2, .92f}, {.005, .555, .525, .76, 2.2, .85, 1, .96f},
  {.04, .545, .515, .745, 2.25, .8, 0, 1},   /* (the hem: just below his waist, over the top of his pants - cut loose and wide over the hip pads) */ {.2, .48, .44, .65, 2.4, .5, 0, 1}, {.36, .47, .415, .63, 2.6, .3, 0, 1}, {.56, .49, .425, .655, 3.0, .18, 0, 1},
  // (the chest protector: a flat front, the shoulders carried out high and level - its shoulder caps - before they
  // turn in to the collar, so he reads square and broad, not round)
  {.72, .48, .45, .71, 3.1, .12, 0, 1}, {.82, .45, .455, .775, 3.1, .05, 3, 1}, {.9, .4, .425, .8, 3.0, 0, 3, 1}, {.95, .34, .37, .78, 2.9, 0, 3, 1},
  {.99, .26, .29, .62, 2.7, 0, 3, .95f}, {1.015, .17, .2, .3, 2.2, 0, 4, .85f}, {1.05, .145, .17, .19, 2.0, 0, 4, .75f}};
static const int G_NTK = (int)(sizeof(G_TK) / sizeof(G_TK[0]));
static int gTK(double h, double &t) { int k = 0; while (k < G_NTK - 2 && G_TK[k + 1].h < h) k++; t = clamp((h - G_TK[k].h) / (G_TK[k + 1].h - G_TK[k].h), 0, 1); return k; }
// the section at height h (no folds): what the picture is built on, and what the puck hits
static void gTorsoSec(double h, double &F, double &Bk, double &W, double &n) {
  double t; int k = gTK(h, t);
  auto C = [&](double TKey::*f) { double v[4]; for (int i = 0; i < 4; i++) v[i] = G_TK[std::max(0, std::min(G_NTK - 1, k - 1 + i))].*f; return crS(v[0], v[1], v[2], v[3], t); };
  F = C(&TKey::F); Bk = C(&TKey::Bk); W = C(&TKey::W); n = G_TK[k].n + (G_TK[k + 1].n - G_TK[k].n) * t; }
// the cloth hanging off his chest: leaning into his stance, the front of a loose jersey doesn't follow his belly back -
// it hangs straight down from the chest protector like a curtain, out in front of the pants, down over his thighs
static V3 gCurtain(const GBody &B, double h, double phi, double grow, V3 p);
static V3 gCurtain(const GBody &B, double h, double phi, double grow, V3 p) {
  const double H0 = .5; double cf = std::cos(phi); if (cf <= 0 || h >= H0) return {0, 0, 0};
  double F, Bk, W, n; gTorsoSec(H0, F, Bk, W, n); double x, y; sec4(phi, F + grow, Bk + grow, W + grow, n, x, y);
  V3 p5 = B.pel + B.sp * H0 + B.SF * (x * B.s) + B.SW * (y * B.s), fh = norm(V3{B.FX.x, B.FX.y, 0});
  double ahead = dot(p5 - p, fh), w = std::pow(cf, 1.3) * std::pow(clamp((H0 - h) / .45, 0, 1), .8);
  return ahead > 0 ? fh * (ahead * w * .88) : V3{0, 0, 0}; }

// ----------------------------------------------------------------- cloth against the gear
// The jersey and the sleeves are cloth: where they'd pass through a pad, a thigh, a forearm, the trapper or the blocker,
// they're pushed out to lie on its surface; the push is spread into the cloth round it (so it lifts and drapes over the
// gear rather than spiking), and where the cloth is pushed it bunches into creases - the harder, the deeper.
static void padSec(double t, double s, double &w, double &dpt, double &off);
struct GColl {
  const GBody *B = nullptr; double pw[2][12], pd[2][12], po[2][12], pL[2]; V3 pD[2], aC[2], lC[2]; double aR[2], lR[2];   // aC/aR: a ball round each forearm and its glove (quick misses)
  void init(const GBody &b) { B = &b; static const double PT[] = {0, .06, .15, .17, .33, .49, .51, .63, .65, .8, .93, 1.0}; for (int li = 0; li < 2; li++) { for (int k = 0; k < 12; k++) padSec(PT[k], b.s, pw[li][k], pd[li][k], po[li][k]);
      V3 ax = b.top[li] - b.bot[li]; pL[li] = std::sqrt(dot(ax, ax)); pD[li] = pL[li] > 1e-6 ? ax * (1 / pL[li]) : V3{0, 0, 1}; }
    for (int k = 0; k < 2; k++) { V3 e = k ? b.elB : b.elG, h = k ? b.bH : b.gH; aC[k] = (e + h) * .5; aR[k] = std::sqrt(dot(h - e, h - e)) * .5 + .85 * b.s; }
    for (int li = 0; li < 2; li++) { V3 lo3 = b.bot[li], hi3 = b.top[li], h3 = b.hip[li]; lC[li] = (lo3 + hi3 + h3) * (1.0 / 3); lR[li] = std::max({std::sqrt(dot(lo3 - lC[li], lo3 - lC[li])), std::sqrt(dot(hi3 - lC[li], hi3 - lC[li])), std::sqrt(dot(h3 - lC[li], h3 - lC[li]))}) + .7 * b.s; } }
  void sec(int li, double t, double &w, double &d, double &o) const { static const double PT[] = {0, .06, .15, .17, .33, .49, .51, .63, .65, .8, .93, 1.0};
    int k = 0; while (k < 10 && PT[k + 1] < t) k++; double u = clamp((t - PT[k]) / (PT[k + 1] - PT[k]), 0, 1);
    w = pw[li][k] + (pw[li][k + 1] - pw[li][k]) * u; d = pd[li][k] + (pd[li][k + 1] - pd[li][k]) * u; o = po[li][k] + (po[li][k + 1] - po[li][k]) * u; }
  // out of a pad's solid front (face, its walls, the top of the thigh rise) - not out of the leg channel behind it
  bool pad(int li, V3 &p, double th, bool top = true) const {
    const GBody &b = *B; V3 bot = b.bot[li]; double L = pL[li]; if (L < 1e-6) return false; V3 D = pD[li], F = b.F[li], Wd = b.Wd[li];
    double t = dot(p - bot, D) / L; if (t < 0 || t > 1 + th / L) return false; double w, d, o; sec(li, std::min(t, 1.0), w, d, o);
    V3 c = bot + D * (std::min(t, 1.0) * L) + F * o, q = p - c; double x = dot(q, F), y = dot(q, Wd), dd = d + th, ww = w + th;
    if (x < -.6 * d || x > dd || std::fabs(y) > ww) return false; double ex = x / dd, ey = y / ww; if (ex * ex * ex * ex + ey * ey * ey * ey > 1) return false;
    double eTop = (1 - t) * L + th, eF = dd - x, eS = ww - std::fabs(y);
    if (top) { if (eTop <= eF * 1.6 && (y < 0 || eTop <= eS * 1.6)) p = p + D * eTop; else if (y < 0 || eF <= eS) p = p + F * eF; else p = p + Wd * eS; }   // (settling the cut: up over the thigh rise or out over the face - never into the five-hole)
    else { double eB = x + .6 * d + th, best = eF; int k = 0; if (y > 0 && eS < best) { best = eS; k = 1; } if (eB < best) { best = eB; k = 2; } if (eTop < .06 * B->s && eTop < best) { best = eTop; k = 3; }   // (moving cloth: out the nearest way - front, outer side, back, or just over the top - so it never snags and flips)
      p = p + (k == 0 ? F : k == 1 ? Wd : k == 2 ? F * -1.0 : D) * best; }
    return true; }
  static bool cap(V3 a, V3 b, double r, V3 &p) { V3 ab = b - a; double t = clamp(dot(p - a, ab) / std::max(1e-9, dot(ab, ab)), 0, 1); V3 c = a + ab * t, d = p - c; double l = std::sqrt(dot(d, d));
    if (l >= r || l < 1e-6) return false; p = c + d * (r / l); return true; }
  static bool ell(const M3 &m, V3 c, V3 r, V3 &p) { V3 q = p - m.ap(c); double x = dot(q, m.X) / r.x, y = dot(q, m.Y) / r.y, z = dot(q, m.Z) / r.z, v = x * x + y * y + z * z;
    if (v >= 1 || v < 1e-9) return false; double k = 1 / std::sqrt(v); p = m.ap(c) + m.X * (x * k * r.x) + m.Y * (y * k * r.y) + m.Z * (z * k * r.z); return true; }
  // the pant legs push the jersey OUT FROM HIS BODY (not just to the nearest side of the leg): the whole hem stays on the
  // outside of a thigh, so the cloth can never end up straddling it with the leg passing between two of its rows
  bool legsOut(V3 &p, double th) const { const GBody &b = *B; const double s = b.s, r = .53 * s + th; bool hit = false;
    V3 c0 = b.pel + b.SD * dot(p - b.pel, b.SD), out = p - c0; double ol = std::sqrt(dot(out, out)); out = ol > 1e-6 ? out * (1 / ol) : b.SF;
    for (int pass = 0; pass < 2 && (pass == 0 || hit); pass++) for (int li = 0; li < 2; li++) { V3 a = lerp3(b.hip[li], b.kn[li], -.2), e = lerp3(b.hip[li], b.kn[li], .5), ab = e - a;
      for (int it = 0; it < 4; it++) { double t = clamp(dot(p - a, ab) / dot(ab, ab), 0, 1); V3 d = p - (a + ab * t); double l = std::sqrt(dot(d, d)); if (l >= r) break;
        V3 nn = l > 1e-6 ? d * (1 / l) : out; double k = dot(out, nn);
        if (k > .25 || dot(nn, b.UP) > .45) p = p + nn * (r - l);   /* (on top of the thigh, or on its outward side: the nearest way out - it rests on the thigh) */
        else { V3 ax = ab * (1 / std::sqrt(dot(ab, ab))), Up = b.UP - ax * dot(b.UP, ax); double uu = dot(Up, Up);
          if (uu > .3) { double dU = dot(d, Up), tt = (-dU + std::sqrt(std::max(0.0, dU * dU - uu * (l * l - r * r)))) / uu; p = p + b.UP * (tt + .002 * s); }   /* (under or behind a thigh that lies forward: up over it - the cloth hangs from above, so that's the side it's on) */
          else p = p + out * ((r - l) / std::max(.35, std::fabs(k)) + 2 * (r - l) + .002 * s); }   /* (a thigh that stands steep: out, away from his middle) */
        hit = true; } }
    return hit; }
  static bool box(const M3 &m, V3 c, V3 h, V3 &p) { V3 q = p - m.ap(c); double x = dot(q, m.X), y = dot(q, m.Y), z = dot(q, m.Z);
    double ex = h.x - std::fabs(x), ey = h.y - std::fabs(y), ez = h.z - std::fabs(z); if (ex <= 0 || ey <= 0 || ez <= 0) return false;
    if (ex <= ey && ex <= ez) p = p + m.X * (x > 0 ? ex : -ex); else if (ey <= ez) p = p + m.Y * (y > 0 ? ey : -ey); else p = p + m.Z * (z > 0 ? ez : -ez); return true; }
  // the jersey/body: out of the torso's own sections (for the sleeves: an elbow tucked in doesn't go through his chest)
  bool torso(V3 &p, double th) const { const GBody &b = *B; const double s = b.s, L = std::sqrt(dot(b.sp, b.sp)); V3 d = p - b.pel; double h = dot(d, b.SD) / L; if (h < -.1 || h > .95) return false;
    double F, Bk, W, n; gTorsoSec(h, F, Bk, W, n); double x = dot(d, b.SF) / s, y = dot(d, b.SW) / s, A = (x > 0 ? F : Bk) + th / s, Ww = W + th / s;
    double v = std::pow(std::fabs(x) / A, n) + std::pow(std::fabs(y) / Ww, n); if (v >= 1 || v < 1e-9) return false; double k = std::pow(v, -1 / n) - 1;
    p = p + b.SF * (x * k * s) + b.SW * (y * k * s); return true; }
  // the padded shorts (the shell over his hip pads: the sections they're drawn from, a hair bigger to cover their squared
  // corners and folds), the tops of the pant legs, and his body under the jersey (the lower chest protector)
  bool body(V3 &p, double th) const {
    // the collider's section at each height up his spine, made once: the shorts (a hair bigger than drawn, for their
    // squared corners and folds), blending up into his chest protector (just inside the jersey as it's cut)
    static float BT[161][3]; static bool bt = false;
    if (!bt) { bt = true; static const double PH[] = {.14, -.08, -.22, -.33, -.4, -.44}, PF[] = {.43, .43, .4, .33, .22, .1}, PB[] = {.45, .47, .46, .4, .27, .12}, PW[] = {.54, .58, .57, .51, .34, .14};
      for (int k = 0; k <= 160; k++) { double h = -.5 + 1.5 * k / 160, F, Bk, W;
        auto pants = [&](double hh, double &f, double &b2, double &w) { hh = clamp(hh, -.44, .14); int i = 0; while (i < 4 && PH[i + 1] > hh) i++; double t = clamp((PH[i] - hh) / (PH[i] - PH[i + 1]), 0, 1); f = crS4(PF, 6, i, t) * 1.07; b2 = crS4(PB, 6, i, t) * 1.07; w = crS4(PW, 6, i, t) * 1.07; };
        if (h < .14) pants(h, F, Bk, W);
        else { double f2, b2, w2, n; pants(.14, f2, b2, w2); gTorsoSec(std::min(h, .97), F, Bk, W, n); F *= .93; Bk *= .93; W *= .93; double t = clamp((.4 - h) / .26, 0, 1); F = F * (1 - t) + f2 * t; Bk = Bk * (1 - t) + b2 * t; W = W * (1 - t) + w2 * t; }
        BT[k][0] = (float)F; BT[k][1] = (float)Bk; BT[k][2] = (float)W; } }
    const GBody &b = *B; const double s = b.s, L = std::sqrt(dot(b.sp, b.sp)); bool hit = false; V3 d = p - b.pel; double h = dot(d, b.SD) / L;
    if (h > -.5 && h < .97) { double u = (h + .5) / 1.5 * 160; int k = std::min(159, (int)u); double f = u - k; const float *a = BT[k], *c = BT[k + 1];
      double F = a[0] + (c[0] - a[0]) * f, Bk = a[1] + (c[1] - a[1]) * f, W = a[2] + (c[2] - a[2]) * f;
      double x = dot(d, b.SF), y = dot(d, b.SW), A = (x > 0 ? F : Bk) * s + th, Ww = W * s + th, v = (x / A) * (x / A) + (y / Ww) * (y / Ww);
      if (v < 1 && v > 1e-9) { double m = 1 / std::sqrt(v) - 1; p = p + b.SF * (x * m) + b.SW * (y * m); hit = true; } }
    hit |= legsOut(p, th);   /* (the whole pant leg, from where it starts at the hip) */
    return hit; }
  // everything the jersey hangs over: what = 1 the pads and pant legs, 2 the forearms, gloves and blocker, 4 the shorts and body
  bool jersey(V3 &p, int what) const { const GBody &b = *B; const double s = b.s, th = .035 * s; bool hit = false;
    if (what & 1) { for (int li = 0; li < 2; li++) { V3 dl = p - lC[li]; if (dot(dl, dl) > lR[li] * lR[li]) continue; hit |= pad(li, p, th, !(what & 8)); } }
    if (what & 4) hit |= body(p, th); else if (what & 1) hit |= legsOut(p, th);   /* (the whole pant leg, from where it starts at the hip: twice, so a point between the two legs ends up outside both) */
    if (what & 2) { auto nearA = [&](int k) { V3 d = p - aC[k]; return dot(d, d) < aR[k] * aR[k]; };
      if (nearA(0)) { hit |= cap(b.elG, b.gH, .2 * s + th, p); const double g = s * G_GLV; hit |= ell(b.gm, {.15 * g, .07 * g, .2 * g}, {.26 * g + th, .46 * g + th, .72 * g + th}, p); }
      if (nearA(1)) { hit |= cap(b.elB, b.bH, .19 * s + th, p); hit |= box(b.bm, {.08 * s, -.08 * s, .06 * s}, {.12 * s + th, .25 * s + th, .46 * s + th}, p); } }
    return hit; }
};
// settle a grid of cloth: push, spread the push round, push again (it never ends up inside), then bunch where pushed.
// rows r0..r1 take part; ctr: each row's centre line (the creases ripple out from it); push(p): out of the gear
template <class PF> static void gClothSettle(V3 *P, int rows, int cols, int r0, int r1, const V3 *ctr, double s, PF push) {
  if (r1 <= r0) return; static std::vector<V3> D, E; static std::vector<V3> Q; const int n = rows * cols; D.assign((size_t)n, V3{0, 0, 0}); bool any = false;
  int lo = r1, hi = r0 - 1;
  for (int r = r0; r < r1; r++) for (int c = 0; c < cols; c++) { V3 q = P[r * cols + c]; if (push(q)) { D[(size_t)(r * cols + c)] = q - P[r * cols + c]; any = true; lo = std::min(lo, r); hi = std::max(hi, r); } }
  if (!any) return;
  r0 = std::max(r0, lo - 3); r1 = std::min(r1, hi + 4);   // (only the cloth round what was touched takes part from here)
  auto spread = [&](int its) { for (int it = 0; it < its; it++) { E = D;   // cloth next to a lifted patch is lifted too (never less than its own push)
      for (int r = r0; r < r1; r++) for (int c = 0; c < cols; c++) { size_t i = (size_t)(r * cols + c); V3 a = E[(size_t)(r * cols + (c + 1) % cols)], b = E[(size_t)(r * cols + (c + cols - 1) % cols)];
        V3 u = r + 1 < r1 ? E[i + (size_t)cols] : E[i], dn = r > r0 ? E[i - (size_t)cols] : E[i]; V3 m = (a + b + u + dn) * .25;
        double lm = dot(m, m), le = dot(E[i], E[i]); D[i] = lm > le ? E[i] * .35 + m * .65 : E[i] * .5 + m * .5 * (le > 1e-12 ? std::max(0.0, dot(m, E[i]) / le) : 0) + E[i] * (le > 1e-12 ? .5 * (1 - std::max(0.0, std::min(1.0, dot(m, E[i]) / le))) : 0); } } };
  spread(3);
  for (int round = 0; round < 2; round++) {   // push again from where the spread left it, and spread that
    for (int r = r0; r < r1; r++) for (int c = 0; c < cols; c++) { size_t i = (size_t)(r * cols + c); V3 q = P[i] + D[i]; if (push(q)) D[i] = q - P[i]; }
    spread(round ? 1 : 2); }
  for (int r = r0; r < r1; r++) for (int c = 0; c < cols; c++) { size_t i = (size_t)(r * cols + c); double l = std::sqrt(dot(D[i], D[i])); V3 p = P[i] + D[i];
    if (l > 1e-6) { V3 rad = p - ctr[r]; double rl = std::sqrt(dot(rad, rad)); if (rl > 1e-6) rad = rad * (1 / rl);
      double crease = std::min(l, .2 * s) * (.24 * std::sin(c * 2.0 * PI * 11 / cols + r * .9 + 1.3) + .12 * std::sin(c * 2.0 * PI * 5 / cols - r * .5));   // bunching, deeper where pushed harder
      p = p + rad * crease; }
    push(p); P[i] = p; }
}
// ----------------------------------------------------------------- cloth, kept from frame to frame
// The jersey and both sleeves are cloth: particles with their own momentum (verlet), gravity, links to their neighbours
// that never stretch but squeeze easily (so it bunches), and a pull back toward how it's cut - kr per point: 1 where it's
// held (the collar, the cuffs), strong over the shoulders, weak at the hem (weaker behind, so it drapes over his seat).
// It can't go into his body or his gear. Stepped on the game clock: still when the game is paused, swinging when he moves.
#ifdef HOST_BUILD
static bool gNoSim() { static const bool v = getenv("CHL_NOSIM") != nullptr; return v; }
static int gDbgK() { static const int v = getenv("CHL_DBGK") ? atoi(getenv("CHL_DBGK")) : 0; return v; }
#else
static inline bool gNoSim() { return false; }
static inline int gDbgK() { return 0; }
#endif
long g_clSleep[4] = {0, 0, 0, 0}; double g_clDbg[3] = {0, 0, 0}; double g_clMs = 0;   // (tests: time spent in the cloth)
#ifdef HOST_BUILD
#include <chrono>
struct GClT { std::chrono::steady_clock::time_point a = std::chrono::steady_clock::now(); ~GClT() { g_clMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); } };
#else
struct GClT {};
#endif   // (tests: calls, not ready, he moved, still settling)
struct GClothSt { bool on = false; int rows = 0, cols = 0, preN = 24; double accLag = -1;   /* (>= 0: carried fully, only a change of speed is felt - a skater at speed) */ std::vector<V3> x, xp; std::vector<float> ct; double t = -1; V3 pel{0, 0, 0}; float mv = 0;
  // asleep: his shape hasn't changed (turning to follow the puck, small shifts) and the cloth has settled. Then there's
  // nothing to simulate: the drape it settled into is carried along with him as it is - only fresh when he really moves
  std::vector<V3> cutL, offL, cutPrev, dPrev, vbPrev; V3 pLast{0, 0, 0}, vLast{0, 0, 0}; int still = 0; double yLast = 0, tLast = -1;
  static V3 toL(V3 d, V3 f) { return {d.x * f.x + d.y * f.y, -d.x * f.y + d.y * f.x, d.z}; }
  static V3 toW(V3 l, V3 f) { return {l.x * f.x - l.y * f.y, l.x * f.y + l.y * f.x, l.z}; }
  bool sleep(std::vector<V3> &P, const GBody &B, double now) {
    extern long g_clSleep[4]; g_clSleep[0]++; if (gDbgK() & 1) return false; const double s = B.s; V3 f = norm(V3{B.FX.x, B.FX.y, 0});
    bool ok = on && cutL.size() == P.size() && offL.size() == P.size() && now >= t - 1e-6 && now - t < .6;
    if (!ok) { g_clSleep[1]++; return false; }
    const double dtl = now - tLast;
    auto shapeOk = [&]() { const double e2 = (.02 * s) * (.02 * s); for (size_t i = 0; i < P.size(); i += 2) { V3 d = toL(P[i] - B.pel, f) - cutL[i]; if (dot(d, d) > e2) return false; } return true; };
    auto carry = [&]() { for (size_t i = 0; i < P.size(); i++) P[i] = P[i] + toW(offL[i], f);
      x.resize(P.size()); xp.resize(P.size()); for (size_t i = 0; i < P.size(); i++) { x[i] = P[i]; xp[i] = P[i]; } cutPrev.clear(); t = now; this->pel = B.pel; return true; };
    if (dtl < 1e-4) { if (shapeOk()) { if (gDbgK() & 8) fprintf(stderr, "carry0 cols %zu now %.3f\n", P.size(), now); return carry(); } g_clSleep[1]++; return false; }   // (no time has passed - a stoppage: the cloth can't have moved)
    V3 v = (B.pel - pLast) * (1 / dtl); V3 dv = v - vLast; double sp = std::sqrt(dot(v, v)) / s, ac = std::sqrt(dot(dv, dv)) / dtl / s, yaw = std::atan2(f.y, f.x), dy = std::fabs(std::remainder(yaw - yLast, 2 * PI)) / dtl;
    pLast = B.pel; vLast = v; yLast = yaw; tLast = now;
    // (what makes a heavy jersey swing is a change of speed - a push off, a stop, a drop - or a quick turn, not steady movement)
    extern double g_clDbg[3]; const bool fast = sp > 4.5 || ac > 14; if (fast || dy > 2.2) { still = 0; g_clSleep[2]++; if (fast) g_clDbg[1]++; else g_clDbg[2]++; return false; }   // (a push, a shuffle, a quick turn: the cloth gets to swing)
    if (!shapeOk()) { still = 0; g_clSleep[2]++; g_clDbg[0]++; return false; }
    if (mv > .005f) { still = 0; g_clSleep[3]++; return false; } if (++still < 3) return false;
    if (gDbgK() & 8) fprintf(stderr, "carry1 cols %zu now %.3f mv %.4f\n", P.size(), now, mv); return carry(); }   // (and when it wakes up, it starts from where it is, at rest)
  void keep(const std::vector<V3> &cut, const std::vector<V3> &drawn, const GBody &B) {   // after a real step: remember the cut and the drape, in his own frame
    V3 f = norm(V3{B.FX.x, B.FX.y, 0}); cutL.resize(cut.size()); offL.resize(cut.size());
    for (size_t i = 0; i < cut.size(); i++) { cutL[i] = toL(cut[i] - B.pel, f); offL[i] = toL(drawn[i] - cut[i], f); }
    double now = SK ? SK->gt : 0; if (now - tLast > 1e-4) { if (tLast > 0 && now - tLast < .3) vLast = (B.pel - pLast) * (1 / (now - tLast)); pLast = B.pel; yLast = std::atan2(f.y, f.x); tLast = now; } }
};
static GClothSt g_gcl[2][3];   // each goalie: the jersey, the glove-side sleeve, the blocker-side sleeve
float gClothMv(int ti, int k) { return g_gcl[ti & 1][k].mv; }
bool gClothMoving(int ti) { for (const GClothSt &c : g_gcl[ti & 1]) if (c.on && c.mv > .006f) return true; return false; }
template <class CF> static void gClothSim(const GBody &B, GClothSt &S, std::vector<V3> &P, int rows, int cols, const std::vector<float> &kr, CF collide) {
  const double s = B.s; const int n = rows * cols; const double now = SK ? SK->gt : 0;
  bool reset = !S.on || S.rows != rows || S.cols != cols || now < S.t - 1e-6 || now - S.t > .6 || dot(B.pel - S.pel, B.pel - S.pel) > 9;
  int pre = 0; if (reset) { S.on = true; S.rows = rows; S.cols = cols; S.x = P; S.xp = P; S.ct.assign((size_t)n, 0); S.t = now; pre = S.preN; }
  std::vector<V3> &X = S.x, &XP = S.xp;
  // most of his movement the cloth simply goes along with (it's worn): it's carried with the body, and only the rest of
  // the movement is felt as the cloth's own inertia - heavy, and steady even when he drops or pushes hard
  static std::vector<V3> DL; DL.assign((size_t)n, V3{0, 0, 0});   // (how much of the body's movement each point was left behind by this frame)
  if (!pre && S.cutPrev.size() == (size_t)n) {
    if (S.accLag < 0) for (int i = 0; i < n; i++) { V3 d = P[(size_t)i] - S.cutPrev[(size_t)i]; DL[(size_t)i] = d * .25; X[(size_t)i] = X[(size_t)i] + d * .75; XP[(size_t)i] = XP[(size_t)i] + d * .75; }
    else {   // (a skater going 20 mph: his jersey goes with him - what it feels is a push off, a stop, a sharp turn, and only part of that)
      const double dts = std::max(1 / 120.0, now - S.t), lm = .03 * s * std::max(1.0, dts * 60); if (S.vbPrev.size() != (size_t)n) S.vbPrev.assign((size_t)n, V3{0, 0, 0});
      for (int i = 0; i < n; i++) { V3 d = P[(size_t)i] - S.cutPrev[(size_t)i], lag = (d - S.vbPrev[(size_t)i] * dts) * S.accLag; double ll = std::sqrt(dot(lag, lag)); if (ll > lm) lag = lag * (lm / ll);
        S.vbPrev[(size_t)i] = d * (1 / dts); DL[(size_t)i] = lag; X[(size_t)i] = X[(size_t)i] + d - lag; XP[(size_t)i] = XP[(size_t)i] + d - lag; } } }
  else if (S.accLag >= 0) S.vbPrev.assign((size_t)n, V3{0, 0, 0});
  S.cutPrev = P;
  static std::vector<V3> X0; X0 = X;
  for (int i = 0; i < n; i++) if (kr[(size_t)i] >= 1) { X[(size_t)i] = P[(size_t)i]; XP[(size_t)i] = P[(size_t)i]; }
  static std::vector<float> Lh, Lv, Ld, Bh, Bv; Lh.resize((size_t)n); Lv.resize((size_t)n); Ld.resize((size_t)n); Bh.resize((size_t)n); Bv.resize((size_t)n);
  for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++) { int i = r * cols + c, cr = r * cols + (c + 1) % cols; V3 d = P[(size_t)cr] - P[(size_t)i]; Lh[(size_t)i] = (float)std::sqrt(dot(d, d));
    if (r + 1 < rows) { V3 e = P[(size_t)(i + cols)] - P[(size_t)i], f = P[(size_t)((r + 1) * cols + (c + 1) % cols)] - P[(size_t)i]; Lv[(size_t)i] = (float)std::sqrt(dot(e, e)); Ld[(size_t)i] = (float)std::sqrt(dot(f, f)); }
    { V3 b2 = P[(size_t)(r * cols + (c + 2) % cols)] - P[(size_t)i]; Bh[(size_t)i] = (float)std::sqrt(dot(b2, b2)); } if (r + 2 < rows) { V3 b2 = P[(size_t)(i + 2 * cols)] - P[(size_t)i]; Bv[(size_t)i] = (float)std::sqrt(dot(b2, b2)); } }
  double dt = clamp(now - S.t, 0, .2); int ns = dt > 1e-6 ? 1 : 0; const double h = ns ? std::min(dt, 1 / 30.0) : 1 / 60.0; if (pre) ns = pre;
  const double fs = (pre ? 1 / 60.0 : h) * 60;   // (this step as a number of 60ths of a second)
  const V3 g = V3{0, 0, -8 * h * h};   // (light: the cut already hangs as the cloth would; this is only the settle after he moves)
  auto link = [&](int a, int b, double L0, double sq = .3) { float wa = kr[(size_t)a] >= 1 ? 0.f : 1.f, wb = kr[(size_t)b] >= 1 ? 0.f : 1.f; if (wa + wb <= 0) return; V3 d = X[(size_t)b] - X[(size_t)a]; double L = std::sqrt(dot(d, d)); if (L < 1e-9) return;
    double e = L - L0; if (e < 0) e *= sq; V3 cor = d * (e / L / (wa + wb)); X[(size_t)a] = X[(size_t)a] + cor * wa; X[(size_t)b] = X[(size_t)b] - cor * wb; };
  for (int st = 0; st < ns; st++) {
    const double damp = pre ? .5 : std::pow(.88, fs), vmax = .045 * s * fs;   // (heavy cloth: its swing dies out in a fraction of a second)
    for (int i = 0; i < n; i++) { if (kr[(size_t)i] >= 1) continue; V3 v = (X[(size_t)i] - XP[(size_t)i]) * damp; double vl = std::sqrt(dot(v, v)); if (vl > vmax) v = v * (vmax / vl);
      XP[(size_t)i] = X[(size_t)i]; X[(size_t)i] = X[(size_t)i] + v + g; X[(size_t)i] = X[(size_t)i] + (P[(size_t)i] - X[(size_t)i]) * (1 - std::pow(1 - (double)kr[(size_t)i], fs)); }
    for (int it = 0; it < 2; it++) for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++) { int i = r * cols + c;
      if (it == 0) link(i, r * cols + (c + 1) % cols, Lh[(size_t)i]); if (r + 1 < rows) { link(i, i + cols, Lv[(size_t)i]); if (it == 0) link(i, (r + 1) * cols + (c + 1) % cols, Ld[(size_t)i]); }
      if (it == 0) { link(i, r * cols + (c + 2) % cols, Bh[(size_t)i], .45); if (r + 2 < rows) link(i, i + 2 * cols, Bv[(size_t)i], .45); } }   /* (and two along: cloth bends in curves, it doesn't fold to a point) */
    for (int i = 0; i < n; i++) { if (kr[(size_t)i] >= 1) continue; V3 q = X[(size_t)i]; double d = collide(q, i);
      if (d > 0) { XP[(size_t)i] = XP[(size_t)i] + (q - X[(size_t)i]); X[(size_t)i] = q; XP[(size_t)i] = XP[(size_t)i] + (X[(size_t)i] - XP[(size_t)i]) * .55; }   /* (no speed from the push; rubbing on his gear slows it a lot) */
      S.ct[(size_t)i] = std::max(S.ct[(size_t)i] * .9f, (float)(d / s * 6)); } }
  // anti-jitter: a point that reverses its own movement every frame (caught between two pushes) is damped hard
  if (!pre && ns > 0) { if (S.dPrev.size() != (size_t)n) S.dPrev.assign((size_t)n, V3{0, 0, 0});
    for (int i = 0; i < n; i++) { V3 d = X[(size_t)i] - X0[(size_t)i] - DL[(size_t)i], &dp = S.dPrev[(size_t)i];
      if (dot(d, dp) < 0) { X[(size_t)i] = X0[(size_t)i] + DL[(size_t)i] + d * .2; collide(X[(size_t)i], i); XP[(size_t)i] = X[(size_t)i]; d = X[(size_t)i] - X0[(size_t)i] - DL[(size_t)i]; } dp = d; } }   /* (and checked against him again) */
  float mv = 0; int mi = 0; for (int i = 0; i < n; i++) { V3 v = X[(size_t)i] - X0[(size_t)i] - DL[(size_t)i]; float m = (float)(std::sqrt(dot(v, v)) / s); if (m > mv) { mv = m; mi = i; } }   /* (its own swing: how it moved apart from going along with him) */
  if ((gDbgK() & 16) && cols > 12) { V3 q = X[(size_t)mi] - B.pel, o = X0[(size_t)mi] - B.pel, r0 = P[(size_t)mi] - B.pel; fprintf(stderr, "mv %.3f r%d c%d kr %.2f now (%.2f %.2f %.2f) was (%.2f %.2f %.2f) rest (%.2f %.2f %.2f)\n", mv, mi / cols, mi % cols, kr[(size_t)mi], dot(q, B.SF), dot(q, B.SW), q.z, dot(o, B.SF), dot(o, B.SW), o.z, dot(r0, B.SF), dot(r0, B.SW), r0.z); }
  if (pre) S.mv = 1; else if (ns > 0) S.mv = mv / ns;   /* (a second draw in the same frame - no time passed - keeps the reading) */
  S.t = now; S.pel = B.pel; P = X;
}

// a flat frame for a decal laid on the cloth at (h up his spine, phi round him): where, and which ways are right, up, out
struct GDec { V3 c, r, u, n; };
static GDec gGridFrame(const std::vector<V3> &P, int rows, int cols, const std::vector<double> &HR, double h, double phi, double s, V3 outHint) {
  int r = 0; while (r < rows - 2 && HR[(size_t)(r + 1)] < h) r++; double tr = clamp((h - HR[(size_t)r]) / std::max(1e-6, HR[(size_t)(r + 1)] - HR[(size_t)r]), 0, 1);
  double cf = phi / (2 * PI) * cols; cf -= std::floor(cf / cols) * cols; int c0 = (int)cf; double tc = cf - c0;
  auto at = [&](int rr, double cc) { rr = std::max(0, std::min(rows - 1, rr)); int a = ((int)std::floor(cc) % cols + cols) % cols, b = (a + 1) % cols; double t = cc - std::floor(cc); return lerp3(P[(size_t)(rr * cols + a)], P[(size_t)(rr * cols + b)], t); };
  auto row = [&](double cc) { return lerp3(at(r, cc), at(r + 1, cc), tr); };
  GDec d; d.c = row(c0 + tc); V3 rt = row(c0 + tc + 1.5) - row(c0 + tc - 1.5), up = lerp3(at(r + 2, c0 + tc), at(r + 3, c0 + tc), tr) - lerp3(at(r - 1, c0 + tc), at(r - 2, c0 + tc), 1 - tr);
  d.r = norm(rt); d.n = norm(cross(d.r, norm(up))); if (dot(d.n, outHint) < 0) d.n = d.n * -1.0; d.u = norm(up - d.r * dot(up, d.r)); d.c = d.c + d.n * (.022 * s); return d; }
static void gTorso(const GBody &B, const GCols &C, int slot = -1, GDec *dec = nullptr) {
  const bool sim = slot >= 0 && SK && g_lod > .45 && !gNoSim(), hi = g_lod > .8, mid = g_lod > .55; const int cols = g_hq ? (sim ? 24 : hi ? 38 : mid ? 28 : 16) : sim ? 16 : hi ? 26 : mid ? 20 : 14, sub = sim || hi ? (g_hq ? 3 : 2) : 1;   // (the finer models: half as many again round him, a row more between keys)
  static std::vector<V3> P, P5; static std::vector<float> U, V, AO, WC; static std::vector<int> band;
  const double s = B.s; const float *ft = foldTab(cols);
  // the pants under it: wide over the hip pads, down to the crotch (rows run down him)
  { static const double PH[] = {.62, .36, .14, -.08, -.22, -.33, -.4, -.44}, PF[] = {.36, .37, .41, .43, .4, .33, .22, .1}, PB[] = {.33, .34, .41, .47, .46, .4, .27, .12}, PW[] = {.5, .5, .52, .58, .57, .51, .34, .14};
    const int nk = 8; P.clear(); AO.clear(); const float *T = seTab(cols, 2.4); FoldRow fr;
    for (int k = 0; k < nk - 1; k++) for (int q = 0; q <= (k == nk - 2 ? sub : sub - 1); q++) { double t = (double)q / sub, h = crS4(PH, nk, k, t), F = crS4(PF, nk, k, t) * s, Bk = crS4(PB, nk, k, t) * s, W = crS4(PW, nk, k, t) * s;
      V3 c = B.pel + B.sp * h; fr.set(h, .35); for (int i = 0; i < cols; i++) { double f = 1 + fr.at(ft, i), x = T[i * 2], y = T[i * 2 + 1]; P.push_back(c + B.SF * (x * (x > 0 ? F : Bk) * f) + B.SW * (y * W * f)); } AO.push_back(h < -.3 ? .65f : .85f); }
    const int pr = (int)AO.size(); int rPants = 0; { int r = 0; for (int k = 0; k < nk - 1; k++) for (int q = 0; q <= (k == nk - 2 ? sub : sub - 1); q++) { if (k < 2) rPants = r + 1; r++; } }
    gMesh(P.data(), pr, cols, true, 1, [&](int r, int) { return (gDbgK() & 4) ? hex("#ff0000") : r < rPants - 1 ? C.pantsS : C.pants; }, nullptr, nullptr, nullptr, AO.data());   // (the core up inside the jersey: dark, it's only ever seen from underneath)
    gCap(P.data(), cols, B.pel + B.sp * .62, B.SD, C.pantsS); gCap(P.data() + (size_t)((pr - 1) * cols), cols, B.pel + B.sp * -.455, B.SD * -1.0, C.pantsS); }
  // the jersey as it's cut (rows run up him): the front hangs from the chest like a curtain, the back is cut longer
  { const double H0 = .5; double F5, B5, W5, n5; gTorsoSec(H0, F5, B5, W5, n5); const float *T5 = seTab(cols, n5); V3 c5 = B.pel + B.sp * H0; P5.clear(); WC.clear();
    for (int i = 0; i < cols; i++) { double x = T5[i * 2], y = T5[i * 2 + 1], cf = std::cos(2 * PI * i / cols); P5.push_back(c5 + B.SF * (x * (x > 0 ? F5 : B5) * s) + B.SW * (y * W5 * s)); WC.push_back(cf > 0 ? (float)std::pow(cf, 1.3) : 0.f); } }
  const V3 fh = norm(V3{B.FX.x, B.FX.y, 0});
  P.clear(); U.clear(); V.clear(); AO.clear(); band.clear(); FoldRow fr; static std::vector<V3> RC; static std::vector<double> HR; RC.clear(); HR.clear();
  for (int k = 0; k + 1 < G_NTK; k++) { const int sk = sim && G_TK[k].h >= .55 ? 1 : sub;   /* (over his chest and shoulders the cloth is held taut: it needs fewer rows) */
    for (int q = 0; q <= (k == G_NTK - 2 ? sk : sk - 1); q++) {
    double tq = (double)q / sk, h = G_TK[k].h + (G_TK[k + 1].h - G_TK[k].h) * tq, F, Bk, W, n; gTorsoSec(h, F, Bk, W, n); F *= s; Bk *= s; W *= s;
    const float *T = seTab(cols, n); fr.set(h, G_TK[k].fold + (G_TK[k + 1].fold - G_TK[k].fold) * tq); V3 c = B.pel + B.sp * h; double hw = h < .5 ? std::pow(clamp((.5 - h) / .45, 0, 1), .8) * .88 : 0;
    double drop = (sim ? .04 : .05) * s * std::pow(clamp((.1 - h) / .2, 0, 1), 1.4);   // (the loose bottom hangs: part of how it's cut, so the cloth is long enough to cover his seat)
    for (int i = 0; i < cols; i++) { double f = 1 + fr.at(ft, i), x = T[i * 2], y = T[i * 2 + 1]; V3 p = c + B.SF * (x * (x > 0 ? F : Bk) * f) + B.SW * (y * W * f);
      if (hw > 0 && WC[(size_t)i] > 0) { double ahead = dot(P5[(size_t)i] - p, fh); if (ahead > 0) p = p + fh * (ahead * WC[(size_t)i] * hw); }
      if (drop > 0) p = p - B.UP * drop;
      if (B.low > .02 && h < .25) { double cf = std::cos(2 * PI * i / cols); if (cf > 0) p = p - B.UP * (.12 * s * std::sqrt(B.low) * cf * std::pow(clamp((.25 - h) / .35, 0, 1), 1.2)); }   // (down in the butterfly the loose front falls over his lap - over the thighs, onto the pads)
      if (h < .1) { double cb = -std::cos(2 * PI * i / cols); if (cb > 0) p = p - B.SD * (.05 * s * cb * clamp((.1 - h) / .2, 0, 1)); }   // (cut longer behind: it covers his seat)
      P.push_back(p); }
    V.push_back((float)((h + .1) / 1.15)); AO.push_back(G_TK[k].ao + (G_TK[k + 1].ao - G_TK[k].ao) * (float)tq); band.push_back(k); RC.push_back(c); HR.push_back(h); } }
  for (int i = 0; i < cols; i++) U.push_back((float)(2.0 * i / cols - std::floor(2.0 * i / cols)));
  const int rows = (int)V.size(); Col cs[5] = {C.jersey, C.stripe, C.sleeve2, C.yoke, C.collar};
  GClothSt *SS = sim ? &g_gcl[slot & 1][0] : nullptr; std::vector<V3> *cutP = nullptr; static std::vector<V3> CUT;
  if (sim && SS->sleep(P, B, SK->gt)) {}
  else if (sim) {   // the whole jersey is cloth, held at the collar
    GClT clT; CUT = P; cutP = &CUT; GColl CL; CL.init(B); GClothSt &S = *SS; static std::vector<V3> R0; R0 = P; static std::vector<float> kr; kr.resize((size_t)(rows * cols));
    for (int r = 0; r < rows; r++) { double hh = HR[(size_t)r], t = clamp((hh + .1) / 1.09, 0, 1);
      for (int c = 0; c < cols; c++) { double cf = std::cos(2 * PI * c / cols), k = hh >= .99 ? 1 : .1 + .55 * std::pow(t, 2.2); if (hh < .3 && cf < 0) k *= 1 + .5 * (-cf);   /* (the back holds its hang - it covers his seat rather than swinging in under it) */ kr[(size_t)(r * cols + c)] = (float)k; } }
    const double th = .03 * s;
    // first the cut is pushed out of his gear as he stands now: that's what the cloth is drawn back toward - so the pull
    // back to its shape never drags it into a pad (no fighting, no bounce). The cloth's own links smooth it
    { for (int i = 0; i < rows * cols; i++) if (kr[(size_t)i] < 1 && HR[(size_t)(i / cols)] < .9) { CL.jersey(P[(size_t)i], 11); CL.body(P[(size_t)i], th); } R0 = P; }
    gClothSim(B, S, P, rows, cols, kr, [&](V3 &q, int) { V3 q0 = q; CL.jersey(q, 11); CL.body(q, th); V3 d = q - q0; return std::sqrt(dot(d, d)); });
    // creases: the cloth bunches where it's squeezed (shorter than it's cut) and where it lies on his gear - less over the chest protector, where it's held taut
    for (int r = 0; r + 1 < rows; r++) { double taut = clamp((.85 - HR[(size_t)r]) / .45, .2, 1); for (int c = 0; c < cols; c++) { size_t i = (size_t)(r * cols + c); V3 dv = P[i + (size_t)cols] - P[i], d0 = R0[i + (size_t)cols] - R0[i];
      double comp = clamp(1 - std::sqrt(dot(dv, dv)) / std::max(1e-6, std::sqrt(dot(d0, d0))), 0, .6), a = taut * std::min(.06 * s, comp * .25 * s); if (a < 1e-5) continue;
      V3 rad = P[i] - RC[(size_t)r]; double rlen = std::sqrt(dot(rad, rad)); if (rlen < 1e-6) continue; rad = rad * (1 / rlen);
      double w = a * (.6 * std::sin(c * 2.0 * PI * 11 / cols + r * .9 + 1.3) + .3 * std::sin(c * 2.0 * PI * 5 / cols - r * .5)); P[i] = P[i] + rad * w;
      if (w < 0) { CL.jersey(P[i], 11); CL.body(P[i], th); } } } }   /* (a crease that dips in is checked against his gear again; one that bulges out, away from his middle, can't go inside) */   /* (a crease that dips in is checked against his gear again; one that bulges out can't go inside) */   // (and after the creases: still never inside him)
  else if (g_lod > .45) { GColl CL; CL.init(B); int rMid = 0; while (rMid < rows && HR[(size_t)rMid] < .9) rMid++;
    gClothSettle(P.data(), rows, cols, 0, rMid, RC.data(), s, [&](V3 &q) { double hq = dot(q - B.pel, B.SD) / std::sqrt(dot(B.sp, B.sp)); return CL.jersey(q, (hq < .45 ? 5 : 0) | 2); }); }
  if (cutP) SS->keep(*cutP, P, B);
  if (gDbgK() & 32) { double worst = 1e9; int wi = -1, wl = 0; double wu = 0;
    for (int i = 0; i < rows * cols; i++) for (int li = 0; li < 2; li++) { V3 h0 = B.hip[li], k0 = B.kn[li], ab = k0 - h0; double u = clamp(dot(P[(size_t)i] - h0, ab) / dot(ab, ab), .1, .8); V3 d = P[(size_t)i] - (h0 + ab * u);
      double rr = u < .6 ? .44 : u < .7 ? .44 - (u - .6) * .7 : .37 - (u - .7) * .9, m = std::sqrt(dot(d, d)) / s - rr; if (m < worst) { worst = m; wi = i; wl = li; wu = u; } }
    fprintf(stderr, "legchk t %.2f sim %d slept %d low %.2f worst %.3f at r%d c%d leg %d u %.2f\n", SK ? SK->gt : 0, (int)sim, (int)(sim && !cutP), B.low, worst, wi / cols, wi % cols, wl, wu); }
  gMesh(P.data(), rows, cols, true, -1, [&](int r, int) { return cs[G_TK[band[(size_t)r]].c]; }, &TP_FABRIC, U.data(), V.data(), AO.data());
  // its inside: the same cloth seen from the other side (where it folds back on itself, curls up over a thigh, or you
  // look up under the hem) - the whole loose lower part, not just a band at the hem, so it's never see-through
  { int rIn = 0; while (rIn < rows - 1 && HR[(size_t)rIn] < .5) rIn++;
    gMesh(P.data(), rIn + 1, cols, true, 1, [&](int, int) { return (gDbgK() & 64) ? hex("#ffee00") : C.lining; }); }
  // where the crest, the number and the name go: on the cloth as it lies now (so they move and wrinkle with it)
  if (dec) { dec[0] = gGridFrame(P, rows, cols, HR, .5, 0, s, B.SF); dec[1] = gGridFrame(P, rows, cols, HR, .52, PI, s, B.SF * -1.0); dec[2] = gGridFrame(P, rows, cols, HR, .78, PI, s, B.SF * -1.0); }
}
// does the puck (p, radius r) touch the jersey or the pants? the same sections the picture is made of
static bool gTorsoHit(const GBody &B, V3 p, double r, V3 &n) {
  const double s = B.s, L = std::sqrt(dot(B.sp, B.sp)); V3 d = p - B.pel; double h = dot(d, B.SD) / L; if (h < -.44 || h > 1.03) return false;
  if (h < .5 && dot(d, B.SF) > 0) { double F0, B0, W0, n0; gTorsoSec(clamp(h, -.1, .5), F0, B0, W0, n0); double phi = std::atan2(dot(d, B.SW) / (s * W0), dot(d, B.SF) / (s * F0));
    V3 q = B.pel + B.sp * h + B.SF * (dot(d, B.SF)) + B.SW * (dot(d, B.SW)); d = d - gCurtain(B, h, phi, r / s, q); h = dot(d, B.SD) / L; }
  double F, Bk, W, nn; if (h < -.1) { double t = clamp((-.1 - h) / .34, 0, 1); F = .46 - .26 * t; Bk = .5 - .24 * t; W = .62 - .26 * t; nn = 2.3; }   /* (below the hem: his pants) */ else gTorsoSec(h, F, Bk, W, nn);
  double x = dot(d, B.SF) / s, y = dot(d, B.SW) / s, A = (x > 0 ? F : Bk) + r / s, Ww = W + r / s;
  double v = std::pow(std::fabs(x) / A, nn) + std::pow(std::fabs(y) / Ww, nn); if (v > 1) return false;
  n = norm(B.SF * ((x > 0 ? 1 : -1) * std::pow(std::fabs(x) / A, nn - 1) / A) + B.SW * ((y > 0 ? 1 : -1) * std::pow(std::fabs(y) / Ww, nn - 1) / Ww)); return true; }

// ----------------------------------------------------------------- a pant leg
static void gPantLeg(const GBody &B, int li, const GCols &C) {
  const double s = B.s; V3 hip = B.hip[li], kn = B.kn[li]; const bool hi = g_lod > .8; const int cols = hi ? (g_hq ? 28 : 18) : 12;
  struct K { double t, F, Bk, W, n; int c; float ao; };
  static const K KS[] = {{-.34, .3, .32, .32, 2.3, 0, .9f}, {-.12, .37, .4, .4, 2.3, 0, 1}, {.15, .41, .44, .43, 2.4, 0, 1.1f}, {.36, .4, .42, .42, 2.4, 0, 1.1f}, {.46, .385, .4, .405, 2.4, 1, 1.1f}, {.51, .38, .395, .4, 2.4, 0, 1.1f}, {.58, .35, .365, .37, 2.3, 0, 1}, {.66, .24, .25, .25, 2.1, 0, .9f}};   /* (hockey pants end a hand above the knee; the pad's thigh rise covers the rest) */   /* (the cuff closes in snug round his thigh: no open leg end to look into) */
  const int nk = 8, sub = hi ? (g_hq ? 3 : 2) : 1; V3 ax = norm(kn - hip), fw0 = B.FX, fw = norm(fw0 - ax * dot(fw0, ax)), sd = cross(ax, fw);
  static std::vector<V3> P; static std::vector<float> AO; static std::vector<int> band; P.clear(); AO.clear(); band.clear();
  for (int k = 0; k + 1 < nk; k++) for (int q = 0; q <= (k == nk - 2 ? sub : sub - 1); q++) { double t = (double)q / sub, u = KS[k].t + (KS[k + 1].t - KS[k].t) * t;
    double F = KS[k].F + (KS[k + 1].F - KS[k].F) * t, Bk = KS[k].Bk + (KS[k + 1].Bk - KS[k].Bk) * t, W = KS[k].W + (KS[k + 1].W - KS[k].W) * t; V3 c = hip + (kn - hip) * u;
    const float *T = seTab(cols, KS[k].n), *ft = foldTab(cols); FoldRow fr; fr.set(u, .3, li);
    for (int i = 0; i < cols; i++) { double f = 1 + fr.at(ft, i), x = T[i * 2], y = T[i * 2 + 1]; P.push_back(c + fw * (x * (x > 0 ? F : Bk) * f * s) + sd * (y * W * f * s)); }
    AO.push_back(KS[k].ao); band.push_back(k); }
  const int rows = (int)AO.size();
  gMesh(P.data(), rows, cols, true, 1, [&](int r, int) { return (gDbgK() & 4) ? hex("#00ff00") : KS[band[(size_t)r]].c ? C.stripe : C.pants; }, nullptr, nullptr, nullptr, AO.data());
  gCap(P.data(), cols, hip + (kn - hip) * -.36, ax * -1.0, C.pants);   // (its top closed: no looking into the leg)
  gCap(P.data() + (size_t)((rows - 1) * cols), cols, hip + (kn - hip) * .66, ax, C.pantsS);   // (and sealed, where his leg goes into it)
  limb({{lerp3(hip, kn, .62), .22 * s, C.pantsS, .5f}, {kn, .2 * s, C.pantsS, .5f}}, fw, 10, false, true);   // (below the pants: the base layer, slim and dark)   // (his thigh under it, dark: no gap shows over the pad)
}

// ----------------------------------------------------------------- a sleeve over the arm protector
// The arm runs along the top of a goalie's sleeve: the jersey is cut big and hangs below it. From the shoulder (the arm
// floater squares it off) over the bicep pad, round the elbow cup, down the forearm to the cuff inside the glove.
static void gSleeve(const GBody &B, V3 sh, V3 el, V3 hd, int j, double wristBack, const GCols &C, int slot = -1) {
  const double s = B.s; V3 SW = B.SW, SD = B.SD, UPw = B.UP; const bool sim = slot >= 0 && SK && g_lod > .45;
  V3 fa = hd - el; double fl = std::sqrt(dot(fa, fa)); V3 fz = fl > 1e-4 ? fa * (1 / fl) : B.SF; V3 wr = hd - fz * (wristBack * s);
  V3 ua = norm(el - sh), out = ua - fz; if (dot(out, out) < .01) out = SW * (double)j; out = norm(out);
  // (cut loose, like a goalie's: the arm runs along the top, a good deal of cloth hangs below it; the shoulder rounds
  // smoothly out of the body - no lump where the sleeve is sewn on)
  struct AK { V3 p; double top, bot, wid, n, fold; int c; float ao; };
  const AK K[] = {{sh - SW * (j * .3 * s) - SD * (.08 * s), .2, .24, .25, 2.2, 0, 3, .85f}, {sh - SW * (j * .08 * s) - UPw * (.01 * s), .23, .32, .3, 2.3, .2, 3, 1},
    {lerp3(sh, el, .3) - UPw * (.02 * s), .21, .4, .3, 2.3, .6, 0, 1}, {lerp3(sh, el, .75), .2, .39, .285, 2.25, .75, 0, 1}, {el + out * (.035 * s), .215, .35, .27, 2.25, .85, 0, 1},
    {lerp3(el, wr, .22), .19, .32, .255, 2.2, .65, 1, 1}, {lerp3(el, wr, .34), .185, .3, .248, 2.2, .6, 2, 1}, {lerp3(el, wr, .46), .18, .28, .24, 2.2, .55, 1, 1},
    {lerp3(el, wr, .6), .172, .25, .228, 2.2, .5, 0, 1}, {lerp3(el, wr, .86), .158, .2, .2, 2.15, .3, 0, .9f}, {wr, .145, .165, .17, 2.1, 0, 0, .7f}};
  const int nk = 11; const bool hi = g_lod > .8; const int cols = g_hq ? (sim ? 14 : hi ? 24 : 14) : sim ? 10 : hi ? 16 : 12, sub = sim ? 1 : hi ? (g_hq ? 3 : 2) : 1;
  static std::vector<V3> P, RC; static std::vector<float> AO, kr; static std::vector<int> band; P.clear(); AO.clear(); band.clear(); RC.clear();
  auto pAt = [&](int k, double t) { V3 a = K[std::max(0, k - 1)].p, b = K[k].p, c = K[std::min(nk - 1, k + 1)].p, d = K[std::min(nk - 1, k + 2)].p; return crV(a, b, c, d, t); };
  for (int k = 0; k + 1 < nk; k++) for (int q = 0; q <= (k == nk - 2 ? sub : sub - 1); q++) { double t = (double)q / sub;
    V3 c = pAt(k, t), T = pAt(k, std::min(1.0, t + .05)) - pAt(k, std::max(0.0, t - .05)); if (dot(T, T) < 1e-10) T = K[k + 1].p - K[k].p; T = norm(T);
    V3 up = UPw - T * dot(UPw, T); double ul = std::sqrt(dot(up, up)); V3 f2 = B.SF - T * dot(B.SF, T);
    up = ul < .35 ? norm(up * (1 / .35) + norm(f2) * (1 - ul / .35)) : up * (1 / ul);
    V3 sd = cross(T, up); double asy = clamp(ul / .5, 0, 1);
    auto L = [&](double AK::*f) { return K[k].*f + (K[k + 1].*f - K[k].*f) * t; };
    double top = L(&AK::top), bot = L(&AK::bot), wid = L(&AK::wid), n = L(&AK::n), fold = L(&AK::fold), mean = (top + bot) * .5; top = mean + (top - mean) * asy; bot = mean + (bot - mean) * asy;
    // (the arm sits along the top of the sleeve: the section's centre drops below the arm by how much more hangs under it)
    V3 cc = c - up * ((bot - top) * .5 * s * 0);
    const float *ST = seTab(cols, n), *ft = foldTab(cols); FoldRow fr; fr.set(k + t, fold * 1.2, j);
    for (int i = 0; i < cols; i++) { double f = 1 + fr.at(ft, i), x = ST[i * 2], y = ST[i * 2 + 1]; P.push_back(cc + up * (x * (x > 0 ? top : bot) * f * s) + sd * (y * wid * f * s)); }
    AO.push_back(K[k].ao + (K[k + 1].ao - K[k].ao) * (float)t); band.push_back(k); RC.push_back(c); }
  const int rows = (int)AO.size(); Col cs[5] = {C.jersey, C.stripe, C.sleeve2, C.yoke, C.collar};
  GClothSt &SS = g_gcl[slot & 1][j > 0 ? 1 : 2]; bool simmed = false; static std::vector<V3> CUT;
  if (sim && SS.sleep(P, B, SK->gt)) {}
  else if (sim) {   // cloth, held where it's sewn to the body and at the cuff; it hangs off his arm and can't go into it, his body or his pads
    GClT clT; CUT = P; simmed = true; GColl CL; CL.init(B); kr.resize((size_t)(rows * cols)); const double th = .03 * s;
    for (int r = 0; r < rows; r++) { int k = band[(size_t)r]; double kk = r == 0 || r == rows - 1 ? 1 : k == 0 ? .65 : k == 1 ? .4 : k >= nk - 2 ? .45 : .18; for (int c = 0; c < cols; c++) kr[(size_t)(r * cols + c)] = (float)kk; }
    const double ra = .17 * s + th, rf = .15 * s + th;
    gClothSim(B, g_gcl[slot & 1][j > 0 ? 1 : 2], P, rows, cols, kr, [&](V3 &q, int i) { V3 q0 = q; GColl::cap(sh, el, ra, q); GColl::cap(el, wr, rf, q); CL.jersey(q, 9); if (band[(size_t)(i / cols)] >= 2) CL.body(q, th); V3 d = q - q0; return std::sqrt(dot(d, d)); }); }
  else if (g_lod > .45) { GColl CL; CL.init(B); int r0 = 0; while (r0 < rows && band[(size_t)r0] < 3) r0++; const double th = .03 * s;
    gClothSettle(P.data(), rows, cols, r0, rows, RC.data(), s, [&](V3 &q) { bool h = false; for (int li = 0; li < 2; li++) h |= CL.pad(li, q, th); h |= CL.torso(q, th); h |= CL.body(q, th); return h; }); }
  if (simmed) SS.keep(CUT, P, B);
  gMesh(P.data(), rows, cols, true, 1, [&](int r, int) { return cs[K[band[(size_t)r]].c]; }, nullptr, nullptr, nullptr, AO.data());
}

// ----------------------------------------------------------------- the neck between the collar and the mask
static void gNeck(const GBody &B, Col guard) {
  const double s = B.s; V3 nd = norm(B.nt - B.nb);
  limb({{B.nb - nd * (.12 * s), .2 * s, guard, .6f}, {B.nb + nd * (.06 * s), .17 * s, guard, .8f}, {B.nt, .15 * s, guard, .7f}}, B.SF, 12, false, false); }

// ----------------------------------------------------------------- a leg pad: the hollow shell, its back, the skate under it
static void padSec(double t, double s, double &w, double &dpt, double &off);
static void padAxis(const GBody &B, int li, double t, V3 &c, V3 &Dr, V3 &Fr, V3 &Wr);   // (along the shin, then up the thigh rise)
static void gPad(const GBody &B, int li, Col pad, Col padS, Col acc, Col acc2, const GCols &C) {
  CAPPART(1 + li);
  const double s = B.s; const int j = li ? 1 : -1; V3 ank = B.ank[li], kn = B.kn[li], hip = B.hip[li], F = B.F[li], Wd = B.Wd[li], bot = B.bot[li], top = B.top[li], D = norm(top - bot);
  static const double PT[] = {0, .06, .15, .17, .33, .49, .51, .63, .65, .8, .93, 1.0}; const int NR = 12;
  // the profile round the shell (x: forward in units of its half-depth, y: outward in units of its half-width), from
  // the back edge of the inner wall, round the inner edge, across the face, over the outer roll, down the outer wall
  static const double PX[] = {-.45, -.12, .42, .84, .98, 1.0, 1.01, 1.0, 1.0, 1.055, .93, .55, -.05, -.74}, PY[] = {-.9, -.985, -1.0, -.965, -.8, -.4, 0, .4, .72, .88, 1.0, 1.03, 1.01, .96};
  static const double PS[] = {-1, -.8, -.6, -.45, -.32, -.16, 0, .16, .3, .4, .5, .62, .8, 1};
  const int NP = 14, K = g_lod > .8 ? (g_hq ? 13 : 9) : 6, NO = 2 * K + 1, NI = g_lod > .8 ? (g_hq ? 10 : 7) : 4, cols = NO + NI; const double tk = .065 * s;
  static std::vector<double> sx, sy; static int sxK = -1;
  if (sxK != K) { sxK = K; sx.clear(); sy.clear();
    for (int i = 0; i < NO; i++) { double sg = -1 + 2.0 * i / (NO - 1); int k = 0; while (k < NP - 2 && PS[k + 1] < sg) k++; double t = (sg - PS[k]) / (PS[k + 1] - PS[k]);
      sx.push_back(crS4(PX, NP, k, t)); sy.push_back(crS4(PY, NP, k, t)); } }
  static std::vector<V3> P; static std::vector<float> U, V, AO; P.clear(); U.clear(); V.clear(); AO.clear();
  for (int c = 0; c < NO; c++) { double sg = -1 + 2.0 * c / (NO - 1); U.push_back((float)(c == K ? 0 : sg < 0 ? 1 + sg * .375 : sg * .375)); }
  for (int c = 0; c < NI; c++) U.push_back((float)(.375 + .25 * (c + 1) / (NI + 1)));
  static std::vector<int> lo; lo.resize((size_t)NI); for (int c = 0; c < NI; c++) lo[(size_t)c] = (int)std::lround((NO - 1) * (1 - (c + 1.0) / (NI + 1)));   // which outer point each lining point sits behind
  V3 Drow[12];
  for (int r = 0; r < NR; r++) { double t = PT[r], w, d, off; padSec(t, s, w, d, off); V3 ca, Dr, Fr, Wr; padAxis(B, li, t, ca, Dr, Fr, Wr); Drow[r] = Dr; V3 cc = ca + Fr * off; const size_t base = P.size();
    for (int c = 0; c < NO; c++) P.push_back(cc + Fr * (sx[(size_t)c] * d) + Wr * (sy[(size_t)c] * w));
    for (int c = 0; c < NI; c++) {   // the lining: back along the inside of the wall, the leg channel
      int oc = lo[(size_t)c]; V3 o = P[base + (size_t)oc], a = P[base + (size_t)std::max(0, oc - 1)], b = P[base + (size_t)std::min(NO - 1, oc + 1)];
      V3 tg = norm(b - a), nin = norm(cross(Dr, tg)); if (dot(nin, cc - o) < 0) nin = nin * -1.0; P.push_back(o + nin * tk); }
    V.push_back((float)(1 - t)); bool cz = r == 2 || r == 3 || r == 5 || r == 6 || r == 7 || r == 8; AO.push_back(cz ? .86f : r == 0 ? .8f : 1); }
  const double nsg = dot(cross(F, Wd), D) > 0 ? 1 : -1; Col lin = shade(acc, -.4);
  const int cOut = (int)std::lround((1.36 / 2) * (NO - 1)), cIn = (int)std::lround((.6 / 2) * (NO - 1));
  // NHL-style graphics in the team's colour: the outer roll, a knee block across the face, the boot break at the
  // bottom, and a thin line up the inner edge
  gMesh(P.data(), NR, cols, true, nsg, [&](int r, int c) { if (c >= NO - 1) return c == NO - 1 || c == cols - 1 ? padS : lin;
      if (c >= cOut - 1 && c <= cOut + 1) return acc;
      if (c > cIn && c < cOut - 1 && (r == 6 || r == 7)) return acc;                    // the knee block
      if (c > cIn && c < cOut - 1 && r == 2) return acc2;                               // the boot break
      return c == cIn ? (r >= 8 ? acc2 : acc) : pad; },
        &TP_PAD, U.data(), V.data(), AO.data());
  // the top of the thigh rise and the bottom of the boot: the wall closed off (a band from each outer point to the lining behind it)
  for (int e = 0; e < 2; e++) { const size_t rb = (size_t)((e ? NR - 1 : 0) * cols); V3 nrm = Drow[e ? NR - 1 : 0] * (e ? 1.0 : -1.0); uint32_t k = litV(e ? pad : padS, lightAt(nrm));
    auto lin_at = [&](int oc) { int best = 0; for (int c = 1; c < NI; c++) if (std::abs(lo[(size_t)c] - oc) < std::abs(lo[(size_t)best] - oc)) best = c; return P[rb + (size_t)(NO + best)]; };
    for (int c = 0; c + 1 < NO; c++) { V3 a = P[rb + (size_t)c], b = P[rb + (size_t)(c + 1)], la = lin_at(c), lb = lin_at(c + 1); striV(a, b, lb, k, k, k, nrm); striV(a, lb, la, k, k, k, nrm); } }
  // behind the face (the photos from behind): the leg in the channel, the knee landing block on the inside edge, the knee
  // strap with its plate, the calf straps, the thigh strap round the back of the pants, and the toe lace to the skate
  V3 back = F * -1.0, inn = Wd * -1.0; Col strap = acc, grey = shade(pad, -.08);
  limb({{kn - F * (.06 * s), .21 * s, C.pantsS, .55f}, {lerp3(kn, ank, .45) - F * (.07 * s), .2 * s, C.pantsS, .55f}, {ank + B.UP * (.14 * s), .14 * s, C.pantsS, .5f}}, F, 10, true, false);
  { double w, d, off; padSec(.58, s, w, d, off); V3 ca, Dr, F, Wd; padAxis(B, li, .58, ca, Dr, F, Wd); V3 c = ca + F * off, inn = Wd * -1.0; M3 m; m.X = F; m.Y = Wd; m.Z = Dr; m.O = c + F * (-.42 * d) + inn * (w + .012 * s);
    rbox(m, {0, 0, 0}, {.12 * s, .03 * s, .3 * s}, shade(grey, -.06), .85); }   // (tucked behind the face: from the front it barely shows)
  for (int k = 0; k < 3; k++) { double ts = k == 0 ? .27 : k == 1 ? .45 : .66, w, d, off; padSec(ts, s, w, d, off); V3 La, D, F, Wd; padAxis(B, li, ts, La, D, F, Wd); V3 c = La + F * off, back = F * -1.0, inn = Wd * -1.0;
    V3 pi = c + F * (-.4 * d) + inn * (.92 * w), po = c + F * (-.7 * d) + Wd * (.95 * w), bk = La + back * (.23 * s), mi = lerp3(pi, bk, .55) + back * (.05 * s), mo = lerp3(po, bk, .55) + back * (.05 * s);
    double hw = (k == 2 ? .06 : .045) * s; gBand(pi, mi, D, hw, .013 * s, strap); gBand(mi, bk, D, hw, .013 * s, strap); gBand(bk, mo, D, hw, .013 * s, strap); gBand(mo, po, D, hw, .013 * s, strap);
    if (k == 2) { M3 m; m.X = back; m.Y = Wd; m.Z = D; m.O = bk + back * (.02 * s); rbox(m, {0, 0, 0}, {.012 * s, .1 * s, .045 * s}, hex("#f4f6f9"), .6); } }   // the knee strap's plate
  { double w, d, off; padSec(.97, s, w, d, off); V3 ca, Dr, F, Wd; padAxis(B, li, .97, ca, Dr, F, Wd); V3 c = ca + F * off, inn = Wd * -1.0; V3 th = norm(hip - kn), bkT = lerp3(kn, hip, .3) - F * (.33 * s);
    V3 pi = c + F * (-.2 * d) + inn * (.95 * w), po = c + F * (-.4 * d) + Wd * (.98 * w); gBand(pi, bkT, th, .05 * s, .013 * s, strap); gBand(bkT, po, th, .05 * s, .013 * s, strap); }
  // the skate: a goalie skate - flat steel blade, the plastic cowling round the bottom of the boot, the low boot. The pad
  // sits on top of it; its toe and the blade stick out in front of the pad, the heel shows behind
  CAPPART(3 + li);
  if (B.low < .5) { V3 dd = norm(V3{B.FX.x, B.FX.y, 0}); M3 sk = frameAt(ank.x, ank.y, .0, std::atan2(dd.y, dd.x) - j * .25 * (1 - B.low));
    Col steel = hex("#cfd6de"), cowl = hex("#e8ebef"), boot = hex("#1b1f27");
    rbox(sk, {.1 * s, 0, .028 * s}, {.38 * s, .016 * s, .028 * s}, steel, .3);                          // the blade
    rbox(sk, {.1 * s, 0, .09 * s}, {.4 * s, .1 * s, .04 * s}, cowl, .8); rbox(sk, {.1 * s, 0, .1 * s}, {.37 * s, .102 * s, .008 * s}, acc, .4);   // the cowling, a stripe of his colour
    blob(sk, {.47 * s, 0, .11 * s}, {.11 * s, .1 * s, .06 * s}, cowl, 4, 10);                             //  rounded at the toe
    rbox(sk, {.06 * s, 0, .2 * s}, {.32 * s, .125 * s, .08 * s}, boot, .9); blob(sk, {.36 * s, 0, .19 * s}, {.11 * s, .118 * s, .07 * s}, boot, 4, 10);   // the boot and its toe cap
    blob(sk, {-.22 * s, 0, .23 * s}, {.1 * s, .12 * s, .12 * s}, boot, 4, 10);                           //  its heel
    V3 tp = sk.ap({.2 * s, 0, .25 * s}); double w, d, off; padSec(0, s, w, d, off); V3 c0 = bot + F * off;   // the toe lace: pad to skate, both sides
    tube(c0 + F * (.4 * d) + inn * (.75 * w), tp - sk.Y * (.11 * s * j), .01 * s, .01 * s, hex("#e5e7eb"), 4, false);
    tube(c0 + F * (.4 * d) + Wd * (.75 * w), tp + sk.Y * (.11 * s * j), .01 * s, .01 * s, hex("#e5e7eb"), 4, false); }
}
