// skater3d.inc - a skater's jersey as cloth (included by sk_draw3d.cpp after goalie3d.inc, whose cloth it uses).
//
// The same jersey the goalies wear, cut for a skater: a surface on a grid over his shoulder pads, loose below them,
// with folds; it hangs (heavy, damped), it can't go into his pants, his thighs or his arms, and the crest, number and
// name are laid on it as it lies. Skaters are many, so the physics is spent where it shows: the few nearest the camera
// that are being rebuilt this frame are simulated; the rest carry the drape they last settled into, at almost no cost.

struct SJKey { double z, x, a, b, n, fold; int c; float ao; };
// (z up his body from the hips, in units of his size; a: half-depth, b: half-width; c: 0 jersey, 1 stripe, 2 trim)
static const SJKey S_JK[] = {
  {.18, 0, .44, .56, 2.4, .9, 1, .7f}, {.25, 0, .44, .555, 2.4, .85, 2, .9f}, {.31, 0, .435, .55, 2.45, .8, 1, 1}, {.37, 0, .43, .545, 2.45, .75, 0, 1},
  {.55, .005, .39, .5, 2.45, .45, 0, 1}, {.75, .015, .37, .48, 2.4, .3, 0, 1}, {.98, .03, .375, .53, 2.45, .15, 0, 1}, {1.16, .02, .36, .58, 2.6, .05, 0, 1},
  {1.28, .01, .3, .5, 2.5, 0, 0, 1}, {1.36, 0, .2, .3, 2.3, 0, 0, .9f}, {1.405, 0, .15, .19, 2.1, 0, 1, .9f}};
static const int S_NJK = (int)(sizeof(S_JK) / sizeof(S_JK[0]));

// what the jersey can't go into: the seat of his pants, his chest (the shoulder pads, just inside the jersey), his
// thighs (the pant legs) and his arms
struct SColl {
  M3 tor; double s = 1; V3 H[2], Kt[2], sh[2], el[2], wr[2]; V3 lC[2]; double lR[2] = {0, 0};
  void init() { for (int k = 0; k < 2; k++) { lC[k] = (H[k] + Kt[k]) * .5; V3 d = Kt[k] - H[k]; lR[k] = std::sqrt(dot(d, d)) * .5 + .7 * s; } }
  static void sec(double z, double &a, double &b) {   // the body's section at height z (seat of the pants, then the chest)
    static const double SZ[] = {-.22, 0, .25, .38}, SA[] = {.26, .36, .36, .34}, SB[] = {.34, .47, .465, .44};
    if (z < .38) { int i = 0; while (i < 2 && SZ[i + 1] < z) i++; double t = clamp((z - SZ[i]) / (SZ[i + 1] - SZ[i]), 0, 1); a = (SA[i] + (SA[i + 1] - SA[i]) * t) * 1.06; b = (SB[i] + (SB[i + 1] - SB[i]) * t) * 1.06; return; }
    int k = 0; while (k < S_NJK - 2 && S_JK[k + 1].z < z) k++; double t = clamp((z - S_JK[k].z) / (S_JK[k + 1].z - S_JK[k].z), 0, 1);
    double ja = S_JK[k].a + (S_JK[k + 1].a - S_JK[k].a) * t, jb = S_JK[k].b + (S_JK[k + 1].b - S_JK[k].b) * t, w = clamp((z - .38) / .25, 0, 1);
    a = .36 * (1 - w) + ja * .88 * w; b = .466 * (1 - w) + jb * .88 * w; }
  static bool cap(V3 a, V3 b, double r, V3 &p) { V3 ab = b - a; double t = clamp(dot(p - a, ab) / std::max(1e-9, dot(ab, ab)), 0, 1); V3 c = a + ab * t, d = p - c; double l = std::sqrt(dot(d, d));
    if (l >= r || l < 1e-6) return false; p = c + d * (r / l); return true; }
  bool push(V3 &p, double th) const {
    bool hit = false; V3 q = p - tor.O; double z = dot(q, tor.Z) / s;
    if (z > -.25 && z < 1.3) { double a, b; sec(z, a, b); double x = dot(q, tor.X), y = dot(q, tor.Y), A = a * s + th, Bb = b * s + th, v = (x / A) * (x / A) + (y / Bb) * (y / Bb);
      if (v < 1 && v > 1e-9) { double m = 1 / std::sqrt(v) - 1; p = p + tor.X * (x * m) + tor.Y * (y * m); hit = true; } }
    // the thighs: cloth on top of one or on its outer side leaves the nearest way (it rests on it); caught under or behind
    // a thigh that lies forward, it goes up over it - the cloth hangs from above, so that's the side it's on
    const V3 UP{0, 0, 1};
    for (int k = 0; k < 2; k++) { V3 dl = p - lC[k]; if (dot(dl, dl) > lR[k] * lR[k]) continue; V3 a = H[k], e = Kt[k], ab = e - a; const double r = .33 * s + th;
      for (int it = 0; it < 3; it++) { double t = clamp(dot(p - a, ab) / dot(ab, ab), 0, 1); V3 d = p - (a + ab * t); double l = std::sqrt(dot(d, d)); if (l >= r) break;
        V3 c0 = tor.O + tor.Z * dot(p - tor.O, tor.Z), out = p - c0; double ol = std::sqrt(dot(out, out)); out = ol > 1e-6 ? out * (1 / ol) : tor.X;
        V3 nn = l > 1e-6 ? d * (1 / l) : out;
        if (dot(nn, out) > .25 || dot(nn, UP) > .45) p = p + nn * (r - l);
        else { V3 ax = ab * (1 / std::sqrt(dot(ab, ab))), Up = UP - ax * dot(UP, ax); double uu = dot(Up, Up);
          if (uu > .3) { double dU = dot(d, Up), tt = (-dU + std::sqrt(std::max(0.0, dU * dU - uu * (l * l - r * r)))) / uu; p = p + UP * (tt + .002 * s); }
          else p = p + out * ((r - l) * 3 + .002 * s); }
        hit = true; } }
    for (int k = 0; k < 2; k++) { hit |= cap(sh[k], el[k], .19 * s + th, p); hit |= cap(el[k], wr[k], .16 * s + th, p); }
    return hit; }
};

struct SkCl { GClothSt S; double used = 0; };
static std::map<const Skater *, SkCl> g_skCl; static const void *g_skClSK = nullptr;
static double g_skBudgetT = -1; static int g_skBudget = 0;
double g_skMs = 0, g_skSimMs = 0; long g_skSims = 0, g_skCalls = 0;   // (tests: the skaters' jerseys - time in all of it, time stepping the cloth, how many steps)
#ifdef HOST_BUILD
struct SkT { double &acc; std::chrono::steady_clock::time_point a = std::chrono::steady_clock::now(); explicit SkT(double &r) : acc(r) {} ~SkT() { acc += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); } };
#else
struct SkT { explicit SkT(double &) {} };
#endif

static void sJersey(const SJIn &J) {
  SkT tAll(g_skMs); g_skCalls++;
  const double s = J.s; const M3 &tor = J.tor; const Kit &K = J.K; const double now = SK ? SK->gt : 0;
  // the state: one cloth per skater, dropped when the game changes or a skater hasn't been seen for a while
  if (g_skClSK != (const void *)SK) { g_skCl.clear(); g_skClSK = SK; }
  if (now != g_skBudgetT) { g_skBudgetT = now; g_skBudget = 3;   // (each frame: the cloth of up to three skaters is stepped)
    for (auto it = g_skCl.begin(); it != g_skCl.end();) { if (now - it->second.used > 3 || now < it->second.used - 1) it = g_skCl.erase(it); else ++it; } }
  const bool live = SK && !g_portrait && J.p && g_lod > .7 && !gNoSim();
  SkCl *st = nullptr; if (live) { st = &g_skCl[J.p]; st->used = now; }
  const bool sim = live && g_skBudget > 0; if (sim) g_skBudget--;
  const int cols = g_hq ? (sim || st ? 20 : J.fine ? 24 : 10) : sim || st ? 10 : J.fine ? 12 : 8, sub = J.fine ? (g_hq ? 3 : 2) : 1;   // (the finer models: twice round, a third more up him)   // (far away: a plain cut, no inside, only the thighs kept out of it)
  // the cut: rows up his body, columns round him (phi 0: straight ahead, then toward his left)
  static std::vector<V3> P, RC; static std::vector<float> U, V, AO; static std::vector<int> band; static std::vector<double> ZR;
  P.clear(); RC.clear(); U.clear(); V.clear(); AO.clear(); band.clear(); ZR.clear(); const float *ft = foldTab(cols);
  for (int k = 0; k + 1 < S_NJK; k++) { const int sk = k < 2 ? sub : 1; for (int q = 0; q <= (k == S_NJK - 2 ? sk : sk - 1); q++) {
    double t = (double)q / sk; const SJKey &A = S_JK[k], &B2 = S_JK[k + 1]; double z = A.z + (B2.z - A.z) * t, x0 = A.x + (B2.x - A.x) * t, a = (A.a + (B2.a - A.a) * t) * s, b = (A.b + (B2.b - A.b) * t) * s, n = A.n + (B2.n - A.n) * t;
    FoldRow fr; fr.set(z * 1.6, (A.fold + (B2.fold - A.fold) * t) * 1.1); const float *T = seTab(cols, n); V3 c = tor.ap({x0 * s, 0, z * s});
    for (int i = 0; i < cols; i++) { double f = 1 + fr.at(ft, i); P.push_back(c + tor.X * (T[i * 2] * a * f) + tor.Y * (T[i * 2 + 1] * b * f)); }
    RC.push_back(c); ZR.push_back(z); V.push_back((float)(1 - (z - .18) / 1.225)); AO.push_back(A.ao + (B2.ao - A.ao) * (float)t); band.push_back(k); } }
  for (int i = 0; i < cols; i++) U.push_back((float)(2.0 * i / cols - std::floor(2.0 * i / cols)));
  const int rows = (int)ZR.size();
  SColl CL; CL.tor = tor; CL.s = s; for (int k = 0; k < 2; k++) { CL.H[k] = J.H[k]; CL.Kt[k] = lerp3(J.H[k], J.Kn[k], .72); CL.sh[k] = J.sh[k]; CL.el[k] = J.el[k]; CL.wr[k] = J.wr[k]; } CL.init();
  const double th = .025 * s; int rLoose = 0; while (rLoose < rows && ZR[(size_t)rLoose] < 1.1) rLoose++;
  // what the cloth is drawn back toward: the cut, fitted round him as he is now
  if (J.fine) for (int i = 0; i < rLoose * cols; i++) CL.push(P[(size_t)i], th);
  else { int r6 = 0; while (r6 < rows && ZR[(size_t)r6] < .6) r6++; for (int k = 0; k < 2; k++) CL.sh[k] = CL.el[k] = CL.wr[k] = tor.O - tor.Z * (9 * s); for (int i = 0; i < r6 * cols; i++) CL.push(P[(size_t)i], th); }
  GBody gb; gb.s = s; gb.pel = tor.O; gb.FX = tor.X;   // (what the cloth needs of a body: his size, where he is, which way he faces)
  if (sim) {
    SkT tSim(g_skSimMs); g_skSims++;
    static std::vector<float> kr; kr.resize((size_t)(rows * cols)); static std::vector<V3> CUT; CUT = P;
    for (int r = 0; r < rows; r++) { double z = ZR[(size_t)r], t = clamp((z - .18) / 1.1, 0, 1);
      for (int c = 0; c < cols; c++) { double cf = std::cos(2 * PI * c / cols), k = z >= 1.27 ? 1 : .1 + .55 * std::pow(t, 2.2); if (z < .7 && cf < 0) k *= 1 + .4 * (-cf); kr[(size_t)(r * cols + c)] = (float)k; } }
    st->S.preN = 10; st->S.accLag = .5;
    gClothSim(gb, st->S, P, rows, cols, kr, [&](V3 &q, int) { V3 q0 = q; CL.push(q, th); V3 d = q - q0; return std::sqrt(dot(d, d)); });
    st->S.keep(CUT, P, gb); }
  else if (st && st->S.cutL.size() == P.size()) {   // not stepped this frame: the drape it last settled into, carried along with him
    V3 f = norm(V3{tor.X.x, tor.X.y, 0}); for (size_t i = 0; i < P.size(); i++) { P[i] = P[i] + GClothSt::toW(st->S.offL[i], f); if ((int)(i / cols) < rLoose) CL.push(P[i], th); } }
  // its inside (the loose lower part: where you see up under it), then the jersey
  V3 n0 = cross(P[(size_t)(rows / 2 * cols + 1)] - P[(size_t)(rows / 2 * cols + cols - 1)], P[(size_t)((rows / 2 + 1) * cols)] - P[(size_t)((rows / 2 - 1) * cols)]);
  const double nsg = dot(n0, P[(size_t)(rows / 2 * cols)] - RC[(size_t)(rows / 2)]) > 0 ? 1 : -1;
  if (J.fine) { int rIn = 0; while (rIn < rows - 1 && ZR[(size_t)rIn] < .75) rIn++; Col lin = shade(K.jersey, -.45); gMesh(P.data(), rIn + 1, cols, true, -nsg, [&](int, int) { return lin; }); }
  Col cs[3] = {K.jersey, K.stripe, K.trim};
  gMesh(P.data(), rows, cols, true, nsg, [&](int r, int) { return cs[S_JK[band[(size_t)r]].c]; }, &TP_FABRIC, U.data(), V.data(), AO.data());
  // the neck above the collar
  limb({{tor.ap({0, 0, 1.33 * s}), .15 * s, K.skin, .7f}, {tor.ap({0, 0, 1.4 * s}), .13 * s, K.skin, .78f}}, tor.X, 8, false, false);   // (the base of the neck, down inside the collar)
  // the number on his back, the name over it, the crest on his chest: laid on the cloth as it lies
  if (J.fine) {
    auto frameOn = [&](double z, double phi, V3 outHint, V3 wantR) { GDec d = gGridFrame(P, rows, cols, ZR, z, phi, s, outHint); if (dot(d.r, wantR) < 0) d.r = d.r * -1.0; if (dot(d.u, tor.Z) < 0) d.u = d.u * -1.0; d.c = d.c - d.n * (.008 * s); return d; };
    GDec dn = frameOn(.74, PI, tor.X * -1.0, tor.Y), dm = frameOn(1.08, PI, tor.X * -1.0, tor.Y), dc = frameOn(.92, 0, tor.X, tor.Y);   // (the crest high on his chest: clear of his arms)
    number(skNum(const_cast<Skater *>(J.p)), dn.c, dn.r, dn.u, dn.n, .42 * s, K.num);
    nameBar(J.p->nm, dm.c, dm.r, dm.u, dm.n, .17 * s, K.num, .86 * s);
    { GDec dv = frameOn(1.3, 0, tor.X, tor.Y); V3 o = dv.c + dv.n * (.02 * s);   // the V-neck: a notch of the stripe colour, edged in the trim
      V3 a = o + dv.u * (.07 * s) - dv.r * (.12 * s), b = o + dv.u * (.07 * s) + dv.r * (.12 * s), c = o - dv.u * (.11 * s); V3 tri[3] = {a, b, c}; patch(tri, 3, K.trim, dv.n);
      V3 o2 = o + dv.n * (.006 * s), a2 = o2 + dv.u * (.07 * s) - dv.r * (.075 * s), b2 = o2 + dv.u * (.07 * s) + dv.r * (.075 * s), c2 = o2 - dv.u * (.05 * s); V3 t2[3] = {a2, b2, c2}; patch(t2, 3, K.stripe, dv.n); }
    double cr = .17 * s; Col cst = J.p->star ? hex("#facc15") : K.trim;
    if (!g_portrait && SK && !g_kitOv) { CrestLift lf; const double R = cr * 1.1;   // (the cloth around the crest, sampled: how far it stands proud of the crest's plane)
      for (double dz : {-.24, -.12, 0.0, .12, .24}) for (double dp : {-.5, 0.0, .5}) { GDec q = gGridFrame(P, rows, cols, ZR, .92 + dz, dp, s, tor.X); V3 v = q.c - dc.c; lf.x[lf.n] = dot(v, dc.r) / R; lf.y[lf.n] = dot(v, dc.u) / R; lf.h[lf.n] = dot(v, dc.n) + .03 * s; lf.n++; }
      g_crestLift = &lf; emblem3D(dc.c, dc.r, dc.u, dc.n, R, J.p->team, K.jersey); g_crestLift = nullptr; }
    else if (portraitCrest(dc.c, dc.r, dc.u, dc.n, cr * 1.15)) {}
    else if (g_portrait || !decal(dc.c + dc.r * cr - dc.u * cr, dc.c - dc.r * cr - dc.u * cr, dc.c - dc.r * cr + dc.u * cr, dc.c + dc.r * cr + dc.u * cr, J.p->team ? TP_CREST1 : TP_CREST0, cst, dc.n))
      crest(dc.c, dc.r, dc.u, dc.n, cr, K.stripe, cst); }
}

// a skater's sleeve: cut loose - the arm along the top of it, cloth hanging below - with folds, the elbow band and trim.
// It follows the arm round the elbow on an arc no tighter than the sleeve is thick (a top hand on the stick bends his
// elbow well past a right angle: a sleeve that turned the corner sharply would fold through itself there).
static void sSleeve(V3 sh, V3 el, V3 wr, V3 fwd, V3 side, const Kit &K, double s, bool fine, int j, int num) {
  SkT tAll(g_skMs);
  struct AK { double u, top, bot, wid, n, fold; int c; float ao; };   // (u: 0 the shoulder, 1 the elbow, 2 the wrist)
  static const AK KS[] = {{0, .19, .21, .21, 2.3, .1, 0, .85f}, {.25, .225, .275, .25, 2.3, .4, 0, 1}, {.5, .19, .26, .215, 2.25, .6, 0, 1}, {.85, .17, .23, .19, 2.2, .7, 0, 1}, {1, .17, .215, .185, 2.2, .7, 1, 1},
    {1.18, .165, .2, .178, 2.2, .6, 2, 1}, {1.3, .16, .195, .172, 2.2, .55, 1, 1}, {1.6, .152, .18, .162, 2.15, .4, 0, 1}, {2, .138, .145, .142, 2.1, 0, 0, .75f}};
  const int nk = 9, cols = g_hq && fine ? 16 : 8; const V3 UPw{0, 0, 1};
  // the path: straight down the upper arm, an arc round the elbow, straight along the forearm
  const V3 s0 = sh - side * (.14 * s) - V3{0, 0, .04 * s}; /* (it starts inside the jersey's shoulder: the seam is where it comes out of it) */ V3 a = el - s0, b = wr - el; const double la = std::max(1e-4, std::sqrt(dot(a, a))), lb = std::max(1e-4, std::sqrt(dot(b, b))); a = a * (1 / la); b = b * (1 / lb);
  const double cb = clamp(dot(a, b), -.999, 1), th = std::acos(cb); V3 nIn = b - a * cb; const double nl = std::sqrt(dot(nIn, nIn)); nIn = nl > 1e-6 ? nIn * (1 / nl) : V3{0, 0, 0};
  double R = .21 * s, d = th > .02 ? R * std::tan(th * .5) : 0; const double dm = .8 * std::min(la, lb); if (d > dm) { R *= dm / d; d = dm; }
  const V3 P1 = el - a * d, C = P1 + nIn * R; const double da = d / la, db = d / lb;
  auto at = [&](double u, V3 &T) -> V3 {
    if (u <= 1 - da) { T = a; return s0 + a * (u * la); }
    if (u >= 1 + db) { T = b; return el + b * ((u - 1) * lb); }
    double ph = u < 1 ? th * .5 * (u - (1 - da)) / std::max(1e-9, da) : th * .5 + th * .5 * (u - 1) / std::max(1e-9, db);
    T = a * std::cos(ph) + nIn * std::sin(ph); return C - nIn * (R * std::cos(ph)) + a * (R * std::sin(ph)); };
  // the rows: at every key (so the bands keep clean edges), between them, and closer together round the bend
  static std::vector<double> us; us.clear(); for (int k = 0; k < nk; k++) us.push_back(KS[k].u);
  for (int k = 1; k < 3; k++) us.push_back((KS[k].u + KS[k + 1].u) * .5);
  if (th > .6) { const int na = th > 1.4 ? 4 : 2; for (int q = 0; q <= na; q++) us.push_back(1 - da + (da + db) * q / na); }
  std::sort(us.begin(), us.end()); { size_t w = 0; for (size_t i = 0; i < us.size(); i++) if (!w || us[i] - us[w - 1] > .015) us[w++] = us[i]; us.resize(w); }
  static std::vector<V3> P; static std::vector<float> AO; static std::vector<int> band; P.clear(); AO.clear(); band.clear();
  for (double u : us) { int k = 0; while (k < nk - 2 && KS[k + 1].u <= u + 1e-9) k++; const double t = clamp((u - KS[k].u) / (KS[k + 1].u - KS[k].u), 0, 1);
    V3 T; V3 c = at(u, T); V3 up = UPw - T * dot(UPw, T); double ul = std::sqrt(dot(up, up)); V3 f2 = fwd - T * dot(fwd, T);   // (an arm hanging straight down: blend toward his front, never a flip)
    up = ul < .35 ? norm(up * (1 / .35) + norm(f2) * (1 - ul / .35)) : up * (1 / ul);
    V3 sd = cross(T, up); double asy = clamp(ul / .5, 0, 1);
    auto L = [&](double AK::*f) { return KS[k].*f + (KS[k + 1].*f - KS[k].*f) * t; };
    double top = L(&AK::top), bot = L(&AK::bot), wid = L(&AK::wid), n = L(&AK::n), mean = (top + bot) * .5; top = mean + (top - mean) * asy; bot = mean + (bot - mean) * asy;
    const double rmax = R / s * 1.05; if (u > 1 - da && u < 1 + db && th > .8) { top = std::min(top, rmax + .02); bot = std::min(bot, rmax + .02); wid = std::min(wid, rmax + .03); }   // (round a sharp elbow: no fatter than the bend)
    const float *ST = seTab(cols, n), *ft = foldTab(cols); FoldRow fr; fr.set(u * 3, L(&AK::fold) * 1.2, j);
    for (int i = 0; i < cols; i++) { double f = 1 + fr.at(ft, i), x = ST[i * 2], y = ST[i * 2 + 1]; P.push_back(c + up * (x * (x > 0 ? top : bot) * f * s) + sd * (y * wid * f * s)); }
    AO.push_back(KS[k].ao + (KS[k + 1].ao - KS[k].ao) * (float)t); band.push_back(KS[k].u + 1e-9 >= u && k > 0 && KS[k].u == u ? k : k); }
  const int rows = (int)AO.size(); Col cs[3] = {K.jersey, K.stripe, K.trim};
  V3 n0 = cross(P[(size_t)(rows / 2 * cols + 1)] - P[(size_t)(rows / 2 * cols + cols - 1)], P[(size_t)((rows / 2 + 1) * cols)] - P[(size_t)((rows / 2 - 1) * cols)]);
  V3 cm{0, 0, 0}; for (int i = 0; i < cols; i++) cm = cm + P[(size_t)(rows / 2 * cols + i)]; cm = cm * (1.0 / cols); const double nsg = dot(n0, P[(size_t)(rows / 2 * cols)] - cm) > 0 ? 1 : -1;
#ifdef HOST_BUILD
  if (getenv("CHL_SLVDBG")) { gMesh(P.data(), rows, cols, true, nsg, [&](int r, int c) { return c == 0 ? hex("#ffff00") : (r & 1) ? hex("#ff2020") : hex("#20c020"); }, nullptr, nullptr, nullptr, AO.data()); return; }
#endif
  gMesh(P.data(), rows, cols, true, nsg, [&](int r, int) { return cs[KS[band[(size_t)r]].c]; }, nullptr, nullptr, nullptr, AO.data());
  if (num >= 0 && fine) {   // the number on the outside of the upper arm (NHL sleeves carry it), on the cloth as it hangs
    int r = 0; for (int i = 0; i < rows; i++) if (std::fabs(us[(size_t)i] - .45) < std::fabs(us[(size_t)r] - .45)) r = i;
    V3 T; V3 c = at(us[(size_t)r], T); V3 no = side - T * dot(side, T); double nl = std::sqrt(dot(no, no)); if (nl < .2) return; no = no * (1 / nl);
    double rad = 0; for (int i = 0; i < cols; i++) rad = std::max(rad, (double)dot(P[(size_t)(r * cols + i)] - c, no));
    V3 up = T * -1.0, rt = norm(cross(no, up)); number(num, c + no * (rad + .012 * s), rt, up, no, .19 * s, K.num); }
}
