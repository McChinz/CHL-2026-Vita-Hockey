// ---------------------------------------------------------------- the sculpted head (Android, from the data pack)
// tools/make_heads.py sculpts one human head - skull, brow, eye sockets with eyeballs and lids, cheekbones, nose, lips,
// chin, ears - as a grid of points round it (densest over the face), and paints its skin. Each player's head is that
// one head with his own dials added (jaw, chin, cheeks, nose, squareness, head width: an offset per point for each),
// his expression (smile, smirk, frown, brows; offsets too) and his eyes opened to their shape (almond, round, hooded...):
// inside the opening the lid's skin sinks back behind the eyeball, so the edge of the lid rolls in to meet it.
// Over the skin: his beard or stubble and his brows (in his hair colour), his freckles, scar or lines of age.
// Drawn when the head is big enough on screen to show it; otherwise (and on the Vita) drawHead's own head.
struct HeadMesh {
  bool tried = false, ok = false; int NT = 0, NP = 0, ND = 0; V3 c0, eye, earO; float er = 0, lr = 0, hr = 0;
  float hairBox[4], browBox[4]; int sw = 0, sh = 0, ow = 0, oh = 0; uint16_t cell[18][4], brow[7][4];
  std::vector<V3> P; std::vector<uint8_t> ao, eyef; float dsc = 0; std::vector<int16_t> D;
  struct Ear { std::vector<V3> v, n; std::vector<uint8_t> ao; std::vector<uint32_t> t; } ear[2];
};
static HeadMesh g_head;
static bool headLoad() {
  HeadMesh &M = g_head; if (M.tried) return M.ok; M.tried = true;
  if (!packOn()) return false;
  std::string b; if (!packRead("head.bin", b) || b.size() < 64 || memcmp(b.data(), "CHLH", 4)) return false;
  size_t o = 4; auto rd = [&](void *d, size_t n) { if (o + n > b.size()) return false; memcpy(d, b.data() + o, n); o += n; return true; };
  auto rf = [&](float *d, int n) { return rd(d, sizeof(float) * n); };
  uint32_t hd[4]; if (!rd(hd, 16) || hd[0] != 1) return false; M.NT = (int)hd[1]; M.NP = (int)hd[2]; M.ND = (int)hd[3];
  if (M.NT < 8 || M.NT > 1024 || M.NP < 8 || M.NP > 1024 || M.ND < 16 || M.ND > 48) return false;
  float f3[3]; if (!rf(f3, 3)) return false; M.c0 = {f3[0], f3[1], f3[2]}; if (!rf(f3, 3)) return false; M.eye = {f3[0], f3[1], f3[2]};
  if (!rf(f3, 3)) return false; M.er = f3[0]; M.lr = f3[1]; M.hr = f3[2]; if (!rf(f3, 3)) return false; M.earO = {f3[0], f3[1], f3[2]};
  if (!rf(M.hairBox, 4) || !rf(M.browBox, 4)) return false;
  uint32_t ts[4]; if (!rd(ts, 16)) return false; M.sw = (int)ts[0]; M.sh = (int)ts[1]; M.ow = (int)ts[2]; M.oh = (int)ts[3];
  if (!rd(M.cell, sizeof M.cell) || !rd(M.brow, sizeof M.brow)) return false;
  const size_t nv = (size_t)M.NT * M.NP; std::vector<float> pf(nv * 3); if (!rf(pf.data(), (int)(nv * 3))) return false;
  M.P.resize(nv); for (size_t i = 0; i < nv; i++) M.P[i] = {pf[i * 3], pf[i * 3 + 1], pf[i * 3 + 2]};
  M.ao.resize(nv); M.eyef.resize(nv); if (!rd(M.ao.data(), nv) || !rd(M.eyef.data(), nv) || !rf(&M.dsc, 1)) return false;
  M.D.resize(nv * 3 * (size_t)M.ND); if (!rd(M.D.data(), M.D.size() * 2)) return false;
  for (int l = 0; l < 2; l++) { uint32_t n[2]; if (!rd(n, 8) || n[0] > 200000 || n[1] > 400000) return false; HeadMesh::Ear &E = M.ear[l];
    std::vector<float> v(n[0] * 3), nn(n[0] * 3); if (!rf(v.data(), (int)v.size()) || !rf(nn.data(), (int)nn.size())) return false;
    E.v.resize(n[0]); E.n.resize(n[0]); for (uint32_t i = 0; i < n[0]; i++) { E.v[i] = {v[i * 3], v[i * 3 + 1], v[i * 3 + 2]}; E.n[i] = {nn[i * 3], nn[i * 3 + 1], nn[i * 3 + 2]}; }
    E.ao.resize(n[0]); if (!rd(E.ao.data(), n[0])) return false; E.t.resize((size_t)n[1] * 3); if (!rd(E.t.data(), E.t.size() * 4)) return false;
    for (uint32_t t : E.t) if (t >= n[0]) return false; }
  // the pictures: skin (with the ears and irises) and what goes over it
  int w = 0, h = 0; std::vector<unsigned char> px;
  if (!packImage("head_skin.png", w, h, px) || w != M.sw || h != M.sh) return false; plat_tex(HEAD_TEX, w, h, px.data());
  if (!packImage("head_over.png", w, h, px) || w != M.ow || h != M.oh) return false; plat_tex(HEAD_OVER, w, h, px.data());
  M.ok = true; return true; }

// the eye's opening (in the eye's own frame: u across, outward from the nose; v up from its middle), by shape and expression
struct EyeShape { float hw, up, dn, tilt, hood, deep, fold = 0, full = 0; };   // fold: the inner corner's fold and a low crease; full: the lid's fullness (dial 36)
static EyeShape headEyeShape() {
  static const EyeShape ES[NEYE] = {{.056f, .02f, .0135f, 0, 0, 0}, {.054f, .025f, .017f, 0, 0, 0}, {.058f, .0145f, .0105f, 0, 0, 0}, {.056f, .0155f, .014f, 0, 1, 0},
                                    {.055f, .018f, .013f, 0, 0, 1}, {.056f, .02f, .013f, .09f, 0, 0}, {.056f, .02f, .013f, -.08f, 0, 0}};   // (open enough to read the eyes at a distance)
  static const float EQ[NEXPR][2] = {{0, 0}, {0, .006f}, {.001f, .003f}, {-.004f, 0}, {-.006f, .002f}, {-.002f, 0}};   // (upper lid down, lower lid up)
  EyeShape s = ES[std::max(0, std::min(NEYE - 1, g_hl.eye))]; const int e = std::max(0, std::min(NEXPR - 1, g_hl.expr));
  s.up += EQ[e][0]; s.dn -= EQ[e][1];
  // his heritage's (and his own): the fold, the tilt, the fullness of the lids
  s.fold = (float)hShape(38); s.full = (float)hShape(36); s.tilt += .045f * (float)hShape(39);
  s.up = std::max(.006f, s.up); s.dn = std::max(.004f, s.dn);
  const float sz = (1 + .1f * (float)hShape(26)) * (g_head.er > 0 ? g_head.er / .05f : 1.f); s.hw *= sz; s.up *= sz; s.dn *= sz; return s; }   // (eye size; the table's for an eyeball of .05)

// this player's dials and expression, as weights on the head's offsets (g_hl: his look; also the Godot app's: natFace)
static void headWeights(float *w) {
  for (int k = 0; k < 48; k++) w[k] = 0;
  const int fc = std::max(0, std::min(NFACE - 1, g_hl.face)), ex = std::max(0, std::min(NEXPR - 1, g_hl.expr));
  static const float FN[NFACE] = {1, 1.12f, .94f, 1, 1.08f, 1, 1, 1, 1}, FL[NFACE] = {1, 1.1f, .95f, 1, .92f, 1, .95f, 1.05f, .98f};
  w[0] = (float)hShape(1); w[1] = (float)hShape(2); w[2] = (float)hShape(3); w[3] = (float)hShape(4) + (FN[fc] - 1) * 4; w[4] = (float)hShape(5) + (FN[fc] - 1) * 5;
  w[5] = (float)hShape(6) + (FN[fc] - 1) * 2; w[6] = (float)hShape(10); w[7] = (float)hShape(11); w[8] = (float)hShape(13);
  static const float EXW[NEXPR][6] = {{0, 0, 0, 0, 0, 0}, {1, 0, 0, 0, .3f, 0}, {0, 1, 0, .2f, 0, 0}, {0, 0, 0, .55f, 0, .3f}, {0, 0, .45f, 1, 0, .6f}, {.3f, 0, 0, 0, .45f, 0}};
  for (int k = 0; k < 4; k++) w[9 + k] = EXW[ex][k]; w[13] = EXW[ex][4]; w[14] = EXW[ex][5]; w[15] = (FL[fc] - 1) * 6;
  if (ex == 2) w[13] = .25f;
  if (g_hl.eye == 4) w[12] += .25f;   // (deep-set: the brow lower over them)
  w[12] += .18f;   // (and everyone a little focused: a slack, level brow is what reads as a mannequin)
  for (int k = 14; k <= 25; k++) w[2 + k] = (float)hShape(k);   // (the finer dials: eyes apart, cheekbones, brow ridge, face length, nose, mouth, forehead, gaunt, cleft)
  for (int k = 27; k <= 29; k++) w[1 + k] = (float)hShape(k);    // (fullness, heavy jaw, lip thickness: the pack's head offsets 28-30)
  for (int k = 30; k <= 37; k++) w[1 + k] = (float)hShape(k);    // (the heritage's bones: low bridge, wide nostrils, flat midface, mouth forward, chin forward, cheek width, full lids, round tip - 31-38)
  if (g_hl.eye == 4) w[18] += .4f;
}
// draws the sculpted head; false if there isn't one (drawHead then draws its own)
static bool headHQ(const M3 &f, double H, Col skin, int kind, bool helmOn) {
  if (!g_gpu || !g_hq || !headLoad()) return false;
  const HeadMesh &M = g_head;
  const double hpx = g_detK * H * C3.F / std::max(1.0, (double)dot(f.O - C3.e, C3.f));
  if (!(g_portrait || g_hl.hiq || hpx > 22)) return false;
  const int st = g_portrait || g_hl.hiq || hpx > 150 ? 1 : hpx > 60 ? 2 : 4;   // every point, every 2nd, every 4th
  const int NT = M.NT, NP = M.NP, nt = NT / st, np = (NP - 1) / st + 1;
  float w[48]; headWeights(w); const int fc = std::max(0, std::min(NFACE - 1, g_hl.face));
  int act[48], na = 0; for (int k = 0; k < std::min(M.ND, 48); k++) if (std::fabs(w[k]) > .01f) act[na++] = k;
  const EyeShape es = headEyeShape();
  // the posed points: the head's own, plus the offsets, the eyes opened
  static std::vector<V3> Lp; static std::vector<float> Ls; Lp.resize((size_t)np * nt); Ls.resize((size_t)np * nt);
  const size_t nv = (size_t)NT * NP;
  for (int i = 0; i < np; i++) for (int j = 0; j < nt; j++) {
    const size_t gi = (size_t)std::min(NP - 1, i * st) * NT + (size_t)j * st; V3 p = M.P[gi]; float s = 0;
    if (M.eyef[gi]) {   // the eye: inside the opening, the skin sinks behind the eyeball along its ray
      const float sg = M.eyef[gi] == 1 ? 1.f : -1.f; const V3 E{M.eye.x, M.eye.y * sg, M.eye.z};
      const float u = (p.y - E.y) * sg, v = p.z - E.z, uh = u / es.hw, k = std::max(0.f, 1 - uh * uh);
      const float top = es.up * std::pow(k, .7f) * (1 - .2f * uh) + es.tilt * u - es.hood * .004f, bot = -es.dn * std::pow(k, .8f) + es.tilt * .6f * u;
      float in = std::min(top - v, v - bot); s = clamp(in / .0075f + .5f, 0, 1);   /* (a soft edge across a couple of the grid's points: a smooth lid line, not a staircase) */ s = s * s * (3 - 2 * s); if (p.x < E.x) s = 0;
      if (s > 0) { V3 d = norm(p - M.c0), oc = M.c0 - E; const double bb = dot(d, oc), cc = dot(oc, oc) - (double)M.hr * M.hr, disc = bb * bb - cc;
        if (disc > 0) { const double t = -bb + std::sqrt(disc); p = p + ((M.c0 + d * t) - p) * s; } else s = 0; }
      Ls[(size_t)i * nt + j] = s + (v > 0 ? 0.f : 2.f); }
    else Ls[(size_t)i * nt + j] = -1;
    for (int a = 0; a < na; a++) { const int k = act[a]; const int16_t *dk = &M.D[((size_t)k * nv + gi) * 3]; const float ww = w[k] * M.dsc; p = p + V3{dk[0] * ww, dk[1] * ww, dk[2] * ww}; }
    Lp[(size_t)i * nt + j] = p; }
  // world points and normals (from the posed grid's neighbours)
  static std::vector<V3> Wp, Wn; static std::vector<Lt> Lv; Wp.resize(Lp.size()); Wn.resize(Lp.size()); Lv.resize(Lp.size());
  const Col SKC(242, 199, 155, 1); const Col tint(std::min(255.f, skin.r / 242 * 255), std::min(255.f, skin.g / 199 * 255), std::min(255.f, skin.b / 155 * 255), 1);
  for (int i = 0; i < np; i++) for (int j = 0; j < nt; j++) { const size_t q = (size_t)i * nt + j;
    const V3 &L = Lp[q]; Wp[q] = f.O + (f.X * L.x + f.Y * L.y + f.Z * L.z) * H;
    const V3 a = Lp[(size_t)i * nt + (j + 1) % nt] - Lp[(size_t)i * nt + (j + nt - 1) % nt];
    const V3 b = Lp[(size_t)std::min(np - 1, i + 1) * nt + j] - Lp[(size_t)std::max(0, i - 1) * nt + j];
    V3 n = cross(a, b); double l = std::sqrt(dot(n, n)); n = l > 1e-12 ? n * (1 / l) : norm(L - M.c0); if (dot(n, L - M.c0) < 0) n = n * -1.0;
    Wn[q] = norm(f.X * n.x + f.Y * n.y + f.Z * n.z); }
  // light and colour per point (the lids' rolled-in edge: lashes along the top, a pink rim along the bottom)
  static std::vector<uint32_t> Ck; Ck.resize(Lp.size()); float g0 = g_gloss; g_gloss = .12f;
  const Col lash(26, 18, 16, 1), rim(150, 92, 84, 1);
  for (size_t q = 0; q < Lp.size(); q++) { const size_t gi = (size_t)std::min(NP - 1, (int)(q / nt) * st) * NT + (q % nt) * st;
    Lt l = lightAt(Wn[q]); const float ao = M.ao[gi] / 255.f; Col c = tint;
    if (Ls[q] > 0 && Ls[q] != 2) { const bool low = Ls[q] >= 2; const float s = low ? Ls[q] - 2 : Ls[q]; const float k = clamp((s - .02f) / .4f, 0, 1) * (s < .98f ? 1.f : .0f);
      const Col &e = low ? rim : lash; const Col et(e.r / SKC.r * tint.r, e.g / SKC.g * tint.g, e.b / SKC.b * tint.b, 1);
      c = Col(c.r + ((low ? et.r : e.r) - c.r) * k, c.g + ((low ? et.g : e.g) - c.g) * k, c.b + ((low ? et.b : e.b) - c.b) * k, 1); }
    Ck[q] = litV(c, l, ao); }
  g_gloss = g0;
  // the triangles: skin texture by grid position (the seam column repeats with u = 1)
  const float su = 1023.f / M.sw, sv = 1023.f / M.sh, u00 = .5f / M.sw, v00 = .5f / M.sh;   // (half a pixel in from the edges: the ears' picture is next door)
  auto Uof = [&](int j) { return u00 + (float)(j * st) / NT * su; }; auto Vof = [&](int i) { return v00 + (float)std::min(NP - 1, i * st) / (NP - 1) * sv; };
  auto vis = [&](const V3 &a, const V3 &b, const V3 &c) { if (g_keep) return true; V3 nn = cross(b - a, c - a); return dot(nn, a - C3.e) < 0; };
  for (int i = 0; i + 1 < np; i++) for (int j = 0; j < nt; j++) { const int j2 = (j + 1) % nt;
    const size_t A = (size_t)i * nt + j, B = (size_t)i * nt + j2, C = (size_t)(i + 1) * nt + j2, Dd = (size_t)(i + 1) * nt + j;
    const float u0 = Uof(j), u1 = j2 ? Uof(j2) : u00 + su, v0 = Vof(i), v1 = Vof(i + 1);
    // (the grid runs left to right round the head and bottom to top: these windings face out)
    if (vis(Wp[A], Wp[B], Wp[C])) { GL_HEAD.push_back(vt(Wp[A], Ck[A], u0, v0)); GL_HEAD.push_back(vt(Wp[B], Ck[B], u1, v0)); GL_HEAD.push_back(vt(Wp[C], Ck[C], u1, v1)); }
    if (vis(Wp[A], Wp[C], Wp[Dd])) { GL_HEAD.push_back(vt(Wp[A], Ck[A], u0, v0)); GL_HEAD.push_back(vt(Wp[C], Ck[C], u1, v1)); GL_HEAD.push_back(vt(Wp[Dd], Ck[Dd], u0, v1)); } }
  // over the skin: stubble or beard and brows in his hair colour, marks in his skin's; each a cell of the overlay picture
  // covering a box of the grid, laid a hair off the skin
  auto overlay = [&](const float *box, const uint16_t *cell, Col col, float lift) {
    const int i0 = std::max(0, (int)std::floor(box[1] * (NP - 1) / st)), i1 = std::min(np - 1, (int)std::ceil(box[3] * (NP - 1) / st));
    const int j0 = (int)std::floor(box[0] * NT / st), j1 = (int)std::ceil(box[2] * NT / st);
    const float cu0 = (float)cell[0] / M.ow, cv0 = (float)cell[1] / M.oh, cw = (float)cell[2] / M.ow, ch = (float)cell[3] / M.oh;
    auto UV = [&](int i, int j, float &u, float &v) { u = cu0 + ((float)(j * st) / NT - box[0]) / (box[2] - box[0]) * cw; v = cv0 + ((float)std::min(NP - 1, i * st) / (NP - 1) - box[1]) / (box[3] - box[1]) * ch; };
    auto P = [&](int i, int j) { const size_t q = (size_t)i * nt + ((j % nt) + nt) % nt; return Wp[q] + Wn[q] * (lift * H); };
    auto C = [&](int i, int j) { const size_t q = (size_t)i * nt + ((j % nt) + nt) % nt; const size_t gi = (size_t)std::min(NP - 1, i * st) * NT + (size_t)((j % nt + nt) % nt) * st;
      return litV(col, lightAt(Wn[q]), M.ao[gi] / 255.f); };
    for (int i = i0; i < i1; i++) for (int j = j0; j < j1; j++) {
      V3 a = P(i, j), b = P(i, j + 1), c = P(i + 1, j + 1), d = P(i + 1, j); float ua, va, ub, vb, uc, vc_, ud, vd; UV(i, j, ua, va); UV(i, j + 1, ub, vb); UV(i + 1, j + 1, uc, vc_); UV(i + 1, j, ud, vd);
      uint32_t ca = C(i, j), cb = C(i, j + 1), cc = C(i + 1, j + 1), cd = C(i + 1, j);
      if (vis(a, b, c)) { GL_HEADO.push_back(vt(a, ca, ua, va)); GL_HEADO.push_back(vt(b, cb, ub, vb)); GL_HEADO.push_back(vt(c, cc, uc, vc_)); }
      if (vis(a, c, d)) { GL_HEADO.push_back(vt(a, ca, ua, va)); GL_HEADO.push_back(vt(c, cc, uc, vc_)); GL_HEADO.push_back(vt(d, cd, ud, vd)); } } };
  const Col hc = g_hl.hc; const Col bc(hc.r * .7f + 30 * .3f, hc.g * .7f + 22 * .3f, hc.b * .7f + 16 * .3f, 1);
  static const bool HASB[NFACE] = {true, true, false, true, true, true, true, true, false}, HASM[NFACE] = {false, true, false, true, true, true, true, false, true};
  {
    if (HASM[fc]) overlay(M.hairBox, M.cell[9 + fc], tint, .0006f);
    if (HASB[fc]) overlay(M.hairBox, M.cell[fc], Col(hc.r * .7f, hc.g * .7f, hc.b * .7f, 1), .0012f);
    overlay(M.browBox, M.brow[std::max(0, std::min(NBROW - 1, g_hl.brow))], bc, .0018f); }
  // the eyeballs: white with the iris (its own cell of the skin picture, looked at straight on), glossy
  { const int ec = std::max(0, std::min(NEYEC - 1, g_hl.eyeC)); const float cu = (1024 + (ec % 4) * 128) / (float)M.sw, cv = (512 + (ec / 4) * 128) / (float)M.sh, cs = 128.f / M.sw, csv = 128.f / M.sh;
    const int ns = st == 1 ? 18 : st == 2 ? 12 : 8, nr = ns / 2; float gk = g_gloss; g_gloss = .35f; const Col wh(255, 255, 255, 1);
    const float edy = .011f * w[16];   // (eyes apart: the balls move with their lids)
    for (int sg = -1; sg <= 1; sg += 2) { const V3 E{M.eye.x, (M.eye.y + edy) * sg, M.eye.z};
      auto PT = [&](int a, int b, V3 &w, V3 &n, float &u, float &v) {   // a: round (0..ns), b: from the back pole to the front (0..nr)
        const double ph = PI * b / nr, th = 2 * PI * a / ns; V3 d{(float)-std::cos(ph), (float)(std::sin(ph) * std::cos(th)), (float)(std::sin(ph) * std::sin(th))};
        V3 L = E + d * M.er; w = f.O + (f.X * L.x + f.Y * L.y + f.Z * L.z) * H; n = norm(f.X * d.x + f.Y * d.y + f.Z * d.z);
        u = cu + (.5f + d.y * .5f) * cs; v = cv + (.5f - d.z * .5f) * csv; };
      for (int b = nr / 2; b < nr; b++) for (int a = 0; a < ns; a++) { V3 w[4], n[4]; float u[4], v[4];
        PT(a, b, w[0], n[0], u[0], v[0]); PT(a + 1, b, w[1], n[1], u[1], v[1]); PT(a + 1, b + 1, w[2], n[2], u[2], v[2]); PT(a, b + 1, w[3], n[3], u[3], v[3]);
        uint32_t c[4]; for (int k = 0; k < 4; k++) c[k] = litV(wh, lightAt(n[k]), .95f);
        GL_HEAD.push_back(vt(w[0], c[0], u[0], v[0])); GL_HEAD.push_back(vt(w[1], c[1], u[1], v[1])); GL_HEAD.push_back(vt(w[2], c[2], u[2], v[2]));
        GL_HEAD.push_back(vt(w[0], c[0], u[0], v[0])); GL_HEAD.push_back(vt(w[2], c[2], u[2], v[2])); GL_HEAD.push_back(vt(w[3], c[3], u[3], v[3])); } }
    g_gloss = gk; }
  // the ears, where nothing covers them
  if (!helmOn && kind != 1) {
    const HeadMesh::Ear &E = M.ear[st == 1 ? 0 : 1]; const float es = 1 + .12f * (float)hShape(7), eo = .25f * (float)hShape(12), hw = .05f * (float)hShape(13);
    const float co = std::cos(eo), so = std::sin(eo); g_gloss = .12f;
    for (int sg = -1; sg <= 1; sg += 2) {
      static std::vector<V3> Ew; static std::vector<uint32_t> Ec; static std::vector<float> Eu, Ev; Ew.resize(E.v.size()); Ec.resize(E.v.size()); Eu.resize(E.v.size()); Ev.resize(E.v.size());
      for (size_t i = 0; i < E.v.size(); i++) { V3 q = E.v[i] - M.earO; V3 n = E.n[i];
        { const float dx = q.x, dy = q.y; q.x = dx * co + dy * so; q.y = dy * co - dx * so; const float nx = n.x, ny = n.y; n.x = nx * co + ny * so; n.y = ny * co - nx * so; }   // (out: the back edge swings away from the head)
        q = q * es; V3 L = M.earO + q; L.y *= 1 + hw; L.y *= sg; n.y *= sg;
        Ew[i] = f.O + (f.X * L.x + f.Y * L.y + f.Z * L.z) * H; Lt l = lightAt(norm(f.X * n.x + f.Y * n.y + f.Z * n.z));
        Ec[i] = litV(tint, l, E.ao[i] / 255.f); Eu[i] = (1024 + ((E.v[i].x - (M.earO.x - .11f)) / .19f) * 512) / M.sw; Ev[i] = ((M.earO.z + .17f - E.v[i].z) / .34f * 512) / M.sh; }
      for (size_t t = 0; t + 2 < E.t.size(); t += 3) { uint32_t a = E.t[t], b = E.t[t + 1], c = E.t[t + 2]; if (sg < 0) std::swap(b, c);
        GL_HEAD.push_back(vt(Ew[a], Ec[a], Eu[a], Ev[a])); GL_HEAD.push_back(vt(Ew[b], Ec[b], Eu[b], Ev[b])); GL_HEAD.push_back(vt(Ew[c], Ec[c], Eu[c], Ev[c])); } }
    g_gloss = g0; }
  return true; }

// ---------------------------------------------------------------- the skater's helmet (helmet.bin, tools/make_heads.py)
// A modern shell on the game's own helmet profile: open for the face above the brows, a hole over each ear, the rear
// adjuster, a ridge down the crown and vents on top; shiny in the team's helmet colour, the dark liner inside. The
// visor and chin strap are still drawHead's own.
struct HelmMesh { bool tried = false, ok = false; struct L { std::vector<V3> v, n; std::vector<uint8_t> ao, mat; std::vector<uint32_t> t; }; std::vector<L> lod; };
static HelmMesh g_helm;
static bool helmLoad() {
  HelmMesh &M = g_helm; if (M.tried) return M.ok; M.tried = true;
  if (!packOn()) return false;
  std::string b; if (!packRead("helmet.bin", b) || b.size() < 12 || memcmp(b.data(), "CHLM", 4)) return false;
  size_t o = 4; auto rd = [&](void *d, size_t n) { if (o + n > b.size()) return false; memcpy(d, b.data() + o, n); o += n; return true; };
  uint32_t h[2]; if (!rd(h, 8) || h[0] != 1 || h[1] < 1 || h[1] > 4) return false; M.lod.resize(h[1]);
  for (auto &L : M.lod) { uint32_t n[2]; if (!rd(n, 8) || n[0] > 200000 || n[1] > 400000) return false;
    std::vector<float> v(n[0] * 3), nn(n[0] * 3); if (!rd(v.data(), v.size() * 4) || !rd(nn.data(), nn.size() * 4)) return false;
    L.v.resize(n[0]); L.n.resize(n[0]); for (uint32_t i = 0; i < n[0]; i++) { L.v[i] = {v[i * 3], v[i * 3 + 1], v[i * 3 + 2]}; L.n[i] = {nn[i * 3], nn[i * 3 + 1], nn[i * 3 + 2]}; }
    L.ao.resize(n[0]); L.t.resize((size_t)n[1] * 3); L.mat.resize(n[1]);
    if (!rd(L.ao.data(), n[0]) || !rd(L.t.data(), L.t.size() * 4) || !rd(L.mat.data(), n[1])) return false;
    for (uint32_t k : L.t) if (k >= n[0]) return false; }
  M.ok = true; return true; }
static bool helmetHQ(const M3 &f, double H, Col helm) {
  if (!g_hq || !helmLoad()) return false;
  const double hpx = g_detK * H * C3.F / std::max(1.0, (double)dot(f.O - C3.e, C3.f));
  if (!(g_portrait || g_hl.hiq) && hpx < 22) return false;   // (a few pixels high: the rings look the same, for far less)
  const auto &L = g_helm.lod[(size_t)std::min<int>((int)g_helm.lod.size() - 1, g_portrait || g_hl.hiq || hpx > 90 ? 0 : hpx > 30 ? 1 : 2)];
  const float hw = 1 + .05f * (float)hShape(13);
  static std::vector<V3> W, N; W.resize(L.v.size()); N.resize(L.v.size());
  for (size_t i = 0; i < L.v.size(); i++) { const V3 q = L.v[i], n = L.n[i]; W[i] = f.ap(V3{q.x, q.y * hw, q.z} * H); N[i] = norm(f.dir(V3{n.x, n.y / hw, n.z})); }
  const Col liner(30, 32, 38, 1), hwc(22, 24, 29, 1); float g0 = g_gloss;
  for (size_t t = 0; t < L.mat.size(); t++) { const uint32_t a = L.t[t * 3], b = L.t[t * 3 + 1], c = L.t[t * 3 + 2];
    const V3 nn = N[a] + N[b] + N[c]; if (!g_keep && dot(cross(W[b] - W[a], W[c] - W[a]), W[a] - C3.e) > 0) continue;
    const bool in = L.mat[t] == 1, hw2 = L.mat[t] == 2; const Col &col = in ? liner : hw2 ? hwc : helm; g_gloss = in ? .05f : hw2 ? .3f : .85f;   // (2: the black ear covers, the chin strap)
    striV(W[a], W[b], W[c], litV(col, lightAt(N[a]), L.ao[a] / 255.f), litV(col, lightAt(N[b]), L.ao[b] / 255.f), litV(col, lightAt(N[c]), L.ao[c] / 255.f), nn); }
  g_gloss = g0; return true; }
