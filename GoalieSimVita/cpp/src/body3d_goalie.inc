// body3d_goalie.inc - the goalie's sculpted body (see body3d.inc), included after goalie3d.inc (it needs his GBody)
// the goalie's body (his jersey over the chest protector, the sleeves over his arm pads, his pants): false if the pack
// hasn't one. GC: his kit's colours; crestTeam/num/nm: his decals
static bool bodyGoalie(const void *key, const GBody &B, const GCols &GC, int crestTeam, int num, const std::string &nm, const Kit &K, bool fine) {
  if (!bodyLoad(g_gBody, "goalie_body.bin") || g_gBody.kind != 1) return false;
  const double s = B.s; BodyPose P; P.tor.X = B.SF; P.tor.Y = B.SW * -1.0; P.tor.Z = B.SD; P.tor.O = B.pel;   // (his frame is mirrored: see make_bodies.py mirror_y)
  for (int side = 0; side < 2; side++) { const int li = side == 0 ? 1 : 0; P.H[side] = B.hip[li]; P.Kn[side] = B.kn[li]; P.A[side] = B.ank[li]; }
  { V3 fz = norm(B.gH - B.elG); P.sh[0] = B.shL; P.el[0] = B.elG; P.wr[0] = B.gH - fz * (.3 * G_GLV * s);
    V3 fb = norm(B.bH - B.elB); P.sh[1] = B.shR; P.el[1] = B.elB; P.wr[1] = B.bH - fb * (.16 * s); }
  const Col MC[9] = {GC.jersey, GC.stripe, GC.sleeve2, GC.pants, GC.pants, GC.lining, GC.yoke, GC.collar, GC.pantsS};
  BodyCap caps[10]; int nc = 0;
  for (int li = 0; li < 2; li++) { caps[nc++] = {B.hip[li], B.kn[li], (float)(.42 * s)}; caps[nc++] = {B.bot[li], B.top[li], (float)(.36 * s)}; }
  for (int k = 0; k < 2; k++) { caps[nc++] = {P.sh[k], P.el[k], (float)(.2 * s)}; caps[nc++] = {P.el[k], P.wr[k], (float)(.17 * s)}; }
  DQ dq[BB_N]; const BodyLod *L = bodyDraw(g_gBody, key, P, s, MC, 9, caps, nc, true, dq);
  if (!fine) return true;
  for (const BodyAnchor &an : L->an) { V3 c, r, u, n; bodyAnchor(an, dq, s, c, r, u, n); if (dot(r, B.SW) < 0) r = r * -1.0;
    if (an.kind == 0) { double cr = .27 * s; Col ci = lum(K.jersey) > .6 ? GC.yoke : hex("#f4f6f9");
      if (!g_portrait && SK && !g_kitOv) emblem3D(c, r, u, n, cr, crestTeam, K.jersey);
      else if (portraitCrest(c, r, u, n, cr * 1.05)) {}
      else if (g_portrait || !decal(c + r * cr - u * cr, c - r * cr - u * cr, c - r * cr + u * cr, c + r * cr + u * cr, crestTeam ? TP_CREST1 : TP_CREST0, ci, n)) crest(c, r, u, n, cr, GC.yoke, ci); }
    else if (an.kind == 1) number(num, c, r, u, n, .5 * s, K.num);
    else if (an.kind == 2) nameBar(nm, c, r, u, n, .17 * s, K.num, 1.05 * s); }
  return true; }
