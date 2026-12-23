// skater3.inc - the skater, rebuilt from scratch (Android, from the data pack's skater3.bin; tools/make_skater.py).
// Included by sk_draw3d.cpp after body3d.inc (it uses its rotations and dual quaternions).
//
// One continuous body in full NHL gear - jersey over the shoulder pads, sleeves over the elbow pads, breezers, socks
// over the shin guards - rigged to twelve bones: pelvis, chest, both clavicles, upper arms, forearms, thighs, shins.
// Each bone takes its frame from the joints the game works out for the pose (the hips, knees and ankles, the leaning
// chest, the shoulders, the elbows, the hands on the stick): a limb's frame is its direction plus its hinge (the axis
// the knee or elbow bends about), so it never rolls round itself; when the limb is straight the hinge it had is
// carried on by its parent. The pelvis takes a third of the chest's lean; the clavicles follow the upper arms a third
// of the way, so a raised arm lifts the shoulder pad with it. Every point follows up to four bones, blended as dual
// quaternions (a bent knee keeps its volume). The jersey's hem and the sleeves under the arms swing with his
// motion - one spring per skater, no per-point cloth to tear. The gloves (closed round the shaft) and the skates are
// rigid pieces on their own frames.

struct SkV { float p[3], n[3]; uint8_t b[4], w[4], ao, lo, pad[2]; };
static_assert(sizeof(SkV) == 36, "SkV layout");
struct SkAnchor { uint8_t kind, b[4], w[4]; float p[3], n[3], r[3], u[3]; };
struct SkLod { std::vector<SkV> v; std::vector<uint32_t> t; std::vector<uint8_t> mat; std::vector<SkAnchor> an; };
struct SkRigid { std::vector<V3> v, n; std::vector<uint8_t> ao, mat; std::vector<uint32_t> t; };
enum { S3_PELVIS, S3_CHEST, S3_CLAV_L, S3_CLAV_R, S3_UARM_L, S3_UARM_R, S3_FARM_L, S3_FARM_R, S3_THIGH_L, S3_THIGH_R, S3_SHIN_L, S3_SHIN_R, S3_N };
enum { SJ_HC, SJ_T0, SJ_HL, SJ_KL, SJ_AL, SJ_HR, SJ_KR, SJ_AR, SJ_SHL, SJ_ELL, SJ_WRL, SJ_GRL, SJ_SHR, SJ_ELR, SJ_WRR, SJ_GRR, SJ_NK, SJ_N };
struct SkMesh { bool tried = false, ok = false; V3 bo[S3_N]; Rot3 br[S3_N]; V3 J[SJ_N]; float lean = .5f, pk = .35f;
  std::vector<SkLod> lod; std::vector<SkRigid> glove, skate; };
static SkMesh g_sk3;

static bool sk3Load() {
  SkMesh &M = g_sk3; if (M.tried) return M.ok; M.tried = true;
  std::string f; if (!packRead("skater3.bin", f)) return false;
  size_t at = 0; auto rd = [&](void *dst, size_t n) { if (at + n > f.size()) return false; memcpy(dst, f.data() + at, n); at += n; return true; };
  auto bad = [&](const char *why) { plat_log(std::string("data pack: skater3.bin ") + why); M.lod.clear(); return false; };
  char mg[4]; uint32_t hd[4]; if (!rd(mg, 4) || memcmp(mg, "CHLS", 4) || !rd(hd, 16) || hd[0] != 3 || hd[1] < 1 || hd[1] > 4 || hd[2] != S3_N) return bad("not recognised (an older pack?)");
  for (int b = 0; b < S3_N; b++) { float q[12]; if (!rd(q, 48)) return bad("cut short"); M.bo[b] = {q[0], q[1], q[2]}; for (int c = 0; c < 3; c++) M.br[b].c[c] = {q[3 + c * 3], q[4 + c * 3], q[5 + c * 3]}; }
  for (int j = 0; j < SJ_N; j++) { float q[3]; if (!rd(q, 12)) return bad("cut short"); M.J[j] = {q[0], q[1], q[2]}; }
  float lk[2]; if (!rd(lk, 8)) return bad("cut short"); M.lean = lk[0]; M.pk = lk[1];
  M.lod.resize(hd[1]);
  for (auto &L : M.lod) { uint32_t n[3]; if (!rd(n, 12) || n[0] > 400000 || n[1] > 800000 || n[2] > 16) return bad("cut short");
    L.v.resize(n[0]); L.t.resize((size_t)n[1] * 3); L.mat.resize(n[1]); L.an.resize(n[2]);
    if (!rd(L.v.data(), (size_t)n[0] * sizeof(SkV)) || !rd(L.t.data(), (size_t)n[1] * 12) || !rd(L.mat.data(), n[1])) return bad("cut short");
    for (uint32_t k : L.t) if (k >= n[0]) return bad("damaged");
    for (auto &v : L.v) for (int k = 0; k < 4; k++) if (v.b[k] >= S3_N) return bad("damaged");
    for (auto &a : L.an) { uint8_t h9[9]; if (!rd(h9, 9) || !rd(a.p, 48)) return bad("cut short"); a.kind = h9[0]; for (int k = 0; k < 4; k++) { a.b[k] = h9[1 + k]; a.w[k] = h9[5 + k]; if (a.b[k] >= S3_N) return bad("damaged"); } } }
  for (auto *G : {&M.glove, &M.skate}) { uint32_t nl = 0; if (!rd(&nl, 4) || nl < 1 || nl > 4) return bad("damaged"); G->resize(nl);
    for (auto &R : *G) { uint32_t n[2]; if (!rd(n, 8) || n[0] > 200000 || n[1] > 400000) return bad("damaged");
      std::vector<float> v(n[0] * 3), nn(n[0] * 3); if (!rd(v.data(), v.size() * 4) || !rd(nn.data(), nn.size() * 4)) return bad("cut short");
      R.v.resize(n[0]); R.n.resize(n[0]); for (uint32_t i = 0; i < n[0]; i++) { R.v[i] = {v[i * 3], v[i * 3 + 1], v[i * 3 + 2]}; R.n[i] = {nn[i * 3], nn[i * 3 + 1], nn[i * 3 + 2]}; }
      R.ao.resize(n[0]); R.t.resize((size_t)n[1] * 3); R.mat.resize(n[1]);
      if (!rd(R.ao.data(), n[0]) || !rd(R.t.data(), R.t.size() * 4) || !rd(R.mat.data(), n[1])) return bad("cut short");
      for (uint32_t k : R.t) if (k >= n[0]) return bad("damaged"); } }
  plat_log("data pack: skater3.bin loaded"); M.ok = true; return true; }

// ---- small rotation helpers
static inline Rot3 rT(const Rot3 &R) { Rot3 o; o.c[0] = {R.c[0].x, R.c[1].x, R.c[2].x}; o.c[1] = {R.c[0].y, R.c[1].y, R.c[2].y}; o.c[2] = {R.c[0].z, R.c[1].z, R.c[2].z}; return o; }
static inline Rot3 rOfM3(const M3 &m) { Rot3 o; o.c[0] = m.X; o.c[1] = m.Y; o.c[2] = m.Z; return o; }
static Rot3 rFrame(V3 xd, V3 hinge) { Rot3 o; V3 X = norm(xd); V3 Z = norm(hinge - X * dot(hinge, X)); o.c[0] = X; o.c[1] = cross(Z, X); o.c[2] = Z; return o; }
static void quatOfR(const Rot3 &R, double *q) { BoneP b; b.R = R; b.pb = b.pc = V3{0, 0, 0}; DQ d = dqOf(b); for (int i = 0; i < 4; i++) q[i] = d.r[i]; }
static Rot3 rOfQuat(const double *q) { const double x = q[0], y = q[1], z = q[2], w = q[3]; Rot3 R;
  R.c[0] = {(float)(1 - 2 * (y * y + z * z)), (float)(2 * (x * y + z * w)), (float)(2 * (x * z - y * w))};
  R.c[1] = {(float)(2 * (x * y - z * w)), (float)(1 - 2 * (x * x + z * z)), (float)(2 * (y * z + x * w))};
  R.c[2] = {(float)(2 * (x * z + y * w)), (float)(2 * (y * z - x * w)), (float)(1 - 2 * (x * x + y * y))}; return R; }
static Rot3 rPart(const Rot3 &R, double t) {   // the same turn, a fraction t of the way
  double q[4]; quatOfR(R, q); if (q[3] < 0) for (double &x : q) x = -x; double o[4] = {q[0] * t, q[1] * t, q[2] * t, 1 - t + q[3] * t};
  double l = std::sqrt(o[0] * o[0] + o[1] * o[1] + o[2] * o[2] + o[3] * o[3]); for (double &x : o) x /= l; return rOfQuat(o); }

// the pose: [0] his left, [1] his right
struct Sk3Pose { M3 base, tor; double lean = 0; V3 H[2], K[2], A[2], sh[2], el[2], gr[2]; M3 foot[2], hand[2]; bool handFlip[2] = {false, false}; };

// a limb's frame now: its direction and its hinge (when it's nearly straight, the hinge it had, carried by its parent)
static Rot3 sk3Limb(V3 d1, V3 d2, V3 hingeRef) {
  V3 h = cross(d1, d2); const double l = std::sqrt(dot(h, h)), k = clamp((l - .05) / .2, 0, 1);
  V3 hr = hingeRef - norm(d1) * dot(hingeRef, norm(d1));
  if (l > 1e-6) { h = h * (1 / l); if (dot(h, hr) < 0 && k < .5) h = h * -1.0; } else h = hr;
  return rFrame(d1, norm(hr * (1 - k) + h * k)); }

static void sk3Bones(const SkMesh &M, const Sk3Pose &P, double s, BoneP *Bn) {
  auto set = [&](int b, const Rot3 &Rw, V3 o) { Bn[b].R = rMul(Rw, rT(M.br[b])); Bn[b].pb = M.bo[b] * s; Bn[b].pc = o; };
  const M3 pel = pitch(P.base, P.lean * M.pk);
  set(S3_PELVIS, rOfM3(pel), P.base.O); set(S3_CHEST, rOfM3(P.tor), P.tor.O);
  for (int k = 0; k < 2; k++) {
    // legs: the thigh's hinge carried by the pelvis, the shin's by the thigh
    const V3 dt = P.K[k] - P.H[k], ds = P.A[k] - P.K[k];
    const Rot3 dP = Bn[S3_PELVIS].R;
    const Rot3 Rt = sk3Limb(dt, ds, rApply(dP, M.br[S3_THIGH_L + k].c[2])); set(S3_THIGH_L + k, Rt, P.H[k]);
    set(S3_SHIN_L + k, rFrame(ds, Rt.c[2]), P.K[k]);
    // arms: the upper arm's hinge carried by the chest, the forearm's by the upper arm
    const V3 du = P.el[k] - P.sh[k], df = P.gr[k] - P.el[k];
    const Rot3 dC = Bn[S3_CHEST].R;
    const Rot3 Ru = sk3Limb(du, df, rApply(dC, M.br[S3_UARM_L + k].c[2])); set(S3_UARM_L + k, Ru, P.sh[k]);
    set(S3_FARM_L + k, rFrame(df, Ru.c[2]), P.el[k]);
    // the clavicle: the chest's turn, plus a third of the upper arm's own
    const Rot3 rel = rMul(rT(dC), Bn[S3_UARM_L + k].R);
    set(S3_CLAV_L + k, rMul(rMul(dC, rPart(rel, .33)), M.br[S3_CLAV_L + k]), P.sh[k]); } }

// a point moved by up to four bones (dual quaternions, each lined up with the first)
static inline void dqSkin4(const DQ *dq, const uint8_t *b, const uint8_t *w, V3 p, V3 n, V3 &po, V3 &no) {
  float r[4] = {0, 0, 0, 0}, d[4] = {0, 0, 0, 0}; const DQ &A = dq[b[0]];
  for (int k = 0; k < 4; k++) { if (!w[k]) continue; const DQ &Q = dq[b[k]]; float wk = w[k] / 255.f;
    if (A.r[0] * Q.r[0] + A.r[1] * Q.r[1] + A.r[2] * Q.r[2] + A.r[3] * Q.r[3] < 0) wk = -wk;
    for (int i = 0; i < 4; i++) { r[i] += Q.r[i] * wk; d[i] += Q.d[i] * wk; } }
  const float il = 1 / std::sqrt(std::max(1e-12f, r[0] * r[0] + r[1] * r[1] + r[2] * r[2] + r[3] * r[3])); for (int i = 0; i < 4; i++) { r[i] *= il; d[i] *= il; }
  const V3 qv{r[0], r[1], r[2]}, dv{d[0], d[1], d[2]};
  auto rot = [&](V3 v) { V3 c1 = cross(qv, v) + v * r[3]; return v + cross(qv, c1) * 2.0; };
  const V3 t = (dv * r[3] - qv * d[3] + cross(qv, dv)) * 2.0; po = rot(p) + t; no = rot(n); }

// the hem's swing: one spring per skater, lagging his acceleration (and settling under its own weight)
struct Sk3Sway { V3 v0{0, 0, 0}, o{0, 0, 0}, ov{0, 0, 0}; double t = -1, used = 0; };
static std::map<const void *, Sk3Sway> g_sk3Sway;
static V3 sk3Sway(const void *key, V3 vel, double s) {
  if (!SK) return V3{0, 0, 0};
  const double now = SK->gt; Sk3Sway &W = g_sk3Sway[key]; W.used = now;
  if (g_sk3Sway.size() > 64) for (auto it = g_sk3Sway.begin(); it != g_sk3Sway.end();) { if (now - it->second.used > 2 || now < it->second.used - 1) it = g_sk3Sway.erase(it); else ++it; }
  if (W.t < 0 || now - W.t > .3 || now < W.t) { W.t = now; W.v0 = vel; W.o = W.ov = V3{0, 0, 0}; return W.o; }
  const double dt = now - W.t; W.t = now; if (dt <= 1e-5) return W.o;
  const V3 acc = (vel - W.v0) * (1 / dt); W.v0 = vel;
  const V3 target = acc * (-.0045 * s);   // (it hangs back against his acceleration)
  // a damped spring toward that (the hem overshoots a little when he stops)
  W.ov = W.ov + ((target - W.o) * 60.0 - W.ov * 9.0) * dt; W.o = W.o + W.ov * dt;
  const double l = std::sqrt(dot(W.o, W.o)), mx = .14 * s; if (l > mx) W.o = W.o * (mx / l);
  return W.o; }

// draws him (body, gloves, skates, decals); false if there's no new skater in the pack
static bool sk3Draw(const Skater *p, const Sk3Pose &P, const Kit &K, double s, bool fine, int handSide0) {
  if (!sk3Load()) return false;
  const SkMesh &M = g_sk3;
  const double hpx = g_detK * 3.8 * s * C3.F / std::max(1.0, (double)dot(P.tor.O - C3.e, C3.f));   // (for the detail: see g_detK)
  const int li = std::min<int>((int)M.lod.size() - 1, g_portrait ? 0 : hpx > 260 ? 0 : hpx > 100 ? 1 : hpx > 45 ? 2 : 3); const SkLod &L = M.lod[(size_t)li];
  BoneP Bn[S3_N]; sk3Bones(M, P, s, Bn); DQ dq[S3_N]; for (int b = 0; b < S3_N; b++) dq[b] = dqOf(Bn[b]);
  if (g_natSk) { NatSk &n = *g_natSk; n.ok = 1;   // (the Godot app draws him from this: natworld.h - only his decals are built here)
    for (int b = 0; b < S3_N; b++) { const Rot3 Rw = rMul(Bn[b].R, M.br[b]); natV(n.bone[b], Bn[b].pc); natV(n.bone[b] + 3, Rw.c[0]); natV(n.bone[b] + 6, Rw.c[1]); natV(n.bone[b] + 9, Rw.c[2]); }
    for (int k = 0; k < 2; k++) { natM3(n.hand[k], P.hand[k]); n.flip[k] = P.handFlip[k] ? 1 : 0; natM3(n.foot[k], P.foot[k]); } }
  else {
  const V3 sway = p && !g_portrait ? sk3Sway(p, V3{(float)p->vx, (float)p->vy, 0}, s) : V3{0, 0, 0};
  static std::vector<V3> Pw, Nw; static std::vector<Lt> Lv; const size_t nv = L.v.size(); Pw.resize(nv); Nw.resize(nv); Lv.resize(nv);
  float g0 = g_gloss; g_gloss = .08f;
  for (size_t i = 0; i < nv; i++) { const SkV &v = L.v[i]; V3 n;
    dqSkin4(dq, v.b, v.w, V3{v.p[0] * (float)s, v.p[1] * (float)s, v.p[2] * (float)s}, V3{v.n[0], v.n[1], v.n[2]}, Pw[i], n); Nw[i] = norm(n);
    if (v.lo) Pw[i] = Pw[i] + sway * (v.lo / 255.f);
    Lt l = lightAt(Nw[i]); const float ao = v.ao / 255.f; l.k *= ao; l.s *= ao; Lv[i] = l; }
  const Col *MC = K.mc;   // (the pack's colour slots, as kitDesign painted them)
  for (size_t t = 0; t < L.mat.size(); t++) { const uint32_t a = L.t[t * 3], b = L.t[t * 3 + 1], c = L.t[t * 3 + 2];
    const V3 nn = Nw[a] + Nw[b] + Nw[c]; if (!g_keep && dot(cross(Pw[b] - Pw[a], Pw[c] - Pw[a]), Pw[a] - C3.e) > 0) continue;   // (culled by the triangle's own facing: by its corners' smooth normals, edge-on ones vanished - holes along every outline)
    const Col &col = MC[std::min<int>(L.mat[t], 30)];
    striV(Pw[a], Pw[b], Pw[c], litV(col, Lv[a]), litV(col, Lv[b]), litV(col, Lv[c]), nn); }
  // the rigid gear: a mesh in its own frame (mirrored for the right side: y flips)
  auto rigid = [&](const SkRigid &R, const M3 &fr, double sc, bool mirror, const Col *cols, int ncol, float gloss) {
    g_gloss = gloss; static std::vector<V3> W, N; static std::vector<uint32_t> C; W.resize(R.v.size()); N.resize(R.v.size());
    const float my = mirror ? -1.f : 1.f;
    for (size_t i = 0; i < R.v.size(); i++) { const V3 q = R.v[i], n = R.n[i]; W[i] = fr.ap(V3{q.x, q.y * my, q.z} * sc); N[i] = norm(fr.dir(V3{n.x, n.y * my, n.z})); }
    for (size_t t = 0; t < R.mat.size(); t++) { uint32_t a = R.t[t * 3], b = R.t[t * 3 + 1], c = R.t[t * 3 + 2]; if (mirror) std::swap(b, c);
      const V3 nn = N[a] + N[b] + N[c]; if (!g_keep && dot(cross(W[b] - W[a], W[c] - W[a]), W[a] - C3.e) > 0) continue;
      const Col &col = cols[std::min<int>(R.mat[t], ncol - 1)];
      striV(W[a], W[b], W[c], litV(col, lightAt(N[a]), R.ao[a] / 255.f), litV(col, lightAt(N[b]), R.ao[b] / 255.f), litV(col, lightAt(N[c]), R.ao[c] / 255.f), nn); } };
  const int gl = std::min<int>((int)M.glove.size() - 1, li == 0 ? 0 : li == 1 ? 1 : 2), sg_ = std::min<int>((int)M.skate.size() - 1, gl);
  { const Col GC[4] = {K.glove, lum(K.glove) > .7 ? K.stripe : K.trim, K.stripe, Col(176, 150, 112, 1)};
    for (int k = 0; k < 2; k++) rigid(M.glove[(size_t)gl], P.hand[k], s, P.handFlip[k], GC, 4, .18f); (void)handSide0; }
  { const Col SC[5] = {Col(28, 30, 36, 1), Col(236, 238, 242, 1), Col(190, 198, 208, 1), Col(222, 226, 232, 1), Col(70, 74, 82, 1)};
    for (int k = 0; k < 2; k++) rigid(M.skate[(size_t)sg_], P.foot[k], s, k == 1, SC, 5, .55f); }
  g_gloss = g0; }
  // the crest, numbers, name and lace, on the posed jersey (the Godot app paints them on its own model: NatSk)
  if (!fine || !p || g_natSk) return true;
  // (the back's number and name ride on the chest alone: the back under them is weighted toward the pelvis too, and when
  // he stands straighter than the pack's crouch it bends in, burying the top of a flat number; on the chest they stay flush
  // with his upper back, just off the small of it)
  static const uint8_t CB[4] = {S3_CHEST, 0, 0, 0}, CW[4] = {255, 0, 0, 0};
  for (const SkAnchor &an : L.an) { V3 c, r, u, n1, n, dummy, u1; const bool onChest = an.kind == 1 || an.kind == 2;
    const uint8_t *ab = onChest ? CB : an.b, *aw = onChest ? CW : an.w;
    dqSkin4(dq, ab, aw, V3{an.p[0] * (float)s, an.p[1] * (float)s, an.p[2] * (float)s}, V3{an.n[0], an.n[1], an.n[2]}, c, n1);
    dqSkin4(dq, ab, aw, V3{0, 0, 0}, V3{an.u[0], an.u[1], an.u[2]}, dummy, u1);
    n = norm(n1); u = norm(u1 - n * dot(u1, n)); r = norm(cross(u, n));
    // (and stand off his back by as much as he's straighter than the pack's crouch: nothing in a game, ~.7" at ease)
    c = c + n * ((.004 + (onChest ? .13 * std::max(0.0, (M.lean - P.lean) * (1 - M.pk)) : 0)) * s);
    if (an.kind <= 3 && dot(r, P.tor.Y) < 0) r = r * -1.0;
    switch (an.kind) {
      case 0: { double cr = .17 * s; Col cst = p->star ? hex("#facc15") : K.trim;
        if (!g_portrait && SK && !g_kitOv) emblem3D(c, r, u, n, cr * 1.1, p->team, K.jersey);
        else if (portraitCrest(c, r, u, n, cr * 1.15)) {}
        else if (g_portrait || !decal(c + r * cr - u * cr, c - r * cr - u * cr, c - r * cr + u * cr, c + r * cr + u * cr, p->team ? TP_CREST1 : TP_CREST0, cst, n)) crest(c, r, u, n, cr, K.stripe, cst);
        break; }
      case 1: number(skNum(const_cast<Skater *>(p)), c, r, u, n, .42 * s, K.num); break;
      case 2: nameBar(p->nm, c, r, u, n, .15 * s, K.num, .82 * s); break;
      case 3: {   // the V of the collar: the league's shield at its top, its lace crossed in an X below
        const Col lace = K.lace;
        V3 o = c + n * (.006 * s) - u * (.075 * s); const double lw = .011 * s, lh = .048 * s, lx = .042 * s;
        for (int e = -1; e <= 1; e += 2) { V3 a0 = o - r * (e * lx) - u * lh, a1 = o + r * (e * lx) + u * lh, sd = norm(a1 - a0), w = norm(cross(n, sd)) * lw; V3 q[4] = {a0 - w, a0 + w, a1 + w, a1 - w}; patch(q, 4, lace, n); }
        // the shield: silver rim, black field, CHL across it (front-on, so it reads the right way round: see nameBar)
        static const float SH[9][2] = {{-.5f, .46f}, {0, .5f}, {.5f, .46f}, {.49f, .05f}, {.42f, -.22f}, {.24f, -.41f}, {0, -.5f}, {-.24f, -.41f}, {-.42f, -.22f}};   // (convex: patch fans it)
        const V3 sc = c + n * (.01 * s) + u * (.025 * s); const double sw = .08 * s, shh = .095 * s;
        for (int ring = 0; ring < 2; ring++) { const double k = ring ? .8 : 1; V3 q[9]; for (int i = 0; i < 9; i++) q[i] = sc + n * (ring * .002 * s) + r * (SH[i][0] * sw * k) + u * (SH[i][1] * shh * k);
          patch(q, 9, ring ? hex("#14171d") : hex("#c9ced6"), n); }
        if (g_portrait || g_lod > .8) nameBar("CHL", sc + n * (.005 * s) + u * (.12 * shh), r * -1.0, u, n, .36 * shh, hex("#f1f4f8"), .62 * sw);
        break; }
      default: if (g_lod > .8) { V3 rt = norm(cross(n, u)); number(skNum(const_cast<Skater *>(p)), c + n * (.014 * s), rt, u, n, .17 * s, K.numSh); } break; } }
  return true; }
