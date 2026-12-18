// gmesh.inc - surfaces on a grid (the goalie's shapes are built with these), and the goalie mask
// ----------------------------------------------------------------- a surface on a grid
// P[r * cols + c]: rows x cols points. wrap: the columns close round. nsg: +1 if cross(along a row, up the rows) points
// out of the surface, -1 if in. colf(r, c): the colour of the patch from (r, c) to (r + 1, c + 1) (alpha 0: a hole).
// U (per column) / V (per row): where it sits on the picture tr; AO (per row): the darkening of creases and undersides
template <class CF> static void gMesh(const V3 *P, int rows, int cols, bool wrap, double nsg, CF colf, const TexR *tr = nullptr,
                                     const float *U = nullptr, const float *V = nullptr, const float *AO = nullptr) {
  if (!g_tex) tr = nullptr; if (rows < 2 || cols < 2) return;
  static std::vector<V3> N; static std::vector<Lt> L; N.resize((size_t)(rows * cols)); L.resize((size_t)(rows * cols));
  for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++) {
    int cp = c + 1 < cols ? c + 1 : (wrap ? 0 : c), cm = c > 0 ? c - 1 : (wrap ? cols - 1 : c), rp = std::min(rows - 1, r + 1), rm = std::max(0, r - 1);
    V3 n = cross(P[r * cols + cp] - P[r * cols + cm], P[rp * cols + c] - P[rm * cols + c]) * nsg; double l = std::sqrt(dot(n, n)); n = l > 1e-12 ? n * (1 / l) : V3{0, 0, 1};
    N[(size_t)(r * cols + c)] = n; Lt lt = lightAt(n); float ao = AO ? AO[r] : 1; lt.k *= ao; lt.s *= ao; L[(size_t)(r * cols + c)] = lt; }
  const int cn = wrap ? cols : cols - 1;
  for (int r = 0; r + 1 < rows; r++) for (int c = 0; c < cn; c++) {
    int c1 = (c + 1) % cols, a = r * cols + c, b = r * cols + c1, cc = (r + 1) * cols + c1, d = (r + 1) * cols + c;
    Col col = colf(r, c); if (col.a <= 0) continue;
    V3 nn = N[(size_t)a] + N[(size_t)b] + N[(size_t)cc] + N[(size_t)d];
    if (!g_keep && dot(nn, P[a] - C3.e) > 0 && dot(nn, P[cc] - C3.e) > 0) continue;
    uint32_t ka = litV(col, L[(size_t)a]), kb = litV(col, L[(size_t)b]), kc = litV(col, L[(size_t)cc]), kd = litV(col, L[(size_t)d]);
    if (tr && U && V) { float u0 = U[c], u1 = U[c1]; if (u1 < u0) u1 += 1; float du = tr->u1 - tr->u0, dv = tr->v1 - tr->v0;
      float x0 = tr->u0 + du * u0, x1 = tr->u0 + du * u1, y0 = tr->v0 + dv * V[r], y1 = tr->v0 + dv * V[r + 1];
      float t1[6] = {x0, y0, x1, y0, x1, y1}, t2[6] = {x0, y0, x1, y1, x0, y1}; striT(P[a], P[b], P[cc], ka, kb, kc, nn, t1); striT(P[a], P[cc], P[d], ka, kc, kd, nn, t2); }
    else { striV(P[a], P[b], P[cc], ka, kb, kc, nn); striV(P[a], P[cc], P[d], ka, kc, kd, nn); } }
}
// a point on a four-part section: F ahead, Bk behind, W either side, n how square (2 round, 4 nearly a box)
static inline void sec4(double phi, double F, double Bk, double W, double n, double &x, double &y) {
  double cs = std::cos(phi), sn = std::sin(phi), e = 2 / n;
  x = (cs < 0 ? -1 : 1) * std::pow(std::fabs(cs), e) * (cs > 0 ? F : Bk); y = (sn < 0 ? -1 : 1) * std::pow(std::fabs(sn), e) * W; }
// a unit superellipse sampled at cols points round (x, y per column), made once per shape (n to the nearest .05):
// the hot loops look these up instead of calling pow() for every point of every surface every frame
static const float *seTab(int cols, double n) {
  static std::map<int, std::vector<float>> T; const int nq = (int)std::lround(n * 20), key = cols * 1000 + nq; auto it = T.find(key); if (it != T.end()) return it->second.data();
  std::vector<float> v((size_t)cols * 2); const double e = 2.0 / (nq / 20.0);
  for (int c = 0; c < cols; c++) { double phi = 2 * PI * c / cols, cs = std::cos(phi), sn = std::sin(phi); v[(size_t)c * 2] = (float)((cs < 0 ? -1 : 1) * std::pow(std::fabs(cs), e)); v[(size_t)c * 2 + 1] = (float)((sn < 0 ? -1 : 1) * std::pow(std::fabs(sn), e)); }
  return T.emplace(key, std::move(v)).first->second.data(); }
// sin and cos of 5, 9 and 13 times each column's angle: the cloth's folds, by the angle-sum rule
static const float *foldTab(int cols) {
  static std::map<int, std::vector<float>> T; auto it = T.find(cols); if (it != T.end()) return it->second.data();
  std::vector<float> v((size_t)cols * 6); for (int c = 0; c < cols; c++) { double phi = 2 * PI * c / cols; for (int k = 0; k < 3; k++) { double m = k == 0 ? 5 : k == 1 ? 9 : 13; v[(size_t)c * 6 + k * 2] = (float)std::sin(m * phi); v[(size_t)c * 6 + k * 2 + 1] = (float)std::cos(m * phi); } }
  return T.emplace(cols, std::move(v)).first->second.data(); }
struct FoldRow { float a[6]; void set(double h, double amp, double ph = 0) { double p[3] = {1.1 + h * 2 + ph, .7 + h * 5 + ph, 2.3 + h * 3 + ph}, w[3] = {.045, .028, .012}; for (int k = 0; k < 3; k++) { a[k * 2] = (float)(amp * w[k] * std::cos(p[k])); a[k * 2 + 1] = (float)(amp * w[k] * std::sin(p[k])); } }
  float at(const float *ft, int c) const { const float *q = ft + c * 6; return q[0] * a[0] + q[1] * a[1] + q[2] * a[2] + q[3] * a[3] + q[4] * a[4] + q[5] * a[5]; } };   // = amp * sum w sin(m phi + p)
static inline double crS4(const double *v, int n, int k, double t) { return crS(v[std::max(0, k - 1)], v[k], v[std::min(n - 1, k + 1)], v[std::min(n - 1, k + 2)], t); }
static void gBand(V3 a, V3 b, V3 up, double hw, double th, Col c) {   // a flat strap from a to b, hw wide each side of the line, th thick
  V3 x = b - a; double l = std::sqrt(dot(x, x)); if (l < 1e-5) return; x = x * (1 / l); V3 z = norm(up - x * dot(up, x)), y = cross(z, x);
  M3 m; m.X = x; m.Y = y; m.Z = z; m.O = (a + b) * .5; rbox(m, {0, 0, 0}, {l * .5 + th, th, hw}, c, .55); }


// ----------------------------------------------------------------- the goalie mask
// Built like the photos: the shell sweeps up from a chin cup that juts forward under the cage, past the jaw wings that
// wrap forward round the sides of the cage (so the cage sits in the shell, not stuck on it), up over the dome; its bottom
// edge climbs from the chin to the jaw line to behind the ears, where the separate back plate covers the back of the head.
// f: the head's frame (x forward, z up, origin at the chin line); H: chin to crown
// the mask's paint at a point of the shell (z up it, phi round it from the front): see MaskArt
static Col maskPaint(double z, double phi, int r) {
  const MaskArt &M = g_mask; const double ap = std::fabs(phi), bk = PI - ap;   // (ap: round from the front; bk: from the back)
  if (r == 0) return M.b;                                                      // (the rim at its lower edge)
  switch (M.style) {
  case 0: {   // the sweep: a band from the chin back along the jaw and up behind the ear, edged; a stripe over the crown
    if (z > .8 && (ap < .17 || bk < .17)) return M.line;
    const double zc = .12 + .46 * clamp((ap - .5) / 2.3, 0, 1), d = std::fabs(z - zc);
    return d < .085 ? M.b : d < .125 ? M.line : M.a; }
  case 1: {   // two-tone: the crown in one colour, the jaw in the other, a pinstripe between (high at the front, dipping behind)
    const double d = z - (.6 + .1 * std::cos(phi));
    return std::fabs(d) < .035 ? M.line : d > 0 ? M.a : M.b; }
  case 2: {   // teeth: a light shell, the club's colour coming up from the jaw in points, edged; its stripe over the crown
    double t = ap / PI * 5; t -= std::floor(t); const double zc = .2 + .32 * std::fabs(2 * t - 1);
    if (z > .82 && (ap < .17 || bk < .17)) return M.a;
    return z < zc ? M.a : z < zc + .045 ? M.b : M.base; }
  default: {  // racing stripes over the top, front to back, the chin in the second colour
    if (z < .2) return M.b;
    if (z > .45) { const double q = std::min(ap, bk); if (q < .1) return M.line; if (q > .24 && q < .4) return M.b; }
    return M.a; } } }
static void gMaskShell(const M3 &f, double H, Col helm, Col acc, Col acc2) {
  // (fine where it can show: from its size on screen - a mask 15 px tall gains nothing from the fine mesh)
  const double ppx = H * C3.F / std::max(1.0, (double)dot(f.O - C3.e, C3.f));
  const bool hi = g_lod > .7 && (g_portrait || g_keep || ppx > 24); const int cols = hi ? (g_hq ? 40 : 28) : 18, rows = hi ? (g_hq ? 22 : 16) : 10;
  static const double ZK[] = {-.22, -.05, .1, .3, .5, .7, .85, .97, 1.06, 1.1};
  static const double FK[] = {.33, .46, .52, .535, .535, .505, .43, .31, .16, .03}, BK[] = {.36, .38, .41, .45, .5, .495, .445, .345, .18, .03};
  static const double WK[] = {.165, .26, .34, .395, .418, .422, .395, .31, .168, .03}, NK[] = {2.3, 2.7, 2.7, 2.55, 2.4, 2.3, 2.2, 2.1, 2.0, 2.0};
  auto at0 = [&](const double *K, double z) { int k = 0; while (k < 8 && ZK[k + 1] < z) k++; double t = clamp((z - ZK[k]) / (ZK[k + 1] - ZK[k]), 0, 1); return crS4(K, 10, k, t); };
  static float ZT[65][4]; static bool zt = false;   // the four profiles on a fine table, made once
  if (!zt) { zt = true; for (int i = 0; i <= 64; i++) { double z = -.22 + 1.32 * i / 64; ZT[i][0] = (float)at0(FK, z); ZT[i][1] = (float)at0(BK, z); ZT[i][2] = (float)at0(WK, z); ZT[i][3] = (float)at0(NK, z); } }
  auto at = [&](const double *K, double z) { int w = K == FK ? 0 : K == BK ? 1 : K == WK ? 2 : 3; double u = clamp((z + .22) / 1.32 * 64, 0, 63.999); int i = (int)u; double f = u - i; return ZT[i][w] + (ZT[i + 1][w] - ZT[i][w]) * f; };
  auto zb = [&](double phi) { double c = std::cos(phi); return -.22 + .64 * (1 - c) * .5 + .08 * (1 - c * c); };   // the bottom edge: chin, jaw line, behind the ears
  static std::vector<V3> P; static std::vector<float> U, V; P.clear(); U.clear(); V.clear();
  for (int r = 0; r < rows; r++) { double v = (double)r / (rows - 1);
    for (int c = 0; c < cols; c++) { double phi = 2 * PI * c / cols, z0 = zb(phi), z = z0 + (1.1 - z0) * v; const float *se = seTab(cols, at(NK, z));   // (the section's shape from the shared table: no pow)
      double x = se[c * 2] * (se[c * 2] > 0 ? at(FK, z) : at(BK, z)), y = se[c * 2 + 1] * at(WK, z); P.push_back(f.ap({x * H, y * H, z * H})); }
    V.push_back((float)(.04 + .9 * (1 - v))); }
  for (int c = 0; c < cols; c++) { double u = (double)c / cols + .5; U.push_back((float)(u - std::floor(u))); }
  V3 n0 = cross(P[(size_t)(rows / 2 * cols + 1)] - P[(size_t)(rows / 2 * cols + cols - 1)], P[(size_t)((rows / 2 + 1) * cols)] - P[(size_t)((rows / 2 - 1) * cols)]);
  const double nsg = dot(n0, f.X) > 0 ? 1 : -1;
  gMesh(P.data(), rows, cols, true, nsg, [&](int r, int c) {
      V3 m = (P[(size_t)(r * cols + c)] + P[(size_t)((r + 1) * cols + (c + 1) % cols)]) * .5; double z = dot(m - f.O, f.Z) / H, phi = 2 * PI * (c + .5) / cols; if (phi > PI) phi -= 2 * PI;
      double po = .6 + .26 * clamp((z - .1) / .25, 0, 1) - .12 * clamp((z - .62) / .12, 0, 1);
      if (z > .1 && z < .74 && std::fabs(phi) < po) return Col(0, 0, 0, 0);   // the opening behind the cage
      if (g_mask.style >= 0) return maskPaint(z, phi, r);
      return z > .88 ? acc : r == 0 ? acc2 : helm; }, &TP_MASK, U.data(), V.data());
  // the club's crest on each side, between the cage and the back plate
  if (g_mask.team >= 0 && SK && g_lod > .62) for (int sd = -1; sd <= 1; sd += 2) {
    auto sp = [&](double phi, double z) { double x, y; sec4(phi, at(FK, z), at(BK, z), at(WK, z), at(NK, z), x, y); return f.ap({x * H, y * H, z * H}); };
    const double ph = sd * 1.62, z = .5; V3 c = sp(ph, z), tz = norm(sp(ph, z + .05) - sp(ph, z - .05)), tp = norm(sp(ph + .05, z) - sp(ph - .05, z)), n = norm(cross(tp, tz));
    if (dot(n, c - f.ap({0, 0, z * H})) < 0) n = n * -1.0;
    emblem3D(c + n * (.004 * H), cross(tz, n) * -1.0, tz, n, .2 * H, g_mask.team, g_mask.a); }
  // the back plate: its own curved piece over the back of the head, and the strap that holds the two together
  { const int pc = hi ? 8 : 5, pr = hi ? 6 : 4; static std::vector<V3> Q; Q.clear();
    for (int r = 0; r < pr; r++) { double z = .18 + .56 * r / (pr - 1); for (int c = 0; c < pc; c++) { double phi = PI - .62 + 1.24 * c / (pc - 1), x, y; sec4(phi, at(FK, z), at(BK, z) + .04, at(WK, z) + .035, at(NK, z), x, y); Q.push_back(f.ap({x * H, y * H, z * H})); } }
    V3 m0 = cross(Q[(size_t)(pr / 2 * pc + pc / 2 + 1)] - Q[(size_t)(pr / 2 * pc + pc / 2 - 1)], Q[(size_t)((pr / 2 + 1) * pc + pc / 2)] - Q[(size_t)((pr / 2 - 1) * pc + pc / 2)]);
    gMesh(Q.data(), pr, pc, false, dot(m0, f.X) < 0 ? 1 : -1, [&](int, int) { return g_mask.style >= 0 ? (g_mask.style == 2 ? g_mask.a : g_mask.b) : acc2; });
  }
}
