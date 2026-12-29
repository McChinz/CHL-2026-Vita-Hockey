// CHL 2026 native - the in-game HUD (broadcast score bug, banners, power play, stamina, perks, hints, the event
// feed) and the matchup screen before the opening skate.
#include "pro.h"
#include "game.h"
#include "emblem.h"
#include "sk_int.h"
#include "ut.h"
#include "json.h"
#include "gui.h"
#include "menu.h"

static std::string abbr(const std::string &n) { std::string o; for (char c : n) if (isalpha((unsigned char)c)) o += (char)toupper(c); return o.size() > 3 ? o.substr(0, 3) : o.empty() ? "---" : o; }
static void pkBadge(int id, int t, double bx, double by, double r) {
  const PerkDef &q = PERKS[id];
  ctx.fill(rgba(2, 6, 23, .8)); ctx.disc(bx, by, r * 1.28);
  ctx.fill(TIERC[t]); ctx.disc(bx, by, r * 1.16);
  ctx.fill(q.col); ctx.disc(bx, by, r * .92);
  ctx.fill("#0b1220"); ctx.textMid(); double px = r * .9; ctx.font(px); double w = ctx.measure(q.ab); if (w > r * 1.5) ctx.font(px * r * 1.5 / w); ctx.fillText(q.ab, bx, by + 1);
}
static int pkLeftAny(const Skater *p, int id) { return pkLeftS(p, id); }

void skHUD(const Layout &lay) {
  Team &T0 = SK->T[0], &T1 = SK->T[1];
  int tl = (int)std::ceil(SK->clock); std::string ts = fmt("%d:%02d", tl / 60, tl % 60), pl = SK->per > 3 ? "OT" : SK->per == 1 ? "1ST" : SK->per == 2 ? "2ND" : "3RD";
  double bx = 8, by = safeTop + 6, lw = .095 * U, tw = .165 * U, cw = .13 * U, h1 = .06 * U, h2 = .034 * U, h3 = .026 * U, bw = lw + 2 * tw + cw, bh = h1 + h2 + h3;
  std::string sv0 = svp(T1.sog - T1.score, T1.sog), sv1 = svp(T0.sog - T0.score, T0.sog);
  if (SK->drill) pracDraw(lay);
  else {
  cached(Key("skbug3") << T0.ab << T1.ab << T0.score << T1.score << T0.sog << T1.sog << pl << safeTop << U << T0.col << T1.col << T0.name << T1.name << sv0 << sv1, [&] {
    ctx.baseline(BL_MIDDLE);
    ctx.fill("#f8fafc"); ctx.fillRect(bx, by, lw, bh);
    ctx.align(AL_CENTER); ctx.font(.038 * U); ctx.fill("#c8102e"); ctx.fillText("CHL", bx + lw / 2, by + bh * .42);
    ctx.font(.016 * U); ctx.fill("#0b1d3a"); ctx.fillText("2026", bx + lw / 2, by + bh * .78);
    auto cell = [&](double x, int ti, int sc) { Col col = SK->T[ti].col; bool lt = lum(col) > .62; ctx.fill(col); ctx.fillRect(x, by, tw, h1);
      ctx.fill(rgba(0, 0, 0, .18)); ctx.fillRect(x + tw * .62, by, tw * .38, h1);
      { const Team &T = SK->T[ti]; std::string k = T.ab.empty() ? T.name : T.ab; drawEmblem(k, x + h1 * .44, by + h1 / 2, h1 * .36, T.col, T.stripe);
        ctx.baseline(BL_MIDDLE); ctx.align(AL_LEFT); ctx.font(.026 * U); ctx.fill(lt ? hex("#0b1d3a") : hex("#ffffff")); ctx.fillText(T.ab.size() == 3 ? T.ab : abbr(T.name), x + h1 * .86, by + h1 / 2); }
      ctx.align(AL_CENTER); ctx.font(.042 * U); ctx.fillText(istr(sc), x + tw * .81, by + h1 / 2); };
    cell(bx + lw, 0, T0.score); cell(bx + lw + tw, 1, T1.score);
    ctx.fill("#f8fafc"); ctx.fillRect(bx + lw + 2 * tw, by, cw, h1);
    double x0 = bx + lw, y2 = by + h1;
    ctx.fill("#f1f5f9"); ctx.fillRect(x0, y2, 2 * tw + cw, h2);
    ctx.font(.022 * U); ctx.fill("#0b1d3a"); ctx.fillText(istr(T0.sog), x0 + tw * .25, y2 + h2 / 2); ctx.fillText(istr(T1.sog), x0 + tw * 1.75, y2 + h2 / 2);
    ctx.font(.018 * U); ctx.fill("#334155"); ctx.fillText("SHOTS", x0 + tw, y2 + h2 / 2);
    ctx.font(.02 * U); ctx.fill("#0b1d3a"); ctx.fillText(pl, x0 + 2 * tw + cw / 2, y2 + h2 / 2);
    double y3 = y2 + h2;
    ctx.fill("#cbd5e1"); ctx.fillRect(x0, y3, 2 * tw + cw, h3);
    ctx.font(.0175 * U); ctx.fill("#0b1d3a"); ctx.fillText(sv0, x0 + tw * .25, y3 + h3 / 2); ctx.fillText(sv1, x0 + tw * 1.75, y3 + h3 / 2);
    ctx.font(.0155 * U); ctx.fill("#334155"); ctx.fillText("SV%", x0 + tw, y3 + h3 / 2);
    ctx.fill(rgba(15, 23, 42, .35)); ctx.fillRect(x0, y2, 2 * tw + cw, 1); ctx.fillRect(x0, y3, 2 * tw + cw, 1);
  });
  cached(Key("skclk") << ts << safeTop << U, [&] { ctx.textMid(); ctx.font(.034 * U); ctx.fill("#0b1d3a"); ctx.fillText(ts, bx + lw + 2 * tw + cw / 2, by + h1 / 2); });
  SK->bugB = {bx, by, bw, bh};
  { std::string t = fmt("YOU  G %d  A %d  SOG %d  HITS %d", SK->me.g, SK->me.a, SK->me.sog, SK->me.hits);
    cached(Key("skme") << t << safeTop << U, [&] { ctx.font(.019 * U); double w = ctx.measure(t) + .03 * U; ctx.fill(rgba(8, 12, 24, .7)); ctx.rr(bx, by + bh + 4, w, .034 * U, .008 * U); ctx.fillPath();
      ctx.textMid(AL_LEFT); ctx.fill("#ffd54a"); ctx.fillText(t, bx + .015 * U, by + bh + 4 + .017 * U); }); }
  }
  // banner
  if (SK->banner.t > 0) {
    ctx.alpha(std::ceil(std::min(1.0, SK->banner.t * 2) * 5) / 5);
    double yb = SK->phase == PH_GOAL ? H * .74 : H * .5; Banner &B = SK->banner;
    ctx.save(); ctx.translate(std::round(W / 2), std::round(yb));
    cached(Key("skbn") << B.txt << B.col << B.sub << U, [&] { ctx.textMid();
      double px = .1 * U; ctx.font(px); double w = ctx.measure(B.txt); if (w > W * .94) ctx.font(px * W * .94 / w);
      ctx.lineWidth(.012 * U); ctx.stroke(rgba(0, 0, 0, .6)); ctx.strokeText(B.txt, 0, 0); ctx.fill(B.col); ctx.fillText(B.txt, 0, 0);
      if (!B.sub.empty()) { double p2 = .032 * U; ctx.font(p2); double sw = ctx.measure(B.sub); if (sw > W * .92) { p2 *= W * .92 / sw; ctx.font(p2); }
        double bw2 = std::min(W * .96, (double)ctx.measure(B.sub) + .04 * U); ctx.fill(rgba(8, 12, 24, .55)); ctx.rr(-bw2 / 2, .075 * U - .025 * U, bw2, .05 * U, .025 * U); ctx.fillPath(); ctx.fill("#fff"); ctx.fillText(B.sub, 0, .075 * U); } });
    ctx.restore(); ctx.alpha(1);
  }
  // power play / penalty kill / you in the box
  { auto &b0 = T0.box, &b1 = T1.box; const Box *inBox = nullptr; for (auto &b : b0) if (b.p == SK->user) inBox = &b;
    std::string txt; Col col = hex("#fff");
    if (inBox) { txt = (inBox->ob ? std::string("OVER THE BOARDS  ") : std::string("YOU ARE IN THE BOX  ")) + istr((int)std::ceil(inBox->t)) + "s" + (skProBench() ? "   TRIANGLE: SIM" : ""); col = hex("#ffb300"); }
    else if (b1.size() > b0.size()) { bool ko = false; for (auto &b : b1) if (b.ko) ko = true; txt = (ko ? std::string("3 ON 2  ") : std::string("POWER PLAY  ")) + istr((int)std::ceil(b1[0].t)) + "s"; col = hex("#7CFC9A"); }
    else if (b0.size() > b1.size()) { bool ko = false; for (auto &b : b0) if (b.ob) ko = true; txt = (ko ? std::string("MAN DOWN  ") : std::string("PENALTY KILL  ")) + istr((int)std::ceil(b0[0].t)) + "s"; col = hex("#ff7a7a"); }
    if (txt.empty() && (SK->dPen.on || SK->dOff.on)) { const bool pen = SK->dPen.on; txt = pen ? "DELAYED PENALTY  " + upper(SK->T[SK->dPen.team].name) : "DELAYED OFFSIDE  " + upper(SK->T[SK->dOff.team].name); col = hex(pen ? "#facc15" : "#93c5fd"); }
    if (!txt.empty()) { double yy = SK->bugB.y + SK->bugB.h + 4 + .04 * U + .019 * U, bxx = SK->bugB.x;
      cached(Key("skpp") << txt << col << bxx << std::round(yy) << U, [&] { ctx.font(.022 * U); ctx.textMid(AL_LEFT);
        double tw2 = ctx.measure(txt) + .03 * U; ctx.fill(rgba(8, 12, 24, .8)); ctx.rr(bxx, yy - .018 * U, tw2, .036 * U, .008 * U); ctx.fillPath(); ctx.fill(col); ctx.fillText(txt, bxx + .015 * U, yy); }); } }
  // stamina bar along the bottom, your perks beside it
  { Skater *me = SK->user; double bw2 = std::min(W * .5, .9 * U), bh2 = .03 * U, bx2 = (W - bw2) / 2, by2 = H - bh2 - .035 * U, f = me->st / 100;
    double fq = std::round(clamp(f, 0, 1) * 60) / 60; Col col = me->tired ? hex("#ff5252") : me->sprint ? hex("#ff9800") : f < .25 ? hex("#ff5252") : hex("#38bdf8");
    if (SK->uBench) {   // Be a Pro: on the bench between shifts
      double pw = std::min(W * .62, 1.1 * U), ph = .1 * U, px = (W - pw) / 2, py = H - ph - .03 * U; int li = SK->T[0].li + 1;
      cached(Key("skbnch") << fq << li << W << H, [&] { ctx.fill(rgba(8, 12, 24, .86)); ctx.rr(px, py, pw, ph, .02 * U); ctx.fillPath(); ctx.fill(ACC); ctx.fillRect(px, py, .008 * U, ph);
        ctx.font(.026 * U); ctx.textMid(AL_LEFT); ctx.fill("#fff"); ctx.fillText("ON THE BENCH  -  LINE " + istr(li) + " IS ON THE ICE", px + .025 * U, py + ph * .27);
        double bx = px + .025 * U, bw = pw * .5, by = py + ph * .55, bh = .022 * U; ctx.fill(rgba(51, 65, 85, .9)); ctx.rr(bx, by, bw, bh, bh / 2); ctx.fillPath();
        ctx.fill("#22c55e"); ctx.rr(bx, by, std::max(bh, bw * fq), bh, bh / 2); ctx.fillPath(); ctx.font(.0175 * U); ctx.fill("#fff"); ctx.fillText("CATCHING YOUR BREATH", bx + bh * .6, by + bh / 2 + .5);
        ctx.textMid(AL_RIGHT); ctx.font(.021 * U); ctx.fill("#93c5fd"); ctx.fillText("TRIANGLE: SIM TO YOUR NEXT SHIFT", px + pw - .025 * U, by + bh / 2); });
    } else { std::string lab = SK->benchRun ? "HEADING TO THE BENCH  (D-PAD RIGHT: STAY ON)" : skBenchOpen() ? "EXHAUSTED - D-PAD RIGHT: LINE CHANGE" : me->tired ? "EXHAUSTED - RECOVERING" : me->sprint ? "SPRINTING" : f < .12 ? "GASSED - NO CHECKS" : (QO.shotB ? "STAMINA  HOLD X: SPRINT" : "STAMINA  R: SPRINT");
    cached(Key("skst") << fq << col << lab << W << H, [&] { ctx.fill(rgba(8, 12, 24, .8)); ctx.rr(bx2, by2, bw2, bh2, bh2 / 2); ctx.fillPath();
      ctx.fill(col); if (fq > 0) { ctx.rr(bx2, by2, std::max(bh2, bw2 * fq), bh2, bh2 / 2); ctx.fillPath(); }
      ctx.font(.0216 * U); ctx.textMid(AL_LEFT); ctx.fill("#fff"); ctx.fillText(lab, bx2 + bh2 * .6, by2 + bh2 / 2 + .5); });
    if (skBenchOpen() && !SK->benchRun) { double k = .5 + .5 * std::sin(now() / 140), tw = .3 * U, th = .034 * U, tx0 = W / 2 - tw / 2, ty0 = by2 - th - .012 * U;   // the reminder above the bar
      ctx.alpha(.7 + .3 * k); ctx.fill(rgba(220, 38, 38, .92)); ctx.rr(tx0, ty0, tw, th, th / 2); ctx.fillPath(); ctx.font(.02 * U); ctx.textMid(); ctx.fill("#fff"); ctx.fillText("D-PAD RIGHT  >  LINE CHANGE", W / 2, ty0 + th / 2 + .5); ctx.alpha(1); } }
    if (!me->pks.empty()) { Key key("skpkh"); for (auto &e : me->pks) key << e.id << e.t << pkLeftAny(me, e.id);
      cached(key << W << H, [&] { double cx = bx2 + bw2 + .03 * U, r = .017 * U, cy = by2 + bh2 / 2;
        ctx.font(.019 * U); double step = r * 2.4 + ctx.measure("x5") + .012 * U; ctx.fill(rgba(8, 12, 24, .8)); ctx.rr(cx - r * 1.6, cy - r * 1.5, step * me->pks.size() + r * .6, r * 3, r * 1.5); ctx.fillPath();
        for (auto &e : me->pks) { const PerkDef &q = PERKS[e.id]; int left = pkLeftAny(me, e.id); bool out = q.kind == PKK_USE && left <= 0; ctx.alpha(out ? .35 : 1); pkBadge(e.id, e.t, cx, cy, r);
          ctx.font(.019 * U); ctx.textMid(AL_LEFT); ctx.fill(out ? "#64748b" : "#fff"); ctx.fillText(q.kind == PKK_PAS ? "ON" : "x" + istr(left), cx + r * 1.45, cy + 1); ctx.alpha(1); cx += step; } }); }
    if (SK->xh.on && SK->xh.t > .22 && SK->puck.owner == me) { double wy = by2 - .05 * U, w = std::min(1.0, (SK->xh.t - .22) / .4);
      ctx.fill(rgba(8, 12, 24, .8)); ctx.rr(bx2 + bw2 * .25, wy, bw2 * .5, bh2, bh2 / 2); ctx.fillPath();
      ctx.fill("#93c5fd"); ctx.rr(bx2 + bw2 * .25, wy, std::max(bh2, bw2 * .5 * w), bh2, bh2 / 2); ctx.fillPath(); ctx.font(.0216 * U); ctx.textMid(); ctx.fill("#fff"); ctx.fillText("POWER PASS", W / 2, wy + bh2 / 2 + .5); } }
  if (SK->phase == PH_FACEOFF) { Faceoff &F = SK->fo; Skater *c0 = nullptr; for (Skater *q : T0.on) if (q->role == R_C) { c0 = q; break; } bool mine = c0 == SK->user && !g_autoplay;
    double ty = H - .2 * U; std::string msg = mine ? (F.t < F.show ? "FACE OFF - GET READY" : "PRESS X WHEN THE GREEN RING HITS THE BLUE RING") : "FACE OFF";
    cached(Key("skfo") << msg << W << H, [&] { ctx.textMid(); ctx.font(.032 * U); ctx.fill(rgba(8, 12, 24, .75));
      double tw2 = ctx.measure(msg) + .04 * U; ctx.rr(W / 2 - tw2 / 2, ty - .03 * U, tw2, .06 * U, .03 * U); ctx.fillPath(); ctx.fill(mine ? "#ffd54a" : "#fff"); ctx.fillText(msg, W / 2, ty); }); }
  // BE A PRO: AROUND THE LEAGUE - the rest of your league's games tonight, live. Slides up along the bottom as each period
  // starts, scrolls through every game once, then drops out of sight until the next period (replaces the old control hints)
  if (::mode == "pro" && SK->phase != PH_PREVIEW && SK->phase != PH_INTRO) {
    double f = SK->per <= 3 ? (SK->per - 1 + (SK_PER - SK->clock) / SK_PER) / 3 : 1 + (60 - SK->clock) / 60 * .05;
    static std::vector<std::string> segs; static int segsFrame = -99; static double segW[64]; static double totW = 0; static int nSeg = 0;
    double t = SK->tick.t, bh = .05 * U, sp = .24 * U, lab = .3 * U, gap = .06 * U;
    if (t < 60 && proTonight(f, segs)) {
      ctx.font(.024 * U); totW = 0; nSeg = (int)std::min<size_t>(segs.size(), 64); for (int i = 0; i < nSeg; i++) { segW[i] = ctx.measure(segs[(size_t)i]); totW += segW[i] + gap; }
      double dur = .5 + (W - lab + totW) / sp + .5;
      if (t < dur) {
        double kin = clamp(t / .45, 0, 1), kout = clamp((dur - t) / .45, 0, 1), k = std::min(kin, kout); k = k * k * (3 - 2 * k);
        double y = H - bh * k; ctx.fill(rgba(8, 12, 24, .86)); ctx.fillRect(0, y, W, bh); ctx.fill(hex("#38bdf8")); ctx.fillRect(0, y, W, std::max(1.0, .004 * U));
        double x = W + .01 * U - std::max(0.0, t - .5) * sp, cy = y + bh / 2 + .5;
        for (int i = 0; i < nSeg; i++) { if (x + segW[i] > lab && x < W) { const std::string &str = segs[(size_t)i]; bool fin = str.find("FINAL") != std::string::npos;
            ctx.save(); ctx.translate(std::round(x), std::round(cy));
            cached(Key("tick") << str << U, [&] { ctx.textMid(AL_LEFT); ctx.font(.024 * U); ctx.fill(fin ? "#94a3b8" : "#fff"); ctx.fillText(str, 0, 0); });
            ctx.restore(); }
          x += segW[i] + gap;
          if (i + 1 < nSeg && x - gap / 2 > lab && x - gap / 2 < W) { ctx.fill(hex("#38bdf8")); ctx.fillRect(x - gap / 2 - .003 * U, cy - .003 * U, .006 * U, .006 * U); } }
        // the label, over the text as it scrolls in under it
        ctx.fill(hex("#0b1a33")); ctx.fillRect(0, y, lab, bh); ctx.fill(hex("#38bdf8")); ctx.fillRect(0, y, lab, std::max(1.0, .004 * U)); ctx.fillRect(lab - .004 * U, y, .004 * U, bh);
        cached(Key("ticklab") << U << (int)std::round(y), [&] { ctx.textMid(); ctx.fill("#38bdf8"); ctx.fitPx("AROUND THE LEAGUE", .02 * U, lab - .03 * U); ctx.fillText("AROUND THE LEAGUE", lab / 2, cy); });
      } }
    (void)segsFrame; }
  // the line that just came out
  if (SK->lineNote.t > 0) { auto &L = T0.lines[SK->lineNote.li]; double w = .27 * U, h = .045 * U + L.size() * .032 * U, x = W - w - .02 * U, y = H * .36;
    ctx.alpha(std::min(1.0, SK->lineNote.t * 2)); ctx.fill(rgba(8, 12, 24, .82)); ctx.rr(x, y, w, h, .012 * U); ctx.fillPath(); ctx.fill(hex("#f26b5b")); ctx.fillRect(x, y, .008 * U, h);
    tx("LINE " + istr(SK->lineNote.li + 1) + " OUT", x + .02 * U, y + .022 * U, .019, hex("#fff"));
    for (size_t i = 0; i < L.size(); i++) { TXL = x; TXR = x + w - .01 * U; tx(upper(L[i]->nm), x + .02 * U, y + .05 * U + i * .032 * U, .017, hex("#cbd5e1")); TXL = 0; TXR = 1e4; }
    ctx.alpha(1); }
  // event feed: newest at the bottom, older ones stacked above
  for (size_t i = 0; i < feed.size(); i++) { Feed &f = feed[i]; double a = f.t / 2.6, ty = H * .5 - (feed.size() - 1 - i) * .04 * U - a * .03 * U;
    f.y = f.y < 0 ? ty : f.y + (ty - f.y) * .3; double al = a < .15 ? a / .15 : a > .7 ? (1 - a) / .3 : 1;
    ctx.alpha(std::ceil(clamp(al, 0, 1) * 5) / 5); ctx.save(); ctx.translate(W - 10, std::round(f.y));
    cached(Key("skfd") << f.txt << f.col << U, [&] { ctx.textMid(AL_RIGHT); ctx.font(.028 * U); ctx.lineWidth(.007 * U); ctx.stroke(rgba(0, 0, 0, .7)); ctx.strokeText(f.txt, 0, 0); ctx.fill(f.col); ctx.fillText(f.txt, 0, 0); });
    ctx.restore(); }
  ctx.alpha(1);
  // skipping the intro: the cut to the opening faceoff (fade to black, then back in with everybody in place)
  { double a = SK->skipT > 0 ? 1 - SK->skipT / .22 : SK->fadeIn > 0 ? SK->fadeIn / .4 : 0;
    if (a > 0) { a = clamp(a, 0, 1); a = a * a * (3 - 2 * a); ctx.fill(rgba(4, 7, 14, a)); ctx.fillRect(0, 0, W, H); } }
}

// ---------------------------------------------------------------- the matchup screen
void skDrawPreview() {
  { extern bool g_view3d; if (g_guiOn && g_view3d) { J o = J::obj(); o["ph"] = (int)SK->phase; o["mode"] = ::mode; hudPreview(o); g_hudJson = o.dump(); ctx.fill("#060a16"); ctx.fillRect(0, 0, W, H); return; } }   // (the Godot app: its own matchup screen)
  { extern bool g_view3d; if (!g_view3d && !SK->T[0].on.empty()) skWarm(skLayout(), 4); }
  double t = SK->pv.t; auto e = [](double k) { return 1 - std::pow(1 - clamp(k, 0, 1), 3); }; double m = .03 * U;
  ctx.fill("#060a16"); ctx.fillRect(0, 0, W, H);
  Col ACC = hex("#f26b5b");
  tx("TONIGHT'S MATCHUP", W / 2, safeTop + .045 * U, .028, ACC, AL_CENTER); tx(SK->ut ? utPreviewSub() : std::string("QUICK PLAY"), W / 2, safeTop + .085 * U, .02, hex("#94a3b8"), AL_CENTER);
  double pw = (W - 2 * m - .12 * U) / 2, rh = std::min(.085 * U, (H - safeTop - .5 * U) / 4), ph = .29 * U + 4 * rh, top = std::max(safeTop + .12 * U, (H - ph) / 2);
  for (int i = 0; i < 2; i++) { PvTeam &o = SK->pv.T[i];
    double sl = (1 - e(t / .4)) * W * .5 * (i ? 1 : -1), x0 = m + i * (pw + .12 * U) + sl;
    ctx.fill(rgba(15, 23, 42, .95)); ctx.fillRect(x0, top, pw, ph);
    ctx.fill(o.col); ctx.fillRect(x0, top, pw, .15 * U); ctx.fill(o.stripe); ctx.fillRect(x0, top + .15 * U, pw, .006 * U);
    { const Team &T = SK->T[i]; drawEmblem(T.ab.empty() ? T.name : T.ab, x0 + pw - .085 * U, top + .075 * U, .062 * U, T.col, T.stripe, 1); }
    TXL = x0; TXR = x0 + pw - .17 * U;
    bool lt = lum(o.col) > .6; Col hc = lt ? hex("#0f172a") : hex("#fff");
    tx(i == SK->homeTi ? "HOME" : "ROAD", x0 + pw - .17 * U, top + .115 * U, .02, hc, AL_RIGHT, true);
    tx(upper(o.name), x0 + .025 * U, top + .06 * U, .045, lt ? hex("#0f172a") : (lum(o.stripe) > .25 ? o.stripe : hex("#fff")), AL_LEFT, true);
    tx(o.recL + "  " + o.rec, x0 + .025 * U, top + .115 * U, .024, hc);
    tx("STARTING LINEUP", x0 + .025 * U, top + .2 * U, .019, hex("#94a3b8"));
    for (size_t k = 0; k < o.sk.size(); k++) { auto &q = o.sk[k]; double y = top + .26 * U + k * rh + rh / 2 - .03 * U;
      ctx.fill(k % 2 ? rgba(30, 41, 59, .5) : rgba(30, 41, 59, .85)); ctx.fillRect(x0 + .015 * U, y - rh * .45, pw - .03 * U, rh * .9);
      tx(q.pos, x0 + .03 * U, y, .02, hex("#7aa7ff")); TXR = x0 + pw * .7; tx(upper(q.nm), x0 + .1 * U, y, .024, hex("#fff")); TXR = x0 + pw - .02 * U;
      for (size_t j = 0; j < q.pk.size(); j++) pkBadge(q.pk[j].id, q.pk[j].t, x0 + pw * .72 + .016 * U + j * .016 * U * 2.6, y, .016 * U);
      tx(istr(q.g) + " G", x0 + pw - .03 * U, y, .024, hex("#fbbf24"), AL_RIGHT); }
    if (o.hasG) { double y = top + .26 * U + 3 * rh + rh / 2 - .03 * U; ctx.fill(rgba(30, 41, 59, .85)); ctx.fillRect(x0 + .015 * U, y - rh * .45, pw - .03 * U, rh * .9);
      tx("G", x0 + .03 * U, y, .02, hex("#93c5fd")); TXR = x0 + pw * .5; tx(upper(o.gk.nm), x0 + .1 * U, y, .024, hex("#fff")); TXR = x0 + pw - .02 * U;
      for (size_t j = 0; j < o.gk.pk.size(); j++) pkBadge(o.gk.pk[j].id, o.gk.pk[j].t, x0 + pw * .52 + .016 * U + j * .016 * U * 2.6, y, .016 * U);
      tx(o.gsv + "  |  " + o.gsub, x0 + pw - .03 * U, y, .021, hex("#7CFC9A"), AL_RIGHT); }
    TXL = 0; TXR = 1e4;
  }
  ctx.alpha(e((t - .25) / .3)); tx("VS", W / 2, top + ph * .45, .06, hex("#fff"), AL_CENTER, true); ctx.alpha(1);
  if (t > .7) tx("X: CONTINUE", W / 2, H - .05 * U, .022, hex("#94a3b8"), AL_CENTER);
}

// ---------------------------------------------------------------- the Godot app's HUD (CHL2026-Godot scripts/gui/hud.gd)
// The same HUD as words and numbers, each frame: the Godot app draws it in its own style. Colours as "#rrggbb".
std::string colHex(Col c) { char b[10]; snprintf(b, sizeof b, "#%02x%02x%02x", (int)clamp(c.r, 0, 255), (int)clamp(c.g, 0, 255), (int)clamp(c.b, 0, 255)); return b; }
void hudGui(J &o) {
  Team &T0 = SK->T[0], &T1 = SK->T[1];
  int tl = (int)std::ceil(SK->clock); std::string pl = SK->per > 3 ? "OT" : SK->per == 1 ? "1ST" : SK->per == 2 ? "2ND" : "3RD";
  o["ph"] = (int)SK->phase; o["paused"] = paused; o["mode"] = ::mode;
  if (SK->drill) o["drill"] = true;
  else { J &B = o["bug"]; B["per"] = pl; B["clk"] = fmt("%d:%02d", tl / 60, tl % 60); B["home"] = SK->homeTi;
    J &tt = B["t"]; tt = J::arr();
    for (int ti = 0; ti < 2; ti++) { const Team &T = SK->T[ti], &O = SK->T[1 - ti]; J e = J::obj(); e["ab"] = T.ab.size() == 3 ? T.ab : abbr(T.name); e["nm"] = upper(T.name);
      e["c"] = colHex(T.col); e["s"] = colHex(T.stripe); e["sc"] = T.score; e["sog"] = T.sog; e["sv"] = svp(O.sog - O.score, O.sog); tt.push(e); }
    B["me"] = fmt("G %d   A %d   SOG %d   HITS %d", SK->me.g, SK->me.a, SK->me.sog, SK->me.hits); }
  if (SK->banner.t > 0) { J &b = o["ban"]; b["t"] = SK->banner.txt; b["c"] = colHex(SK->banner.col); b["s"] = SK->banner.sub; b["a"] = std::min(1.0, SK->banner.t * 2); b["goal"] = SK->phase == PH_GOAL; }
  { auto &b0 = T0.box, &b1 = T1.box; const Box *inBox = nullptr; for (auto &b : b0) if (b.p == SK->user) inBox = &b;
    std::string txt; std::string col = "#ffffff"; double left = 0;
    if (inBox) { txt = inBox->ob ? "OVER THE BOARDS" : "YOU ARE IN THE BOX"; left = inBox->t; col = "#ffb300"; if (skProBench()) o["boxSim"] = true; }
    else if (b1.size() > b0.size()) { bool ko = false; for (auto &b : b1) if (b.ko) ko = true; txt = ko ? "3 ON 2" : "POWER PLAY"; left = b1[0].t; col = "#7CFC9A"; }
    else if (b0.size() > b1.size()) { bool ko = false; for (auto &b : b0) if (b.ob) ko = true; txt = ko ? "MAN DOWN" : "PENALTY KILL"; left = b0[0].t; col = "#ff7a7a"; }
    if (!txt.empty()) { J &p = o["pp"]; p["t"] = txt; p["c"] = col; p["s"] = (int)std::ceil(left); p["f"] = clamp(left / 120, 0, 1); } }
  // the arm's up: a delayed penalty (on whom), a delayed offside (whose men have to tag up)
  if (SK->dPen.on || SK->dOff.on) { J &q = o["dl"]; const bool pen = SK->dPen.on; const int t = pen ? SK->dPen.team : SK->dOff.team;
    q["t"] = pen ? "DELAYED PENALTY" : "DELAYED OFFSIDE"; q["w"] = upper(SK->T[t].ab.size() == 3 ? SK->T[t].ab : abbr(SK->T[t].name)); q["c"] = pen ? "#facc15" : "#93c5fd"; q["k"] = pen ? SK->dPen.kind : std::string("TAG UP"); }
  { Skater *me = SK->user; double f = me->st / 100;
    if (SK->uBench) { J &u = o["ub"]; u["li"] = SK->T[0].li + 1; u["f"] = clamp(f, 0, 1); }
    else { J &s = o["st"]; s["f"] = clamp(f, 0, 1); s["c"] = me->tired ? "#ff5252" : me->sprint ? "#ff9800" : f < .25 ? "#ff5252" : "#38bdf8";
      s["l"] = SK->benchRun ? "HEADING TO THE BENCH  (D-PAD RIGHT: STAY ON)" : skBenchOpen() ? "EXHAUSTED - D-PAD RIGHT: LINE CHANGE" : me->tired ? "EXHAUSTED - RECOVERING" : me->sprint ? "SPRINTING" : f < .12 ? "GASSED - NO CHECKS" : (QO.shotB ? "STAMINA   HOLD A: SPRINT" : "STAMINA   R: SPRINT");
      if (skBenchOpen() && !SK->benchRun) s["lc"] = true; }
    if (!me->pks.empty()) { J &P = o["pk"]; P = J::arr();
      for (auto &e : me->pks) { const PerkDef &q = PERKS[e.id]; int left = pkLeftS(me, e.id); J k = J::obj(); k["ab"] = q.ab; k["c"] = q.col; k["tc"] = colHex(TIERC[e.t]);
        k["n"] = q.kind == PKK_PAS ? std::string("ON") : "x" + istr(left); k["out"] = q.kind == PKK_USE && left <= 0; P.push(k); } }
    if (SK->xh.on && SK->xh.t > .22 && SK->puck.owner == me) o["xh"] = std::min(1.0, (SK->xh.t - .22) / .4); }
  if (SK->phase == PH_FACEOFF) { Faceoff &F = SK->fo; Skater *c0 = nullptr; for (Skater *q : T0.on) if (q->role == R_C) { c0 = q; break; } bool mine = c0 == SK->user && !g_autoplay;
    J &f = o["fo"]; f["t"] = mine ? (F.t < F.show ? "FACE OFF - GET READY" : "PRESS A WHEN THE GREEN RING HITS THE BLUE RING") : "FACE OFF"; f["mine"] = mine; }
  if (::mode == "pro" && SK->phase != PH_PREVIEW && SK->phase != PH_INTRO && SK->tick.t < 60) {
    double f = SK->per <= 3 ? (SK->per - 1 + (SK_PER - SK->clock) / SK_PER) / 3 : 1 + (60 - SK->clock) / 60 * .05;
    std::vector<std::string> segs; if (proTonight(f, segs)) { J &t = o["tk"]; t["t"] = SK->tick.t; J &S = t["segs"]; S = J::arr(); for (auto &s : segs) S.push(s); } }
  if (SK->lineNote.t > 0) { auto &L = T0.lines[SK->lineNote.li]; J &n = o["ln"]; n["li"] = SK->lineNote.li + 1; n["a"] = std::min(1.0, SK->lineNote.t * 2); J &N = n["nm"]; N = J::arr(); for (auto *q : L) N.push(upper(q->nm)); }
  if (!feed.empty()) { J &F = o["feed"]; F = J::arr(); for (Feed &f : feed) { J e = J::obj(); e["t"] = f.txt; e["c"] = colHex(f.col); e["k"] = f.t / 2.6; F.push(e); } }
  { double a = SK->skipT > 0 ? 1 - SK->skipT / .22 : SK->fadeIn > 0 ? SK->fadeIn / .4 : 0; if (a > 0) o["fade"] = clamp(a, 0, 1); }
  if (SK->phase == PH_GOAL) { J &g = o["goal"]; g["c"] = colHex(SK->gcol);
    if (SK->hasCel) { Team &T = SK->T[SK->cel.team]; double t = SK->cel.t; g["t"] = t; g["a"] = clamp(std::min(t / .3, (3 - t) / .5), 0, 1); g["c1"] = colHex(T.col); g["c2"] = colHex(T.stripe); } }
}
// the matchup screen before the opening skate
void hudPreview(J &o) {
  J &p = o["pv"]; p["t"] = SK->pv.t; p["sub"] = SK->ut ? utPreviewSub() : std::string("QUICK PLAY"); p["home"] = SK->homeTi;
  J &T = p["teams"]; T = J::arr();
  for (int i = 0; i < 2; i++) { const PvTeam &q = SK->pv.T[i]; const Team &tm = SK->T[i]; J e = J::obj(); e["nm"] = upper(q.name); e["rec"] = q.rec; e["recL"] = q.recL; e["c"] = colHex(q.col); e["s"] = colHex(q.stripe);
    e["ab"] = tm.ab.size() == 3 ? tm.ab : abbr(tm.name);
    auto pks = [](const std::vector<PerkE> &v) { J a = J::arr(); for (auto &k : v) { J x = J::obj(); x["ab"] = PERKS[k.id].ab; x["c"] = PERKS[k.id].col; x["tc"] = colHex(TIERC[k.t]); a.push(x); } return a; };
    J &R = e["sk"]; R = J::arr(); for (auto &r : q.sk) { J x = J::obj(); x["pos"] = r.pos; x["nm"] = upper(r.nm); x["g"] = r.g; x["pk"] = pks(r.pk); R.push(x); }
    if (q.hasG) { J &g = e["gk"]; g["nm"] = upper(q.gk.nm); g["sv"] = q.gsv; g["sub"] = q.gsub; g["pk"] = pks(q.gk.pk); }
    T.push(e); }
}
