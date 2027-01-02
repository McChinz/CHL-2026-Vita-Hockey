// CHL 2026 native - forward game engine, part 2: your controls (pad + touch), the CPU skaters, the goalies,
// the main update, the puck, goals, whistles, line changes and the end of the game. Ported from the web build.
#include "game.h"
#include "sk_int.h"
#include "pro.h"

bool g_autoplay = false;

// ---------------------------------------------------------------- touch: on the ice it only skips the matchup card (the pad does everything else)
void skTouchFrame() {
  static Touch prev; const Touch &T = g_touch;
  for (int i = 0; i < T.n; i++) { bool was = false; for (int j = 0; j < prev.n; j++) if (prev.p[j].id == T.p[i].id) was = true; if (!was && SK->phase == PH_PREVIEW) SK->tap = true; }
  prev = T;
}
bool skTouchOn(int, double &, double &, double &, double &) { return false; }

// ---------------------------------------------------------------- the L passes: who is under which button
// SQUARE = your left winger, TRIANGLE = the center, CIRCLE = your right winger (by where they line up);
// whoever is left over (an extra attacker, a man who swapped spots) takes a free button
Skater *skMateFor(int btn) {
  if (!SK || !SK->user) return nullptr; Team &T = SK->T[SK->user->team];
  Skater *m[3] = {nullptr, nullptr, nullptr}; std::vector<Skater *> rest;
  for (Skater *q : T.on) { if (q == SK->user) continue; int k = q->role == R_LW ? 0 : q->role == R_C ? 1 : q->role == R_RW ? 2 : -1; if (k >= 0 && !m[k]) m[k] = q; else rest.push_back(q); }
  for (Skater *q : rest) for (int k : {1, 0, 2}) if (!m[k]) { m[k] = q; break; }
  return btn >= 0 && btn < 3 ? m[btn] : nullptr;
}
// a quick full turn of the left stick: the spin-o-rama
static bool skStick360(double lx, double ly) {
  static double last = 0, acc = 0, t0 = 0; static bool on = false;
  double m = hyp(lx, ly), t = now() / 1000;
  if (m < .6) { on = false; acc = 0; return false; }
  double a = std::atan2(ly, lx);
  if (!on) { on = true; last = a; acc = 0; t0 = t; return false; }
  double d = wrapA(a - last); last = a;
  if (acc * d < 0) { acc = 0; t0 = t; }            // changed direction: start over
  acc += d;
  if (t - t0 > .6) { acc = d; t0 = t; }             // too slow: only quick turns count
  if (std::fabs(acc) >= PI * 1.8) { acc = 0; t0 = t; return true; }
  return false;
}
Input skInput() {
  Input I; const Pad &pad = g_pad; uint32_t press = g_press;
  auto toW = [](double sx, double sy, double &wx, double &wy) { wx = -sy; wy = sx; };   // screen up = up the ice
  auto n = [](int v) { return (v - 128) / 127.0; };
  double lx = n(pad.lx), ly = n(pad.ly), rx = n(pad.rx), ry = n(pad.ry);
  if (hyp(lx, ly) > .18) toW(lx, ly, I.mx, I.my);
  if (hyp(rx, ry) > .2) { toW(rx, ry, I.ax, I.ay); I.am = hyp(rx, ry); }
  I.rsx = rx; I.rsy = ry; I.rsm = hyp(rx, ry); I.rb = pad.btn & B_R; I.lb = pad.btn & B_L;
  bool mine = SK->user && SK->puck.owner == SK->user;
  I.lHold = (pad.btn & B_L) && mine;
  if (!mine && (press & B_SQUARE)) I.block = true;   // SQUARE without the puck: drop to block the shot
  if (I.lHold) {
    // L held with the puck: the face buttons pick who gets the pass (and do nothing else)
    if (press & B_SQUARE) I.lpass = 0; else if (press & B_TRIANGLE) I.lpass = 1; else if (press & B_CIRCLE) I.lpass = 2;
  } else {
    if (press & B_TRIANGLE) I.tri = true;
    if (press & B_CIRCLE) I.check = true;
    if (pad.btn & B_SQUARE) I.dk = true;
    if (press & B_SQUARE) I.dkP = true;
  }
  if (press & B_CROSS) I.pass = true;
  if (pad.btn & B_CROSS) I.xdown = true;
  if (pad.btn & B_R) { if (QO.shotB) { if (mine) I.rDown = true; } else I.sprint = true; }
  if (QO.shotB) {   // type B: R is the shot, so X does double duty all the time: tap = pass / call / poke, hold = sprint
    static double x0 = -1; double nowMs = g_nowMs; I.pass = false; I.xdown = false;   // (timed in real ms: same feel at 30 or 60 FPS)
    if (pad.btn & B_CROSS) { if (x0 < 0) x0 = nowMs; if (nowMs - x0 > 180) I.sprint = true; }
    else { if (x0 >= 0 && nowMs - x0 <= 180) I.pass = true; x0 = -1; } }
  if (skStick360(lx, ly)) I.spin = true;
  if (SK->tap) { I.pass = true; SK->tap = false; }
  return I;
}
// teammates call for the puck when they have the better look: an open net, or a clear shot that beats yours
void skCallsUpdate(double dt) {
  Skater *u = SK ? SK->user : nullptr; bool live = u && SK->phase == PH_PLAY && SK->puck.owner == u && onTeam(0, u);
  for (Skater *q : SK->T[0].on) {
    if (q == u) continue;
    bool want = false;
    if (live && skInZone(q) && !q->stun && !(q->block > 0)) {
      double mq = skShotQ(0, q->x, q->y), uq = skShotQ(0, u->x, u->y), lane = skLaneOpen(u->x, u->y, q->x, q->y, 0);
      bool en = SK->T[1].g.out;
      want = lane > 2.5 && ((en && mq > .25) || mq > .42 || (mq > .28 && mq > uq + .08));
    }
    if (want) q->call = std::max(q->call, .7); else q->call = std::max(0.0, q->call - dt);
  }
}

// ---------------------------------------------------------------- the goalies
static double skQ(double v) { return clamp((v - 50) / 49, 0, 1); }   // a 50-99 rating as 0..1
Pose poseOf(const char *s) { std::string q = s; return q == "lo" ? GP_LO : q == "kick" ? GP_KICK : q == "hi" ? GP_HI : q == "body" ? GP_BODY : q == "dive" ? GP_DIVE : q == "poke" ? GP_POKE : q == "cover" ? GP_COVER : q == "look" ? GP_LOOK : GP_NONE; }
void skGoalieAnimStart(Goalie &g, Pose pose, double side, double hold) {
  if (g.hasAn && g.an.p == pose && g.an.s == side && g.an.t < g.an.i + g.an.h) return;
  const bool big = pose == GP_DIVE || pose == GP_STACK;   // (throwing himself across: slower to get there, slower back up)
  g.hasAn = true; g.an = GAnim(); g.an.p = pose; g.an.s = side ? side : 1; g.an.t = 0; g.an.i = big ? .14 : .09;
  g.an.h = hold > 0 ? hold : (big ? .4 : .38); g.an.o = big ? .35 : .22;
}
// the save animation reaches for where the puck will be: lateral offset from the goalie and the shot's height
// (the spot is kept on the ice, not relative to him: he keeps sliding while the puck comes, and the glove goes to the spot)
// his agility for MOVING (skating the crease, pushes, reach across, reactions): his rating, plus his size - each inch
// under 6'2" makes him a little quicker, each inch over a little slower (the big ones fill more net by just standing there)
// HIS FEET AND EYES, curved: from 50 to 75 he gets a little quicker and sharper, from 75 up a lot - the gap between a
// good goalie and a great one is as big as the gap between a poor one and a good one
static inline double gCurve(double v) {
#ifdef HOST_BUILD
  static const double CE = getenv("CHL_GCE") ? atof(getenv("CHL_GCE")) : 1.6;   // (tests: tuning)
#else
  const double CE = 1.6;
#endif
  return v <= 50 ? v : 50 + 49 * std::pow(std::min(1.0, (v - 50) / 49), CE) + std::max(0.0, v - 99); }
// how eager he is to drop into his butterfly (1: a 50 goalie, down early and often; 0: a 95, patient on his feet)
double goalieEager(const Goalie &g) { return 1 - clamp((g.gs.ovr - 50) / 45, 0, 1); }
static inline double gAg(const Goalie &g) { return gCurve(g.gs.agi) + (74 - g.ht) * 2.7; }
static inline double gRd(const Goalie &g) { return gCurve(g.gs.rd); }
static void skGoalieAim(Goalie &g, double off, double hh) { g.aimY = off; g.aimWY = g.y + off; g.aimZ = (clamp(hh, 0, 1.3) * PZ * .94 + .1) * 1.7; g.aimT = SK->gt; }
void skGoalieReact(Goalie &g, double px, double py, double pvx, double pvy, double h) {
  if (g.out || g.user) return;
  double d = tdir(g.team), vx = pvx * -d; if (vx <= 5) return;
  double tt = std::max(.02, ((px - g.x) * d) / vx), yAt = py + pvy * tt, off = yAt - g.y;
  if (std::fabs(yAt - RK.cy) > RK.post + 3.5) { if (rnd() < .5) { g.hasRq = true; g.rq = {std::min(.12, tt * .5), GP_LOOK, off > 0 ? 1.0 : -1.0}; } return; }
  // he's turned square to the shooter, so which side of HIM the shot is on is measured across his own body (where the
  // puck's path crosses the plane he faces), not straight across the rink
  { double fa = (g.team == 0 ? 0 : PI) + g.face, Fx = std::cos(fa), Fy = std::sin(fa), rx = px - g.x, ry = py - g.y, vF = pvx * Fx + pvy * Fy;
    if (vF < -1) { double t = -(rx * Fx + ry * Fy) / vF; off = ((rx + pvx * t) * -Fy + (ry + pvy * t) * Fx) * d; } }
  // THE READ. Which save this shot asks for: high or low (by its height) on his glove side, his blocker side, or into
  // his body. That save's rating (glove high / glove low / blocker high / blocker low / chest / pads), with his
  // reflexes, fatigue, the shot's speed and the usual perks, decides whether he reads it. A read shot gets the glove,
  // blocker or pad right where it's going; a misread puts it somewhere else (short of it, the wrong height, or late).
  // Then the puck is a real object: it goes in only if it actually finds a hole in him (skGoalieSave).
  Puck &P = SK->puck; const Shot *S = P.hasShot ? &P.shot : nullptr; const GS &gs = g.gs;
  bool high = h >= .5, gSide = g.team == 0 ? off < 0 : off > 0, centre = std::fabs(off) < .8;
  int zone = centre ? (high ? 1 : 0) : gSide ? (high ? 2 : 4) : (high ? 3 : 5);   // 0 pads / five-hole, 1 chest, 2 glove high, 3 blocker high, 4 glove low, 5 blocker low
  double st = zone == 0 ? gs.pad : zone == 1 ? gs.chs : zone == 2 ? gs.gh : zone == 3 ? gs.bh : zone == 4 ? gs.gl : gs.bl;
  double spd = hyp(pvx, pvy), reach = (1.6 + ((gAg(g) - 50) / 49) * .6) * 1.65 * (g.broke ? .82 : 1);
  const SkD &D = SKD(); double gk = g.team == 1 ? D.gk : -D.gk * .5, sq = clamp(1 - std::fabs(off) / reach, 0, 1);
  static const double RS4[4] = {1, .6, .3, 0}, IM[4] = {1, .8, .65, .5}, SP4[4] = {0, .03, .05, .08}, PL4[4] = {0, .02, .035, .05}, FL4[4] = {0, .03, .045, .06};
  double fat = (1 - g.ast / 100) * .16, quick = SK->gt - g.lastSv < 1.3 ? (1 - (gs.rec - 50) / 49) * .12 * RS4[pkTg(&g, PK_RESET)] : 0;
  g.faced++; g.ast = std::max(0.0, g.ast - (11.5 - (gs.sta - 50) / 49 * 3.5) * IM[pkTg(&g, PK_IRONMAN)]);
  // HOT GOALIES: tonight's form plus the confidence he's built: a hot goalie reads almost everything, reacts sooner and
  // holds his angle; a cold one is a step behind
  double hotK = clamp(g.form + g.conf, -1, 1.3);
  // HOW GOOD HE IS AGAINST HOW GOOD THE SHOOTER IS. Against league-average shooters (63) a 50 goalie stops about
  // .790, a 75 about .860, a 95 about .940; against shooters as good as he is, any goalie is back near .820-.850 (a
  // 50 against AHL plumbers looks like a star; a 95 against snipers has to earn it). The read itself is level until
  // he's clearly the better of the two (10+ points), then climbs steeply - his own body, feet and eyes (a weak
  // goalie is slow to the puck, off his angle, his misses wide open) and the shooter's own aim and release (a sniper
  // picks the corner, a plumber hits the logo) do the rest. Form, confidence and the shot itself still move every save
#ifdef HOST_BUILD
  static const double PSB = getenv("CHL_PSB") ? atof(getenv("CHL_PSB")) : .47;   // (tests: tuning)
#else
  const double PSB = .47;
#endif
#ifdef HOST_BUILD
  auto ev = [](const char *k, double v) { const char *e = getenv(k); return e ? atof(e) : v; };
  static const double PSW = ev("CHL_PSW", 0), PSC = ev("CHL_PSC", 2.05), PD0 = ev("CHL_PD0", 10), KS = ev("CHL_KS", 1.2), WWK = ev("CHL_WWK", .5), PSF = ev("CHL_PSF", .05), PAG = ev("CHL_PAG", 0);   // (tests: tuning)
#else
  const double PSW = 0, PSC = 2.05, PD0 = 10, KS = 1.2, WWK = .5, PSF = .05, PAG = 0;
#endif
  const double PLT = 72;
  // THE SHOOTER: his shooting for this kind of shot (aim and release), on the card scale. The read is goalie against
  // shooter: a sniper's release is quicker and his aim truer than a grinder's, so the same goalie reads less of it.
  // DM: that save's rating against his shooting (0: an even match; a 63 is a league-average shooter). An elite goalie
  // against ordinary shooters reads nearly everything; against shooters as good as he is, he has to earn every save
  double shk = 63;
  if (S && S->by) { const Attr &A = S->by->at; const double a = S->kind == SH_SLAP ? A.lacc * .5 + A.spow * .5 : S->kind == SH_BACK ? A.bha * .6 + A.bhp * .4 : A.wacc * .6 + A.wpow * .4;
    shk = 50 + (a - 3.5) / 6.5 * 49; }
  const double DM = st - (63 + (shk - 63) * KS), DMp = std::max(0.0, DM - PD0) / 49;
  const double PSL = 0;   // (a weak goalie now pays mostly through his slow eyes and feet - see skGoalie - not a flat misread penalty)
  double ps = clamp(PSB + (hotK > 0 ? .24 : .18) * hotK - std::max(0.0, PLT - st) * PSL + (SK->T[g.team].score < SK->T[1 - g.team].score - 1 ? .035 * skTilt(g.team) : 0) - fat - quick - (g.broke ? .1 : 0)
    + std::min(0.0, DM) / 49 * PSW + DMp * DMp * PSC + ((gs.agi - 50) / 49) * PAG - (std::min(spd, S && S->otk ? 140.0 : 999.0) - 75) / 230 + gk + sq * .14 + (zone == 1 ? SP4[pkTg(&g, PK_STPAUL)] : 0) + (zone == 0 ? PL4[pkTg(&g, PK_PADLOCK)] : 0)
    - (S && S->flk ? FL4[S->flk] : 0) - (S && (S->tip || S->defl) ? .15 : 0) - (S && S->dk ? .04 + (S->by ? S->by->at.hand : 5) * .004 : 0)
    - (S && S->t < .35 && P.lastPasser && now() - P.passT < 900 ? .06 : 0) - (S && S->one ? .04 : 0) - (S && S->dk && S->by ? (S->by->at.deke - 5) * .008 : 0), PSF, .97);
  // distance: from out there he sees it all the way (and he's out at the top of his crease); in tight he has no time
  ps = clamp(ps + clamp(((px - g.x) * d - 22) * .007, -.1, .2), PSF, .97);
  // A SCREEN: a body between the shooter and him, close to him and right in the line of it - he loses the puck for a
  // moment (one of theirs standing in his eyes the most; one of his own as well, a little less)
  { double scr = 0; const double lx = g.x - px, ly = g.y - py, L = hyp(lx, ly);
    if (L > 8) for (Skater *q : skAll()) { if (S && q == S->by) continue; const double qx = q->x - px, qy = q->y - py, al = (qx * lx + qy * ly) / L, ac = std::fabs(-qx * ly + qy * lx) / L;
      const double toG = hyp(q->x - g.x, q->y - g.y); if (al < 3 || al > L - 2.5 || ac > 2.4 || toG > 16) continue;
      double w = (1 - ac / 2.4) * clamp((16 - toG) / 9, 0, 1) * (q->team == g.team ? .6 : 1); scr = std::max(scr, w); }
    if (scr > 0) { ps = clamp(ps - .16 * scr, PSF, .97); g_fs.screened++; } }
  Skater *shooter = S ? S->by : nullptr; if (shooter && shooter->user) ps = std::min(.97, ps + .03);
#ifdef HOST_BUILD
  static const double REB = getenv("CHL_REBP") ? atof(getenv("CHL_REBP")) : .5;   // (tests: tuning)
#else
  const double REB = .5;
#endif
  if (g.cd > SK->gt) ps *= 1 - (REB - .22 * clamp((gs.rec - 40) / 59, 0, 1)) * RS4[pkTg(&g, PK_RESET)];   // (still recovering from the last one: a second save is hard, not hopeless - he's quicker back on his feet now, but his read of the next one still lags)
  int pl = pkTg(&g, PK_PADLOCK);
  bool five = S && h < .25 && centre && shooter && shooter->user && !(pl && rnd() < (pl == 1 ? .5 : pl == 2 ? .75 : 1));
  if (five) ps = std::max(PSF, ps - .12);
  // DOWN ALREADY, AND IT'S GOING UPSTAIRS: on his knees when it's let go (he went down early - or he's still down from
  // the last one) he has to get the glove or blocker up from low, and the top corners are a long way from there. That's
  // what an early drop hands a shooter
#ifdef HOST_BUILD
  static const double DNH = getenv("CHL_DNH") ? atof(getenv("CHL_DNH")) : .3;   // (tests: tuning)
#else
  const double DNH = .3;
#endif
  const double dwn = std::max(clamp((g.dnK - .3) / .5, 0, 1), clamp((g.lowRaw - .55) / .35, 0, 1)), hiq = clamp((h - .5) / .35, 0, 1) * dwn;
  if (hiq > 0) ps = std::max(PSF, ps - DNH * hiq);
  double roll = rnd(); int fz = -1;
  if (roll >= ps) { int t; if ((zone == 2 || zone == 4) && (t = pkCanG(&g, PK_LEATHER)) && rnd() < (t == 1 ? .4 : t == 2 ? .55 : .7)) fz = PK_LEATHER; else if ((t = pkCanG(&g, PK_ROBBER)) && rnd() < (t == 1 ? .35 : t == 2 ? .5 : .65)) fz = PK_ROBBER; if (fz >= 0) { roll = 0; pkSpendG(&g, fz); } }
  bool read = roll < ps; g.read = read; g.psL = ps; g.rid = P.id; g.fz = fz; g.zone = zone; if (S && S->team != g.team) g_fs.zShot[zone]++;
#ifdef HOST_BUILD
  if (getenv("CHL_SVDBG")) fprintf(stderr, "READ %d zone %d ps %.2f dist %.0f on %d off %.2f h %.2f\n", (int)read, zone, ps, (px - g.x) * d, (int)(std::fabs(yAt - RK.cy) < RK.post - .25 && h < 1.0), off, h);
#endif
  // he meets the puck out in front of him (pads about a foot out, the glove and blocker further): aim where it will be there
  // (ice friction slows the puck - e^-.42t - so it gets there later, and lower, than distance / speed says)
  auto tArr = [&](double dx) { dx = std::max(0.0, dx); double q = 1 - .42 * dx / vx; return q > .05 ? -std::log(q) / .42 : dx / vx * 1.6; };
  double xr = 2.0, ttR = std::max(.02, tArr((px - g.x) * d - xr)), dR = (1 - std::exp(-.42 * ttR)) / .42, offR = py + pvy * dR - g.y;
  // (and where it crosses his reach plane is also measured across his own, turned body: the puck's path is straight,
  // so where it meets that plane doesn't depend on how fast it slows down)
  { double fa = (g.team == 0 ? 0 : PI) + g.face, Fx = std::cos(fa), Fy = std::sin(fa), rx = px - g.x, ry = py - g.y, vF = pvx * Fx + pvy * Fy;
    if (vF < -1) { double t = (xr - (rx * Fx + ry * Fy)) / vF; offR = ((rx + pvx * t) * -Fy + (ry + pvy * t) * Fx) * d; } }
  { double zR = P.bz + P.bvz * ttR - .5 * PG * ttR * ttR; if (P.bz > .1 || P.bvz > 0) h = clamp((std::max(0.0, zR) - .1) / (PZ * .94), 0, 1.3); }   // its height when it gets to him
  double ay = offR, ah = h, rt = clamp((.1 - ((gAg(g) - 50) / 49) * .06 + (g.broke ? .06 : 0)) * (1 - .25 * hotK), .02, .18) + .05 * hiq, lead = .55;   // (up from his knees: later)
  // HOW GOOD THAT PART OF HIS GAME IS (the glove high, the blocker low, the pads...: qz) shapes the save itself, not just
  // whether he reads it: a strong side is quick to the puck and dead on it, and even a misread there is a near thing; a
  // weak side gets there late, and a misread there leaves the hole wide open
#ifdef HOST_BUILD
  static const double QZE = getenv("CHL_QZE") ? atof(getenv("CHL_QZE")) : 2.5;   // (tests: tuning)
#else
  const double QZE = 2.5;
#endif
  const double qz = std::pow(skQ(st), QZE), wk = 1 - qz;   // (curved: a 75 is solid there, only an 85-90 plus is a real strength)
  g.mrT = read ? 0 : 1;
  if (read) { ay += rand(-.12, .12) * (.6 + .8 * wk); ah = clamp(ah + rand(-.05, .05) * (.6 + .8 * wk), 0, 1.3); }
  else if (centre && !high) { ah = rand(.6, .8); ay = offR + rand(-.25, .25); g.stkOff = SK->gt + 1.2; }   // he stays up, stick out of position: the five-hole is open
  else if (rnd() < WWK * std::min(1.0, std::exp(-DM / 40))) { g.mrT = 5; ay = -sgn(offR ? offR : 1) * rand(1.2, 2.4); g.stkOff = SK->gt + 1.2; }   // he guesses the wrong way (beaten clean: the more the shooter has on him, the likelier)
  else { double m = rnd();
    g.mrT = m < .5 ? 2 : m < .8 ? 3 : 4;
    if (m < .5) ay = offR - sgn(offR ? offR : 1) * (rand(1.0, 1.6) + 1.1 * wk);                                 // short of it: the gap is where the puck goes
    else if (m < .8) { const double hm = rand(.45, .65) * (.7 + .6 * wk); ah = high ? std::max(0.0, h - hm) : h + hm + .05; ay = offR - sgn(offR ? offR : 1) * rand(.3, .8) * (.7 + .6 * wk); }   // the wrong height
    else { rt += rand(.12, .25) * (.6 + .8 * wk); lead = .97; } }                                                // late
  // WHICH SAVE: wide of him with no time to get there - a desperation save: high, he dives at it (the glove or the
  // blocker out at full stretch); low, the two-pad stack (down on his side, feet first, pads one on the other) or, along
  // the ice and not so far, the paddle down across the crease. Low from out there and read clean: often a stick save on
  // his feet. Otherwise the butterfly (a pad kicked out for a wide one), the body, or the glove / blocker
  const bool late = std::fabs(ay) > reach * 1.25 && tt < .4;
#ifdef HOST_BUILD
  static const bool noStick = getenv("CHL_NOSTICK") != nullptr;   // (tests: no standing stick saves)
#else
  const bool noStick = false;
#endif
  Pose pose;
  static const bool oldBfS = getenv("CHL_OLDBF") != nullptr;   // (tests: the goalie as he was - more stick saves on his feet)
  if (fz == PK_ROBBER) pose = GP_DIVE;
  else if (late) pose = ah >= .55 ? GP_DIVE : (ah >= .2 || std::fabs(ay) > reach * 1.6) ? GP_STACK : GP_PADDLE;
  else if (ah < .4) pose = (!noStick && read && ah < .2 && (px - g.x) * d > 30 && std::fabs(offR) < .9 && spd < 92 && rnd() < (oldBfS ? .45 : .25)) ? GP_STICK : (std::fabs(ay) > 1.1 ? GP_KICK : GP_LO);
  else pose = std::fabs(ay) < .55 ? GP_BODY : GP_HI;
  // HE HOLDS HIS FEET: an NHL goalie doesn't drop (or throw the glove) the moment the shot's off - he stays up and set,
  // eyes on it, and moves into the save just in time for it to get there (a shot from far out: a long beat; in tight:
  // at once). Only a late read waits longer than that
  double rqt = std::min(rt, tt * lead);
#ifdef HOST_BUILD
  static const bool noLate = getenv("CHL_NOLATE") != nullptr;   // (tests: dropping as soon as he's read it)
#else
  const bool noLate = false;
#endif
  const double iT = (pose == GP_DIVE || pose == GP_STACK) ? .14 : .09;
  if (lead < .9 && !noLate) rqt = std::max(rqt, std::min(tt * .8, tt - iT - (.03 + .07 * qz)));   // (a strong side gives himself a beat to spare; a weak one cuts it fine)
  g.rqI = iT * (1.4 - .75 * qz);   // (and the save gets there that quickly: .065 s with an elite glove, .125 with a poor one)
  g.hasRq = true; g.rq = {rqt, pose, ay > 0 ? 1.0 : -1.0}; skGoalieAim(g, ay, ah);
  if (fz >= 0) { g.rq.t = std::min(g.rq.t, .03); if (fz == PK_ROBBER) { g.aimY = offR; g.aimWY = g.y + offR; } }
  g.rqH = std::max(.38, tt - g.rq.t + .25);   // hold the save until the puck has got there
}
static void skGoalieAnim(Goalie &g, double dt, Puck &P, double gx, double d) {
  if (g.hasRq) { g.rq.t -= dt; if (g.rq.t <= 0) { g.hasRq = false; skGoalieAnimStart(g, g.rq.p, g.rq.s, g.rq.p == GP_LOOK ? .2 : g.rqH); g.rqH = -1; if (g.rqI > 0 && g.rq.p != GP_LOOK) g.an.i = g.rqI; g.rqI = -1; } }
  if (g.hasAn) { g.an.t += dt; if (g.an.t > g.an.i + g.an.h + g.an.o) g.hasAn = false; }
  g.set = SK->phase == PH_PLAY && (P.x - gx) * d > 0 && (P.x - gx) * d < 70 ? 1 : 0;
  Skater *c = P.owner;
  // THE POKE CHECK: a man carrying it in on him gets the stick thrown at the puck - more often the closer he comes, and
  // right at the crease (or in it, off to the side) all the time
  if (c && c->team != g.team && !g.hasAn && !g.hasRq && SK->phase == PH_PLAY) {
    double dd = hyp(c->x - g.x, c->y - g.y), fx = (c->x - g.x) * d, rate = dd < 4.4 ? 4.5 : 2.4;
    if (dd < 6 && (fx > .5 || (dd < 4.4 && fx > -1)) && rnd() < dt * rate) { skGoalieAnimStart(g, GP_POKE, c->y > g.y ? 1 : -1, .18); g.pk = c; g.pkLoose = false; }
  }
  // a loose puck lying at his feet with one of theirs coming for it: he pokes it away to the corner first
  if (!c && !P.hasShot && !g.hasAn && !g.hasRq && SK->phase == PH_PLAY && hyp(P.vx, P.vy) < 12 && P.bz < .5 && SK->gt > g.cd) {
    double pd = hyp(P.x - g.x, P.y - g.y), fx = (P.x - g.x) * d; Skater *th = nullptr; double td = 1e9;
    for (Skater *q : SK->T[1 - g.team].on) { if (q->stun > 0) continue; double qd = hyp(q->x - P.x, q->y - P.y); if (qd < td) { td = qd; th = q; } }
    if (pd < 5 && fx > -1.5 && th && td < 9 && td > 1.6 && rnd() < dt * 5) { skGoalieAnimStart(g, GP_POKE, P.y > g.y ? 1 : -1, .16); g.pk = nullptr; g.pkLoose = true; } }
  if (g.hasAn && g.an.p == GP_POKE && g.pkLoose && g.an.t >= g.an.i && !g.an.done) { g.an.done = true; g.pkLoose = false;
    if (!P.owner && hyp(P.x - g.x, P.y - g.y) < 5.6) { const double side = P.y > RK.cy ? 1 : -1; P.vx = d * rand(14, 24); P.vy = side * rand(14, 24); P.last = nullptr; P.hasShot = false; P.passTo = nullptr; P.ice = -1; P.bvz = 0; g.fum = SK->gt + .4;
      sfx(S_SAVE, sndAt(g.x, g.y) * .35, 1.2); } }
  // THE SHOVE: one of theirs parked in his crease (or right on top of him at its edge) without the puck gets moved -
  // the blocker or the glove in his chest, a shove back out
  if (SK->phase == PH_PLAY && !g.hasAn && !g.hasRq && g.shoveCd <= 0 && !(g.spr > 0)) {
    double gx2 = defendX(g.team);
    for (Skater *q : SK->T[1 - g.team].on) { if (q == c || q->stun > 0) continue;
      double dd = hyp(q->x - g.x, q->y - g.y), fx = (q->x - gx2) * d, lat = std::fabs(q->y - RK.cy);
      bool inCrease = fx > -.5 && fx < RK.crD + .4 && lat < RK.post + .8;
      if ((inCrease && dd < 5.2) || dd < 3.9) { if (rnd() < dt * (inCrease ? 3.5 : 2.2)) {
        double ly = (q->y - g.y) * d; skGoalieAnimStart(g, GP_SHOVE, ly > 0 ? 1 : -1, .14); g.an.i = .12; g.an.o = .25; g.shv = q; } break; } } }
  if (g.shoveCd > 0) g.shoveCd -= dt;
  if (g.hasAn && g.an.p == GP_SHOVE && g.shv && g.an.t >= g.an.i && !g.an.done) { g.an.done = true; Skater *q = g.shv; g.shoveCd = rand(1.2, 2.2);
    double dx = q->x - g.x, dy = q->y - g.y, dd = hyp(dx, dy);
    if (dd < 5.6 && dd > .01) { const double str = rand(6, 9) * clamp(.8 + (g.ht - 70) * .03, .75, 1.25); double nx = dx / dd, ny = dy / dd;
      if ((q->x - g.x) * d < .5) { nx = nx * .5 + d * .5; double l = hyp(nx, ny); nx /= l; ny /= l; }   // (out of the crease, not further across it)
      q->vx += nx * str; q->vy += ny * str; q->hitT = SK->gt;
      sfx(S_HIT, sndAt(q->x, q->y) * .45, rand(1.05, 1.2));
      if (q->user) pushFeed("SHOVED OUT OF THE CREASE", "#ff7a7a"); } }
  if (g.hasAn && g.an.p == GP_POKE && g.pk && g.an.t >= g.an.i && !g.an.done) { g.an.done = true; Skater *c2 = g.pk; g.pk = nullptr;
    const double close = hyp(c2->x - g.x, c2->y - g.y) < 3.4 ? .1 : 0;   // (right on top of him: harder to keep it away from the stick)
    if (P.owner == c2 && hyp(c2->x - g.x, c2->y - g.y) < 4.6 && rnd() < clamp(.32 + close + ((gAg(g) - 50) / 49) * .15 - (c2->at.hand - 5) * .03, .12, .55) * (c2->user ? .6 : 1)) {
      skRelease(c2); c2->cool = .5; double a = std::atan2(P.y - g.y, (P.x - g.x)) + rand(-.6, .6); P.vx = std::fabs(std::cos(a)) * d * rand(22, 32); P.vy = std::sin(a) * rand(18, 28); P.last = c2; P.hasShot = false; P.passTo = nullptr; P.ice = -1;
      if (c2->user) pushFeed("POKED BY THE GOALIE", "#ff7a7a"); } }
}
static void skFreeze(Goalie &g);
static void skGoalieAim(Goalie &g, double off, double hh);
static void skCover(Goalie &g, int kind);
// THE SPRAWL. A rebound he can't control drops into the slot with a shooter coming: after a beat to see it (a slow
// reader takes longer) he throws himself flat toward where it's going, hands out front. Land on it and it's covered
// (a faceoff); miss it and he's lying out of position, the net open behind him, until he scrambles back up.
static void skSprawlGo(Goalie &g) {
  Puck &P = SK->puck; double d = tdir(g.team), gx = defendX(g.team);
  double t = .32, fx = P.owner ? P.x : P.x + P.vx * t * .8, fy = P.owner ? P.y : P.y + P.vy * t * .8;   // where it'll be as he gets there (he reads it again as he goes)
  double dx = fx - g.x, dy = fy - g.y, dist = std::max(.5, hyp(dx, dy)), agi = clamp((gAg(g) - 45) / 50, 0, 1), reach = 4.6 + 2.4 * agi, lungeT = .34 - .08 * agi;
  double go = std::max(0.0, std::min(dist - 3.6, reach));   // he dives so his hands land on it (his body is about 4 ft long)
#ifdef HOST_BUILD
  if (getenv("CHL_GKIND")) fprintf(stderr, "SPRAWL team %d dist %.1f\n", g.team, dist);
#endif
  g.sprVX = dx / dist * go / lungeT; g.sprVY = dy / dist * go / lungeT; g.sprL = lungeT;
  double rec = clamp((g.gs.rec - 45) / 50, 0, 1); g.spr = lungeT + 1.0 - .45 * rec;   // down on the ice, then up
  g.face = clamp(std::atan2(dy * d, std::max(.3, dx * d)), -1.25, 1.25); g.hasRq = false; g.hasBite = false;
  skGoalieAnimStart(g, GP_SPRAWL, dy > 0 ? 1 : -1, g.spr - .2); g.an.i = .2; g.an.o = .5;
  (void)gx;
}
void skSprawlTest(Goalie &g) { skSprawlGo(g); }   // (tests)
static void skSprawlCheck(Goalie &g) {
  if (g.out || g.user || SK->phase != PH_PLAY) return;
#ifdef HOST_BUILD
  if (getenv("CHL_NOSPRAWL")) return;
#endif
  Puck &P = SK->puck; double d = tdir(g.team), gx = defendX(g.team), t = .5;
  double fx = P.x + P.vx * t * .75, fy = P.y + P.vy * t * .75, ahead = (fx - gx) * d, side = std::fabs(fy - RK.cy);
  if (hyp(P.vx, P.vy) < 9 || ahead < 3 || ahead > 16 || side > 9 - ahead * .15) return;   // not landing in the slot (a dead puck at his feet he just covers)
  double bestA = 1e9, bestD = 1e9;   // who gets there first (counting how fast each is already going)
  for (int tm = 0; tm < 2; tm++) for (Skater *q : SK->T[tm].on) { if (q->stun > 0) continue; double dd = hyp(q->x - fx, q->y - fy) - hyp(q->vx, q->vy) * .3;
    if (tm == g.team) bestD = std::min(bestD, dd); else bestA = std::min(bestA, dd); }
  if (bestA > 5 || bestD < bestA + 2.5) return;   // a shooter right on it, nobody of his own anywhere near: that's deadly
  double rk = clamp((gRd(g) - 45) / 50, 0, 1) * .6 + clamp((gAg(g) - 45) / 50, 0, 1) * .4;
  g.sprRq = (.16 + .2 * (1 - rk)) * clamp(1 - .3 * (g.form + g.conf), .75, 1.3); g.sprX = fx; g.sprY = fy;
}
void skGoalie(Goalie &g, double dt) {
  if (g.out) return;
  g.sv = std::max(0.0, g.sv - dt);
  // the sprawl: the beat before he goes, the lunge, the time down (no positional game while he's on the ice)
  if (g.sprRq > 0) { g.sprRq -= dt; if (g.sprRq <= 0) { g.sprRq = 0; if (SK->phase == PH_PLAY) skSprawlGo(g); } }
  if (g.spr > 0 && (SK->phase == PH_FACEOFF || SK->phase == PH_PREVIEW || SK->phase == PH_INTRO)) { g.spr = 0; g.sprL = 0; g.hasAn = false; }   // a new faceoff: he's up
  if (g.spr > 0) {
    g.spr -= dt; if (g.hasAn) g.an.t += dt; g.mv = 0; g.cd = std::max(g.cd, SK->gt + .3);
    if (g.sprL > 0) { double k = std::min(dt, g.sprL); g.sprL -= dt; g.x += g.sprVX * k; g.y += g.sprVY * k;
      double d = tdir(g.team), gx = defendX(g.team); if ((g.x - gx) * d < .3) g.x = gx + d * .3; g.y = clamp(g.y, RK.cy - 16, RK.cy + 16); }
    Puck &P = SK->puck;
    if (SK->phase == PH_PLAY && !P.owner && !SK->hold.on) {   // land on it - his gloves out in front, or the length of him: covered (the whistle's a second away)
      double fa = (g.team == 0 ? 0 : PI) + g.face, hx = g.x + std::cos(fa) * 3.6, hy = g.y + std::sin(fa) * 3.6, cx = g.x + std::cos(fa) * 2.0, cy = g.y + std::sin(fa) * 2.0, sp = hyp(P.vx, P.vy);
      if (sp < 22 && P.bz < .6 && (hyp(P.x - hx, P.y - hy) < 1.25 || hyp(P.x - cx, P.y - cy) < 1.4)) {
#ifdef HOST_BUILD
        if (getenv("CHL_GKIND")) fprintf(stderr, "COVERED team %d\n", g.team);
#endif
        skCover(g, 1); g.sprL = 0;
        if (P.last && P.last->team != g.team && P.last->team == 0) pushFeed("HE SMOTHERED IT", "#ff7a7a"); else if (g.team == 0) pushFeed("YOUR GOALIE SMOTHERS IT", "#7CFC9A"); } }
    if (SK->hold.on && SK->hold.g == &g) g.spr = std::max(g.spr, .3);   // (lying on it till the whistle)
    if (g.spr <= 0) { g.spr = 0; g.sprL = 0; }
    return;
  }
  // HE HAS IT: still till the whistle - on his feet with it in his glove, or down on it (in his butterfly, the glove on top)
  if (SK->hold.on && SK->hold.g == &g) { g.mv = 0; if (SK->hold.kind != 0) { g.dnK = 1; g.covX = SK->hold.x; g.covY = SK->hold.y; } if (g.hasAn) g.an.t += dt; return; }
  // GRABBING AT IT: a loose puck at his feet, slow enough to get a glove on - he goes down onto it with his glove to
  // where it'll be (quicker with good hands and a good recovery). Get there and it's covered; if it's moved (a stick
  // got to it first, it was still rolling) he's missed and it's still loose. A bit further away, nobody's stick on
  // it: he throws himself on it (the sprawl)
  { Puck &P = SK->puck; const double d = tdir(g.team), gx = defendX(g.team);
    if (g.covT > 0) { g.covT -= dt;
      if (g.covT <= 0) { g.covT = 0; const double sp = hyp(P.vx, P.vy); double px, py, pz; skGlovePocket(g, px, py, pz);
        const double miss = std::min(hyp(P.x - g.covX, P.y - g.covY), hyp(P.x - px, P.y - py) + .25);
        if (SK->phase == PH_PLAY && !P.owner && !SK->hold.on && sp < 16 && P.bz < .6 && miss < 1.15) { g_fs.grabs++; skCover(g, 1); return; }
        g_fs.grabMiss++; g.fum = SK->gt + .22; } }
    else if (SK->phase == PH_PLAY && !SK->hold.on && !P.owner && !(g.fum > SK->gt) && !g.hasRq && !(g.hasAn && g.an.p != GP_LOOK && SK->gt - g.aimT < 1.2 && !(g.lastSv > g.aimT)) && g.pushT <= 0) {
      const double sp = hyp(P.vx, P.vy), dist = hyp(P.x - g.x, P.y - g.y), fx = (P.x - gx) * d;
      if (sp < 12 && P.bz < .6 && fx > -.3 && (P.x - g.x) * d > -1.2 && dist < 3.4) {
        const double q = .5 * skQ(g.gs.rec) + .5 * skQ(g.gs.glv), tg = .13 + .13 * (1 - q) + (g.broke ? .05 : 0);
        g.covT = tg; g.covX = P.x + P.vx * tg * .85; g.covY = P.y + P.vy * tg * .85;
        skGoalieAnimStart(g, GP_COVER, (g.covY - g.y) * -d > 0 ? 1 : -1, .35); g.an.i = tg; g.an.o = .3; g.hasRq = false; }
      else if (sp < 14 && P.bz < .5 && fx > .5 && dist >= 3.4 && dist < 4.8 && !(g.spr > 0) && g.sprRq <= 0) {
        bool stick = false; for (Skater *q : SK->T[1 - g.team].on) { const Pt st = stickPt(q); if (q->stun <= 0 && hyp(st.x - P.x, st.y - P.y) < 2.2) stick = true; }
        if (!stick && rnd() < dt * 6) skSprawlGo(g); } } }
  // a pass (or a loose puck) sliding at the net: he plays it like a shot - pads to it - rather than letting it in
  { Puck &P = SK->puck; double d = tdir(g.team), gx = defendX(g.team), vx = P.vx * -d;
    if (SK->phase == PH_PLAY && !P.owner && !P.hasShot && vx > 6 && g.rid != P.id && !g.hasAn && !g.hasRq) {
      double tt = ((P.x - gx) * d) / vx, yAt = P.y + P.vy * tt;
      if (tt > .05 && tt < 1.1 && std::fabs(yAt - RK.cy) < RK.post + 1.2 && (P.x - gx) * d < 30) { g.rid = P.id; g.read = true;
        if (tt < .35) { skGoalieAnimStart(g, GP_LO, yAt > g.y ? 1 : -1, .4); skGoalieAim(g, yAt - g.y, .02); }   // right on top of him: he just drops and seals the ice
        else skGoalieReact(g, P.x, P.y, P.vx, P.vy, .05); } } }
  { Puck &P0 = SK->puck; bool away = SK->phase != PH_PLAY || (P0.x - defendX(g.team)) * tdir(g.team) > RK.L / 2; double sa = (g.gs.sta - 50) / 49;
    g.ast = std::min(100.0, g.ast + (away ? 8 + sa * 6 : .6 + sa * 1.2) * dt);
    if (g.ast <= .5 && !g.broke) { g.broke = true; if (g.team == 1) pushFeed("THEIR GOALIE IS RATTLED!", "#ff7a7a"); } else if (g.broke && g.ast > 35) g.broke = false; }
  Puck &P = SK->puck; double gx = defendX(g.team), d = tdir(g.team); bool front = (P.x - gx) * d > 0;
  if (SK->phase == PH_PLAY && !g.out) { g_fs.gPlayT += dt; if (g.lowRaw > .6) g_fs.gDownT += dt; }   // (tests: how much of the game he plays on his knees)
  skGoalieAnim(g, dt, P, gx, d);
  // (the shot he reacted to has been stopped, and he's had a moment to get himself together - his recovery rating)
  const bool saved = g.lastSv > g.aimT && SK->gt - g.lastSv > std::max(.1, .75 * (g.cd - g.lastSv)) && !g.hasRq;
  // THE REBOUND CROUCH: a low save that's left the puck loose in front of him - he stays down (as NHL goalies do) and
  // turns and pushes on his knees to stay square to it, ready for the second shot; up once it's cleared, carried away
  // wide, or his own man has it
  { const double fxp = (P.x - gx) * d, pd = hyp(P.x - g.x, P.y - g.y); const bool mine = P.owner && P.owner->team == g.team;
#ifdef HOST_BUILD
    static const bool noDn = getenv("CHL_NODN") != nullptr;   // (tests: without the rebound crouch)
#else
    const bool noDn = false;
#endif
    const bool reb = !noDn && SK->phase == PH_PLAY && !mine && fxp > .5 && pd < 15 && (g.lowRaw > .55 || g.dnK > .3) && SK->gt - g.lastSv < 1.8 && !(P.owner && pd > 11) && !(g.spr > 0);
    // THE BLOCKING BUTTERFLY: the puck in tight in front of him - one of theirs walking in on him, or a loose puck in the
    // crease with bodies round it - he drops early and takes the bottom of the net away (as today's goalies do: they
    // play most of the game on their knees in close), pushing side to side on his knees to stay square to it
#ifdef HOST_BUILD
    static const bool oldBf = getenv("CHL_OLDBF") != nullptr;   // (tests: the goalie as he was, standing more)
#else
    const bool oldBf = false;
#endif
    // HOW EAGER HE IS TO GET DOWN: a weak goalie drops early and often - a shooter still well out, a loose puck nearer
    // the hash marks than the crease - and guesses low on a wind-up (he bites on the fake too), so he's on his knees
    // with the top of the net open; a good one is patient, on his feet till he has to go down
    const double eg = goalieEager(g);
    const bool tight = !noDn && !oldBf && SK->phase == PH_PLAY && !mine && fxp > .5 && fxp < 13 + 9 * eg && std::fabs(P.y - RK.cy) < 7.5 + 3 * eg && pd < (P.owner ? 6 + 12 * eg : 8 + 7 * eg) && !(g.spr > 0) && g.hugK < .5 && P.bz < 1.5;
    // (the wind-up: one look at it - does he go down early, guessing low?)
    const Skater *cw = P.owner; const bool wnd = !oldBf && SK->phase == PH_PLAY && cw && cw->team != g.team && (cw->wind > 0 || cw->fakeA > 0) && fxp > 2 && fxp < 50 && std::fabs(P.y - RK.cy) < 24;
    if (wnd && !g.wUp) { g.guess = rnd() < .85 * eg * eg; g_fs.windups++; if (g.guess) g_fs.guesses++; }
    g.wUp = wnd; if (!wnd && !P.hasShot) g.guess = false;
    const bool early = tight || (g.guess && (wnd || P.hasShot));
    g.bfT = tight ? std::min(1.0, g.bfT + dt * 5) : std::max(0.0, g.bfT - dt * 3);
    if (reb && g.dnK < g.lowRaw) g.dnK = std::min(1.0, g.lowRaw);
    g.dnK = (reb || early) ? std::min(1.0, g.dnK + dt * 6) : std::max(0.0, g.dnK - dt * 4.5); }
  // A SCREEN: one of theirs (or his own man) standing in his line to the puck - he leans to look round him
  { double want = 0;
    if (SK->phase == PH_PLAY && front && !g.hasAn && !g.hasRq) { const double lx = g.x - P.x, ly = g.y - P.y, L = hyp(lx, ly);
      if (L > 7) { const double yaw = (g.team == 0 ? 0 : PI) + g.face, Yx = std::sin(yaw), Yy = -std::cos(yaw); double best = 0;
        for (Skater *q : skAll()) { if (q == P.owner) continue; const double qx = q->x - P.x, qy = q->y - P.y, al = (qx * lx + qy * ly) / L, cr = (-qx * ly + qy * lx) / L, toG = hyp(q->x - g.x, q->y - g.y);
          if (al < 3 || al > L - 2 || std::fabs(cr) > 2.2 || toG > 13) continue;
          const double w = (1 - std::fabs(cr) / 2.2 * .6) * clamp((13 - toG) / 6, 0, 1) * (q->team == g.team ? .7 : 1);
          if (w > std::fabs(best)) { const double side = (q->x - g.x) * Yx + (q->y - g.y) * Yy; best = (side > 0 ? -1 : 1) * w; } }
        want = best; } }
    g.peek += (want - g.peek) * std::min(1.0, dt * 4); }
  // the NHL-style positional game: with the puck down low at a sharp angle (or behind the net) he seals the post
  // (reverse-VH: the post-side pad flat on the ice along the goal line); moving fast across the crease he slides in
  // his butterfly. Both are his real body, so they really cover the ice they look like they cover
  // POST TO POST: the puck carried (or passed) across behind the net, he stays down in the seal and pushes across the
  // crease on his knees to the other post - the lead pad flat along the ice the whole way (a reverse-VH push)
  { double fx = (P.x - gx) * d, dy = P.y - RK.cy;
    const bool across = SK->phase == PH_PLAY && !g.hasAn && fx < 1.5 && fx > -14 && std::fabs(dy) <= 3 && g.hugK > .4;
    bool hugW = SK->phase == PH_PLAY && !g.hasAn && fx < 5 && fx > -14 && std::fabs(dy) > 3 && std::fabs(dy) < 22;
    g.hugK += (((hugW || across) ? 1.0 : 0.0) - g.hugK) * std::min(1.0, dt * 6);
    if (hugW) g.hugS = dy > 0 ? 1 : -1; else if (across && std::fabs(P.vy) > 2) g.hugS = P.vy > 0 ? 1 : -1;
    bool slW = SK->phase == PH_PLAY && std::fabs(g.mv) > 6.5 && fx > 0 && fx < 28 && !(g.pushT > 0);   // (a push is up on his skates, not a slide)
    g.slideK += ((slW ? 1.0 : 0.0) - g.slideK) * std::min(1.0, dt * 8); }
  if (g.hasBite) { g.bite.t -= dt; if (g.bite.t <= 0) g.hasBite = false; }
  if (g.pushAt > 0 && SK->gt >= g.pushAt && SK->phase == PH_PLAY) {   // THE PUSH: out of the bite, off his skate, back onto the puck's line
    g.pushAt = -1; g.hasBite = false; g.hasAn = false; g.hasRq = false; g.cd = SK->gt + .05;
    double fx = std::max(1.0, (P.x - gx) * d), k = clamp(1.2 / fx * 4, .05, .6); g.pushY = clamp(RK.cy + (P.y - RK.cy) * k, RK.cy - RK.post + .6, RK.cy + RK.post - .6);
    double rk = clamp((gAg(g) - 40) / 59, 0, 1); g.pushV = 15 + rk * 10; g.pushT = .35; sfx(S_STOP, sndAt(g.x, g.y) * .5, 1.25); }
  if (g.pushT > 0) g.pushT -= dt;
  // THE ANGLE GAME. He stands on the line from the puck to the middle of his net. Against a shooter far out he skates
  // up to the top of his crease (a step past it from the point) and takes the angle away - long shots see almost no
  // net; as a skater comes in he skates backward into his net to stay square and not get walked around. At a sharp
  // angle he stays near his post. How well he keeps that line is his SHOT READ: a poor reader drifts off it (and a
  // quick pass across leaves anyone behind the play), and that's net you can see in the aim cone.
  // WHAT HE SEES: he follows the puck through his own eyes, a beat behind it. A quick goalie (high reaction) is on
  // a pass almost at once; a slow one is still looking where it was, so a pass across the crease beats him to the
  // far side. (Between whistles he's simply on it.)
  const double TAU0 = .05, TAU1 = .14, FACEK = 1, TYM = .35;   // (his eyes: .05 s behind the puck at best, up to .19 s for a slow one)
  { double rk = clamp((gRd(g) - 45) / 50, 0, 1) * .6 + clamp((gAg(g) - 45) / 50, 0, 1) * .4, tau = (TAU0 + TAU1 * (1 - rk)) * clamp(1 - .35 * (g.form + g.conf), .7, 1.4);
    if (SK->phase != PH_PLAY || g.trkV == 0) { g.trkX = P.x; g.trkY = P.y; g.trkV = 1; }
    else { double k = 1 - std::exp(-dt / tau); g.trkX += (P.x - g.trkX) * k; g.trkY += (P.y - g.trkY) * k; }
    if (SK->phase != PH_PLAY) g.trkV = 0; }
  double ty, tx;
  if (front) {
    double ex = g.trkX - gx, ey = g.trkY - RK.cy, dist = std::max(1.0, hyp(ex, ey)), ux = ex / dist, uy = ey / dist;
    // HOW FAR OUT HE PLAYS (his depth), by how far away the puck is:
    //  - up the ice he waits in the middle of his crease;
    //  - as the play comes over the blue line he's already moving up, and from the blue line to the slot he holds the
    //    TOP of his crease (where the crease ends): a shot from out there sees almost no net;
    //  - inside the slot (under 28 ft) he skates backward with the shooter, to about a foot out at the doorstep, so a
    //    skater can't walk around him or pass across behind him;
    //  - from a sharp angle he plays deeper still, close to his post (and seals it from the goal line).
    const double TOP = RK.crD - .15, IN = 1.2;
    double depth = dist >= 28 ? TOP : IN + (TOP - IN) * clamp((dist - 10) / 18, 0, 1);
    if (dist > 62) depth = std::max(TOP * .52, TOP - (dist - 62) * .12);
    depth *= clamp(std::fabs(ux) * 1.5, .35, 1);
    if (SK->phase != PH_PLAY) depth = std::min(depth, 2.4);
#ifdef HOST_BUILD
    if (getenv("CHL_DEPTHLOG") && g.team == 1 && SK->phase == PH_PLAY && P.owner && P.owner->team == 0) fprintf(stderr, "DEPTH %.1f %.2f %.2f\n", dist, depth, (g.x - gx) * d);
#endif
    double pe = (1 - clamp((gRd(g) - 45) / 50, 0, 1)) * clamp(1 - .7 * (g.form + g.conf), .2, 1.8);   // a hot goalie holds his angle
    g.pEt -= dt; if (g.pEt <= 0) { g.pEt = rand(.8, 1.8); g.pE = rand(-1, 1); }
    g.pEv += (g.pE - g.pEv) * std::min(1.0, dt * 1.5);
    tx = gx + ux * depth * (1 - .25 * pe * std::fabs(g.pEv)); ty = RK.cy + uy * depth + g.pEv * pe * 1.7;
  } else { tx = gx + d; ty = RK.cy + (P.y < RK.cy ? -2.4 : 2.4); }
  // he sets up on the shooter's side of his crease (right out to just inside the post) ...
  ty = clamp(ty, RK.cy - (RK.post - TYM), RK.cy + (RK.post - TYM));
  // ... and turns square to him: his chest, pads and gloves face the puck (as far as 60 degrees off straight out;
  // sealing a post he turns back along the goal line). He turns at his own pace - a pass across makes a slow goalie
  // turn and push at the same time.
  { double want = 0;
    if (front || SK->phase != PH_PLAY) { double ex = (g.trkX - gx) * d, ey = (g.trkY - RK.cy) * d; want = SK->phase == PH_PLAY ? clamp(std::atan2(ey, std::max(.5, ex)), -1.05, 1.05) : 0; }
    want *= (1 - .75 * g.hugK) * FACEK;
    double rate = (2.6 + clamp((gAg(g) - 50) / 49, -.5, 1) * 2.4) * (g.broke ? .6 : 1) * dt, df = want - g.face;
    if (!(g.hasRq || (g.hasAn && g.an.p != GP_LOOK && g.an.p != GP_POKE && SK->gt - g.aimT < 1.2 && !saved))) g.face += clamp(df, -rate, rate); }
  double ag = (gAg(g) - 50) / 49, sp = (8 + ag * 10) * dt * (g.broke ? .5 : 1), dx = tx - g.x, dy = ty - g.y, dd = hyp(dx, dy);
  if (dx * d < 0) sp *= .85;   // skating backward into the net is a touch slower than pushing out
  if (g.pushT > 0) { double dy2 = g.pushY - g.y, st = std::min(std::fabs(dy2), g.pushV * dt); g.y += sgn(dy2) * st; g.mv = sgn(dy2) * g.pushV; if (std::fabs(dy2) < .05) g.pushT = 0; return; }
  if (g.hasBite) { g.y = clamp(g.y + g.bite.s * 7 * dt, RK.cy - RK.post, RK.cy + RK.post); g.mv = g.bite.s * 7; return; }
  // once he's reacting to a shot he's committed: no more sliding over to wherever the puck is now (the save is the glove,
  // blocker or pads going to where he read it)
  // ...except a small push: an agile goalie edges across toward a shot going wider than he can reach from where he stands
  // ...until he's made the save: a beat after it he lets the save pose go and plays the rebound (on his feet, or still
  // down in his butterfly, pushing across on his knees to stay square to it)
  if (saved && g.hasAn && g.an.p != GP_LOOK && g.an.p != GP_POKE && g.an.p != GP_COVER && g.an.p != GP_SPRAWL && g.an.p != GP_SHOVE && g.an.t > g.an.i && g.an.t < g.an.i + g.an.h)
    g.an.h = std::max(.06, g.an.t - g.an.i);
  if (g.hasRq || (g.hasAn && g.an.p != GP_LOOK && g.an.p != GP_POKE && SK->gt - g.aimT < 1.2 && !saved)) {
    double gap = g.aimWY - g.y, lim = 1.5, v = std::max(0.0, .4 + ag * 3) * (g.broke ? .7 : 1); g.mv = 0;
    if (v > 0 && SK->gt - g.aimT < 1.2 && std::fabs(gap) > lim) { double st = std::min(std::fabs(gap) - lim, v * dt) * (gap > 0 ? 1 : -1);
      double ny = clamp(g.y + st, RK.cy - (RK.post + .3), RK.cy + (RK.post + .3)); g.mv = dt > 0 ? (ny - g.y) / dt : 0; g.y = ny; }
    return; }
  // just after a save he's still getting himself back together (his recovery rating: how long that takes) - slow to
  // move at first; down in his butterfly on a rebound he pushes across on his knees (slower than skating, and he
  // stays at his depth)
  if (SK->gt < g.cd && g.lastSv > 0 && g.cd > g.lastSv) sp *= clamp((SK->gt - g.lastSv) / (g.cd - g.lastSv), .15, 1);
  if (g.dnK > .5) { const double bs = (3.5 + 3.5 * g.bfT + std::max(-.5, ag) * (3 + 2 * g.bfT)) * dt * (g.broke ? .7 : 1); sp = std::min(sp, bs); tx = g.x + (tx - g.x) * .25; dx = tx - g.x; dd = hyp(dx, dy); }   // (a blocking butterfly in tight: quick pushes on his knees)
  else if (g.hugK > .6 && std::fabs(dy) > 1) sp = std::max(sp, (10 + std::max(-.5, ag) * 6) * dt * (g.broke ? .7 : 1));   // (post to post: the push across is quick)
  double oy = g.y; if (dd > sp) { g.x += dx / dd * sp; g.y += dy / dd * sp; } else { g.x = tx; g.y = ty; }
  g.mv = dt > 0 ? (g.y - oy) / dt : 0;
}
// EVERY PHASE, the goalies between saves: each leg finds its own way back up out of the butterfly (the one on the
// puck's side first - that skate plants and he comes up over it - then the other); out of play, the rebound crouch and
// the screen lean let go; and a stoppage is a breather - he stands up out of his crouch and does something with it (a
// couple of stick taps on the ice, a stretch to the side, the glove fixed on his hand; after a goal against, head
// down), back into his stance before the puck's dropped
void skGoalieRest(double dt) {
  if (!SK) return;
  for (int ti = 0; ti < 2; ti++) { Goalie &g = SK->T[ti].g;
    if (SK->phase != PH_PLAY) { g.dnK = std::max(0.0, g.dnK - dt * 4); g.peek -= g.peek * std::min(1.0, dt * 4); }
    { const double yaw = (g.team == 0 ? 0 : PI) + g.face, lp = (SK->puck.x - g.x) * std::sin(yaw) - (SK->puck.y - g.y) * std::cos(yaw);
      const int lead = lp > 0 ? 1 : 0;
      for (int li = 0; li < 2; li++) { double &h = g.legHold[li]; const double rate = li == lead ? 5.0 : 2.4;
        h = g.lowRaw >= h ? g.lowRaw : std::max(g.lowRaw, h - rate * dt); } }
    const bool fo = SK->phase == PH_FACEOFF && SK->fo.t < SK->fo.show - .9;
    const bool rest = !g.out && (SK->phase == PH_STOP || SK->phase == PH_GOAL || SK->phase == PH_TRANS || fo);
    g.idleK += ((rest ? 1.0 : 0.0) - g.idleK) * std::min(1.0, dt * (rest ? 2.2 : 7));
    if (!rest) { g.idleT = 0; g.idleA = -1; continue; }
    g.idleT += dt;
    const bool against = SK->phase == PH_GOAL && SK->hasCel && SK->cel.team != g.team;
    if (against) { if (g.idleA != 3) { g.idleA = 3; g.idleT = 0; } }
    else if (g.idleA < 0 || g.idleT > 2.2) { const double r = rnd(); g.idleA = r < .45 ? 0 : r < .75 ? 1 : 2; g.idleT = 0; } }
}
static void skFreeze(Goalie &g) {
  Puck &P = SK->puck; P.vx = P.vy = 0; P.owner = nullptr; P.hasShot = false; SK->hold.on = false; g.covT = 0;
  SK->phase = PH_STOP; SK->stopT = .9;
  double d = tdir(g.team), gx = defendX(g.team);
  SK->hasNextFo = true; SK->nextFo = {gx + d * 20, P.y < RK.cy ? RK.cy - 22 : RK.cy + 22};
  SK->banner = {.9, "SAVE", "", hex("#cbd5e1")};
}
// THE COVER. The goalie has it - the puck in his glove (kind 0), his glove or his body down on it on the ice (1), or
// trapped under a pad (2) - but it isn't dead until the referee sees it: about a second later he blows the whistle
// (the faceoff in that end). Until then the play goes on round him: they crash the net, sticks jab at it, and a cover
// that isn't all there (the weaker his pads and hands, the likelier) squirts out and it's a loose puck again. A glove
// save he can play himself - a teammate in the clear, nobody on him - he drops out to him (most get frozen)
static void skCover(Goalie &g, int kind) {
  Puck &P = SK->puck; auto &H = SK->hold;
  P.vx = P.vy = 0; P.owner = nullptr; P.hasShot = false; P.passTo = nullptr; P.lastPasser = nullptr; P.pl = false; P.ice = -1; P.id++; P.wob = 0; P.mag = 0; P.saucer = false;
  if (kind != 0) { P.bz = 0; P.bvz = 0; }
  H.on = true; H.g = &g; H.kind = kind; H.t = 0; H.wt = rand(.85, 1.15); H.trick = -1; H.jab = 0; H.play = false; H.x = P.x; H.y = P.y;
  g.covT = 0; g.hasRq = false; g_fs.hold[kind < 0 ? 0 : kind > 2 ? 2 : kind]++;
  if (kind != 0) { const double q = kind == 2 ? skQ(g.gs.pad) : .5 * (skQ(g.gs.chs) + skQ(g.gs.glv)); if (rnd() < .04 + .2 * (1 - q)) H.trick = rand(.25, .75); }
  else { const Team &M = SK->T[g.team]; const double d = tdir(g.team); double press = 99, bo = -1;
    for (Skater *q : SK->T[1 - g.team].on) press = std::min(press, hyp(q->x - g.x, q->y - g.y));
    for (Skater *p : M.on) { if (p->stun > 0 || (p->x - g.x) * d < 4) continue; double o = 99; for (Skater *q : SK->T[1 - g.team].on) o = std::min(o, hyp(q->x - p->x, q->y - p->y)); bo = std::max(bo, o); }
    if (bo > 14 && press > 12 && rnd() < .3) { H.play = true; H.dec = rand(.3, .55); } }
}
// the cover comes loose before the whistle: it squirts out from under him, a few feet, and it's anyone's
static void skSquirt(Goalie &g, bool jab) {
  Puck &P = SK->puck; auto &H = SK->hold; H.on = false; const double d = tdir(g.team);
  const double a = rand(-1.3, 1.3), v = rand(3, jab ? 8 : 5.5); P.vx = d * std::cos(a) * v; P.vy = std::sin(a) * v; P.bz = 0; P.bvz = 0; P.id++; P.last = nullptr;
  g.fum = SK->gt + .45; g.cd = std::max(g.cd, SK->gt + .3);
  if (jab) g_fs.holdJab++; else g_fs.holdSquirt++;
  pushFeed(jab ? "JABBED LOOSE!" : "IT SQUIRTS OUT!", "#ffd54a");
}
void skHoldTick(double dt) {
  auto &H = SK->hold; if (!H.on || !H.g) { H.on = false; return; }
  Goalie &g = *H.g; Puck &P = SK->puck;
  if (SK->phase != PH_PLAY || g.out) { H.on = false; return; }
  H.t += dt; g_fs.holdT += dt;
  if (H.kind == 0) { double x, y, z; skGlovePocket(g, x, y, z); P.x = x; P.y = y; P.bz = z; } else { P.x = H.x; P.y = H.y; P.bz = 0; }
  P.vx = P.vy = 0; P.bvz = 0; P.owner = nullptr;
  // a delayed penalty on his own team: he has it, so his team has it - it's called now
  if (SK->dPen.on && g.team == SK->dPen.team) { H.on = false; skFreeze(g); return; }
  if (H.kind != 0) {
    if (H.trick > 0 && H.t >= H.trick) { skSquirt(g, false); return; }
    bool jab = false; for (Skater *q : SK->T[1 - g.team].on) { if (q->stun > 0) continue; const Pt st = stickPt(q); if (hyp(st.x - P.x, st.y - P.y) < 1.6) jab = true; }
    if (jab) { H.jab += dt; const double q = H.kind == 2 ? skQ(g.gs.pad) : .5 * (skQ(g.gs.chs) + skQ(g.gs.glv)); if (rnd() < dt * (1.3 - .9 * q)) { skSquirt(g, true); return; } } }
  if (H.play && H.t >= H.dec) {   // he plays it: out to the man in the clear
    const double d = tdir(g.team); Skater *to = nullptr; double bs = -1;
    for (Skater *p : SK->T[g.team].on) { if (p->stun > 0 || (p->x - g.x) * d < 4) continue; double o = 99; for (Skater *q : SK->T[1 - g.team].on) o = std::min(o, hyp(q->x - p->x, q->y - p->y)); if (o > bs) { bs = o; to = p; } }
    H.on = false;
    if (to) { const double spd = 62, dist = hyp(to->x - P.x, to->y - P.y), tt = dist / spd, lx = to->x + to->vx * tt * .8, ly = to->y + to->vy * tt * .8, a = std::atan2(ly - P.y, lx - P.x) + (rnd() - .5) * .1;
      P.x = g.x + d * 2; P.bz = 0; P.vx = std::cos(a) * spd; P.vy = std::sin(a) * spd; P.passTo = to; P.lastPasser = nullptr; P.passT = now(); P.last = nullptr; P.hasShot = false; P.id++; P.pl = true; P.clearThru(); P.clearTips(); P.pp = 0; P.ice = -1; P.saucer = false;
      g_fs.holdPlay++; g.sv = 0; if (to == SK->user) pushFeed("OUTLET PASS TO YOU", "#93c5fd"); }
    else { P.x = g.x + d * 2; P.bz = 0; P.vx = d * 4; P.vy = 0; }
    return; }
  if (H.t >= H.wt) { H.on = false; skFreeze(g); if (H.kind != 0) SK->banner = {.9, "COVERED", "", hex("#cbd5e1")}; }
}
static void skUserFree(Skater *p, double dt);
void skHoldUpdate(double dt) {
  Goalie &g = *SK->hold.g; int t = g.team; double d = tdir(t); Puck &P = SK->puck;
  SK->hold.t -= dt; P.x = g.x + d * 1.2; P.y = g.y; P.vx = P.vy = 0;
  double gx = defendX(t); Pt tg[3] = {{gx + d * 24, RK.cy - 26}, {gx + d * 24, RK.cy + 26}, {gx + d * 48, RK.cy}};
  auto steer = [&](Skater *p, double tx, double ty, double sp) { double dx = tx - p->x, dy = ty - p->y, dd = hyp(dx, dy), wv = dd > 1 ? std::min(sp, dd * 2) : 0;
    p->vx += ((dd > 1 ? dx / dd * wv : 0) - p->vx) * std::min(1.0, dt * 3); p->vy += ((dd > 1 ? dy / dd * wv : 0) - p->vy) * std::min(1.0, dt * 3); p->x += p->vx * dt; p->y += p->vy * dt; skBoardsP(p, 1.3, .2); };
  auto &mine = SK->T[t].on; Skater *me = SK->user; int k = 0;
  for (Skater *p : mine) { if (p == me && !g_autoplay) skUserFree(p, dt); else { steer(p, tg[k % 3].x, tg[k % 3].y, 24); k++; } }
  { int i = 0; for (Skater *p : SK->T[1 - t].on) { if (p == me && !g_autoplay) skUserFree(p, dt); else steer(p, defendX(t) + d * (38 + i * 9), RK.cy + (i - 1) * 22, 14); i++; } }
  auto open = [&](Skater *p) { double m = 99; for (Skater *q : SK->T[1 - t].on) m = std::min(m, hyp(q->x - p->x, q->y - p->y)); return m; };
  bool pass = false, cover = false;
  SK->hold.dec -= dt;
  if (SK->hold.dec <= 0) { SK->hold.dec = 9; Skater *best = nullptr; double bo = -1; for (Skater *p : mine) if (p->stun <= 0) { double o = open(p); if (o > bo) { bo = o; best = p; } }
    // (an NHL goalie freezes most of what he catches; he plays it out only to a man clearly free, nobody bearing down)
    double press = 99; for (Skater *q : SK->T[1 - t].on) press = std::min(press, hyp(q->x - g.x, q->y - g.y));
    if (best && open(best) > 14 && press > 12 && rnd() < .45) pass = true; else cover = true; }
  if (pass && !mine.empty()) {
    Skater *to = nullptr; double bs = -1; for (Skater *p : mine) { double o = open(p); if (o > bs) { bs = o; to = p; } }
    double spd = 62, dist = hyp(to->x - P.x, to->y - P.y), tt = dist / spd, lx = to->x + to->vx * tt * .8, ly = to->y + to->vy * tt * .8, a = std::atan2(ly - P.y, lx - P.x) + (rnd() - .5) * .1;
    P.x = g.x + d * 2; P.vx = std::cos(a) * spd; P.vy = std::sin(a) * spd; P.passTo = to; P.lastPasser = nullptr; P.passT = now(); P.last = nullptr; P.hasShot = false; P.id++; P.pl = true; P.clearThru(); P.clearTips(); P.pp = 0; P.ice = -1; P.saucer = false;
    SK->hold.on = false; SK->phase = PH_PLAY; g.sv = 0;
    if (to == me) pushFeed("OUTLET PASS TO YOU", "#93c5fd");
    return;
  }
  if (cover || SK->hold.t <= 0) { SK->hold.on = false; SK->phase = PH_PLAY; skFreeze(g); }
}
bool skGoalieSave(Goalie &g) {
  // THE PUCK IS A REAL OBJECT and the goalie's body is solid (the same shapes the 3D view draws): every step the puck
  // is tested against his pads, glove, blocker, stick, arms, body and mask. Touch him and it's a save, and what
  // happens next depends on what it hit; miss him (through the five-hole, over a shoulder, past a glove that went to
  // the wrong spot) and it carries on to the goal line like any other puck.
  // (and nothing freezes just by touching him: a loose puck at his feet he has to grab at, or get down on - skGoalieGrab,
  // the sprawl - and only the glove, or a pad on top of it, holds it: skCover)
  Puck &P = SK->puck; if (g.out || P.owner || g.user || SK->hold.on) return false;
  const GS &gs = g.gs; double d = tdir(g.team), spd = hyp(P.vx, P.vy), dist = hyp(P.x - g.x, P.y - g.y);
  if (dist > 9 || (SK->gt < g.hitT && P.vx * d >= 0)) return false;   // (just touched him: ignore it on its way out - but a puck still heading into the net hits him again)
  double n[3] = {0, 0, 1}, edge = 0; int part = skGoalieTouch(g, P.x, P.y, P.bz, PUCK_R, n, &edge);
#ifdef HOST_BUILD
  if (getenv("CHL_SVDBG2") && std::fabs(P.x - g.x) < 5 && P.hasShot) fprintf(stderr, "STEP t %.3f rx %.2f ry %.2f z %.2f part %d an %.2f gt %.3f hitT %.3f\n", SK->gt, (P.x - g.x) * d, P.y - g.y, P.bz, part, g.hasAn ? g.an.t : -1, SK->gt, g.hitT);
#endif
  if (part < 0) return false;
  g.hitT = SK->gt + .12;
#ifdef HOST_BUILD
  if (getenv("CHL_SVDBG")) fprintf(stderr, "HIT part %d read %d spd %.0f z %.2f shot %d\n", part, (int)(g.rid == P.id ? g.read : -1), hyp(P.vx, P.vy), P.bz, (int)(P.hasShot && P.shot.team != g.team));
#endif
  const Shot *S = P.hasShot ? &P.shot : nullptr; Skater *shooter = S ? S->by : nullptr;
  auto sk = [](double v) { return clamp((v - 50) / 49, 0, 1); };
  bool high = P.bz > 2.1, shotOn = S && S->team != g.team && spd > 18;
  // UNDER HIM: a slow puck on the ice that ends up under a pad (or his body) while he's down on it - trapped, covered
  if ((part == GT_PAD || part == GT_LEG || part == GT_BODY) && spd < 8 && P.bz < .35 && g.lowRaw > .65 && !(g.fum > SK->gt)) { g_fs.svPart[part & 7]++; skCover(g, 2); return true; }
  // a slow one into the trapper: he closes it on it
  if (part == GT_GLOVE && spd < 26 && !(g.fum > SK->gt) && !shotOn) { skCover(g, 0); return true; }
  double hn = hyp(n[0], n[1]); if (hn > 1e-6) { P.x += n[0] / hn * .3; P.y += n[1] / hn * .3; }   // back out of him
  auto away = [&](double a, double v) { P.vx = d * std::cos(a) * v; P.vy = std::sin(a) * v; };       // a = angle off straight out
  if (!shotOn) {   // a pass or a slow puck just bounces off him
    double vn = P.vx * n[0] + P.vy * n[1]; if (vn < 0) { P.vx -= 1.4 * vn * n[0]; P.vy -= 1.4 * vn * n[1]; } P.vx *= .5; P.vy *= .5; P.bvz = std::max(0.0, P.bvz) * .3;
    P.passTo = nullptr; return true; }
  // a save: the old bookkeeping (shots on goal, sound, the save pose, the recovery clock)
  P.ice = -1; g.sv = .45; g.svSide = P.y > g.y ? 1 : -1; g.lastSv = SK->gt; g_fs.svK = 11; if (part == GT_BLOCKER) g.punchT = SK->gt; g_fs.svPart[part & 7]++; sfx(S_SAVE, sndAt(g.x, g.y) * std::min(1.0, .4 + spd / 140), rand(.92, 1.08));
  { double rk = clamp((gs.rec - 40) / 59, 0, 1); bool dv = g.hasAn && g.an.p == GP_DIVE; g.cd = SK->gt + (.55 - .4 * rk) * (dv ? 1.9 - .8 * rk : 1); }
  if (g.fz >= 0 && g.rid == P.id && shooter && shooter->team == 0) pushFeed(g.fz == PK_ROBBER ? "ROBBED!" : "FLASH OF LEATHER!", "#ff7a7a");
  if (shooter) { g_fs.svAll++; if (g.lowRaw > .6) g_fs.svDown++; g_fs.svD[fsBin(g_fs.lastShotD)]++; g_fs.psB[(int)clamp(g.psL * 10, 0, 9)][0]++; g_fs.mrB[g.mrT][0]++; }
  if (shooter) { SK->T[shooter->team].sog++; SK->ps[shooter->team][std::min(SK->per, 4) - 1]++; if (shooter->user) { SK->me.sog++; award(2); fillStat(P.shot.kind == SH_SLAP ? "slacc" : P.shot.kind == SH_BACK ? "bha" : "sacc", .03); pushFeed(xpTag(skShotName(P) + " ON NET", 2), "#cbd5e1"); } }
  { double c0 = g.conf; g.conf = std::min(.35, g.conf + .03); g.svRun++;   // confidence: every save builds it
    if (g.team == 1 && ((c0 < .2 && g.conf >= .2) || g.svRun == 12)) pushFeed(g.form > .5 ? "THEIR GOALIE IS ON FIRE TONIGHT" : "THEIR GOALIE IS FEELING IT", "#ff7a7a");
    if (g.team == 0 && c0 < .2 && g.conf >= .2) pushFeed("YOUR GOALIE IS LOCKED IN", "#7CFC9A"); }
  int blkSide = g.team == 0 ? 1 : -1;   // the blocker side of the rink (the glove is the other way)
  auto loose = [&](double v0, double v1, double spread) { away(rand(-spread, spread), rand(v0, v1)); };
  auto done = [&](const char *msg) { P.hasShot = false; P.passTo = nullptr; P.lastPasser = nullptr; g.fum = SK->gt + .5; skPuckJolt(spd, 1.1); if (msg && shooter && shooter->team == 0) pushFeed(msg, "#ffd54a"); return true; };
  // his own perks still work: a held glove (Flash of Leather) or a smothered chest save (St. Paul)
  int tl = part == GT_GLOVE ? pkTg(&g, PK_LEATHER) : 0, ts = (part == GT_BODY || part == GT_LEG) ? pkTg(&g, PK_STPAUL) : 0;
  if (tl && rnd() < (tl == 1 ? .6 : tl == 2 ? .8 : 1)) { g.flashT = SK->gt; skCover(g, 0); return true; }
  if (ts && rnd() < (ts == 1 ? .7 : ts == 2 ? .85 : 1)) {   // (St. Paul: it dies right on him and he's on it at once)
    P.vx = d * rand(.3, 1.2); P.vy = rand(-.6, .6); P.bvz = 0; P.hasShot = false; P.passTo = nullptr; g.covT = .07; g.covX = P.x + P.vx * .07; g.covY = P.y; skGoalieAnimStart(g, GP_COVER, P.y > g.y ? 1 : -1, .3); g.an.i = .07; return true; }
  // the shooter's King of the Rebound: the puck comes off him right to a teammate
  if (S && S->otk && shooter && part != GT_GLOVE && rnd() < (S->otk == 1 ? .4 : S->otk == 2 ? .7 : 1)) {
    Skater *al = nullptr; double bd = 1e9; for (Skater *q : SK->T[shooter->team].on) if (q != shooter && q->stun <= 0) { double dd = hyp(q->x - g.x, q->y - g.y); if (dd < bd) { bd = dd; al = q; } }
    if (al) { Pt st2 = stickPt(al); double dx = st2.x - P.x, dy = st2.y - P.y, dd = hyp(dx, dy); if (!dd) dd = 1; double v = clamp(dd * 1.6, 18, 46);
      P.vx = dx / dd * v; P.vy = dy / dd * v; P.bz = 0; P.bvz = 0; P.hasShot = false; P.passTo = al; P.lastPasser = nullptr; P.pl = false; P.mag = 6; g.fum = SK->gt + .8; skPkFire(shooter, PK_OTKING);
      if (shooter->team == 0) pushFeed("REBOUND RIGHT TO " + upper(al->nm), "#ffd54a"); return true; } }
  if (part == GT_GLOVE) {
    // THE GLOVE catches: a good glove (high or low, wherever this one was) holds it - no rebound, a faceoff
    double q = sk(high ? gs.gh : gs.gl), c = clamp(.3 + .64 * q - std::max(0.0, spd - 95) / 320 - (1 - g.ast / 100) * .1 + .1 * (g.form + g.conf), .15, .98);
    if (rnd() < c || spd < 32) { if (shooter && shooter->user) pushFeed(high ? "GLOVE SAVE" : "LOW GLOVE SAVE", "#cbd5e1"); g.flashT = SK->gt; skCover(g, 0); return true; }
    g_fs.svK = 0; loose(3, 9, .9); P.bvz = rand(1.5, 3.5); P.wob = 1; return done("BOBBLED IT!");
  }
  if (part == GT_BLOCKER) {
    // THE BLOCKER steers it away: a good one puts it in the corner or onto a teammate's stick; a bad one leaves a
    // rebound in the slot - and now and then it squeaks off the blocker and behind him
    double q = sk(high ? gs.bh : gs.bl);
    if (rnd() < .35 + .63 * q) {   // (a touch better than before: the sprawl makes the bad ones costlier)
      Skater *mate = nullptr; double md = 1e9;
      if (rnd() < .3 + .35 * q) for (Skater *m : SK->T[g.team].on) { if (m->stun > 0) continue; double fx = (m->x - g.x) * d, dd = hyp(m->x - g.x, m->y - g.y); if (fx > 4 && dd < 48 && (m->y - g.y) * blkSide > -6 && dd < md) { md = dd; mate = m; } }
      if (mate) { g_fs.svK = 1; Pt st2 = stickPt(mate); double dx = st2.x - P.x, dy = st2.y - P.y, dd = std::max(1.0, hyp(dx, dy)), v = clamp(dd * 1.5, 20, 40); P.vx = dx / dd * v; P.vy = dy / dd * v; P.bvz = 0;
        P.hasShot = false; P.passTo = mate; P.lastPasser = nullptr; P.mag = 3; g.fum = SK->gt + .5; skPuckJolt(spd, .6); return true; }
      double cx = defendX(g.team) + d * rand(2, 14), cyy = RK.cy + blkSide * (RK.Wd / 2 - 2), dx = cx - P.x, dy = cyy - P.y, dd = std::max(1.0, hyp(dx, dy)), v = rand(26, 40);
      g_fs.svK = 2; P.vx = dx / dd * v; P.vy = dy / dd * v; P.bvz = rand(0, 2); return done(nullptr); }
    if (rnd() < .14 * (1 - q)) { P.vx = -d * rand(5, 11); P.vy = (RK.cy - P.y) * rand(.5, 1.2); P.bz = 0; P.bvz = 0; P.wob = .8; return done(nullptr); }   // off the blocker and in behind him
    g_fs.svK = 4; { const double a = (rnd() < .5 ? -1 : 1) * rand(.4, 1.05); away(a, rand(11, 22)); } P.bvz = rand(0, 3); done("REBOUND!"); skSprawlCheck(g); return true;   // (off the blocker, out wide more than back up the slot)
  }
  if (part == GT_PAD || part == GT_STICK) {
    // THE PADS (and the stick): kick it to the side with good pads, spit it out front with bad ones; a soft one off the
    // edge of a pad can keep trickling toward the line
    double q = sk(gs.pad);
    if (spd < 34) { g_fs.svK = 10; loose(1.5, 4, 1.2); P.bvz = 0; return done(nullptr); }
    if (edge > .72 && rnd() < .18 * (1 - q)) { P.vx *= .13; P.vy *= .2; P.bz = 0; P.bvz = 0; P.wob = .9; P.x -= n[0] / std::max(1e-6, hn) * .3; P.y -= n[1] / std::max(1e-6, hn) * .3; return done(nullptr); }   // a trickler
    if (rnd() < .4 + .5 * q) { g_fs.svK = 6; double sd = std::fabs(n[1]) > .2 ? sgn(n[1]) : (rnd() < .5 ? -1 : 1); P.vx = d * rand(0, 9); P.vy = sd * rand(24, 36); P.bvz = rand(0, 1.5); return done(nullptr); }   // (kicked away to the corner - along the goal line, not out into the slot)
    g_fs.svK = 7; { const double a = (rnd() < .5 ? -1 : 1) * rand(.35, 1.0); away(a, rand(6, 15)); } P.bvz = rand(0, 2); done("REBOUND!"); skSprawlCheck(g); return true;   // (a rebound - more often wide of the slot than straight back out)
  }
  if (part == GT_HEAD) { g_fs.svK = 8; loose(6, 13, .9); P.bvz = rand(5, 8); P.wob = 1; return done("OFF THE MASK!"); }
  // the chest, the arms, the legs: it isn't caught - it drops. A good chest takes the pace off it so it dies right at
  // his feet, where he can get his glove on it; a bad one lets it bounce out in front of him
  { double q = sk(gs.chs);
    if (spd < 40 || rnd() < .42 + .48 * q) { g_fs.svK = 9; P.vx = d * rand(.4, 1.6 + 2.4 * (1 - q)); P.vy = rand(-1, 1) * (1.2 + 2 * (1 - q)); P.bvz = 0; P.hasShot = false; P.passTo = nullptr; P.lastPasser = nullptr; g.fum = SK->gt + .1; skPuckJolt(spd, .7); return true; }
    g_fs.svK = 9; loose(3, 9, 1.0); P.bvz = rand(0, 2); return done("REBOUND!"); }
}

// ---------------------------------------------------------------- your skater
static Pt skStickTarget(const Skater *p, double rx, double &h) {
  double ax = attackX(p->team), d = tdir(p->team);
  if (skInZone(p)) { double ty = RK.cy + rx * (RK.post + 3.2); if (QO.autoAim) { ty = clamp(ty, RK.cy - RK.post + .6, RK.cy + RK.post - .6); h = std::min(h, .95); } return {ax, ty}; }
  double vx = d, vy = clamp(rx, -1, 1) * 1.4, l = hyp(vx, vy); h = std::min(h, .35); return {p->x + vx / l * 60, p->y + vy / l * 60};
}
static void skShotFake(Skater *p, double rx, double hIn) {
  Goalie &g = SK->T[1 - p->team].g;
  p->fakeA = .32; sfx(S_PASS, .25, 1.4);   // the stick move, bite or not
  if (g.out || g.user) return;
  double dn = hyp(attackX(p->team) - p->x, RK.cy - p->y); if (dn > 55) return;
  double rd = g.gs.rd, h = hIn; Pt T = skStickTarget(p, rx, h);
  double bite = clamp(.88 - (rd - 40) / 59 * .9, .04, .85) * (dn < 30 ? 1.1 : .85);
  if (rnd() < bite) {
    double side = T.y > g.y ? 1 : -1; Pose pose = rd < 60 && rnd() < .5 ? GP_DIVE : hIn > .45 ? GP_HI : GP_KICK;
    skGoalieAnimStart(g, pose, side, .35); skGoalieAim(g, T.y - g.y, hIn); g.hasBite = true; g.bite = {.5, side}; g.cd = SK->gt + .45 + (70 - clamp(g.gs.rec, 40, 99)) * .008;
    // ...but a goalie with quick reflexes can catch himself: a hard push off his skate back across to close the gap
    // (the better his REFLEXES, the more likely and the sooner). A dive is too far gone to push out of
    double rk = clamp((gAg(g) - 40) / 59, 0, 1);
    if (pose != GP_DIVE && rnd() < .08 + rk * .67) g.pushAt = SK->gt + .26 - rk * .12;
    if (p->user) { award(1); pushFeed(xpTag("HE BIT ON THE FAKE!", 1), "#7CFC9A"); }
  } else if (p->user) pushFeed("HE DIDN'T BUY IT", "#94a3b8");
}
Pt skATarget(const Skater *p, double mx, double my, bool &none) {
  double m = hyp(mx, my), ax = attackX(p->team), d = tdir(p->team); none = false;
  if (m < .3) { if (skInZone(p) && QO.autoAim) { none = true; return {0, 0}; } return {p->x + std::cos(p->ang) * 60, p->y + std::sin(p->ang) * 60}; }
  if (skInZone(p) && mx * d > .05) { double ty = p->y + my / mx * (ax - p->x); if (QO.autoAim) ty = clamp(ty, RK.cy - RK.post + .6, RK.cy + RK.post - .6); return {ax, ty}; }
  return {p->x + mx / m * 60, p->y + my / m * 60};
}
static double skAutoHeight(const Skater *p, ShotKind kind, bool hasT, Pt T) {
  double acc = kind == SH_SLAP ? p->at.lacc : p->at.wacc; Goalie &g = SK->T[1 - p->team].g;
  if (rnd() < clamp(.25 + acc * .07, .25, .95)) { double side = hasT ? (T.y > g.y ? 1 : -1) : 1; bool glove = g.team == 0 ? side < 0 : side > 0; double hi = glove ? g.gs.gh : g.gs.bh, lo = std::min(glove ? g.gs.gl : g.gs.bl, g.gs.pad + 4);
    return rnd() < clamp(.5 + (lo - hi) * .02, .2, .8) ? rand(.72, .92) : rand(.04, .18); }
  return rand(.35, .6);
}
// THE SHOOTING STICK (NHL style). Push the right stick UP to prime a wrist shot, PULL it BACK to wind up a slap shot;
// let go (back to centre) to shoot. Once it's primed the whole half circle counts: slide the stick left / right while
// holding to aim across the net (you keep skating). A loaded slap shot pushed all the way up is a fake.
Pt skAimTarget(const Skater *p) {   // where the held shot is aimed (SK->rs.rx: -1 left .. 1 right across the net)
  double ax = attackX(p->team), d = tdir(p->team), a = SK->rs.rx;
  if (skInZone(p)) { double ty = RK.cy + a * (RK.post + .6) * d; if (QO.autoAim) ty = clamp(ty, RK.cy - RK.post + .6, RK.cy + RK.post - .6); return {ax, ty}; }
  double ang = std::atan2(RK.cy - p->y, ax - p->x) + a * .6 * d; return {p->x + std::cos(ang) * 60, p->y + std::sin(ang) * 60};
}
double skShotOpen(const Skater *u, double ty) {
  // trace the shot from the puck to that spot on the goal line (rising to about mid-net) against the goalie's real body
  double ax = attackX(u->team); if (std::fabs(ty - RK.cy) > RK.post - .2) return -1;
  Goalie &g = SK->T[1 - u->team].g; if (g.out) return 1;
  const Puck &P = SK->puck; double z1 = .45 * PZ;
  double gt0 = ax == P.x ? 0 : clamp((g.x - 9 - P.x) / (ax - P.x), 0, 1), gt1 = ax == P.x ? 1 : clamp((g.x + 9 - P.x) / (ax - P.x), 0, 1);   // only near him
  if (gt0 > gt1) std::swap(gt0, gt1);
  for (int i = 0; i <= 10; i++) { double t = gt0 + (gt1 - gt0) * i / 10.0, x = P.x + (ax - P.x) * t, y = P.y + (ty - P.y) * t, z = .1 + (z1 - .1) * std::min(1.0, t * 3);
    if (skGoalieTouch(g, x, y, z, PUCK_R, nullptr, nullptr) >= 0) return 0; }
  return 1;
}
double skAimSpread(const Skater *u) { bool sl = SK->rs.kind == 1; double acc = sl ? u->at.lacc : u->at.wacc; return ((11 - acc) * (sl ? 1.1 : .82) + 1.2) * PI / 180; }
static bool skBehindNet(const Skater *p);
void skGoal(int team);
static void skStickA(Skater *p, const Input &I, double dt, double mx, double my) {
  (void)mx; (void)my;
  auto &RS = SK->rs; double rx = I.rsx, ry = I.rsy, m = I.rsm; bool mine = SK->puck.owner == p;
  if (QO.shotB) {   // SHOT TYPE B: the right stick only aims; tap R = wrist shot, hold R = slap wind-up, let go = fire
    if (!mine) { RS.dn = false; RS.aim = false; p->wind = 0; return; }
    RS.aim = m > .25; if (RS.aim && !RS.dn) RS.rx = clamp(rx * 1.3, -1, 1);   // tilting the stick to aim shows the cone
    if (I.rDown) { if (!RS.dn) { RS.dn = true; RS.kind = 0; RS.t = 0; } RS.t += dt; if (RS.t > .2) RS.kind = 1;
      RS.rx = m > .2 ? clamp(rx * 1.3, -1, 1) : 0; p->wind = RS.kind ? std::min(1.0, (RS.t - .2) / .32) : 0; p->wk = RS.kind; return; }
    if (!RS.dn) return;
    RS.dn = false; p->wind = 0; RS.rx = m > .2 ? clamp(rx * 1.3, -1, 1) : RS.rx;
    ShotKind K = RS.kind ? SH_SLAP : SH_WRIST; double ch = RS.kind ? clamp((RS.t - .35) / .75, 0, 1) : clamp(.25 + p->at.wpow * .075, 0, 1);
    Pt T = skAimTarget(p); double h = skAutoHeight(p, K, true, T); skShoot(p, T.x - p->x, T.y - p->y, ch, K, skInZone(p) ? h : .1); return; }
  if (m < .25) SK->rsCtrT = SK->gt;
  if (!RS.dn) {
    if (!mine || m < .45) return;
    // a stick already pushed when the puck reaches him (a stick check, the end of the last shot) doesn't load a shot:
    // it has to come back to the middle first - or have been there just before the pass arrived (a one-timer)
    if (SK->rsCtrT < p->gotT - .25) return;
    if (skBehindNet(p)) return;   // behind the net the stick up / down is the lacrosse flick, not a shot
    if (std::fabs(rx) > std::fabs(ry) * 1.4) return;   // mostly sideways: a flick (dribble / fake), not a shot
    if (ry < -.3) { RS.dn = true; RS.kind = 0; } else if (ry > .3) { RS.dn = true; RS.kind = 1; } else return;
    RS.t = 0; RS.rx = 0; }
  if (!mine) { RS.dn = false; p->wind = 0; return; }
  if (m >= .25) {   // still held (anywhere in the half circle): aim and load
    RS.t += dt; RS.rx = clamp(rx * 1.3, -1, 1);
    p->wind = RS.kind ? std::min(1.0, RS.t / .32) : std::min(.3, RS.t / .25); p->wk = RS.kind;
    if (RS.kind == 1 && ry < -.75 && RS.t > .15) { if (SK->gt > SK->fakeCd) { skShotFake(p, RS.rx * tdir(p->team), .5); SK->fakeCd = SK->gt + 3; } RS.dn = false; p->wind = 0; }
    return; }
  // let go: the shot
  RS.dn = false; p->wind = 0;
  ShotKind K = RS.kind ? SH_SLAP : SH_WRIST;
  double ch = RS.kind ? clamp((RS.t - .15) / .75, 0, 1) : clamp(.25 + p->at.wpow * .075, 0, 1);
  Pt T = skAimTarget(p); double h = skAutoHeight(p, K, true, T);
  skShoot(p, T.x - p->x, T.y - p->y, ch, K, skInZone(p) ? h : .1);
}
// RIGHT-STICK FLICKS with the puck (both shot types; not while a shot is loaded):
//  - LEFT-RIGHT (or right-left) quickly, outside the offensive zone: a DRIBBLE - the puck shifts forehand to backhand
//    and back. For about a second after, poke checks are less likely to work (more so with better hands); fumbles it
//    now and then with bad hands
//  - LEFT-RIGHT in the offensive zone: a SHOT FAKE (the goalie may bite). Costs stamina, then a 3 s cooldown (a flick
//    while it's cooling down is a dribble)
//  - UP-DOWN (or down-up) quickly from BEHIND THE NET: the LACROSSE MOVE
static double handK(const Skater *p) { return clamp((p->at.hand - 3.5) / 6.5, 0, 1); }
static bool skBehindNet(const Skater *p) { double d = tdir(p->team), b = (p->x - attackX(p->team)) * d; return b > .5 && b < 14 && std::fabs(p->y - RK.cy) < 13; }
void skLaxResolve(Skater *p) {
  Puck &P = SK->puck; if (P.owner != p) return;
  Goalie &g = SK->T[1 - p->team].g; double d = tdir(p->team), ax = attackX(p->team);
  // perfect hands (99) against the weakest goalie: 35%. Average hands against an average goalie: about 1 in 8
  double gk = g.out ? 1 : clamp(1 - (clamp(g.gs.rd, 40, 99) - 40) / 59 * .35, .65, 1), q = std::min(.35, (.04 + handK(p) * .31) * gk), r = rnd();
  if (p->user) { SK->me.shots++; fillStat("hand", .03); }
  if (r < q) {   // tucked under the bar
    skRelease(p); double side = p->y > RK.cy ? 1 : -1;
    P.x = ax + d * .5; P.y = RK.cy + side * (RK.post - .8); P.bz = PZ * .8; P.vx = d * 6; P.vy = -side * 2; P.bvz = 0;
    P.hasShot = true; P.shot = Shot(); P.shot.team = p->team; P.shot.by = p; P.shot.spd = 30; P.shot.h = .85; P.shot.lax = true; P.last = p; P.passTo = nullptr; P.mag = 0;
    if (!p->user) { extern int g_aiStat[12]; g_aiStat[5]++; } sfx(S_WRIST, .6, 1.1); skGoal(p->team); return; }
  skRelease(p); p->cool = .6;
  double side = p->y > RK.cy ? 1 : -1;
  if (r < q + (1 - q) * .55 && !g.out) {   // the goalie gets a piece of it: a shot on goal, puck drops off the side of the net
    SK->T[p->team].sog++; if (p->user) SK->me.sog++; P.x = ax - d * .8; P.y = RK.cy + side * (RK.post + .8); P.bz = PZ * .6; P.vx = -d * rand(6, 14); P.vy = side * rand(4, 10); P.bvz = rand(2, 4);
    P.last = p; P.hasShot = false; P.ice = -1; pushFeed("LACROSSE ATTEMPT - STOPPED", "#94a3b8"); sfx(S_SAVE, .6, 1); }
  else {   // off the blade
    P.x = p->x + std::cos(p->ang) * 1.6; P.y = p->y + std::sin(p->ang) * 1.6; P.bz = 2.2; P.vx = p->vx * .4 + rand(-5, 5); P.vy = p->vy * .4 + rand(-5, 5); P.bvz = 0;
    P.last = p; P.hasShot = false; P.ice = -1; pushFeed("LOST IT OFF THE BLADE", "#94a3b8"); }
}
static void skStickFlicks(Skater *p, Input &I) {
  auto &F = SK->fl; double rx = I.rsx, ry = I.rsy, now = SK->gt; const double W = .32;   // both ends of the flick inside about a third of a second
  bool lN = rx < -.7 && std::fabs(ry) < .6, rN = rx > .7 && std::fabs(ry) < .6, uN = ry < -.7 && std::fabs(rx) < .6, dN = ry > .7 && std::fabs(rx) < .6;
  bool lE = lN && now - F.lT > .05, rE = rN && now - F.rT > .05, uE = uN && now - F.uT > .05, dE = dN && now - F.dT > .05;   // (edges: just got there)
  if (lN) F.lT = now; if (rN) F.rT = now; if (uN) F.uT = now; if (dN) F.dT = now;
  // up-down from behind the net: lacrosse
  if (skBehindNet(p) && ((uE && now - F.dT < W && F.dT > F.uT - W) || (dE && now - F.uT < W && F.uT > F.dT - W)) && now > SK->laxCd && SK->puck.owner == p) {
    F.uT = F.dT = -9; SK->laxCd = now + 4; p->lax = .42; p->laxT0 = now; p->st = std::max(0.0, p->st - 6);
    p->dbT = p->y > RK.cy ? 1 : -1; pushFeed("LACROSSE!", "#fbbf24"); sfx(S_PASS, .4, 1.3); return; }
  if (!((lE && now - F.rT < W) || (rE && now - F.lT < W))) return;
  F.lT = F.rT = -9;
  double fx = std::cos(p->ang), fy = std::sin(p->ang), lx = -fy, ly = fx, s = I.ax * lx + I.ay * ly;   // where the flick ended, across his facing
  if (skInZone(p) && hyp(attackX(p->team) - p->x, RK.cy - p->y) <= 55 && now > SK->fakeCd && p->st > 8) {   // (in range for the goalie to care)
    SK->fakeCd = now + 3; p->st = std::max(0.0, p->st - 10); p->dbT = s > 0 ? .6 : -.6; p->drib = .35;
    skShotFake(p, clamp(s, -1, 1), .5); return; }
  if (now < SK->dribCd) return;
  SK->dribCd = now + .16; p->dbT = s > 0 ? 1 : -1; p->drib = 1.0;
  if (rnd() < clamp(.1 - handK(p) * .095, .005, .1)) {   // bad hands: it gets away from him
    Puck &P = SK->puck; skRelease(p); P.vx = p->vx + lx * (s > 0 ? 1 : -1) * rand(6, 11); P.vy = p->vy + ly * (s > 0 ? 1 : -1) * rand(6, 11); P.last = p; P.ice = -1; pushFeed("FUMBLED IT", "#94a3b8"); return; }
  fillStat("hand", .004);
}
Want skUserControl(Skater *p, Input &I, double dt) {
  Puck &P = SK->puck; bool mine = P.owner == p, teamHas = P.owner && P.owner->team == p->team;
  double mx = I.mx, my = I.my, m = hyp(mx, my); if (m > 1) { mx /= m; my /= m; }
  auto &RS = SK->rs; if (m > .3) { SK->lastMx = mx; SK->lastMy = my; }
  p->swOn = false; p->back = false;
  if (mine && RS.dn) { I.spin = false; I.sprint = false; }
  { double cs = hyp(p->vx, p->vy), dot = cs > 1 && m > .2 ? (mx * p->vx + my * p->vy) / (cs * std::min(1.0, m)) : 1;
    // a HARD STOP is a snap: the stick along his skating, then through the middle, then hard the other way, all inside
    // about a fifth of a second. Rolling the stick around the rim (a turn) never passes the middle, so it never stops him
    if (dot > .3 && m > .55) SK->dimeOk = SK->gt;
    if (m < .4) SK->stkCtrT = SK->gt;
    bool snap = SK->stkCtrT >= SK->dimeOk && SK->gt - SK->dimeOk < .2;
    if (cs > 12 && m > .8 && dot < -.8 && snap && !(I.lb && SK->puck.owner != p) && !(p->hs > 0) && !(p->hsCd > SK->gt) && p->dash <= 0) {
      double sk = clamp((p->at.agl - 3.5) / 6.5, 0, 1); p->hs = .32; p->hsCd = SK->gt + .7; p->st = std::max(0.0, p->st - (20 - sk * 10)); p->stT = std::max(p->stT, 1.0); } }
  bool busy = mine && (RS.on || RS.dn);
  if (busy) { I.spin = false; I.sprint = false; }
  if (mine && I.spin) skSpin(p);
  if (mine && I.lpass >= 0 && !RS.dn) { Skater *to = skMateFor(I.lpass); if (to) { skPass(p, to); SK->xh.on = false; } }
  if (p->spin > 0) { p->wind = 0; double ms = skMaxSpd(p); return {mx * ms, my * ms}; }
  // THE LACROSSE MOVE in progress: scooped up onto the blade behind the net, a moment to cradle it (he slows, nothing
  // else works), then the tuck. It never goes in more than 35% of the time, even with perfect hands against a bad
  // goalie - most of them get stopped or fall off the blade
  if (p->lax > 0) {
    if (P.owner != p) p->lax = 0;
    else { p->lax -= dt; I.spin = false; I.sprint = false; RS.dn = false; p->wind = 0;
      if (p->lax <= 0) { p->lax = 0; skLaxResolve(p); }
      return {mx * 9, my * 9}; } }
  if (mine && !RS.dn && !(p->hasDk)) skStickFlicks(p, I);
  if (mine) {
    if (I.dkP && !RS.dn) skDeke(p, skDekeSide(p, mx, my));
    p->dkHeld = I.dk;
    skStickA(p, I, dt, mx, my);
    if (I.tri && P.owner == p && !RS.dn) { skPass(p, skBestPassTarget(p, I.mx, I.my), 0, true); SK->xh.on = false; }
    auto &X = SK->xh;
    if (I.pass && I.xdown && !X.on) { X.on = true; X.t = 0; }
    else if (I.pass && !X.on) skPass(p, skBestPassTarget(p, I.mx, I.my));
    if (X.on) { if (I.xdown) X.t += dt; else { double pw = X.t < .22 ? 0 : std::min(1.0, (X.t - .22) / .4); X.on = false; X.t = 0; if (P.owner == p) skPass(p, skBestPassTarget(p, I.mx, I.my), pw); } }
    if (I.ppass && P.owner == p) skPass(p, skBestPassTarget(p, I.mx, I.my), 1);
  } else {
    p->wind = 0; p->wl = 0; RS.on = false; SK->xh.on = false;
    // THE POKE CHECK: hold L and sweep the right stick side to side. The blade follows the stick across the front of
    // him; sweep it through the puck and it's knocked loose (stickhandling against his hands), sweep it through his
    // skates instead and it can be a trip (less often the better your stick, more often the more you hack). A quick
    // R + the right stick (since 0.7c; was L). R with the right stick left alone is still the sprint (shot type A).
    { auto &W = SK->sw; bool rOn = I.rb && !(p->block > 0) && p->stun <= 0;
      if (rOn && !W.lHeld) { W.lHeld = true; W.l0 = SK->gt; W.moved = false; W.has = false; }
      if (!I.rb) W.lHeld = false;
      if (rOn && I.rsm > .3) W.moved = true;   // the right stick's in play: this is a poke, not a sprint
      p->swOn = false;
      if (rOn && W.moved) { I.sprint = false;
        double fx = std::cos(p->ang), fy = std::sin(p->ang), lx = -fy, ly = fx;
        double s = clamp(I.ax * lx + I.ay * ly, -1, 1) * std::min(1.0, I.am / .9); if (I.am < .2) s = 0;   // the stick across his facing
        // the blade swings on an arc a stick's length out (about 4 ft): the puck has to be out there, not under his feet
        double th = s * 1.05, R = 4.2, bx = p->x + (fx * std::cos(th) + lx * std::sin(th)) * R, by = p->y + (fy * std::cos(th) + ly * std::sin(th)) * R;
        double obx = W.has ? p->bx : bx, oby = W.has ? p->by : by, sv = W.has ? (s - W.s) / std::max(dt, 1e-3) : 0;
        p->swOn = true; p->bx = bx; p->by = by; W.has = true; W.s = s; W.cd = std::max(0.0, W.cd - dt);
        auto segD = [&](double qx, double qy) { double dx = bx - obx, dy = by - oby, L2 = dx * dx + dy * dy, t = L2 > 1e-6 ? clamp(((qx - obx) * dx + (qy - oby) * dy) / L2, 0, 1) : 0;
          return hyp(qx - (obx + dx * t), qy - (oby + dy * t)); };
        if (std::fabs(sv) > 2.5 && W.cd <= 0) {   // a real sweep, not the stick resting out to one side
          double dir = sv > 0 ? 1 : -1, kx = lx * dir, ky = ly * dir; Skater *c = P.owner && P.owner->team != p->team ? P.owner : nullptr;
          if (segD(P.x, P.y) < 1.15 && !(c && c->spin > 0)) {
            W.cd = .3; p->pokeA = .2; std::vector<double> keep; for (double t : p->pokes) if (SK->gt - t < 2.6) keep.push_back(t); keep.push_back(SK->gt); p->pokes = keep;
            if (!c) { if (!P.owner) { P.vx = P.vx * .3 + kx * 18; P.vy = P.vy * .3 + ky * 18; P.ice = -1; } }
            else {
              // from behind him (his back to you, close): it's a STICK LIFT - surer, and it hardly ever trips him
              const double cfx = std::cos(c->ang), cfy = std::sin(c->ang), bk = hyp(p->x - c->x, p->y - c->y) < 4.6 && ((p->x - c->x) * cfx + (p->y - c->y) * cfy) < -1;
              bool won = skSweepWin(p, c) || (bk && rnd() < .3);
              if (won) { if (c->windT > 0) { c->windT = 0; c->wind = 0; } skRelease(c); c->cool = .6; p->cool = std::max(p->cool, .3);
                double sp = bk ? rand(6, 12) : rand(20, 30); P.vx = kx * sp + fx * 6 + c->vx * .3; P.vy = ky * sp + fy * 6 + c->vy * .3; P.last = c; P.hasShot = false; P.passTo = nullptr; P.ice = -1;
                SK->me.tk++; award(1); fillStat("hand", .02); pushFeed(xpTag(bk ? "STICK LIFT!" : "POKE CHECK!", 1), "#7CFC9A"); sfx(S_PASS, .5, rand(.9, 1)); if (bk) g_fs.lifts++; }
              else if (rnd() < clamp(.1 - p->at.hand * .008, .02, .1) * (1 + std::max(0, (int)p->pokes.size() - 1) * 1.2) * (bk ? .3 : 1)) { c->stun = std::max(c->stun, .5); skPenalty(p, bk ? "SLASHING" : "TRIPPING"); } }
          } else if (c && segD(c->x, c->y) < .95) {   // through his skates, not the puck: too close to him
            W.cd = .3; std::vector<double> keep; for (double t : p->pokes) if (SK->gt - t < 2.6) keep.push_back(t); keep.push_back(SK->gt); p->pokes = keep;
            double tr = clamp(.42 - p->at.hand * .032, .06, .42) * (1 + std::max(0, (int)p->pokes.size() - 1) * .35);
            if (rnd() < tr) { c->stun = std::max(c->stun, .5); skPenalty(p, "TRIPPING"); } }
        }
      } else W.has = false; }
    if (I.block) skBlock(p);
    // BACK-CHECKING: hold L without the puck and he skates backwards, square to the play (facing the far end), the way a
    // defender gaps up on a rush - stick out front for the poke. Slower than skating forwards, no hard stops
    p->back = I.lb && p->stun <= 0 && !(p->block > 0);
    bool cv = false; double cvx = 0, cvy = 0, pw = 1;
    { auto &C = SK->ck;
      // THE CHECK (since 0.7d, was holding O): pull the right stick DOWN to load it - the longer it's held, the bigger
      // the hit - then FLICK IT UP to throw it. Let the stick come back without the flick and the check's off (no hit,
      // no stamina spent). A quick down-up is a bump. X while it's loading calls it off too. Not with R held (that's
      // the poke sweep)
      bool down = I.rsy > .6 && std::fabs(I.rsx) < .75 && !I.rb, up = I.rsy < -.55 && std::fabs(I.rsx) < .8;
      if (C.dn && I.pass) { C.dn = false; C.t = 0; C.cancel = true; I.pass = false; }
      if (!down && I.rsm < .3) C.cancel = false;
      if (down && !teamHas && !C.cancel) { if (!C.dn) { C.dn = true; C.t = 0; } C.t = std::min(.9, C.t + dt); C.upT = SK->gt; }
      else if (C.dn) {
        if (up && SK->gt - C.upT < .3) { C.dn = false; pw = C.t < .22 ? .5 : .85 + std::min(1.0, (C.t - .22) / .6) * .6; cv = true; }   // flicked up: the hit
        else if (SK->gt - C.upT >= .3 || teamHas) { C.dn = false; C.t = 0; } }   // came back, no flick: never mind
      if (cv) { if (m > .3) { cvx = mx; cvy = my; }
        else { Skater *tg = nullptr; if (P.owner && P.owner->team != p->team) tg = P.owner;
          else { double bd = 1e9; for (Skater *o : SK->T[1 - p->team].on) { double dd = hyp(o->x - p->x, o->y - p->y); if (dd < bd) { bd = dd; tg = o; } } }
          if (tg) { cvx = tg->x - p->x; cvy = tg->y - p->y; } else { cvx = std::cos(p->ang); cvy = std::sin(p->ang); } } } }
    if (I.hasRel && !teamHas) { cv = true; cvx = I.relx; cvy = I.rely; pw = 1; }
    if (cv) { SK->lastCkPw = pw; skStartCheck(p, cvx, cvy, pw); }
    if (I.pass) {
      if (teamHas) SK->callPass = .9;
    }
  }
  double ms = skMaxSpd(p);
  if (p->dash > 0) return {p->dx * ms * 1.45, p->dy * ms * 1.45};
  if (mine && RS.dn) return {mx * ms * (RS.kind ? .55 : .85), my * ms * (RS.kind ? .55 : .85)};   // you keep skating while you aim (slower winding up a slapper)
  if (p->wind > 0 || p->wl > 0 || RS.on) return {mx * ms * .72, my * ms * .72};
  return {mx * ms, my * ms};
}
static void skUserFree(Skater *p, double dt) {
  Input I = skInput(); Want w = skUserControl(p, I, dt);
  p->vx += (w.vx - p->vx) * std::min(1.0, dt * 4); p->vy += (w.vy - p->vy) * std::min(1.0, dt * 4); p->x += p->vx * dt; p->y += p->vy * dt; skBoardsP(p, 1.3, .2);
}

// ---------------------------------------------------------------- the CPU skaters
// a CPU sweep poke at its halfway point: did the blade go through his puck, or his skates?
int g_aiStat[12] = {0};   // tests: dribbles, fumbles, fakes, bites, lacrosse tries, lacrosse goals, sweeps, sweep wins, sweep trips, back-skate frames, checks, big checks
static void skAISweepHit(Skater *p) {
  Puck &P = SK->puck; Skater *c = P.owner && P.owner->team != p->team ? P.owner : nullptr; if (!c) return;
  double dP = hyp(P.x - p->x, P.y - p->y), dC = hyp(c->x - p->x, c->y - p->y);
  std::vector<double> keep; for (double t : p->pokes) if (SK->gt - t < 2.6) keep.push_back(t); keep.push_back(SK->gt); p->pokes = keep; g_aiStat[6]++;
  if (std::fabs(dP - 4.2) < 1.3 && !(c->spin > 0)) {
    bool won = skSweepWin(p, c) && rnd() < (c->user ? SKD().poke * 1.35 : 1) * .8;
    if (won) { g_aiStat[7]++; if (c->windT > 0) { c->windT = 0; c->wind = 0; } skRelease(c); c->cool = .6; p->cool = std::max(p->cool, .3);
      double fx = std::cos(p->ang), fy = std::sin(p->ang), sp = rand(18, 28); P.vx = -fy * p->swDir * sp + fx * 6 + c->vx * .3; P.vy = fx * p->swDir * sp + fy * 6 + c->vy * .3; P.last = c; P.hasShot = false; P.passTo = nullptr; P.ice = -1;
      sfx(S_PASS, sndAt(P.x, P.y) * .5, rand(.9, 1)); if (c->user) pushFeed("POKED AWAY", "#ff7a7a"); }
    else if (rnd() < clamp(.1 - p->at.hand * .008, .02, .1) * .2) { g_aiStat[8]++;   // (CPU defenders are disciplined: rarely called)
      c->stun = std::max(c->stun, .5); skPenalty(p, rnd() < .55 ? "TRIPPING" : "SLASHING"); } }   // (his skates or his stick)
  else if (dC < 3.0 && rnd() < clamp(.42 - p->at.hand * .032, .06, .42) * .07) { g_aiStat[8]++; c->stun = std::max(c->stun, .5); skPenalty(p, "TRIPPING"); }
}
// CLEARING, CHIPPING, DUMPING - the NHL's way when there's nothing on. In his own end with a man on him and no
// outlet: off the glass, up the boards, around the back, or a flip out over the sticks (a clear that goes the length
// is icing; a hard one off the glass can go out of play). Over the red line into a set defence with no play to make -
// or his line's shift run long - in it goes, deep, for the chase (dump and change)
static bool skAIClear(Skater *p, Skater *best, double bv, double nearO) {
  Team &T = SK->T[p->team]; const double d = tdir(p->team), ownX = defendX(p->team), ownBlue = skBlueX(1 - p->team), attBlue = skBlueX(p->team);
  const double wallD = std::min(p->y, RK.Wd - p->y), side = p->y < RK.cy ? -1 : 1, wallY = side < 0 ? .5 : RK.Wd - .5;
  const bool longShift = T.lines.size() > 1 && T.lineT > skShiftLenPub(T.li);
  const double hk = clamp((p->at.hand - 3.5) / 6.5, 0, 1);   // (good hands would rather keep it)
  // ---- in his own end, pressured, nothing open
  if ((p->x - ownBlue) * d < 0) {
    if (nearO > 5.5 || (best && bv > .3)) return false;
    // (ice to skate into - nobody between him and the way out - and he carries it out instead)
    bool room = true; for (Skater *o : SK->T[1 - p->team].on) if ((o->x - p->x) * d > -1.5 && std::fabs(o->y - p->y) < 9 && hyp(o->x - p->x, o->y - p->y) < 14) room = false;
    if (room && rnd() < .7) return false;
    double ch = .13 + (nearO < 4 ? .2 : 0) + (wallD < 9 ? .1 : 0) - hk * .1 + (longShift ? .15 : 0);
    if (rnd() > ch) return false;
    const bool behind = (p->x - ownX) * d < 1;
    if (nearO < 4 && (p->x - ownX) * d < 30 && rnd() < .22 + (longShift ? .2 : 0)) {   // heavy pressure deep in his end: fire it down the ice and get out (icing, often)
      skClear(p, attackX(p->team) + d * rand(-2, 8), RK.cy + rand(-28, 28), rand(74, 86), rand(0, 3), false); return true; }
    if (behind) {   // round the boards behind the net, up the far side
      skClear(p, ownX - d * 6, RK.cy - side * 30, rand(60, 74), 0, false); return true; }
    if (wallD < 11 && rnd() < .62) {   // off the glass and out: it should hit the glass about head high and drop at the blue line
      const double tx = ownBlue + d * rand(-6, 6), dist = hyp(tx - p->x, wallY - p->y), spd = rand(56, 70), tw = std::max(.12, dist / spd);
      const double Z = clamp(7.5 + (rnd() + rnd() + rnd() - 1.5) * 2.3, 4.2, 16), lift = (Z - .15 + .5 * PG * tw * tw) / tw;
      skClear(p, tx, wallY, spd, lift, false); return true; }
    if (wallD < 11) { skClear(p, ownBlue + d * rand(12, 30), wallY, rand(62, 76), 0, false); return true; }   // hard up the boards
    skClear(p, RK.L / 2 + d * rand(-12, 14), RK.cy + rand(-18, 18), rand(48, 60), rand(11, 15), false); return true;   // the flip out over the sticks
  }
  // ---- over the red line, closing on their blue line: dump it in?
  if ((p->x - RK.L / 2) * d > 1 && (attBlue - p->x) * d > -1 && (attBlue - p->x) * d < 18) {
    int set = 0; for (Skater *o : SK->T[1 - p->team].on) if ((o->x - p->x) * d > -2 && std::fabs(o->y - p->y) < 24 && (o->x - attBlue) * d < 26) set++;
    const bool change = longShift && !p->user && (p->team == 1 || !skProBench() || SK->uBench);
    double ch = change ? .75 : set >= 2 ? .42 - hk * .25 : set == 1 && nearO < 6 ? .18 - hk * .12 : 0;
    if (best && bv > .38) ch *= .3;
    if (ch <= 0 || rnd() > ch) return false;
    const bool far = rnd() < .6;   // (cross-ice to the far corner mostly; now and then chip it in his own side and chase)
    skClear(p, attackX(p->team) + d * rand(4, 9), RK.cy + (far ? -side : side) * rand(18, 30), rand(52, 66), rand(0, 2), true); return true;
  }
  return false;
}

// THE ATTACKING ZONE: the men without the puck take the spots an NHL line works from, by where the carrier is - down
// low or behind the net (the net front, the high slot), on the half-wall (the net front, the weak-side point, the low
// cycle), up at the point (a screen in front, the other point). Each keeps his spot unless swapping is clearly
// better (no shuffling every frame), and slides over to open a lane for the pass
static Pt skSupportSpot(Skater *p, Skater *car, Team &T) {
  const double d = tdir(p->team), ax = attackX(p->team), side = car->y < RK.cy ? -1 : 1, out = (ax - car->x) * d;
  Pt S[4];
  if (out < 12) { S[0] = {ax - d * 6.5, RK.cy - side * 3}; S[1] = {ax - d * 24, RK.cy - side * 9}; S[2] = {ax - d * 34, RK.cy + side * 16}; S[3] = {ax - d * 36, RK.cy - side * 18}; }
  else if (out < 40) { S[0] = {ax - d * 6.5, RK.cy + side * 2}; S[1] = {ax - d * 36, RK.cy - side * 14}; S[2] = {ax - d * 3, RK.cy + side * 21}; S[3] = {ax - d * 22, RK.cy - side * 19}; }
  else { S[0] = {ax - d * 5.5, RK.cy + side * 1.5}; S[1] = {ax - d * 33, RK.cy - side * 20}; S[2] = {ax - d * 14, RK.cy - side * 17}; S[3] = {ax - d * 14, RK.cy + side * 18}; }
  std::vector<Skater *> sup; for (Skater *q : T.on) if (q != car) sup.push_back(q);
  const int n = std::min((int)sup.size(), 4); if (n <= 0) return {p->x, p->y};
  // the power play (three on two): always a man up top - the carrier, or one of the two with him - for the point shot
  // and as the safety against the shorthanded rush; the other on the far side, for the pass across (the one-timer at
  // the far circle) or the back door. Only these two spots
  int ns = 4; { const Team &O = SK->T[1 - p->team];
    if (n == 2 && T.on.size() > O.on.size()) { ns = 2;
      if (out < 20) { S[0] = {ax - d * 8, RK.cy - side * 9}; S[1] = {ax - d * 35, RK.cy - side * 7}; }          // (him low: the back door, and the top)
      else if (out < 31) { S[0] = {ax - d * 24, RK.cy - side * 16}; S[1] = {ax - d * 36, RK.cy + side * 2}; }   // (on the half wall: the far circle, and the top)
      else { S[0] = {ax - d * 24, RK.cy - side * 16}; S[1] = {ax - d * 8, RK.cy + side * 4}; } } }               // (up top himself: the far circle, and the net front)
  // the best assignment of the n men to n of the spots (every way of doing it - at most 4 x 3 x 2): the distance each
  // skates, less a bonus for keeping the spot he has; a man the CPU doesn't drive (you) is wherever you put him
  int perm[4] = {0, 1, 2, 3}, best[4] = {0, 1, 2, 3}; double bc = 1e18;
  std::vector<int> idx = {0, 1, 2, 3};
  do { double c = 0; for (int i = 0; i < n; i++) { Skater *q = sup[(size_t)i]; const Pt &sp = S[idx[(size_t)i]]; double dd = hyp(sp.x - q->x, sp.y - q->y);
        if (q->user && !g_autoplay) dd *= .2; if (q->sup == idx[(size_t)i]) dd -= 9; if (idx[(size_t)i] >= ns) dd += 1e6; c += dd; }
       if (c < bc) { bc = c; for (int i = 0; i < 4; i++) best[i] = idx[(size_t)i]; } } while (std::next_permutation(idx.begin(), idx.end()));
  (void)perm; int mine = -1; for (int i = 0; i < n; i++) { sup[(size_t)i]->sup = best[i]; if (sup[(size_t)i] == p) mine = best[i]; }
  if (mine < 0) return {p->x, p->y};
  Pt t = S[mine];
  // open the lane: a man in the way of the pass to him - slide a few feet the way it opens
  if (mine > 0 && skLaneOpen(car->x, car->y, t.x, t.y, p->team) < 2) { double a = skLaneOpen(car->x, car->y, t.x, t.y - 5, p->team), b = skLaneOpen(car->x, car->y, t.x, t.y + 5, p->team); t.y += a > b ? -5 : 5; }
  return t;
}
// DEFENDING: the men not on the puck each take a man - goal side of him, tighter the closer he is to the net (out at
// the point, half way: the slot covered). Short-handed, the man left protects the slot. When they're breaking out of
// their own end, the man furthest from it stays high as the safety
static Pt skCoverSpot(Skater *p, Team &T, Team &O, Skater *car, Skater *press, double ownX, bool &have) {
  have = false; const double d = tdir(p->team);
  std::vector<Skater *> dfs; for (Skater *q : T.on) if (q != press && (!q->user || g_autoplay)) dfs.push_back(q);
  std::vector<Skater *> att; for (Skater *q : O.on) if (q != car && q->stun <= 0) att.push_back(q);
  if (dfs.empty() || att.empty()) return {p->x, p->y};
  // the forecheck's safety: they're deep in their own end
  if ((car->x - ownX) * d > 128 && dfs.size() >= 2) { Skater *far = nullptr; double fd = -1; for (Skater *q : dfs) { double v = hyp(q->x - car->x, q->y - car->y); if (v > fd) { fd = v; far = q; } }
    if (far == p) { have = true; return {skBlueX(p->team) + d * 5, RK.cy + clamp((car->y - RK.cy) * -.3, -12, 12)}; }
    dfs.erase(std::find(dfs.begin(), dfs.end(), far)); }
  if (T.on.size() < O.on.size() && dfs.size() == 1) { have = true; double ax = 0, ay = 0; for (Skater *q : att) { ax += q->x; ay += q->y; } ax /= att.size(); ay /= att.size();   // killing a penalty: the slot
    return {ownX + d * clamp((ax - ownX) * d * .45, 8, 22), RK.cy + clamp((ay - RK.cy) * .35, -6, 6)}; }
  // the most dangerous men (nearest the net) first; the best assignment of defenders to them, keeping who he has
  std::stable_sort(att.begin(), att.end(), [&](Skater *a, Skater *b) { return hyp(a->x - ownX, a->y - RK.cy) < hyp(b->x - ownX, b->y - RK.cy); });
  const int n = (int)std::min(dfs.size(), att.size()), m = (int)std::min(att.size(), (size_t)4);
  std::vector<int> idx; for (int i = 0; i < m; i++) idx.push_back(i);
  std::vector<int> best(idx); double bc = 1e18;
  do { double c = 0; for (int i = 0; i < n; i++) { Skater *q = dfs[(size_t)i], *a = att[(size_t)idx[(size_t)i]]; double dd = hyp(a->x - q->x, a->y - q->y) + idx[(size_t)i] * 4; if (q->mark == a) dd -= 10; c += dd; }
       if (c < bc) { bc = c; best = idx; } } while (std::next_permutation(idx.begin(), idx.end()));
  Skater *mk = nullptr; for (int i = 0; i < n; i++) { dfs[(size_t)i]->mark = att[(size_t)best[(size_t)i]]; if (dfs[(size_t)i] == p) mk = att[(size_t)best[(size_t)i]]; }
  if (!mk) { have = true; return {ownX + d * 7, RK.cy}; }   // (a man spare: the front of the net)
  have = true; const double dn = hyp(mk->x - ownX, mk->y - RK.cy), k = clamp(.2 + dn / 110, .2, .55) * (p->tend == TD_CRASH ? .7 : 1);
  return {mk->x + (ownX + d * 3 - mk->x) * k + mk->vx * .2, mk->y + (RK.cy - mk->y) * k + mk->vy * .2};
}

Want skAI(Skater *p, double dt) {
  Puck &P = SK->puck; Team &T = SK->T[p->team], &O = SK->T[1 - p->team]; double d = tdir(p->team); Skater *car = P.owner; double ms = skMaxSpd(p); const SkD &D = SKD();
  double tx = p->x, ty = p->y;
  p->dec -= dt;
  double ax = attackX(p->team), ownX = defendX(p->team);
  p->wantSprint = false; if (car != p && p->windT > 0) { p->windT = 0; p->wind = 0; }
  Skater *user = SK->user;
  if (car == p && p->windT > 0) {
    p->windT -= dt; p->wind = std::min(1.0, 1 - p->windT / .42); p->wk = 1;
    if (p->windT <= 0) { p->aiCh = p->windAim.ch; skShoot(p, p->windAim.x - p->x, p->windAim.y - p->y, 0, SH_SLAP, p->windAim.h); p->aiCh = -1; }
    return {p->vx * .85, p->vy * .85};
  }
  auto anyO = [&](auto f) { for (Skater *o : O.on) if (f(o)) return true; return false; };
  p->aiMv = std::max(0.0, p->aiMv - dt);
  // the lacrosse cradle in progress (CPU too): slows, then the tuck
  if (p->lax > 0) { if (car != p) p->lax = 0; else { p->lax -= dt; if (p->lax <= 0) { p->lax = 0; skLaxResolve(p); } return {p->vx * .5, p->vy * .5}; } }
  // a sweep poke in progress: the blade crosses in front of him over .3 s; halfway through, it gets there
  if (p->swT > 0) { double fx = std::cos(p->ang), fy = std::sin(p->ang), k = 1 - p->swT / .3, th = (k * 2 - 1) * 1.05 * p->swDir;
    p->swOn = true; p->bx = p->x + (fx * std::cos(th) - fy * std::sin(th)) * 4.2; p->by = p->y + (fy * std::cos(th) + fx * std::sin(th)) * 4.2;
    double was = p->swT; p->swT -= dt;
    if (was > .15 && p->swT <= .15) skAISweepHit(p);
    if (p->swT <= 0) { p->swT = 0; p->swOn = false; } }
  if (car == p) {
    p->wantSprint = p->st > 30 && !anyO([&](Skater *o) { return (o->x - p->x) * d > 0 && hyp(o->x - p->x, o->y - p->y) < 16; }) && hyp(ax - p->x, RK.cy - p->y) > 28;
    double gy = RK.cy + (p->lane ? p->lane : (p->y < RK.cy ? -1 : 1)) * 11;
    tx = ax - d * 16; ty = gy;
    double dn = hyp(ax - p->x, RK.cy - p->y);
    if (dn < 30) { tx = ax - d * 9; ty = RK.cy + (p->y < RK.cy ? -5 : 5); }
    // good hands down low in the corner, now and then: take it round the back of the net to try the lacrosse move
    p->aiBehind = std::max(0.0, p->aiBehind - dt);
    if (p->aiBehind <= 0 && p->at.hand >= 6.8 && dn < 45 && std::fabs(p->y - RK.cy) > 6 && (ax - p->x) * d < 24 && SK->gt > SK->aiLaxCd[p->team] && rnd() < dt * .3) p->aiBehind = 2.6;
    if (p->aiBehind > 0) { double sy = p->y < RK.cy ? -1 : 1;   /* round the post wide, then in behind the net */
      if ((p->x - ax) * d < 1.5) { tx = ax + d * 4; ty = RK.cy + sy * 10; } else { tx = ax + d * 6.5; ty = RK.cy + sy * 3; } }
    if (!(p->aiBehind > 0)) for (Skater *o : O.on) { double dx = o->x - p->x, dy = o->y - p->y, dd = hyp(dx, dy); if (dd < 10 && dx * d > 0) ty += (dy > 0 ? -1 : 1) * 9; }
    if (dn < 40 && !(p->aiBehind > 0)) { double a = skShotQ(p->team, p->x + d * 3, p->y - 4), b = skShotQ(p->team, p->x + d * 3, p->y + 4); if (std::fabs(a - b) > .08) ty += (a > b ? -1 : 1) * 5; }
    if (!(p->spin > 0) && p->st > 90 && !p->spinCd && (ax - p->x) * d > 60 && anyO([&](Skater *o) { return (o->x - p->x) * d > 0 && hyp(o->x - p->x, o->y - p->y) < 4.5; }) && rnd() < dt * .15) skSpin(p);
    if (!p->hasDk && !(p->spin > 0) && p->at.hand >= 5.5 && anyO([&](Skater *o) { return (o->x - p->x) * d > 0 && hyp(o->x - p->x, o->y - p->y) < 5; }) && rnd() < dt * (.25 + (p->at.hand - 5) * .12)) skDeke(p, skDekeSide(p, 0, 0));
    // DRIBBLE: a man reaching in on him - shift it forehand to backhand (protects it from the poke; bad hands lose it)
    if (!p->hasDk && !(p->drib > 0) && p->aiMv <= 0 && anyO([&](Skater *o) { return hyp(o->x - p->x, o->y - p->y) < 6.5 && o->stun <= 0; }) && rnd() < dt * (.5 + handK(p) * 1.6) * std::min(1.0, D.ai + .3)) {
      p->aiMv = .5; p->dbT = p->dbT > 0 ? -1 : 1; p->drib = 1.0; g_aiStat[0]++;
      if (rnd() < clamp(.1 - handK(p) * .095, .005, .1)) { g_aiStat[1]++; skRelease(p); double fx = std::cos(p->ang), fy = std::sin(p->ang); P.vx = p->vx - fy * p->dbT * rand(6, 11); P.vy = p->vy + fx * p->dbT * rand(6, 11); P.last = p; P.ice = -1; return {p->vx, p->vy}; } }
    // THE LACROSSE MOVE: good hands, behind the net, nobody on him - now and then (rare; same odds as yours)
    if (skBehindNet(p) && p->at.hand >= 6.8 && SK->gt > SK->aiLaxCd[p->team] && !anyO([&](Skater *o) { return hyp(o->x - p->x, o->y - p->y) < 4; }) && rnd() < dt * (p->aiBehind > 0 ? 6 : .2) * (p->at.hand - 6.5)) {
      SK->aiLaxCd[p->team] = SK->gt + 40; g_aiStat[4]++; p->lax = .42; p->laxT0 = SK->gt; p->dbT = p->y > RK.cy ? 1 : -1; p->st = std::max(0.0, p->st - 6); return {p->vx * .5, p->vy * .5}; }
    if (p->aiBehind > 0 && anyO([&](Skater *o) { return hyp(o->x - p->x, o->y - p->y) < 3.5; })) p->aiBehind = 0;   // pressured: forget the trip
    if (p->dec <= 0 && !(p->spin > 0) && !(p->aiBehind > 0)) {   /* (on the trip behind the net he holds it) */
      p->dec = .22 + rnd() * .15;
      bool front = (ax - p->x) * d > 4;
      bool userOpen = p->team == 0 && user && user != p && user->stun <= 0;
      if (p->team == 0 && SK->callPass > 0 && userOpen) { skPass(p, user); SK->callPass = 0; return {p->vx, p->vy}; }
      if (skShort(p->team)) { bool brk = !anyO([&](Skater *o) { return !((o->x - p->x) * d < 0); }) && (p->x - RK.L / 2) * d > -10;
        if (!brk && (p->x - RK.L / 2) * d < 25) { double ty2 = RK.cy + (p->y < RK.cy ? -1 : 1) * rand(18, 30); skClear(p, ax + d * 4, ty2, rand(70, 82), rand(0, 2), false); return {p->vx, p->vy}; } }   // (killing a penalty: down the ice - icing's allowed)
      double nearO = 99; for (Skater *o : O.on) if (o->stun <= 0) nearO = std::min(nearO, hyp(o->x - p->x, o->y - p->y));
      double ai = D.ai, sk = (p->at.wacc + p->at.lacc) / 20; auto noise = [&] { return 1 + (rnd() - .5) * (p->team == 1 ? .5 / ai : .3); };
      double sq = skShotQ(p->team, p->x, p->y) * (.7 + .5 * sk) * noise() * (1 + .15 * skTilt(p->team));
      if (SK->gt - p->gotT < .35) sq *= 1.25;
      Skater *best = nullptr; double bv = -1, bq = 0;
      for (Skater *q : T.on) { if (q == p || q->stun > 0) continue;
        double lx = q->x + q->vx * .3, ly = q->y + q->vy * .3, dl = hyp(lx - p->x, ly - p->y); if (dl < 6 || dl > 95) continue;
        double lane = skLaneOpen(p->x, p->y, lx, ly, p->team); if (lane < 1.4) continue;
        double rcv = 99; for (Skater *o : O.on) if (o->stun <= 0) rcv = std::min(rcv, hyp(o->x - lx, o->y - ly)); if (rcv < 2.5) continue;
        bool ownZone = (p->x - ownX) * d < 45, cross = (p->y - RK.cy) * (ly - RK.cy) < 0;
        if (g_rOff && (p->x - (RK.L / 2 + d * SK_BLUE / 2)) * d < .5 && std::max(q->x, lx) * d - (RK.L / 2 + d * SK_BLUE / 2) * d > -2.5 && (lx - (RK.L / 2 + d * SK_BLUE / 2)) * d > -2.5) continue;   // he's over the line and the puck isn't: offside
        if (ownZone && cross && lane < 5) continue;
        double qq = skShotQ(p->team, lx, ly) * (.7 + .5 * (q->at.wacc + q->at.lacc) / 20);
        double v = qq * 1.5 + std::min(lane, 8.0) * .045 + std::min(rcv, 12.0) * .03 + clamp((lx - p->x) * d, -30, 40) * .006 - (dl > 60 ? (dl - 60) * .012 : 0) + (q->user ? .02 : 0);
        if (v > bv) { bv = v; best = q; bq = qq; } }
      if (p->team == 0 && SK->callPass > 0 && userOpen && skLaneOpen(p->x, p->y, user->x, user->y, 0) > .8) { skPass(p, user); SK->callPass = 0; return {p->vx, p->vy}; }
      if (skAIClear(p, best, bv, nearO)) return {p->vx, p->vy};
      bool oneT = SK->gt - p->gotT < .35 && sq > .3;
      // PATIENCE: on a rush (in with speed, as many of them coming as there are back) a shot's there to be taken; but set up
      // in the zone they work it - move it, find the lane - before shooting at the first half chance
      bool rush = false; { int back = 0, fwd = 0; for (Skater *o : O.on) if ((o->x - p->x) * d > 0) back++; for (Skater *q : T.on) if ((q->x - p->x) * d > -12) fwd++; rush = SK->ozPos[p->team] >= 0 && SK->gt - SK->ozPos[p->team] < 2.2 && fwd >= back; }
      const double settle = SK->ozPos[p->team] >= 0 ? SK->gt - SK->ozPos[p->team] : 9;
      const bool early = !rush && settle < 2.2 && !oneT;
      const double tA = early ? .64 : .5, tB = early ? .42 : .3, tC = early ? .3 : .22;
      bool shootNow = front && (p->st > 8 || dn < 20) && (oneT || sq > tA || (sq > tB && nearO < 6) || (sq > tC && nearO < 3.5)) && !(!oneT && best && bq > sq * 1.35 + .12 && nearO > 3);
      // THE FAKE: in close, the goalie set, good hands - sell the shot first (the goalie may bite), then shoot next look
      Goalie &og = O.g;
      if (shootNow && dn < 32 && !og.out && SK->gt > SK->aiFakeCd[p->team] && !(og.hasBite) && p->at.deke >= 5 && rnd() < (.05 + (p->at.deke - 5) * .03) * std::min(1.0, ai + .2)) {
        SK->aiFakeCd[p->team] = SK->gt + 6; p->st = std::max(0.0, p->st - 10); p->dec = .28; p->dbT = rnd() < .5 ? .6 : -.6; p->drib = .35;
        g_aiStat[2]++; skShotFake(p, rnd() < .5 ? -.7 : .7, .5); if (og.hasBite) g_aiStat[3]++; return {p->vx, p->vy}; }
      if (shootNow && rnd() < clamp(.55 + .45 * ai, .5, 1)) {
        bool slap = p->src && dn > 22 && nearO > 9 && rnd() < fqSl(p->src) / (fqSl(p->src) + fqWr(p->src)) * .9;
        skAIShot(p, slap ? SH_SLAP : SH_WRIST); if (slap) return {p->vx * .85, p->vy * .85}; return {p->vx, p->vy};
      }
      if (best && ((bq > sq + .12 && bv > .35) || (nearO < 5 && bv > .15) || (nearO < 8 && sq < .15 && bv > .25 && rnd() < .5))) { skPass(p, best); return {p->vx, p->vy}; }
      if (userOpen && user->x * d > p->x * d + 5 && best == user && rnd() < .35) { skPass(p, user); return {p->vx, p->vy}; }
    }
  } else if (car && car->team == p->team) {
    bool deep = (car->x - RK.L / 2) * d > 10, inZone = (car->x - skBlueX(p->team)) * d > 1;
    if (P.passTo == p) { tx = P.x; ty = P.y; }
    else if (inZone) { Pt sp = skSupportSpot(p, car, T); tx = sp.x; ty = sp.y; }
    // (trailing the play going the other way: get up the ice and join it)
    if (P.passTo != p && (car->x - p->x) * d > 12 && p->st > 30 && (inZone || (skBlueX(p->team) - p->x) * d > 28)) p->wantSprint = true;   // (not into the blue line ahead of the puck)
    if (P.passTo == p || inZone) {}
    else if (p->lane == 0) { tx = deep ? ax - d * 15 : car->x + d * (car->role == R_C ? 14 : 6); ty = RK.cy + (std::fabs(car->y - RK.cy) < 6 ? (car->y < RK.cy ? 9 : -9) : 0); }
    else { tx = deep ? ax - d * 30 : car->x - d * (car->role == R_C ? 10 : 2); ty = RK.cy + p->lane * (deep ? 20 : 17); }
  } else if (car) {
    int job = skDefJobPub(p, T, car, ownX);
    if (car->windT > 0 && !(p->block > 0) && p->st > 40) { double sx = ownX - car->x, sy = RK.cy - car->y, sl = hyp(sx, sy); if (!sl) sl = 1; double qx = p->x - car->x, qy = p->y - car->y, al = (qx * sx + qy * sy) / sl, ac = std::fabs(-qx * sy + qy * sx) / sl;
      if (al > 3 && al < 16 && ac < 3.5 && rnd() < dt * 1.4 * (car->team == 0 ? D.ai * .7 : 1)) skBlock(p); }
    if (job == 0) {
      tx = car->x + car->vx * .25 - d * (car->team == 0 ? D.gap : 1.5); ty = car->y + car->vy * .25;
      if (std::fabs(car->x - ownX) < 75 && (car->x - ownX) * d > -2) {
        p->step = std::max(0.0, p->step - dt);
        if (p->step <= 0 && rnd() < dt * (car->user ? .35 * D.ai : .6)) p->step = .7;
        if (p->step <= 0) { double nx = ownX + d * 3 - car->x, ny = RK.cy - car->y, nl = hyp(nx, ny); if (!nl) nl = 1; double gp = car->team == 0 ? D.gap + 2 : 3;
          tx = car->x + nx / nl * std::min(gp, nl * .6); ty = car->y + ny / nl * std::min(gp, nl * .6); }
      }
      double dd = hyp(car->x - p->x, car->y - p->y), uk = car->user ? D.poke : 1;
      p->wantSprint = dd > 10 && p->st > 35;
      // KILLING A PENALTY: the power play regrouping in its own end - he doesn't chase it in there two men short of
      // help; he waits for it up at their blue line, in the middle, shading to the puck's side (and takes it on there)
      if (skShort(p->team) && (car->x - skBlueX(p->team)) * d > 4 && dd > 7) { tx = skBlueX(p->team) - d * 6; ty = RK.cy + clamp((car->y - RK.cy) * .5, -16, 16); p->wantSprint = false; }
      // THE STICK LIFT: right on his back, the stick under his and up - the puck's left behind for a teammate (clean)
      { const double cfx = std::cos(car->ang), cfy = std::sin(car->ang), bh2 = (p->x - car->x) * cfx + (p->y - car->y) * cfy;
        if (dd < 3.8 && bh2 < -1 && p->poke <= 0 && !(car->spin > 0) && rnd() < dt * .7 * (car->user ? D.ai : 1)) { p->poke = 1.3 / std::min(1.0, D.ai);
          if (rnd() < clamp(.32 + (p->at.hand + p->at.chk - 2 * car->at.hand) * .03, .1, .6) * (car->user ? SKD().poke * 1.3 : 1)) { g_fs.lifts++; if (car->windT > 0) { car->windT = 0; car->wind = 0; }
            skRelease(car); car->cool = .55; P.vx = car->vx * .5 + rand(-3, 3); P.vy = car->vy * .5 + rand(-3, 3); P.last = car; P.hasShot = false; P.passTo = nullptr; P.ice = -1; if (car->user) pushFeed("STICK LIFTED", "#ff7a7a"); } } }
      // HOOKING: beaten and chasing him from behind, the stick goes round him - it slows him (now and then the puck goes
      // too), and the referee sees some of them
      { const double cs = hyp(car->vx, car->vy), ps = hyp(p->vx, p->vy), bh = cs > 1 ? ((p->x - car->x) * car->vx + (p->y - car->y) * car->vy) / cs : 0;
        if (dd < 5.2 && cs > 13 && bh < -.5 && cs > ps - 3 && p->dcd <= 0 && p->poke <= 0 && rnd() < dt * .9 * (car->user ? D.ai : 1)) {
          p->dcd = 1.4; p->poke = .8; car->vx *= .78; car->vy *= .78; g_aiStat[8]++;
          if (rnd() < .2) { skRelease(car); car->cool = .4; P.vx = car->vx * .6 + rand(-6, 6); P.vy = car->vy * .6 + rand(-6, 6); P.last = car; P.hasShot = false; P.passTo = nullptr; P.ice = -1; if (car->user) pushFeed("HOOKED OFF THE PUCK", "#ff7a7a"); }
          if (rnd() < .4) skPenalty(p, "HOOKING"); } }
      // BACK-CHECKING: a rush coming at him and he's between it and his net - skate backwards, facing it, gap up
      { double cv = (car->vx * -d), ahead = (car->x - p->x) * d; if (cv > 8 && ahead > 2 && dd < 26 && dd > 5 && std::fabs(car->x - ownX) > 12) { p->back = true; g_aiStat[9]++; } }
      // THE SWEEP POKE: a stick's length off him, sweep it through his puck (stickhandling vs his hands); too close and
      // it's through his skates - a trip
      if (dd > 3.4 && dd < 5.8 && p->poke <= 0 && p->swT <= 0) { p->poke = 1.5 / std::min(1.0, D.ai); p->swT = .3; p->swDir = rnd() < .5 ? 1 : -1; p->pokeA = .2; }
      else if (dd <= 2.6 && p->poke <= 0) { p->poke = 1.2 / std::min(1.0, D.ai); if (skPoke(p, car, .16 * uk) && car->user) pushFeed("POKED AWAY", "#ff7a7a"); }   // (right on him: the quick jab)
      // a CHECK, charged: the better his checking, the more he loads it up (a bump to a big hit)
      if (dd < 4 && p->dcd <= 0 && hyp(p->vx, p->vy) > 10 && rnd() < dt * (.15 + p->at.chk * .07) * D.ai * (car->user ? D.hit : 1)) {
        double pw = clamp(.5 + (p->at.chk - 3) * .13 + rand(-.15, .2), .5, 1.45); if (skStartCheck(p, car->x - p->x, car->y - p->y, pw)) { p->dash = .28; p->dcd = 1.6; g_aiStat[10]++; if (pw > 1.1) g_aiStat[11]++; } }
    } else if (job == 2) { tx = ownX + d * 6; ty = RK.cy + clamp((car->y - RK.cy) * .25, -2.5, 2.5);
      // clearing the front of the net: now and then the stick goes in two-handed - a cross-check
      for (Skater *o : O.on) if (o != car && hyp(o->x - p->x, o->y - p->y) < 3.6 && std::fabs(o->x - ownX) < 14 && rnd() < dt * .06) { o->stun = std::max(o->stun, .35); if (rnd() < .5) skPenalty(p, "CROSS-CHECKING"); break; } }
    else if (job == 3) { tx = ownX + d * 15; ty = RK.cy + (car->y < RK.cy ? 5 : -5); }
    else {
      bool have = false; Pt cs = skCoverSpot(p, T, O, car, T.prs, ownX, have);
      Skater *mk = nullptr; double bd = 1e9; for (Skater *q : O.on) if (q != car) { double dd = hyp(q->x - p->x, q->y - p->y); if (dd < bd) { bd = dd; mk = q; } }
      if (mk && bd < 3.6 && std::fabs(mk->x - ownX) < 14 && std::fabs(mk->y - RK.cy) < 10 && rnd() < dt * .04) { mk->stun = std::max(mk->stun, .35); if (rnd() < .5) skPenalty(p, "CROSS-CHECKING"); }   // (moving him out of the front of the net)
      double tight = p->tend == TD_CRASH ? .16 : .38;
      if (have) { tx = cs.x; ty = cs.y; }
      else if (mk) { tx = mk->x + (ownX - mk->x) * tight; ty = mk->y + (RK.cy - mk->y) * tight; } else { tx = ownX + d * 18; ty = RK.cy; }
    }
  } else {
    bool shotAt = P.hasShot && P.shot.team != p->team, ourShot = P.hasShot && P.shot.team == p->team;
    double px = P.x + P.vx * .35, py = P.y + P.vy * .35, dOwn = std::fabs(P.x - ownX);
    Skater *mk = p->mark && onTeam(1 - p->team, p->mark) && hyp(p->mark->x - ownX, p->mark->y - RK.cy) < 30 ? p->mark : nullptr;
    if (shotAt && mk && mk != P.shot.by) {   // a shot coming in: onto his man in front, goal side of him and tight - his stick tied up for the rebound
      tx = mk->x + (ownX + d * 2 - mk->x) * .12; ty = mk->y + (RK.cy - mk->y) * .12; p->wantSprint = p->st > 20; }
    else if (shotAt) {
      if (p->tend == TD_NET || p->tend == TD_USER) { tx = ownX + d * 7; ty = RK.cy; }
      else if (p->tend == TD_REB) { tx = ownX + d * 6; ty = RK.cy + (P.y < RK.cy ? 6.5 : -6.5); }
      else { Skater *o = nullptr; double bd = 1e9; for (Skater *q : O.on) if (q != P.shot.by) { double v = std::fabs(q->x - ownX); if (v < bd) { bd = v; o = q; } }
        if (o) { tx = o->x + (ownX - o->x) * .15; ty = o->y + (RK.cy - o->y) * .15; } else { tx = ownX + d * 10; ty = RK.cy; } }
    } else if (ourShot && P.shot.by != p) {
      if (p->tend == TD_CRASH) { tx = ax - d * 5; ty = RK.cy + (p->y < RK.cy ? -2.5 : 2.5); }
      else if (p->tend == TD_REB) { tx = ax - d * 9; ty = RK.cy + (p->y < RK.cy ? -7 : 7); }
      else { tx = ax - d * 30; ty = RK.cy + p->lane * 14; }
    } else {
      std::vector<Skater *> ch; for (Skater *q : T.on) if (!q->user || g_autoplay) ch.push_back(q);
      std::stable_sort(ch.begin(), ch.end(), [&](Skater *a, Skater *b) { return hyp(a->x - px, a->y - py) < hyp(b->x - px, b->y - py); });
      int ci = alIndex(ch, p); double nearD = hyp(px - p->x, py - p->y);
      bool userCloser = p->team == 0 && user && !g_autoplay && onTeam(0, user) && hyp(user->x - px, user->y - py) < nearD - 4;
      if (P.passTo == p || (ci == 0 && !userCloser) || (ci == 1 && p->tend == TD_CRASH && nearD < 22)) { tx = px; ty = py; p->wantSprint = p->st > 40 && nearD > 12; }
      else if (dOwn < 70 && (p->tend == TD_NET || p->tend == TD_REB)) { tx = ownX + d * (p->tend == TD_NET ? 7 : 14); ty = RK.cy + (p->tend == TD_REB ? (py < RK.cy ? 5 : -5) : 0); }
      else if (p->lane == 0) { tx = px - d * 4; ty = RK.cy; }
      else { tx = px - d * 12; ty = RK.cy + p->lane * 16; }
    }
  }
  // offsides: off the puck, hold up at the blue line until it's in (and tag up when it comes out)
  if (g_rOff && car != p && !SK->drill) { double bx = RK.L / 2 + d * SK_BLUE / 2; bool pin = (P.x - bx) * d > .5;
    if (!pin && (tx - bx) * d > -3) tx = bx - d * (P.passTo == p ? 1.2 : 3 + std::max(0.0, p->vx * d) * .3); }   // (a man taking a pass waits for it at the line)
  // carrying it up to their blue line with a teammate still inside: hold up at the line (along it) until he's tagged up
  if (g_rOff && car == p && !SK->drill) { const double bx = skBlueX(p->team);
    if ((p->x - bx) * d < 0 && (bx - p->x) * d < 9) { bool off = false; for (Skater *q : T.on) if (q != p && (q->x - bx) * d > 1.2) off = true;
      if (off) { tx = bx - d * 3.5; ty = clamp(p->y + (p->y < RK.cy ? -1 : 1) * 4, 6, RK.Wd - 6); p->wantSprint = false; } } }
  // a delayed offside against them: everyone back out over the line to tag up - and nobody touches it till then
  if (SK->dOff.on && SK->dOff.team == p->team && car != p) { const double bx = skBlueX(p->team); tx = bx - d * 2.5; ty = clamp(p->y, 8, RK.Wd - 8); p->wantSprint = p->st > 25; }
  tx = clamp(tx, 3, RK.L - 3); ty = clamp(ty, 3, RK.Wd - 3);
  if (p->dash > 0) return {p->dx * ms * 1.4, p->dy * ms * 1.4};
  double dx = tx - p->x, dy = ty - p->y, dd = hyp(dx, dy);
  if (dd < .5) return {0, 0};
  double sp = ms * std::min(1.0, dd / 4);
  return {dx / dd * sp, dy / dd * sp};
}
