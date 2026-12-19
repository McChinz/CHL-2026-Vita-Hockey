// body3d.inc - the sculpted player bodies from the data pack (Android): one continuous surface per body, skinned to
// the player's own skeleton every frame, its loose cloth simulated (included by sk_draw3d.cpp before drawSkater3).
//
// tools/make_bodies.py sculpts each body in gear in a bind pose - the skater standing, the goalie in his ready stance -
// and stores, for each of three levels of detail: every point's two bones and weights, its baked ambient occlusion, how
// loose the cloth is there, each triangle's part of the kit (coloured here in the team's colours), and where the crest,
// numbers and name sit. Plus the cloth: particles on the loose parts (the jersey's lower half, the hanging cloth under
// the sleeves) and the links between them.
//
// POSE  Each bone is posed from the joints the game has already worked out (torso frame, hips, knees, ankles,
//       shoulders, elbows, wrists): a limb turns from its bind direction to its direction now, relative to its parent
//       (no twist of its own, so it never flips). Points follow their two bones by dual-quaternion blending: a bent knee
//       or elbow keeps its volume instead of pinching, a raised arm doesn't twist the shoulder flat.
// CLOTH Each loose particle is simulated (Verlet, in the world): it carries its own momentum - so the hem swings when he
//       turns, lags when he starts, flies up when he stops - falls under gravity, is pulled back toward where the cloth
//       is cut to hang (loosest at the hem: there it barely is), keeps its links' lengths, can't go inside the body
//       under it, and is pushed off his thighs, arms and (a goalie's) pads. Every point of the surface moves with the
//       particles round it.
// The head, the gloves, the skates, a goalie's pads, mask, trapper and blocker, and the sticks are still built by the
// game. The puck still hits the same shapes as before: the goalie's body is sculpted from the very sections his
// collisions use.

#include "pack.h"

struct BodyV { float p[3], n[3]; uint8_t b0, b1, ao, c; float w0; uint16_t cg[3]; uint8_t cw[3], pad; };
static_assert(sizeof(BodyV) == 44, "BodyV layout");
struct BodyAnchor { uint8_t kind, b0, b1, w; float p[3], n[3], r[3], u[3]; };   // (it follows the surface under it: that point's two bones)
struct BodyLod { std::vector<BodyV> v; std::vector<uint32_t> t; std::vector<uint8_t> mat; std::vector<BodyAnchor> an; };
struct BodyMesh { bool tried = false, ok = false; uint32_t kind = 0; V3 skel[13]; std::vector<BodyLod> lod; std::vector<uint32_t> part; std::vector<uint16_t> edge; };
static BodyMesh g_skBody, g_gBody;
enum { BB_TOR, BB_THIGH_L, BB_THIGH_R, BB_SHIN_L, BB_SHIN_R, BB_UARM_L, BB_UARM_R, BB_FARM_L, BB_FARM_R, BB_N };
enum { BJ_TO, BJ_HL, BJ_HR, BJ_KL, BJ_KR, BJ_AL, BJ_AR, BJ_SHL, BJ_SHR, BJ_ELL, BJ_ELR, BJ_WRL, BJ_WRR };

static bool bodyLoad(BodyMesh &M, const char *file) {
  if (M.tried) return M.ok; M.tried = true;
  std::string f; if (!packRead(file, f)) return false;
  size_t at = 0; auto rd = [&](void *dst, size_t n) { if (at + n > f.size()) return false; memcpy(dst, f.data() + at, n); at += n; return true; };
  auto bad = [&](const char *why) { plat_log(std::string("data pack: ") + file + " " + why); M.lod.clear(); return false; };
  char mg[4]; uint32_t ver = 0, nl = 0, nb = 0;
  if (!rd(mg, 4) || memcmp(mg, "CHLB", 4) || !rd(&ver, 4) || !rd(&nl, 4) || !rd(&nb, 4) || !rd(&M.kind, 4) || ver != 2 || nb != BB_N || nl < 1 || nl > 4) return bad("not recognised (an older pack?)");
  for (int i = 0; i < 13; i++) { float q[3]; if (!rd(q, 12)) return bad("cut short"); M.skel[i] = V3{q[0], q[1], q[2]}; }
  M.lod.resize(nl);
  for (uint32_t l = 0; l < nl; l++) { BodyLod &L = M.lod[l]; uint32_t nv = 0, nt = 0; if (!rd(&nv, 4) || !rd(&nt, 4) || nv > 400000 || nt > 800000) return bad("cut short");
    L.v.resize(nv); L.t.resize((size_t)nt * 3); L.mat.resize(nt);
    if (!rd(L.v.data(), (size_t)nv * sizeof(BodyV)) || !rd(L.t.data(), (size_t)nt * 12) || !rd(L.mat.data(), nt)) return bad("cut short");
    for (uint32_t k : L.t) if (k >= nv) return bad("damaged");
    for (BodyV &v : L.v) if (v.b0 >= BB_N || v.b1 >= BB_N) return bad("damaged");
    uint32_t na = 0; if (!rd(&na, 4) || na > 32) return bad("damaged"); L.an.resize(na);
    for (auto &a : L.an) { uint8_t hd[4]; if (!rd(hd, 4) || !rd(a.p, 48)) return bad("cut short"); a.kind = hd[0]; a.b0 = hd[1]; a.b1 = hd[2]; a.w = hd[3]; if (a.b0 >= BB_N || a.b1 >= BB_N) return bad("damaged"); } }
  uint32_t np = 0, ne = 0; if (!rd(&np, 4) || np > 20000) return bad("damaged"); M.part.resize(np); if (!rd(M.part.data(), (size_t)np * 4)) return bad("cut short");
  if (!rd(&ne, 4) || ne > 100000) return bad("damaged"); M.edge.resize((size_t)ne * 2); if (!rd(M.edge.data(), (size_t)ne * 4)) return bad("cut short");
  const size_t nc = M.lod.back().v.size(); for (uint32_t k : M.part) if (k >= nc) return bad("damaged");
  for (uint16_t e : M.edge) if (e >= np) return bad("damaged");
  for (auto &L : M.lod) for (auto &v : L.v) for (int k = 0; k < 3; k++) if (v.cg[k] != 0xFFFF && v.cg[k] >= np) return bad("damaged");
  plat_log(std::string("data pack: ") + file + " loaded"); M.ok = true; return true; }

// ---- rotations and dual quaternions
struct Rot3 { V3 c[3]; };   // (its columns: where the bind pose's x, y and z axes go)
static inline V3 rApply(const Rot3 &R, V3 v) { return R.c[0] * v.x + R.c[1] * v.y + R.c[2] * v.z; }
static inline V3 rApplyT(const Rot3 &R, V3 v) { return V3{(float)dot(R.c[0], v), (float)dot(R.c[1], v), (float)dot(R.c[2], v)}; }
static inline Rot3 rMul(const Rot3 &A, const Rot3 &B) { Rot3 o; for (int i = 0; i < 3; i++) o.c[i] = rApply(A, B.c[i]); return o; }
static Rot3 rFromTo(V3 a, V3 b) {   // the shortest turn taking direction a to direction b
  V3 v = cross(a, b); double c = dot(a, b); Rot3 R;
  if (c < -.9995) { V3 ax = norm(std::fabs(a.x) < .9 ? cross(a, V3{1, 0, 0}) : cross(a, V3{0, 1, 0}));
    for (int i = 0; i < 3; i++) { V3 e{(float)(i == 0), (float)(i == 1), (float)(i == 2)}; R.c[i] = ax * (2 * dot(ax, e)) - e; } return R; }
  const double k = 1 / (1 + c);
  for (int i = 0; i < 3; i++) { V3 e{(float)(i == 0), (float)(i == 1), (float)(i == 2)}; R.c[i] = e * c + cross(v, e) + v * (dot(v, e) * k); }
  return R; }
struct BoneP { Rot3 R; V3 pb, pc; };   // a bind point p goes to R (p - pb) + pc
struct DQ { float r[4], d[4]; };      // (x, y, z, w)
static DQ dqOf(const BoneP &B) {
  const Rot3 &R = B.R; const double m00 = R.c[0].x, m10 = R.c[0].y, m20 = R.c[0].z, m01 = R.c[1].x, m11 = R.c[1].y, m21 = R.c[1].z, m02 = R.c[2].x, m12 = R.c[2].y, m22 = R.c[2].z;
  double q[4], tr = m00 + m11 + m22;
  if (tr > 0) { double S = std::sqrt(tr + 1) * 2; q[3] = .25 * S; q[0] = (m21 - m12) / S; q[1] = (m02 - m20) / S; q[2] = (m10 - m01) / S; }
  else if (m00 > m11 && m00 > m22) { double S = std::sqrt(1 + m00 - m11 - m22) * 2; q[3] = (m21 - m12) / S; q[0] = .25 * S; q[1] = (m01 + m10) / S; q[2] = (m02 + m20) / S; }
  else if (m11 > m22) { double S = std::sqrt(1 + m11 - m00 - m22) * 2; q[3] = (m02 - m20) / S; q[0] = (m01 + m10) / S; q[1] = .25 * S; q[2] = (m12 + m21) / S; }
  else { double S = std::sqrt(1 + m22 - m00 - m11) * 2; q[3] = (m10 - m01) / S; q[0] = (m02 + m20) / S; q[1] = (m12 + m21) / S; q[2] = .25 * S; }
  double l = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]); for (double &x : q) x /= l;
  V3 t = B.pc - rApply(R, B.pb); DQ o; for (int i = 0; i < 4; i++) o.r[i] = (float)q[i];
  // d = 1/2 (t, 0) * r
  o.d[0] = (float)(.5 * (t.x * q[3] + t.y * q[2] - t.z * q[1])); o.d[1] = (float)(.5 * (-t.x * q[2] + t.y * q[3] + t.z * q[0]));
  o.d[2] = (float)(.5 * (t.x * q[1] - t.y * q[0] + t.z * q[3])); o.d[3] = (float)(.5 * (-t.x * q[0] - t.y * q[1] - t.z * q[2])); return o; }
// a point and its normal, moved by two bones blended (w: the first's weight)
static inline void dqSkin(const DQ &A, const DQ &B, float w, V3 p, V3 n, V3 &po, V3 &no) {
  const float sg = A.r[0] * B.r[0] + A.r[1] * B.r[1] + A.r[2] * B.r[2] + A.r[3] * B.r[3] < 0 ? -1.f : 1.f, w2 = (1 - w) * sg;
  float r[4], d[4]; for (int i = 0; i < 4; i++) { r[i] = A.r[i] * w + B.r[i] * w2; d[i] = A.d[i] * w + B.d[i] * w2; }
  const float il = 1 / std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2] + r[3] * r[3]); for (int i = 0; i < 4; i++) { r[i] *= il; d[i] *= il; }
  const V3 qv{r[0], r[1], r[2]}, dv{d[0], d[1], d[2]};
  auto rot = [&](V3 v) { V3 c1 = cross(qv, v) + v * r[3]; return v + cross(qv, c1) * 2.0; };
  const V3 t = (dv * r[3] - qv * d[3] + cross(qv, dv)) * 2.0;
  po = rot(p) + t; no = rot(n); }

// ---- posing
struct BodyPose { M3 tor; V3 H[2], Kn[2], A[2], sh[2], el[2], wr[2]; };   // (all [0] left, [1] right)
static void bodyBones(const BodyMesh &M, const BodyPose &P, double s, BoneP *Bn) {
  Rot3 Rt; Rt.c[0] = P.tor.X; Rt.c[1] = P.tor.Y; Rt.c[2] = P.tor.Z;
  Bn[BB_TOR] = {Rt, M.skel[BJ_TO] * s, P.tor.O};
  for (int side = 0; side < 2; side++) {
    const V3 Hb = M.skel[BJ_HL + side] * s, Kb = M.skel[BJ_KL + side] * s, Ab = M.skel[BJ_AL + side] * s;
    const Rot3 Rth = rMul(Rt, rFromTo(norm(Kb - Hb), rApplyT(Rt, norm(P.Kn[side] - P.H[side]))));
    Bn[BB_THIGH_L + side] = {Rth, Hb, P.H[side]};
    const Rot3 Rsh = rMul(Rth, rFromTo(norm(Ab - Kb), rApplyT(Rth, norm(P.A[side] - P.Kn[side]))));
    Bn[BB_SHIN_L + side] = {Rsh, Kb, P.Kn[side]};
    const V3 Sb = M.skel[BJ_SHL + side] * s, Eb = M.skel[BJ_ELL + side] * s, Wb = M.skel[BJ_WRL + side] * s;
    const Rot3 Rua = rMul(Rt, rFromTo(norm(Eb - Sb), rApplyT(Rt, norm(P.el[side] - P.sh[side]))));
    Bn[BB_UARM_L + side] = {Rua, Sb, P.sh[side]};
    const Rot3 Rfa = rMul(Rua, rFromTo(norm(Wb - Eb), rApplyT(Rua, norm(P.wr[side] - P.el[side]))));
    Bn[BB_FARM_L + side] = {Rfa, Eb, P.el[side]};
  } }

// ---- the cloth
struct BodyCap { V3 a, b; float r; };
struct BodyCloth { std::vector<V3> x, xp, d; double t = -1, used = 0; };
static std::map<const void *, BodyCloth> g_bodyCl; static const void *g_bodyClSK = nullptr;
// one step of a body's cloth. rest: where each particle is cut to hang (posed), rn: the body's normal there.
// Returns each particle's offset from its rest place
static std::vector<V3> *bodyClothStep(const BodyMesh &M, const void *key, const std::vector<V3> &rest, const std::vector<V3> &rn, const BodyCap *caps, int ncap, double s) {
  const BodyLod &C = M.lod.back(); const size_t np = M.part.size(); if (!np || !SK) return nullptr;
  if (g_bodyClSK != (const void *)SK) { g_bodyCl.clear(); g_bodyClSK = SK; }
  const double now = SK->gt;
  for (auto it = g_bodyCl.begin(); it != g_bodyCl.end();) { if (it->first != key && (now - it->second.used > 3 || now < it->second.used - 1)) it = g_bodyCl.erase(it); else ++it; }
  BodyCloth &S = g_bodyCl[key]; S.used = now;
  bool reset = S.x.size() != np || S.t < 0 || now - S.t > .3 || now < S.t;
  if (!reset) { double farD = 0; for (size_t i = 0; i < np; i += 37) { V3 q = S.x[i] - rest[i]; farD = std::max(farD, (double)dot(q, q)); } if (farD > 4 * s * s) reset = true; }   // (teleported: start over)
  if (reset) { S.x = rest; S.xp = rest; S.d.assign(np, V3{0, 0, 0}); S.t = now; return &S.d; }
  const double dt = now - S.t; S.t = now;
  if (dt > 1e-5) {
    const int nsub = std::max(1, std::min(3, (int)std::ceil(dt / (1 / 90.0)))); const double h = dt / nsub; const V3 g{0, 0, (float)(-32.2 * h * h)};
    for (int st = 0; st < nsub; st++) {
      for (size_t i = 0; i < np; i++) { const float c = C.v[M.part[i]].c / 255.f;
        if (c < .03f) { S.xp[i] = S.x[i]; S.x[i] = rest[i]; continue; }   // (pinned: where the cloth is held)
        V3 v = (S.x[i] - S.xp[i]) * .985; S.xp[i] = S.x[i]; S.x[i] = S.x[i] + v + g;
        const float k = .9f - .78f * std::min(1.f, c * 1.15f); S.x[i] = S.x[i] + (rest[i] - S.x[i]) * k; }   // (back toward its cut: firmly near the top, hardly at the hem)
      for (int it = 0; it < 4; it++) for (size_t e = 0; e + 1 < M.edge.size(); e += 2) {
        const uint16_t a = M.edge[e], b = M.edge[e + 1]; const float wa = C.v[M.part[a]].c < 8 ? 0.f : 1.f, wb = C.v[M.part[b]].c < 8 ? 0.f : 1.f; if (wa + wb <= 0) continue;
        V3 dd = S.x[b] - S.x[a], d0 = rest[b] - rest[a]; const double l = std::sqrt(dot(dd, dd)), l0 = std::sqrt(dot(d0, d0)); if (l < 1e-6) continue;
        const V3 corr = dd * ((l - l0) / l / (wa + wb)); S.x[a] = S.x[a] + corr * wa; S.x[b] = S.x[b] - corr * wb; }
      for (size_t i = 0; i < np; i++) { if (C.v[M.part[i]].c < 8) continue;
        const double in = dot(S.x[i] - rest[i], rn[i]); if (in < 0) S.x[i] = S.x[i] - rn[i] * in;   // (never inside the body under it)
        for (int k = 0; k < ncap; k++) { V3 ab = caps[k].b - caps[k].a; double t = clamp(dot(S.x[i] - caps[k].a, ab) / std::max(1e-9, (double)dot(ab, ab)), 0, 1); V3 q = S.x[i] - (caps[k].a + ab * t); double l = std::sqrt(dot(q, q));
          if (l < caps[k].r && l > 1e-6) S.x[i] = S.x[i] + q * ((caps[k].r - l) / l); } } } }
  for (size_t i = 0; i < np; i++) S.d[i] = S.x[i] - rest[i];
  // (what the points show: each particle's offset eased toward its neighbours' and held to a sensible reach - the cloth
  // swings and folds as a sheet; no single point can poke out of it)
  static std::vector<V3> acc; static std::vector<float> cnt; acc.assign(np, V3{0, 0, 0}); cnt.assign(np, 0.f);
  for (int pass = 0; pass < 2; pass++) {
    std::fill(acc.begin(), acc.end(), V3{0, 0, 0}); std::fill(cnt.begin(), cnt.end(), 0.f);
    for (size_t e = 0; e + 1 < M.edge.size(); e += 2) { const uint16_t a = M.edge[e], b = M.edge[e + 1]; acc[a] = acc[a] + S.d[b]; acc[b] = acc[b] + S.d[a]; cnt[a] += 1; cnt[b] += 1; }
    for (size_t i = 0; i < np; i++) if (cnt[i] > 0 && C.v[M.part[i]].c >= 8) S.d[i] = S.d[i] * .5 + acc[i] * (.5f / cnt[i]); }
  const double reach = .2 * s;
  for (size_t i = 0; i < np; i++) { const double l = std::sqrt(dot(S.d[i], S.d[i])); if (l > reach) S.d[i] = S.d[i] * (float)(reach / l); }
  return &S.d; }

// ---- drawing a body: posed, its cloth moved, coloured. MC: the colour of each kit part (material id)
static const BodyLod *bodyDraw(const BodyMesh &M, const void *key, const BodyPose &P, double s, const Col *MC, int nmc, const BodyCap *caps, int ncap, bool cloth, DQ *dq) {
#ifdef HOST_BUILD
  { static const bool nocl = getenv("CHL_NOCLOTH") != nullptr; if (nocl) cloth = false; }
#endif
  const double hpx = g_detK * 3.8 * s * C3.F / std::max(1.0, (double)dot(P.tor.O - C3.e, C3.f));   // (about how tall he stands on screen, in lines of the 544-line picture, for the detail: see g_detK)
  const int li = std::min<int>((int)M.lod.size() - 1, g_portrait ? 1 : hpx > 300 ? 0 : hpx > 120 ? 1 : 2); const BodyLod &L = M.lod[(size_t)li];
  BoneP Bn[BB_N]; bodyBones(M, P, s, Bn); for (int b = 0; b < BB_N; b++) dq[b] = dqOf(Bn[b]);
  auto skin = [&](const BodyV &v, V3 &po, V3 &no) { dqSkin(dq[v.b0], dq[v.b1], v.w0, V3{v.p[0] * (float)s, v.p[1] * (float)s, v.p[2] * (float)s}, V3{v.n[0], v.n[1], v.n[2]}, po, no); };
  // the cloth: its particles posed, then stepped (for a body close enough to see it move; never on a card)
  std::vector<V3> *off = nullptr;
  if (cloth && !g_portrait && hpx > 90) { const BodyLod &C = M.lod.back(); static std::vector<V3> rest, rn; rest.resize(M.part.size()); rn.resize(M.part.size());
    for (size_t i = 0; i < M.part.size(); i++) { V3 n; skin(C.v[M.part[i]], rest[i], n); rn[i] = norm(n); }
    off = bodyClothStep(M, key, rest, rn, caps, ncap, s); }
  static std::vector<V3> Pw, Nw; static std::vector<Lt> Lv; const size_t nv = L.v.size(); Pw.resize(nv); Nw.resize(nv); Lv.resize(nv);
  for (size_t i = 0; i < nv; i++) { const BodyV &v = L.v[i]; V3 n; skin(v, Pw[i], n); Nw[i] = norm(n);
    if (off && v.c) { V3 d{0, 0, 0}; for (int k = 0; k < 3; k++) if (v.cg[k] != 0xFFFF) d = d + (*off)[v.cg[k]] * (v.cw[k] / 255.f); const float cc = v.c / 255.f; Pw[i] = Pw[i] + d * (cc * (2 - cc)); }   // (eased in with the looseness: the cloth tears from nothing where it's held)
    Lt l = lightAt(Nw[i]); const float ao = v.ao / 255.f; l.k *= ao; l.s *= ao; Lv[i] = l; }
  float g0 = g_gloss; g_gloss = .1f;
  for (size_t t = 0; t < L.mat.size(); t++) { const uint32_t a = L.t[t * 3], b = L.t[t * 3 + 1], c = L.t[t * 3 + 2];
    const V3 nn = Nw[a] + Nw[b] + Nw[c]; if (!g_keep && dot(cross(Pw[b] - Pw[a], Pw[c] - Pw[a]), Pw[a] - C3.e) > 0) continue;   // (culled by the triangle's own facing: by its corners' smooth normals, edge-on ones vanished - holes along every outline)
    const Col &col = MC[std::min<int>(L.mat[t], nmc - 1)];
    striV(Pw[a], Pw[b], Pw[c], litV(col, Lv[a]), litV(col, Lv[b]), litV(col, Lv[c]), nn); }
  g_gloss = g0;
  return &L; }
// a decal's frame on the posed surface
static void bodyAnchor(const BodyAnchor &an, const DQ *dq, double s, V3 &c, V3 &r, V3 &u, V3 &n) {
  V3 n1, u1, dummy; const float w = an.w / 255.f;
  dqSkin(dq[an.b0], dq[an.b1], w, V3{an.p[0] * (float)s, an.p[1] * (float)s, an.p[2] * (float)s}, V3{an.n[0], an.n[1], an.n[2]}, c, n1);
  dqSkin(dq[an.b0], dq[an.b1], w, V3{0, 0, 0}, V3{an.u[0], an.u[1], an.u[2]}, dummy, u1);
  n = norm(n1); u = norm(u1 - n * dot(u1, n)); r = norm(cross(u, n)); c = c + n * (.002 * s); }

// the skater's body: false if there's no pack body (drawSkater3 then draws its own)
static bool bodySkater(const Skater *p, const BodyPose &P, const Kit &K, double s, bool fine) {
  if (!bodyLoad(g_skBody, "skater_body.bin") || g_skBody.kind != 0) return false;
  const Col MC[6] = {K.jersey, K.stripe, K.trim, K.pants, K.sock, shade(K.jersey, -.45)};
  BodyCap caps[6]; int nc = 0;
  for (int k = 0; k < 2; k++) { caps[nc++] = {P.H[k], lerp3(P.H[k], P.Kn[k], .8), (float)(.3 * s)}; caps[nc++] = {P.sh[k], P.el[k], (float)(.19 * s)}; caps[nc++] = {P.el[k], P.wr[k], (float)(.16 * s)}; }
  DQ dq[BB_N]; const BodyLod *L = bodyDraw(g_skBody, p, P, s, MC, 6, caps, nc, true, dq);
  { const M3 &tor = P.tor; limb({{tor.ap({0, 0, 1.33 * s}), .15 * s, K.skin, .7f}, {tor.ap({0, 0, 1.4 * s}), .13 * s, K.skin, .78f}}, tor.X, 8, false, false); }   // (the neck above the collar)
  if (!fine || !p) return true;
  for (const BodyAnchor &an : L->an) { V3 c, r, u, n; bodyAnchor(an, dq, s, c, r, u, n);
    if (an.kind <= 3 && dot(r, P.tor.Y) < 0) r = r * -1.0;   // (the jersey's decals: their right along his left, as on the cloth jersey)
    switch (an.kind) {
      case 0: { double cr = .17 * s; Col cst = p->star ? hex("#facc15") : K.trim;
        if (!g_portrait && SK && !g_kitOv) emblem3D(c, r, u, n, cr * 1.1, p->team, K.jersey);
        else if (portraitCrest(c, r, u, n, cr * 1.15)) {}
        else if (g_portrait || !decal(c + r * cr - u * cr, c - r * cr - u * cr, c - r * cr + u * cr, c + r * cr + u * cr, p->team ? TP_CREST1 : TP_CREST0, cst, n)) crest(c, r, u, n, cr, K.stripe, cst);
        break; }
      case 1: number(skNum(const_cast<Skater *>(p)), c, r, u, n, .42 * s, K.num); break;
      case 2: nameBar(p->nm, c, r, u, n, .17 * s, K.num, .86 * s); break;
      case 3: { V3 o = c + n * (.012 * s);   // the V-neck: a notch of the stripe colour, edged in the trim
        V3 a = o + u * (.07 * s) - r * (.12 * s), b = o + u * (.07 * s) + r * (.12 * s), cc = o - u * (.11 * s); V3 tri[3] = {a, b, cc}; patch(tri, 3, K.trim, n);
        V3 o2 = o + n * (.006 * s), a2 = o2 + u * (.07 * s) - r * (.075 * s), b2 = o2 + u * (.07 * s) + r * (.075 * s), c2 = o2 - u * (.05 * s); V3 t2[3] = {a2, b2, c2}; patch(t2, 3, K.stripe, n); break; }
      default: if (g_lod > .8) { V3 rt = norm(cross(n, u)); number(skNum(const_cast<Skater *>(p)), c + n * (.004 * s), rt, u, n, .19 * s, K.num); } break; } }
  return true; }

