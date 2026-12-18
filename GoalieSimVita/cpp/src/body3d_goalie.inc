// body3d_goalie.inc - the goalie's sculpted body (see body3d.inc), included after goalie3d.inc (it needs his GBody)
// the goalie's body (his jersey over the chest protector, the sleeves over his arm pads, his pants): false if the pack
// hasn't one. GC: his kit's colours; crestTeam/num/nm: his decals
static bool bodyGoalie(const void *key, const GBody &B, const GCols &GC, int crestTeam, int num, const std::string &nm, const Kit &K, bool fine) {
  if (!bodyLoad(g_gBody, "goalie_body.bin") || g_gBody.kind != 1) return false;
  const double s = B.s; BodyPose P; P.tor.X = B.SF; P.tor.Y = B.SW * -1.0; P.tor.Z = B.SD; P.tor.O = B.pel;   // (his frame is mirrored: see make_bodies.py mirror_y)
  for (int side = 0; side < 2; side++) { const int li = side == 0 ? 1 : 0; P.H[side] = B.hip[li]; P.Kn[side] = B.kn[li]; P.A[side] = B.ank[li]; }
  { V3 fz = norm(B.gH - B.elG); P.sh[0] = B.shL; P.el[0] = B.elG; P.wr[0] = B.gH - fz * (.3 * G_GLV * s);
    V3 fb = norm(B.bH - B.elB); P.sh[1] = B.shR; P.el[1] = B.elB; P.wr[1] = B.bH - fb * (.16 * s); }
  // (the pack's slots, tools/make_bodies.py GMAT: the sweater's design from his kit, as the skaters wear it)
  Col MC[25] = {GC.jersey, GC.stripe, GC.sleeve2, GC.pants, GC.pants, GC.lining, K.yoke, K.collar, GC.pantsS, K.yedge, K.mc[13], K.forearm, K.cuff};
  for (int i = 0; i < 6; i++) { MC[13 + i] = K.mc[14 + i]; MC[19 + i] = K.mc[20 + i]; }
  BodyCap caps[12]; int nc = 0;
  for (int li = 0; li < 2; li++) { caps[nc++] = {B.hip[li], B.kn[li], (float)(.42 * s)}; caps[nc++] = {B.bot[li], B.kn[li], (float)(.36 * s)}; caps[nc++] = {B.kn[li], B.top[li], (float)(.36 * s)}; }
  for (int k = 0; k < 2; k++) { caps[nc++] = {P.sh[k], P.el[k], (float)(.2 * s)}; caps[nc++] = {P.el[k], P.wr[k], (float)(.17 * s)}; }
  DQ dq[BB_N]; const BodyLod *L = bodyDraw(g_gBody, key, P, s, MC, 25, caps, nc, true, dq);
  if (!fine) return true;
  for (const BodyAnchor &an : L->an) { V3 c, r, u, n; bodyAnchor(an, dq, s, c, r, u, n); if (dot(r, B.SW) < 0) r = r * -1.0;
    if (an.kind == 0) { double cr = .27 * s; Col ci = lum(K.jersey) > .6 ? GC.yoke : hex("#f4f6f9");
      if (!g_portrait && SK && !g_kitOv) emblem3D(c, r, u, n, cr, crestTeam, K.jersey);
      else if (portraitCrest(c, r, u, n, cr * 1.05)) {}
      else if (g_portrait || !decal(c + r * cr - u * cr, c - r * cr - u * cr, c - r * cr + u * cr, c + r * cr + u * cr, crestTeam ? TP_CREST1 : TP_CREST0, ci, n)) crest(c, r, u, n, cr, GC.yoke, ci); }
    else if (an.kind == 1) number(num, c, r, u, n, .5 * s, K.num);
    else if (an.kind == 2) nameBar(nm, c, r, u, n, .17 * s, K.num, 1.05 * s);
    else if (an.kind == 3 && g_lod > .7) {   // the collar's V: its insert (edged in the collar's colour), the lace crossed in an X, the league's shield at its top
      const V3 o = c + n * (.008 * s); const double vw = .13 * s, vd = .2 * s, vt = .035 * s;
      { V3 t[3] = {o + u * vt - r * vw, o + u * vt + r * vw, o - u * vd}; patch(t, 3, K.collar, n); }
      { const V3 o2 = o + n * (.003 * s); V3 t[3] = {o2 + u * vt - r * (vw * .66), o2 + u * vt + r * (vw * .66), o2 - u * (vd * .66)}; patch(t, 3, K.vneck, n); }
      { const V3 lo = o + n * (.005 * s) - u * (.06 * s); const double lw = .012 * s, lh = .05 * s, lx = .045 * s;
        for (int e = -1; e <= 1; e += 2) { V3 a0 = lo - r * (e * lx) - u * lh, a1 = lo + r * (e * lx) + u * lh, sd = norm(a1 - a0), w = norm(cross(n, sd)) * lw; V3 q[4] = {a0 - w, a0 + w, a1 + w, a1 - w}; patch(q, 4, K.lace, n); } }
      static const float SH[9][2] = {{-.5f, .46f}, {0, .5f}, {.5f, .46f}, {.49f, .05f}, {.42f, -.22f}, {.24f, -.41f}, {0, -.5f}, {-.24f, -.41f}, {-.42f, -.22f}};
      const V3 sc = o + n * (.007 * s) + u * (.01 * s); const double sw = .085 * s, shh = .1 * s;
      for (int ring = 0; ring < 2; ring++) { const double k = ring ? .8 : 1; V3 q[9]; for (int i = 0; i < 9; i++) q[i] = sc + n * (ring * .002 * s) + r * (SH[i][0] * sw * k) + u * (SH[i][1] * shh * k);
        patch(q, 9, ring ? hex("#14171d") : hex("#c9ced6"), n); }
      if (g_portrait || g_lod > .8) nameBar("CHL", sc + n * (.005 * s) + u * (.12 * shh), r * -1.0, u, n, .36 * shh, hex("#f1f4f8"), .62 * sw); } }
  return true; }
