// CHL 2026 native - forward game engine, part 3: the main update, the puck, goals and celebrations, whistles,
// board battles, line changes, periods / overtime / shootout and the end of the game.
#include "game.h"
#include "sk_int.h"
#include "pro.h"
#include <set>
#include <atomic>
#include "menu.h"

// the Godot app's instant replay (CHL2026-Godot scripts/replay.gd): while it plays, the goal's celebration waits for it
// (ChlGame.replay_hold) - never longer than 15 s, whatever happens on Godot's side
std::atomic<bool> g_replayHold{false};

void skGoal(int team);
static void skGoalCredit(int team, Skater *sc, Skater *as, const std::string &shotNm, int shotKind, bool hadShot);
static void skGITrack();
// the goalie's body on the ice, for the men skating round him: an oval about his skates, wide across his pads (wider
// still when he's down in the butterfly) - how far inside it (x, y) is (under 1: in him), and the way out
static double gFoot(const Goalie &g, double x, double y, double *nx = nullptr, double *ny = nullptr) {
  const double fa = (g.team == 0 ? 0 : PI) + g.face, c = std::cos(fa), sn = std::sin(fa), dx = x - g.x, dy = y - g.y;
  const double u = dx * c + dy * sn, v = -dx * sn + dy * c, down = std::max({g.hugK, g.slideK, g.hasAn && (g.an.p == GP_LO || g.an.p == GP_KICK || g.an.p == GP_SPRAWL || g.an.p == GP_DIVE) ? 1.0 : 0.0});
  const double a = 2.4 + .3 * down, b = 3.4 + .7 * down, q = (u * u) / (a * a) + (v * v) / (b * b);
  if (nx) { double gu = u / (a * a), gv = v / (b * b), l = hyp(gu, gv); if (l < 1e-6) { gu = 1; gv = 0; l = 1; } gu /= l; gv /= l; *nx = gu * c - gv * sn; *ny = gu * sn + gv * c; }
  return q; }
void skIcing(int t);
void skOffside(double dt);
void skPeriodEnd();
static bool skChangeLine(int ti, bool fly);
static double skShiftLen(int li);
void skToFaceoff(const std::string &name, Col col, const std::string &sub);
void skBattleStart(Skater *a, Skater *b);
bool skIcingRace(int ti);
bool skPuckInZone(int t);
void skOutOfPlay();
void skBattleUpdate(double dt, const Input &I);
void skBenchCheck();
void skNetPuck(double dt);
void skCeleb(double dt);
void skBottleUpdate(double dt);
void skScratch(double dt);
static void skPuck(double dt);
double fqSl(const Src *q);

void skPuckJolt(double sp, double k) { Puck &P = SK->puck; double q = clamp(sp / 60, 0, 1.2); if (q < .15) return; P.bvz = std::max(P.bvz, q * rand(3, 7.5) * k); P.wob = std::max(P.wob, .45 + .55 * std::min(1.0, q)); }

// ---------------------------------------------------------------- the main update
unsigned g_skTick = 0;
#ifdef HOST_BUILD
int g_giStat[3] = {0, 0, 0}; int g_gzStat[6] = {0};   // tests: goals, challenged, overturned
#endif
#ifdef HOST_BUILD
bool g_gaitFreeze = false;   // tests: hold the goalies' skating state where a test put it
#endif   // counts updates: the goalie's body is rebuilt once per update, in every phase
void skUpdate(double dt, const Pad &pad, uint32_t press) {
  if (!SK) return;
  g_skTick++;
  if (SK->fadeIn > 0) SK->fadeIn = std::max(0.0, SK->fadeIn - dt);   // (the skipped intro's fade back in, through the faceoff set-up)
  // the goalies' skating (drawn only - see gBody): how fast and which way they're going, the stride phase, and a turn
  // to skate forwards on a long trip (out to / back from his crease); around the crease he stays square and shuffles
#ifdef HOST_BUILD
  extern bool g_gaitFreeze;
  if (!g_gaitFreeze)
#endif
  if (dt > 0) for (int ti = 0; ti < 2; ti++) { Goalie &g = SK->T[ti].g;
    double vx = (g.x - g.lpx) / dt, vy = (g.y - g.lpy) / dt; if (!g.gInit || hyp(vx, vy) > 60) { vx = vy = 0; g.gInit = true; }   // (a teleport isn't skating)
    g.lpx = g.x; g.lpy = g.y; double k = std::min(1.0, dt * 9); g.gvx += (vx - g.gvx) * k; g.gvy += (vy - g.gvy) * k;
    double sp = hyp(g.gvx, g.gvy), stride = sp > 9 ? 6.5 : 3.0; g.gPh = std::fmod(g.gPh + sp * dt / stride * 2 * PI, 2 * PI * 64);
    double tgt = 0; if (sp > 9 && !(g.pushT > 0)) { double base = (ti == 0 ? 0 : PI) + g.face; tgt = wrapA(std::atan2(g.gvy, g.gvx) - base); tgt *= clamp((sp - 9) / 5, 0, 1); }
    g.gYaw += wrapA(tgt - g.gYaw) * std::min(1.0, dt * 5); }
  (void)pad; (void)press;
  dt = std::min(dt, .05);
  skTouchFrame();
  if (SK->shk > 0) SK->shk = std::max(0.0, SK->shk - dt * 3.4);
  if (SK->hitFl > 0) SK->hitFl -= dt;
  if (!SK->gls.empty()) { for (auto &q : SK->gls) q.t += dt; if (SK->gls[0].t > 1.5) SK->gls.erase(SK->gls.begin()); }
  if (SK->hstop > 0) { SK->hstop -= dt; if (SK->phase == PH_PLAY) return; }
  if (SK->phase == PH_PLAY && SK->user && onIce(SK->user)) SK->me.toi += dt;   // your ice time
  for (auto &f : feed) f.t += dt; while (!feed.empty() && feed[0].t > 2.6) feed.erase(feed.begin());
  if (SK->banner.t > 0) SK->banner.t -= dt;
  skRefUpdate(dt);
  for (auto &e : SK->fx) e.t += dt; SK->fx.erase(std::remove_if(SK->fx.begin(), SK->fx.end(), [](const HitFx &e) { return e.t >= .5; }), SK->fx.end());
  if (skHint > 0 && SK->phase == PH_PLAY) skHint -= dt;
  Puck &P = SK->puck; std::vector<Skater *> all = skAll();
  // camera
  Layout lay = skLayout();
  { double svx = P.owner ? P.owner->vx : P.vx, svy = P.owner ? P.owner->vy : P.vy, lk = std::min(1.0, dt * 2.5);
    SK->lx += (svx * (P.owner ? .55 : .2) - SK->lx) * lk; SK->ly += (svy * (P.owner ? .55 : .2) - SK->ly) * lk; }
  Pt tg = skCamClamp(lay, P.x + SK->lx, P.y + SK->ly);
  if (SK->phase == PH_INTRO) { Pt f{0, 0}; if (SK->user) f = {SK->user->x, SK->user->y}; else { for (Skater *q : SK->T[0].on) { f.x += q->x; f.y += q->y; } f.x /= SK->T[0].on.size(); f.y /= SK->T[0].on.size(); } tg = skCamClamp(lay, f.x, f.y); }
  { double k = std::min(1.0, dt * 3.5); SK->cam += (tg.x - SK->cam) * k; SK->camY += (tg.y - SK->camY) * k; }
  skGoalieRest(dt);
  if (SK->drill && pracUpdate(dt)) return;
  if (SK->phase == PH_FACEOFF) {
    Faceoff &F = SK->fo; F.t += dt;
    // the goalies skate (not teleport) back to their creases for the faceoff - from the bench gate at the start of a
    // game, or from wherever the last play left them; the puck isn't dropped until they're set
    { bool set = true;
      for (int ti = 0; ti < 2; ti++) { Goalie &g = SK->T[ti].g; if (g.out) continue; double tx = defendX(ti) + tdir(ti) * 2.2, ty = RK.cy, dx = tx - g.x, dy = ty - g.y, dd = hyp(dx, dy);
        if (dd > .3) { double v = std::min(24.0, dd * 3) * dt; g.x += dx / dd * std::min(dd, v); g.y += dy / dd * std::min(dd, v); g.mv = dd > 2 ? 10 : 0; } else g.mv = 0;
        if (dd > 2.5) set = false; }
      if (!set && F.t > F.show - .15) F.t = F.show - .15;
#ifdef HOST_BUILD
      if (getenv("CHL_FODBG")) fprintf(stderr, "FO t %.2f g0 %.1f,%.1f g1 %.1f,%.1f set %d\n", F.t, SK->T[0].g.x, SK->T[0].g.y, SK->T[1].g.x, SK->T[1].g.y, (int)set);
#endif
    }
    auto cOf = [](Team &t) { for (Skater *q : t.on) if (q->role == R_C) return q; return t.on.empty() ? (Skater *)nullptr : t.on[0]; };
    Skater *c0 = cOf(SK->T[0]), *c1 = cOf(SK->T[1]); double drop = F.show + F.close;
    bool mine = c0 == SK->user && c0 && c0->user && !g_autoplay;
    int w = -1; Input I;
    if (!mine) SK->tap = false;
    if (mine) {
      I = skInput(); if (F.t < F.show + .08) I.pass = false;
      double win = skFoWindow(c0);
      if (I.pass) { double e = F.t - drop;
        if (std::fabs(e) <= win) { w = 0; F.res = std::fabs(e) < win * .35 ? "PERFECT DRAW" : "FACEOFF WON"; }
        else { w = 1; F.res = e < 0 ? "TOO EARLY" : "TOO LATE"; } }
      else if (F.t > drop + win) { w = 1; F.res = "TOO LATE"; }
      if (w >= 0) { bool ok = w == 0; if (ok) award(1); fillStat("fo", ok ? .06 : .015); pushFeed(xpTag(F.res, ok ? 1 : 0), ok ? "#7CFC9A" : "#ff7a7a"); SK->me.fow += ok ? 1 : 0; SK->me.fot++; }
    } else if (F.t >= std::min(drop, 1.0) && c0 && c1) {
      w = rnd() < clamp(.5 + (c0->at.fo - c1->at.fo) * .06, .15, .85) ? 0 : 1;
    }
    if (w >= 0) {
      SK->T[w].fow++;
      std::vector<Skater *> wg; for (Skater *q : SK->T[w].on) if (q != cOf(SK->T[w])) wg.push_back(q);
      Skater *back = !wg.empty() ? wg[(int)std::floor(rnd() * wg.size())] : SK->T[w].on[0];
      if (w == 0 && mine && hyp(I.mx, I.my) > .3 && !wg.empty()) {
        double bs = -1e9; for (Skater *b : wg) { double v = ((b->x - P.x) * I.mx + (b->y - P.y) * I.my) / std::max(1e-6, hyp(b->x - P.x, b->y - P.y)); if (v > bs) { bs = v; back = b; } } }
      double bx = back->x - P.x, by = back->y - P.y, bd = hyp(bx, by); if (!bd) bd = 1;
      c0->cool = .55; c1->cool = .55; P.x += bx / bd * 2; P.y += by / bd * 2;
      P.vx = bx / bd * 34; P.vy = by / bd * 34; P.passTo = back; P.last = cOf(SK->T[w]); P.lastPasser = P.last; P.passT = now(); P.pl = false; P.id++;
      SK->phase = PH_PLAY;
    }
    return;
  }
  if (SK->phase == PH_PREVIEW) { SK->pv.t += dt; if ((SK->pv.t > .7 && ((g_press & B_CROSS) || SK->tap)) || SK->pv.t > 9 || g_autoplay) { SK->tap = false; skIntroBegin(); } else SK->tap = false; return; }
  if (SK->phase == PH_INTRO) { skIntroTick(dt); return; }
  if (SK->lineNote.t > 0) SK->lineNote.t -= dt;
  SK->tick.t += dt;
  if (SK->phase == PH_HOLD) { SK->gt += dt; if (SK->dPen.on && SK->hold.g && SK->hold.g->team == SK->dPen.team) { skDelayedEnd(false); return; } skHoldUpdate(dt); return; }
  if (SK->phase == PH_STOP || SK->phase == PH_GOAL) {
    { static double held = 0; if (SK->phase == PH_GOAL && g_replayHold.load() && held < 15) { held += dt; return; } held = 0; }   // (the replay's on)
    if (SK->dPen.on && SK->phase == PH_STOP) skDelayedEnd(false);
    SK->stopT -= dt;
    if (SK->phase == PH_GOAL) { SK->goalT += dt; skNetPuck(dt); skCeleb(dt); skBottleUpdate(dt); }
    else for (Skater *p : all) { p->vx *= .9; p->vy *= .9; p->x += p->vx * dt; p->y += p->vy * dt; skBoardsP(p, 1.3, .2); }
    if (SK->stopT <= 0) {
      auto &R = SK->rev;
      if (SK->phase == PH_GOAL && R.on && R.stage == 0) {   // the review
        R.stage = 1; SK->stopT = 3.2; for (Skater *q : skAll()) q->cel = 0;
        SK->banner = {3.2, "COACH'S CHALLENGE", std::string(SK->T[1 - R.team].name) + " - GOALIE INTERFERENCE - UNDER REVIEW", hex("#facc15")}; return; }
      if (SK->phase == PH_GOAL && R.on && R.stage == 1) {   // the call
        R.stage = 2; SK->stopT = 2.4;
#ifdef HOST_BUILD
        { extern int g_giStat[3]; if (R.over) g_giStat[2]++; }
#endif
        if (R.over) SK->banner = {2.4, "NO GOAL", "GOALIE INTERFERENCE" + (R.who.empty() ? std::string() : " - " + upper(R.who)), hex("#ef4444")};
        else { skGoalCredit(R.team, R.sc, R.as, R.shotNm, R.shotKind, true); SK->chalLeft[1 - R.team] = 0;
          SK->banner = {2.4, "GOAL STANDS", std::string(R.gi ? "INCIDENTAL CONTACT" : "NO INTERFERENCE") + " - MINOR TO " + upper(SK->T[1 - R.team].name) + " (DELAY OF GAME)", hex("#22c55e")};
          Team &CT = SK->T[1 - R.team]; Skater *srv = nullptr; for (Skater *q : CT.on) if (!q->user) srv = q;   // a failed challenge: a bench minor
          if (srv && CT.box.empty() && g_rPen) { CT.on.erase(std::find(CT.on.begin(), CT.on.end(), srv)); CT.box.push_back({srv, SK_PEN, false, 0}); CT.pen++; SK->T[R.team].ppn++; } }
        if (R.over) { SK->hasNextFo = true; SK->nextFo = {RK.L / 2 + tdir(R.team) * 20, RK.cy + 22}; }   // (no goal: the faceoff out in the neutral zone)
        return; }
      if (SK->phase == PH_GOAL && R.on) { bool over = R.over; R.on = false; if (over) { SK->phase = PH_STOP; SK->stopT = .05; for (Skater *q : skAll()) q->wind = 0; SK->hasNetIn = false; SK->hasCel = false; return; } }
      if (SK->phase == PH_GOAL) {
        Team &T0 = SK->T[0], &T1 = SK->T[1]; Celeb &cl = SK->cel; SK->phase = PH_TRANS;
        for (Skater *q : skAll()) { q->cel = 0; q->wind = 0; }   // (the celebration's over)
        std::string sub = upper(T0.name) + "  " + istr(T0.score) + "  -  " + istr(T1.score) + "  " + upper(T1.name);
        if (cl.sc) sub += "   |   " + upper(cl.sc->nm) + (cl.as ? " (A: " + upper(cl.as->nm) + ")" : "");
        if (trActive()) skResume(); else skToFaceoff(SK->endAfter ? "FINAL" : "FACEOFF", SK->T[cl.team].col, sub);
        return;
      }
      if (!trActive() && !SK->endAfter) {
        Team &T0 = SK->T[0], &T1 = SK->T[1]; SK->phase = PH_TRANS;
        std::string sub = SK->nextPer ? (SK->per >= 3 ? std::string("OVERTIME") : std::string(SK->per == 1 ? "2ND" : "3RD") + " PERIOD")
          : upper(T0.name) + "  " + istr(T0.score) + "  -  " + istr(T1.score) + "  " + upper(T1.name);
        skToFaceoff("FACEOFF", hex("#38bdf8"), sub); return; }
      skResume();
    }
    return;
  }
  if (SK->phase == PH_TRANS) return;
  if (SK->phase == PH_PLAY) skGITrack();
  // (tests, CHL_GALLERY: a shooting gallery - one of yours set up in front of their net with the puck every few seconds
  // and shooting, everyone else out of the way: recordings of the goalie making saves)
  { static const bool gal = getenv("CHL_GALLERY") != nullptr;   // (every other one a pass across the crease to a man at the far post, who shoots it first time)
    if (gal && SK->phase == PH_PLAY && SK->T[0].on.size() >= 2 && !SK->drill) { static double nextT = -1, shootT = -1; static int kind = 0; static const Game *gg = nullptr;
      Skater *a = SK->T[0].on[0], *b = SK->T[0].on[1]; Puck &Q = SK->puck; const double ax = attackX(0), dd = tdir(0);
      if (gg != SK || nextT < 0 || SK->gt > nextT + 6) { nextT = SK->gt + .6; gg = SK; }
      if (SK->gt >= nextT && !SK->hold.on) { nextT = SK->gt + 3.2; kind ^= 1; shootT = SK->gt + rand(.35, .6);
        int k = 0; for (Skater *q : skAll()) if (q != a && q != b) { q->x = RK.L / 2 - dd * 20 + (k % 3) * 6; q->y = RK.cy + (k % 2 ? 18 : -18) + k; q->vx = q->vy = 0; k++; }
        if (kind == 0) { const double ang = rand(-.85, .85), dist = rand(16, 42);
          a->x = ax - dd * std::cos(ang) * dist; a->y = RK.cy + std::sin(ang) * dist; b->x = RK.L / 2; b->y = RK.cy - 20; b->vx = b->vy = 0; }
        else { const double sd = rnd() < .5 ? 1 : -1;   // the passer out wide at the half wall, the shooter at the far post
          a->x = ax - dd * rand(12, 22); a->y = RK.cy + sd * rand(14, 22); b->x = ax - dd * rand(6, 10); b->y = RK.cy - sd * rand(5, 8); b->vx = b->vy = 0; b->ang = std::atan2(RK.cy - b->y, ax - b->x); }
        a->ang = std::atan2(RK.cy - a->y, ax - a->x); a->vx = std::cos(a->ang) * 7; a->vy = std::sin(a->ang) * 7; a->wind = 0; a->stun = 0; b->stun = 0;
        Q.owner = a; Q.x = a->x; Q.y = a->y; Q.vx = Q.vy = 0; Q.bz = 0; Q.bvz = 0; Q.hasShot = false; Q.passTo = nullptr; a->gotT = SK->gt; }
      if (shootT > 0 && SK->gt >= shootT) {
        if (kind == 0) { shootT = -1; if (Q.owner == a) { const double ty = RK.cy + rand(-2.6, 2.6);
            skShoot(a, ax - a->x, ty - a->y, rand(.2, 1), rnd() < .25 ? SH_SLAP : SH_WRIST, rnd() < .5 ? rand(0, .3) : rand(.55, 1.15), true); } }
        else if (Q.owner == a) { skPass(a, b); shootT = SK->gt + .01; }
        else if (Q.owner == b) { shootT = -1; const double ty = RK.cy + (b->y < RK.cy ? 1 : -1) * rand(.8, 2.6); skShoot(b, ax - b->x, ty - b->y, rand(.4, 1), SH_WRIST, rnd() < .6 ? rand(0, .25) : rand(.5, 1.0), true); }
        else if (SK->gt > shootT + 1.5) shootT = -1; } } }
  // clock
  if (!SK->drill) { SK->clock -= dt; if (SK->clock <= 0) { SK->clock = 0; skPeriodEnd(); return; } }
  SK->callPass = std::max(0.0, SK->callPass - dt);
  skCallsUpdate(dt);
  skBoxTick(dt);
  for (int t = 0; t < 2; t++) if (skShort(1 - t)) SK->T[t].ppt += dt;
  { Skater *o = P.owner; if (o && (P.x - RK.L / 2) * tdir(o->team) > 0) SK->T[o->team].toa += dt; }
  for (auto &T : SK->T) T.lineT += dt;
  Input I = skInput();
  SK->gt += dt;
  if (SK->phase == PH_PLAY) { skScratch(dt); skSprayUpd(dt); }
  if (SK->per == 3 && (SK->pullT -= dt) <= 0) { SK->pullT = .5;
    for (int ti = 0; ti < 2; ti++) { Team &t = SK->T[ti]; Skater *o = P.owner; if (!t.pulled && o && o->team == ti && (P.x - RK.L / 2) * tdir(ti) > 0 && skWantPull(ti) && t.box.empty()) skCheckPull(ti); } }
  if (SK->user && !onTeam(0, SK->user)) { SK->user->sprint = false; SK->user->st = std::min(100.0, SK->user->st + (SK->uBench ? 14 : 6) * dt); if (SK->user->st > 30) SK->user->tired = false; }   // resting in the box (or on the bench)
  // D-pad RIGHT when you're tired: the CPU skates you to the bench for a line change (RIGHT again: stay on).
  // Be a Pro, on the bench: TRIANGLE sims to your next shift.
  if (!g_autoplay && SK->user) { Skater *u = SK->user;
    if ((g_press & B_RIGHT) && onTeam(0, u)) {
      if (SK->benchRun) { SK->benchRun = false; pushFeed("STAYING ON", "#cbd5e1"); }
      else if (skBenchOpen()) { SK->benchRun = true; pushFeed("HEADING TO THE BENCH", "#93c5fd");
        if (P.owner == u) { Skater *to = nullptr; double bd = 1e9; for (Skater *q : SK->T[0].on) if (q != u) { double d = hyp(q->x - u->x, q->y - u->y); if (d < bd) { bd = d; to = q; } } if (to) skPass(u, to); } }
      else pushFeed(u->st < 70 ? "NOT TIRED ENOUGH TO CHANGE YET" : "YOU'RE FRESH - STAY OUT THERE", "#cbd5e1"); }
    if ((g_press & B_TRIANGLE) && SK->uBench) { skSimShift(); if (SK->phase != PH_PLAY) return; }
    if ((g_press & B_TRIANGLE) && skUserBox()) { skSimBox(); if (!SK || SK->phase != PH_PLAY) return; } }
  if (SK->benchRun && (!SK->user || !onTeam(0, SK->user))) SK->benchRun = false;
  // lines change on the fly when a shift runs long (the top line stays out longest): the other team always, and
  // your team in Be a Pro while you're on the bench (on your line, you decide when to go off)
  for (int ti = 0; ti < 2; ti++) { Team &T = SK->T[ti];
    if (SK->drill || T.lines.size() < 2 || !T.box.empty() || T.pulled || T.lineT < skShiftLen(T.li)) continue;
    if (ti == 0 && !(skProBench() && SK->uBench) && !(mode == "quick" && !SK->ut)) continue;   // (quick play: your linemates change on the fly too - you stay out)
    if (P.owner && onTeam(ti, P.owner)) { if (T.lineT < skShiftLen(T.li) + 12) continue; }
    else if ((P.x - RK.L / 2) * tdir(ti) < -20 && T.lineT < skShiftLen(T.li) + 10) continue;   // not with the puck deep in their own end
    if (skChangeLine(ti, true) && ti == 0) SK->lineNote = {3, T.li}; }
  skBattleUpdate(dt, I);
  all = skAll();
  for (Skater *p : all) {
    if (SK->hasBat && (p == SK->bat.a || p == SK->bat.b)) { p->vx = p->vy = 0; p->ph += dt * 3; p->stun = std::max(0.0, p->stun - dt); continue; }
    if (p->folT > 0) p->folT -= dt;
    if (p->pkF > 0) p->pkF -= dt; if (p->chopT > 0) p->chopT -= dt; if (p->pkL.t > 0) p->pkL.t -= dt;
    if (p->hasDk || p->dkLat) skDekeUpdate(p, dt);
    p->stun = std::max(0.0, p->stun - dt); if (p->stun <= 0) p->kd = false; else if (p->kd) p->rgT += dt; p->cool = std::max(0.0, p->cool - dt); p->dcd = std::max(0.0, p->dcd - dt); p->poke = std::max(0.0, p->poke - dt);
    p->pokeA = std::max(0.0, p->pokeA - dt); p->spin = std::max(0.0, p->spin - dt); p->spinCd = std::max(0.0, p->spinCd - dt); p->block = std::max(0.0, p->block - dt);
    p->dash = std::max(0.0, p->dash - dt);
    if (p->fakeA > 0) p->fakeA = std::max(0.0, p->fakeA - dt);
    if (p->drib > 0) { p->drib -= dt; if (p->drib <= 0) { p->drib = 0; p->dbT = 0; } }
    if (SK->puck.owner != p && (p->dbT || p->lax > 0)) { p->dbT = 0; p->lax = 0; }
    Want want; p->back = false; if (!(p->swT > 0)) p->swOn = false;   // (set again by skUserControl while L is held / the CPU's sweep)
    if (p->bot) { if (p->stun <= 0) { want.vx = p->bvx; want.vy = p->bvy; } }
    else if (p->stun <= 0 && !(p->block > 0)) want = (p->user && !g_autoplay) ? (SK->benchRun && p == SK->user ? skBenchSteer(p) : skUserControl(p, I, dt)) : skAI(p, dt);
    if (want.glide) { double cs0 = hyp(p->vx, p->vy), dec = 4 * dt; if (cs0 > dec) { p->vx -= p->vx / cs0 * dec; p->vy -= p->vy / cs0 * dec; } else p->vx = p->vy = 0; want = {p->vx, p->vy, false}; }
    { double k = skStam(p, (p->user && !g_autoplay) ? (SK->benchRun ? false : I.sprint && !p->back) : p->wantSprint, hyp(want.vx, want.vy) > 4, dt); want.vx *= k; want.vy *= k; }
    if (p->back) { double wm0 = hyp(want.vx, want.vy), cap = 15 + clamp((p->at.agl - 3.5) / 6.5, 0, 1) * 6; if (wm0 > cap) { want.vx *= cap / wm0; want.vy *= cap / wm0; } }   // backwards: about two thirds of top speed (more with agility)
    if (p->hs > 0) { p->hs -= dt; double skl = clamp((p->at.agl - 3.5) / 6.5, 0, 1), k = std::exp(-dt * (2.6 + skl * 10)); p->vx *= k; p->vy *= k; p->hb = .55; if (p->hs <= 0) p->hs = 0; }
    else if (p->hb > 0) p->hb -= dt;
    double wm = hyp(want.vx, want.vy), cs = hyp(p->vx, p->vy);
    if (p->dash <= 0 && wm < 1) {
      double dec = (p->block > 0 ? 34 : p->user ? 5 : 8) * clamp(195 / p->wt, .88, 1.1) * dt; /* (a heavier man glides further) */ if (cs > dec) { p->vx -= p->vx / cs * dec; p->vy -= p->vy / cs * dec; } else { p->vx = p->vy = 0; }
    } else {
      double turn = cs > 4 && wm > 1 ? (p->vx * want.vx + p->vy * want.vy) / (cs * wm) : 1, sk = clamp((p->at.agl - 3.5) / 6.5, 0, 1);
      double hard = turn < .6 ? clamp((.6 - turn) / 1.6, 0, 1) * clamp((cs - 6) / 22, 0, 1) : 0; p->turnHard = hard > .2;
      if (p->user) { if (cs > 20) fillStat("skate", .00009 * dt * 60); if (cs > 12 && p->turnHard) fillStat("edge", .00016 * dt * 60); /* (slow: about half a point a game) */ }
      const double massK = clamp(1 + (195 - p->wt) / 550, .9, 1.06);   // (a big man takes a little longer to get going; a small one jumps)
      double acc = (p->dash > 0 ? 140 : (p->user ? 33 + sk * 24 : 38 + sk * 24) * massK * (p->hb > 0 ? 1.35 + sk * .9 : 1 - hard * (p->user ? .72 - .4 * sk : .5 - .3 * sk))) * dt;
      double dvx = want.vx - p->vx, dvy = want.vy - p->vy, dm = hyp(dvx, dvy);
      if (p->dash > 0 || cs < 3) { if (dm > acc) { p->vx += dvx / dm * acc; p->vy += dvy / dm * acc; } else { p->vx = want.vx; p->vy = want.vy; } }
      else {
        double ux = p->vx / cs, uy = p->vy / cs, al = dvx * ux + dvy * uy, pe = -dvx * uy + dvy * ux, m = hyp(al, pe);
        if (m > acc) { al *= acc / m; pe *= acc / m; }
        double grip = 1 - .42 * clamp((cs - 8) / 24, 0, 1) * (1 - sk * .45); pe *= grip;
        p->vx += al * ux - pe * uy; p->vy += al * uy + pe * ux;
      }
    }
    p->x += p->vx * dt; p->y += p->vy * dt;
    { double v0 = hyp(p->vx, p->vy); if (skBoardsP(p, 1.3, .15) && v0 > 10 && SK->gt - p->hitT < .8) { skGlassHit(p->x, p->y, clamp(v0 / 28, .3, 1)); p->hitT = -9; } }
    skNetBox(p->x, p->y, p->vx, p->vy, 1.3, .1, false);
    double sp = hyp(p->vx, p->vy);
    if (p->back) { p->ang = wrapA(p->ang); double da = wrapA((tdir(p->team) > 0 ? 0 : PI) - p->ang); p->ang += da * std::min(1.0, dt * 7); }   // back-checking: square to the far end, whatever way he's moving
    else if (sp > 2) { p->ang = wrapA(p->ang); double da = wrapA(std::atan2(p->vy, p->vx) - p->ang); p->ang += da * std::min(1.0, dt * 6.5); }
    p->ph += sp * dt * .45;
    if (p->dash > 0) for (Skater *o : SK->T[1 - p->team].on) { if (o->stun <= 0 && hyp(o->x - p->x, o->y - p->y) < 3.2) { skHit(p, o); p->dash = 0; p->vx *= .4; p->vy *= .4; break; } }
    if (SK->phase != PH_PLAY) break;   // a hit that stopped play (knockout, penalty): the rest of the frame waits
  }
  all = skAll();
  for (size_t i = 0; i < all.size(); i++) for (size_t j = i + 1; j < all.size(); j++) {
    Skater *a = all[i], *b = all[j]; double dx = b->x - a->x, dy = b->y - a->y, d = hyp(dx, dy);
    if (d < 3.3 && d > 0) { double push = (3.3 - d) * std::min(1.0, dt * 20), nx = dx / d, ny = dy / d, fa = b->wt / (a->wt + b->wt), fb = 1 - fa;   // (the lighter man gives more ground)
      a->x -= nx * push * fa; a->y -= ny * push * fa; b->x += nx * push * fb; b->y += ny * push * fb; }
  }
  // no one skates through a goalie: a man who runs into him stops against his pads (and slides off round him)
#ifdef HOST_BUILD
  static const bool noColl = getenv("CHL_NOGCOLL") != nullptr;   // (tests: scoring without it)
#else
  const bool noColl = false;
#endif
  for (auto &t : SK->T) { const Goalie &g = t.g; if (g.out || noColl) continue;
    for (Skater *p : skAll()) { double nx, ny, q = gFoot(g, p->x, p->y, &nx, &ny); if (q >= 1) continue;
      const double f = q > 1e-4 ? 1 / std::sqrt(q) : 1.5, k = std::min(1.0, dt * 25); double ex = p->x - g.x, ey = p->y - g.y;
      if (q > 1e-4) { p->x += (g.x + ex * f - p->x) * k; p->y += (g.y + ey * f - p->y) * k; } else { p->x += nx * k; p->y += ny * k; }
      const double vn = p->vx * nx + p->vy * ny; if (vn < 0) { p->vx -= nx * vn * 1.15; p->vy -= ny * vn * 1.15; } } }
  skBenchCheck();
  for (auto &t : SK->T) { Goalie &g = t.g; if (g.pkF > 0) g.pkF -= dt; if (g.pkL.t > 0) g.pkL.t -= dt; skGoalie(g, dt); skGoalieBody(g); }   // (his body as he is after this step, drawn or not)
  if (SK->phase == PH_PLAY) skPuck(dt);
  if (SK && SK->phase == PH_PLAY) skOffside(dt);
  if (SK && SK->phase == PH_PLAY) skDelayedTick();
  if (SK && SK->phase == PH_PLAY) for (int t = 0; t < 2; t++) { const Puck &Q = SK->puck; const bool in = skPuckInZone(t);   // (possession set up in the zone)
    if (!in || (Q.owner && Q.owner->team != t)) SK->ozPos[t] = -1; else if (Q.owner && Q.owner->team == t && SK->ozPos[t] < 0) SK->ozPos[t] = SK->gt; }
#ifdef HOST_BUILD
  if (SK && SK->phase == PH_PLAY) { const int man = (int)SK->T[1].box.size() - (int)SK->T[0].box.size();   // (tests: the man advantage, which way it's being played)
    if (man != 0) { const int pp = man > 0 ? 0 : 1; g_fs.ppT += dt; if (skPuckInZone(pp)) g_fs.ppZoneT += dt; if (skPuckInZone(1 - pp)) g_fs.pkZoneT += dt;
      if (getenv("CHL_PPDBG")) { static double acc = 0; acc += dt; if (acc > .5) { acc = 0; const Puck &Q = SK->puck; std::string on0, on1; for (Skater *q : SK->T[0].on) on0 += std::to_string((int)q->x) + ","; for (Skater *q : SK->T[1].on) on1 += std::to_string((int)q->x) + ",";
        fprintf(stderr, "PP t%d  puck %.0f,%.0f owner %d  T0 on [%s] box %zu  T1 on [%s] box %zu  g %.0f/%.0f\n", pp, Q.x, Q.y, Q.owner ? Q.owner->team : -1, on0.c_str(), SK->T[0].box.size(), on1.c_str(), SK->T[1].box.size(), SK->T[0].g.x, SK->T[1].g.x); } } } }
#endif
  if (SK && SK->dPen.on && SK->phase != PH_PLAY && SK->phase != PH_GOAL && !(SK->phase == PH_HOLD && SK->hold.g && SK->hold.g->team != SK->dPen.team)) skDelayedEnd(false);   // (play stopped for something else: it's called now)
}
// offsides: the puck has to cross the blue line before any attacker does (the man carrying it in is fine). A man
// already over when it goes in kills the play - faceoff at the neutral-zone dot outside that line. Off in Settings,
// and in practice. Also counts your attacking-zone time (the coach watches it).
double skBlueX(int t) { return RK.L / 2 + tdir(t) * SK_BLUE / 2; }
bool skPuckInZone(int t) { return (SK->puck.x - skBlueX(t)) * tdir(t) > .5; }
long g_offN = 0;
// the whistle: faceoff at the neutral-zone dot outside that blue line, on the puck's side
static void skOffsideCall(int t, Skater *off) {
  Puck &P = SK->puck; const double bx = skBlueX(t), d = tdir(t);
  P.owner = nullptr; P.vx = P.vy = 0; P.hasShot = false; P.passTo = nullptr; P.ice = -1; SK->dOff.on = false;
  SK->phase = PH_STOP; SK->stopT = 1.2; SK->hasNextFo = true; SK->nextFo = {bx - d * 5, P.y < RK.cy ? RK.cy - 22 : RK.cy + 22};
  if (off && off->user) SK->me.offs++;
  g_offN++; SK->banner = {1.2, "OFFSIDE", off ? (off->user ? std::string("YOU") : off->nm) + " - over the line before the puck" : std::string("they didn't tag up"), hex("#93c5fd")};
  if (SK->hasRef) SK->ref.arm = 1.4;
}
void skOffside(double dt) {
  Puck &P = SK->puck;
  if (SK->user && onIce(SK->user) && skPuckInZone(SK->user->team)) SK->me.ozt += dt;
  for (int t = 0; t < 2; t++) {
    int in = skPuckInZone(t) ? 1 : 0, was = SK->pzIn[t]; SK->pzIn[t] = in;
    if (was == 1 && in == 0) SK->pzOut[t] = SK->gt;
    const double bx = skBlueX(t), d = tdir(t);
    // a DELAYED OFFSIDE running: over when the puck leaves the zone or every one of them is back over the line (tagged
    // up); whistled the moment one of them plays the puck first
    if (SK->dOff.on && SK->dOff.team == t) {
      if (!in) { SK->dOff.on = false; continue; }
      bool any = false; for (Skater *q : SK->T[t].on) if ((q->x - bx) * d > .5) any = true;
      if (!any) { SK->dOff.on = false; g_fs.dOffUp++; if (SK->user && SK->user->team == t) pushFeed("TAGGED UP - YOU'RE ONSIDE", "#7CFC9A"); continue; }
      if ((P.owner && P.owner->team == t) || (P.last && P.last->team == t && P.last != SK->dOff.by)) { g_fs.dOffCall++; skOffsideCall(t, P.owner ? P.owner : P.last); return; }
      continue; }
    if (SK->gt - SK->pzOut[t] < 2.5) continue;   // just came out and straight back in: the linesman lets it go (they had no time to tag up)
    if (!g_rOff || SK->drill || mode == "practice" || was != 0 || in != 1) continue;
    Skater *by = P.owner ? P.owner : P.last; if (!by || by->team != t) continue;
    Skater *off = nullptr;
    for (Skater *q : SK->T[t].on) if (q != by && q != P.owner && (q->x - bx) * d > 1.5) { off = q; break; }
    if (!off) continue;
#ifdef HOST_BUILD
    if (getenv("CHL_OFFDBG")) fprintf(stderr, "OFF team %d pass %d passTo %d owner %d dist %.1f offvx %.1f byx %.1f user %d\n", t, (int)P.pl, (int)(off == P.passTo), (int)(P.owner != nullptr), (off->x - bx) * d, off->vx * d, (by->x - bx) * d, (int)off->user);
#endif
    // carried in with a man already over: offside now. Passed, dumped or shot in: the arm goes up - delayed
    if (P.owner || (P.passTo && P.passTo->team == t)) { skOffsideCall(t, off); return; }
    SK->dOff.on = true; SK->dOff.team = t; SK->dOff.t0 = SK->gt; SK->dOff.by = by; g_fs.dOff++;
    if (SK->hasRef) SK->ref.arm = 2.0;
    if (SK->user && SK->user->team == t) pushFeed("DELAYED OFFSIDE - TAG UP", "#facc15"); else pushFeed("DELAYED OFFSIDE", "#cbd5e1");
  }
}

// ---- skate scratches: each stride carves a short mark; hard stops spray a wider one (cleaned every faceoff)
static double skU = 0, skT2 = 0;
void skScratch(double dt) {
  auto &S = SK->scr;
  for (int ti = 0; ti < 2; ti++) for (Skater *p : SK->T[ti].on) {
    double sp = hyp(p->vx, p->vy); if (!p->scrInit) { p->scrInit = true; p->sx = p->x; p->sy = p->y; p->sv = sp; p->sf = 1; }
    double dx = p->x - p->sx, dy = p->y - p->sy, d = hyp(dx, dy), dec = (p->sv - sp) / std::max(dt, 1e-3); p->sv = sp;
    if (dec > 55 && sp > 3 && !(p->stopT > 0) && (!p->user || p->hs > 0)) { p->stopT = .35;   // (yours: only a real hard stop sprays, not a sharp turn)
      { double v = sp + dec * dt; if (v > 12 && !(p->dash > 0) && !(p->stun > 0) && SK->gt - p->hitT > .5) { skSpray(p, v); sfx(S_STOP, sndAt(p->x, p->y) * std::min(1.0, v / 30) * (p->user ? 1 : .75), rand(.93, 1.07)); } }
      double a = std::atan2(p->vy, p->vx) + PI / 2;
      S.cur.push_back({(float)(p->x - std::cos(a) * 1.2), (float)(p->y - std::sin(a) * 1.2), (float)(p->x + std::cos(a) * 1.2), (float)(p->y + std::sin(a) * 1.2), .32f, .5f}); }
    if (p->stopT > 0) p->stopT = std::max(0.0, p->stopT - dt);
    if (d > 2.4) {
      { double sv = sndAt(p->x, p->y), nw = now() / 1000; if (sp > 7 && (p->user ? nw - skU > .05 : sv > .5 && nw - skT2 > .17)) { if (p->user) skU = nw; else skT2 = nw; sfx(S_SKATE, sv * (p->user ? .9 : .5) * std::min(1.0, .35 + sp / 40), rand(.9, 1.12)); } }
      if (sp > 7) { p->sf = -p->sf; double nx = -dy / d * .32 * p->sf, ny = dx / d * .32 * p->sf;
        S.cur.push_back({(float)(p->sx + nx), (float)(p->sy + ny), (float)(p->x + nx * 1.4), (float)(p->y + ny * 1.4), (float)(.11 + std::min(.07, sp * .002)), (float)(.22 + std::min(.14, sp * .003))}); }
      p->sx = p->x; p->sy = p->y; }
  }
  if (S.cur.size() >= 12) { S.b.push_back({++S.id, S.cur}); S.cur.clear(); if (S.b.size() > 30) S.b.erase(S.b.begin()); }
}

// ---------------------------------------------------------------- the puck
static void skPuckBounce(double dt) {
  Puck &P = SK->puck;
  if (P.bvz || P.bz > 0) { P.bvz -= PG * dt; P.bz += P.bvz * dt;
    if (P.bz <= 0) { P.bz = 0; double v = -P.bvz; if (v > 2.6) { P.bvz = v * .38; P.wob = std::max(P.wob, std::min(1.0, .35 + v * .05)); P.hop = .45; P.hopN++;
        if (v > 5 && !(P.roll > 0) && rnd() < .22) P.roll = rand(.8, 1.5); double sp = hyp(P.vx, P.vy); if (sp > 1) { double k = 1 - std::min(.25, v * .012); P.vx *= k; P.vy *= k; } } else P.bvz = 0; } }
  if (P.hop > 0) P.hop -= dt;
  if (P.roll > 0) { P.roll -= dt; double sp = hyp(P.vx, P.vy); if (sp > 3) { double sg = sgn(std::sin((P.id ? P.id : 1) * 7.1)); double c = .9 * dt * (sg ? sg : 1), cs = std::cos(c), sn = std::sin(c), vx = P.vx; P.vx = vx * cs - P.vy * sn; P.vy = vx * sn + P.vy * cs; } else P.roll = 0; }
  // a fluttering shot also dips and rises a little (the knuckle puck) - the goalie read where it was going, not this
  if (P.wob > 0 && P.hasShot && P.bz > .25) P.bvz += std::sin(SK->gt * 17 + P.id * 3.1) * P.wob * 5 * dt;
  if (P.wob > 0) { P.wob = std::max(0.0, P.wob - dt * .85); double sp = hyp(P.vx, P.vy);
    if (sp > 4) { double w = std::sin(SK->gt * 13 + P.id) * P.wob * sp * .32 * dt; P.vx += -P.vy / sp * w; P.vy += P.vx / sp * w; P.vx *= 1 - .18 * P.wob * dt; P.vy *= 1 - .18 * P.wob * dt; } }
}
static void skRedirect(Puck &P, int team, double spd, double errDeg, Skater *by, bool tip, Skater *from) {
  double a = attackX(team), ty = RK.cy + rand(-2.3, 2.3), ang = std::atan2(ty - P.y, a - P.x) + errDeg * PI / 180 * (rnd() + rnd() - 1) * 1.4;
  P.vx = std::cos(ang) * spd; P.vy = std::sin(ang) * spd; P.owner = nullptr; P.passTo = nullptr; P.saucer = false; P.pl = false; P.id++;
  P.hasShot = true; P.shot = Shot(); P.shot.team = team; P.shot.by = by; P.shot.spd = spd; P.shot.h = rnd(); P.shot.kind = SH_WRIST; P.shot.tip = tip; P.shot.defl = !tip;
  if (tip) { P.lastPasser = from; P.passT = now(); P.last = by; SK->T[team].shots++; if (by->user) SK->me.shots++; }
  P.clearTips();
}
static void skPuck(double dt) {
  if (SK->hasBat) return;
  if (SK->hold.on) { skHoldTick(dt); if (SK->hold.on || SK->phase != PH_PLAY) return; }   // (the goalie has it: it's where he has it till the whistle, or it squirts loose)
  std::vector<Skater *> AL = skAll(); Puck &P = SK->puck;
  if (P.owner) { P.bz = 0; P.bvz = 0; P.wob = 0;
    Skater *o = P.owner; o->dbS += (o->dbT - o->dbS) * std::min(1.0, dt * 16);   // the dribble: the puck slides across, forehand to backhand
    double dl = o->dkLat, sw = std::sin(o->ph * 2.2) * .5 * (dl || o->dbS ? .3 : 1) + dl + o->dbS, fw = 2.2 + o->dkF - std::fabs(o->dbS) * .35;
    if (o->lax > 0) { double k = clamp((SK->gt - o->laxT0) / .3, 0, 1); P.bz = 2.6 * k; fw = 1.6; sw = .9 * (o->dbT >= 0 ? 1 : -1); }   // scooped up onto the blade
    P.x = o->x + std::cos(o->ang) * fw - std::sin(o->ang) * sw; P.y = o->y + std::sin(o->ang) * fw + std::cos(o->ang) * sw; P.vx = o->vx; P.vy = o->vy;
    P.lpx = P.x; P.lpy = P.y; P.lpt = o->team; P.clr = false;
    return; }
  skPuckBounce(dt);
  int steps = std::max(1, (int)std::ceil(hyp(P.vx, P.vy) * dt / .15)); double h = dt / steps;   // fine steps (under two inches): the puck can't jump through a pad, or the shaft of his stick (chl_host gholes checks it)
  for (int s = 0; s < steps; s++) {
    double px = P.x;
    if (P.mag) { if (P.passTo && !P.hasShot) { Pt st = stickPt(P.passTo); double dx = st.x - P.x, dy = st.y - P.y, dd = hyp(dx, dy);
        if (dd > .4) { double sp = hyp(P.vx, P.vy), k = std::min(1.0, h * P.mag); P.vx += (dx / dd * sp - P.vx) * k; P.vy += (dy / dd * sp - P.vy) * k; } } else P.mag = 0; }
    P.x += P.vx * h; P.y += P.vy * h;
    if (P.hasShot) P.shot.t += h;
    bool over = P.bz > PZ + .3;
    if (!over && skGoalieSave(SK->T[0].g)) return;
    if (!over && skGoalieSave(SK->T[1].g)) return;
    for (int ti = 0; ti < 2; ti++) {
      double gx = defendX(ti), d = tdir(ti);
      if ((px - gx) * d > 0 && (P.x - gx) * d <= 0) {
        double off = std::fabs(P.y - RK.cy);
        if (over && off < RK.post + .6) { if (P.hasShot && P.shot.by && P.shot.by->user) pushFeed("OVER THE NET", "#94a3b8"); continue; }
        if (off < RK.post - .25) { skGoal(1 - ti); return; }
        if (off < RK.post + .4) { sfx(S_POST, sndAt(P.x, P.y) * std::min(1.0, .45 + hyp(P.vx, P.vy) / 120), rand(.97, 1.03)); skPuckJolt(hyp(P.vx, P.vy), 1.4); P.vx = -P.vx * .6; P.x = gx + d * .3; pushFeed("POST!", "#ffb300"); skShake(.38); }
        else if (g_rIce && P.ice == 1 - ti && !skShort(1 - ti)) { if (skIcingRace(ti)) { skIcing(1 - ti); return; } P.ice = -1; }
      }
    }
    { double sp0 = hyp(P.vx, P.vy), z0 = P.bz; bool b1 = skBoardsPuck(.4, .55);
      if (b1 && z0 > SK_BH + SK_GH) { skOutOfPlay(); return; }   // over the glass
      bool b2 = over ? false : skNetBox(P.x, P.y, P.vx, P.vy, .4, .4, true); if (b1 || b2) { if (P.hasShot) P.shot.gnd = true; skPuckJolt(sp0, .8); } }
    double spd = hyp(P.vx, P.vy);
    if (spd < 48) { Skater *mp = nullptr; double md = 1e9; Pt ms{0, 0};
      for (Skater *p : AL) { if (p->stun > 0 || p->cool > 0 || (P.hasShot && P.shot.by == p && P.shot.t < .3)) continue; Pt st = stickPt(p); double dd = hyp(st.x - P.x, st.y - P.y); if (dd < md) { md = dd; mp = p; ms = st; } }
      if (mp) { double R = 2.4 + mp->at.hand * .18; if (md < R && md > .05) { double a = (10 + mp->at.hand * 3) * (1 - md / R) * h; P.vx += (ms.x - P.x) / md * a; P.vy += (ms.y - P.y) / md * a; } } }
    for (Skater *p : AL) {
      int k = alIndex(AL, p);
      if (p->block > 0) {
        if (p->block > .2 && ((P.hasShot && P.shot.team != p->team) || (P.pl && P.lastPasser && P.lastPasser->team != p->team))) {
          double ax = std::cos(p->blkA), ay = std::sin(p->blkA), rx = P.x - p->x, ry = P.y - p->y, along = rx * ax + ry * ay, across = -rx * ay + ry * ax; long kk = (long)P.id * 100 + k;
          if (std::fabs(along) < 3.1 && std::fabs(across) < 1.1 && P.lbk != kk) { P.lbk = kk;
            if (rnd() < (P.hasShot && P.shot.team == 0 ? SKD().blk : .25)) { skPuckJolt(hyp(P.vx, P.vy), 1.2); P.vx = -P.vx * .12 + rand(-6, 6); P.vy = -P.vy * .12 + rand(-6, 6); bool wasShot = P.hasShot; P.hasShot = false; P.passTo = nullptr; P.pl = false; P.ice = -1;
              if (p->user) { if (wasShot) SK->me.blk++; award(3); pushFeed(xpTag(wasShot ? "SHOT BLOCKED" : "PASS BLOCKED", 3), "#7CFC9A"); } else if (p->team == 1 && wasShot && P.last && P.last->user) pushFeed("BLOCKED", "#ff7a7a"); break; } } }
        continue;
      }
      if (p->stun > 0 || p->cool > 0) continue;
      Pt st = stickPt(p); double dd = hyp(st.x - P.x, st.y - P.y), bd = hyp(p->x - P.x, p->y - P.y);
      if (P.saucer && P.passTo && p != P.passTo && hyp(P.x - P.passTo->x, P.y - P.passTo->y) > 5) continue;
      if (P.hasShot && P.shot.team != p->team && bd < 1.3 && spd > 40 && P.blk != (long)P.id * 100 + k) { P.blk = (long)P.id * 100 + k;
        if (rnd() < (P.shot.team == 0 ? SKD().blk : .3)) {
          Skater *sh = P.shot.by;
          if (sh && rnd() < clamp(.06 + (sh->at.wacc + sh->at.wpow - 7) * .01, .06, .2)) { skRedirect(P, sh->team, spd * .7, 6, sh, false, nullptr); if (sh->team == 0) pushFeed("DEFLECTED!", "#ffd54a"); break; }
          P.vx = -P.vx * .25 + rand(-10, 10); P.vy = P.vy * .3 + rand(-10, 10); P.hasShot = false; if (p->user) { SK->me.blk++; pushFeed("BLOCKED SHOT", "#7CFC9A"); } break; } }
      if (P.hasShot && P.shot.team != p->team && spd > 25 && dd < 2.4) {
        if (P.sthId != P.id) { P.sthId = P.id; memset(P.sth, -1, sizeof P.sth); }
        if (k < 16 && P.sth[k] < 0) P.sth[k] = rnd() < (P.shot.team == 0 ? (P.shot.kind == SH_SLAP ? SKD().thruS : SKD().thru) : .4) ? 1 : 0;
        if (k < 16 && P.sth[k] == 1) continue;
      }
      double r0 = (P.passTo == p ? 2.8 : 1.9) + p->at.hand * .05;
      if (P.pl && P.lastPasser && p->team != P.lastPasser->team && dd < r0 && k < 16) {
        if (P.thru[k] < 0) { P.thru[k] = rnd() < clamp((P.lastPasser->team == 0 ? .17 : .1) + (P.lastPasser->at.pass - 3.5) * .03, .1, .38) + P.pp * .3 ? 1 : 0; if (P.thru[k] && P.lastPasser->team == 0) pushFeed("THREADED IT THROUGH", "#93c5fd"); }
        if (P.thru[k] > 0) { if (P.thru[k] == 1 && bd < 1.3 && P.bz < .4 && rnd() < .22) { P.thru[k] = 2; double a = std::atan2(P.vy, P.vx) + rand(-.45, .45), v = hyp(P.vx, P.vy) * .7; P.vx = std::cos(a) * v; P.vy = std::sin(a) * v; P.passTo = nullptr; P.wob = std::max(P.wob, .5);
            if (P.lastPasser && P.lastPasser->team == 0) pushFeed("OFF THE SKATE", "#94a3b8"); } continue; }
      }
      if (dd < 2 && P.last && P.last->team == p->team && P.last != p && ((P.hasShot && P.shot.team == p->team) || (P.pl && P.passTo == p))) {
        double a = attackX(p->team), dn = hyp(a - p->x, RK.cy - p->y); bool front = (a - p->x) * tdir(p->team) > 2;
        if (front && dn < 22 && P.tipOn && k < 16 && P.tipT[k] < 0) {
          Skater *fr = P.last; double ch = P.hasShot ? clamp(.1 + (p->at.hand + p->at.wacc - 7) * .012, .1, .3) : clamp(.06 + (fr->at.pass + p->at.wacc - 7) * .01, .06, .22);
          P.tipT[k] = rnd() < ch ? 1 : 0;
          if (P.tipT[k]) { skRedirect(P, p->team, std::max(spd * .8, 55.0), (11 - p->at.wacc) * .6, p, true, fr); if (p->team == 0) pushFeed(p->user ? "TIPPED IT!" : "TIPPED!", "#ffd54a"); break; }
        }
      }
      double r = r0;
      // TIED UP: a loose puck in front of the other team's net, a defender right on him - his stick's tied up and he can't get to it
      if (!P.owner && !P.passTo && (dd < r || bd < 1.9) && hyp(P.x - defendX(1 - p->team), P.y - RK.cy) < 22) {
        bool tied = false; for (Skater *o : SK->T[1 - p->team].on) if (o->stun <= 0 && hyp(o->x - p->x, o->y - p->y) < 3.2 && hyp(o->x - defendX(o->team), o->y - RK.cy) < hyp(p->x - defendX(o->team), p->y - RK.cy) + 2) { tied = true; break; }
        if (tied && rnd() < .6) { p->cool = std::max(p->cool, .3); g_fs.tied++; continue; } }
      if ((dd < r || (bd < 1.9 && spd < 30)) && !(P.bz > .9) && (spd < 70 || P.passTo == p) && !(P.hasShot && P.shot.by == p && P.shot.t < .3)) {
        if (!P.owner && !P.passTo && !P.hasShot && SK->phase == PH_PLAY && !SK->hasBat && !(SK->batCd > SK->gt) && !(p->stun > 0)) {
          Wall w = skWall(P.x, P.y); if (hyp(P.x - w.x, P.y - w.y) < 5) {
            Skater *o = nullptr; for (Skater *q : SK->T[1 - p->team].on) if (!(q->stun > 0) && !(q->block > 0) && hyp(q->x - P.x, q->y - P.y) < 7) { o = q; break; }
            if (o && rnd() < .65) { skBattleStart(p, o); return; } } }
        bool chop = false;
        if (!P.passTo && (P.bz > .15 || P.hop > 0 || P.roll > 0)) { if (P.hopRid != P.id) { P.hopRid = P.id; P.hopR.clear(); }
          int kk = k * 1000 + P.hopN; auto it = P.hopR.find(kk);
          if (it == P.hopR.end()) it = P.hopR.emplace(kk, rnd() < (P.roll > 0 ? .4 : .5) ? (rnd() < clamp(.15 + p->at.hand * .07, .2, .85) ? 2 : 0) : 1).first;
          if (it->second == 0) { p->cool = std::max(p->cool, .25); continue; }
          chop = it->second == 2; }
        bool fromPass = P.passTo == p && P.lastPasser && P.lastPasser->team == p->team;
        if (chop) { p->chopT = .4; P.roll = 0; if (p->user) pushFeed("CHOPPED IT DOWN", "#93c5fd"); }
        P.owner = p; P.vx = P.vy = 0; P.hasShot = false; P.ice = -1; P.saucer = false; P.mag = 0;
        p->gotT = SK->gt; p->gotPass = fromPass; if (spd > 12) sfx(S_PASS, sndAt(p->x, p->y) * std::min(.6, spd / 90), rand(.78, .86)); p->dec = std::min(p->dec, fromPass ? .03 : .1);
        if (P.lastPasser && P.lastPasser->team != p->team) P.lastPasser = nullptr;
        if (!fromPass && P.last && P.last->team != p->team && p->user) SK->me.tk++;
        if (P.pl && P.lastPasser && P.lastPasser != p && P.lastPasser->team == p->team) SK->T[p->team].pc++;
        if (P.pl && P.lastPasser && P.lastPasser->user && P.lastPasser != p && P.lastPasser->team == p->team) { SK->me.pass++; award(1); fillStat("pass", .03); pushFeed(xpTag("PASS", 1), "#93c5fd"); }
        if (p->user) fillStat("hand", .006);
        P.pl = false;
        P.passTo = nullptr; P.last = p; return;
      }
    }
  }
  double f = std::exp(-.42 * dt); P.vx *= f; P.vy *= f;
  { double sp = hyp(P.vx, P.vy);
    if (P.passTo && sp < 8) { P.passTo = nullptr; P.saucer = false; }
    if (P.hasShot && (sp < 22 || P.shot.t > 1.6)) P.hasShot = false; }
}
FlowStat g_fs;
// the faceoff dot for a stoppage at (x, y): the nearest of the eight (the centre dot is for the period starts and goals);
// an attacker's own play in his attacking zone goes out to the neutral-zone dot outside that line (team: who played it)
Pt skFoSpot(double x, double y, int team) {
  const double sy = y < RK.cy ? RK.cy - 22 : RK.cy + 22;
  if (team >= 0 && (x - skBlueX(team)) * tdir(team) > 0) return {skBlueX(team) - tdir(team) * 5, sy};
  const double xs[4] = {defendX(0) + 20, RK.L / 2 - SK_BLUE / 2 + 5, RK.L / 2 + SK_BLUE / 2 - 5, defendX(1) - 20};
  double bx = xs[0], bd = 1e9; for (double q : xs) if (std::fabs(q - x) < bd) { bd = std::fabs(q - x); bx = q; }
  return {bx, sy};
}
// THE PUCK OUT OF PLAY: over the glass. The faceoff goes to the dot nearest where it was last played - and a clear
// straight out of his own end, touched by nobody, is a minor for delay of game
void skOutOfPlay() {
  Puck &P = SK->puck; const bool dog = P.clr && g_rPen && P.last && P.last->team == P.lpt && onIce(P.last) && SK->T[P.lpt].box.empty();
  Skater *by = P.last; const Pt f = skFoSpot(P.lpx, P.lpy, P.lpt);
  P.owner = nullptr; P.vx = P.vy = 0; P.bz = 0; P.bvz = 0; P.hasShot = false; P.passTo = nullptr; P.ice = -1; P.clr = false; P.x = clamp(P.x, 3, RK.L - 3); P.y = clamp(P.y, 3, RK.Wd - 3);
  g_fs.oop++; sfx(S_POST, .25, .6);
  if (dog) { g_fs.dog++; skPenalty(by, "DELAY OF GAME", true); if (SK->phase != PH_PLAY) { SK->banner.sub = (by->user ? std::string("YOU") : by->nm) + " - OVER THE GLASS (2:00 = 20s)"; return; } }
  SK->phase = PH_STOP; SK->stopT = 1.2; SK->hasNextFo = true; SK->nextFo = f;
  SK->banner = {1.2, "OUT OF PLAY", "over the glass", hex("#93c5fd")};
  if (SK->hasRef) SK->ref.arm = 1.4;
}
// HYBRID ICING (the NHL's rule since 2013): when an iced puck crosses the goal line the linesman judges the race to
// the end-zone faceoff dots. A man of the team that iced it there first: waved off, play on. A defender first (or
// level with him - a tie goes to the defence): icing. ti: the team defending that end
static double skRaceT(const Skater *p, int ti) {
  const double xd = defendX(ti) + tdir(ti) * 20, dist = (p->x - xd) * tdir(ti);   // (how far he still has to go to the dots' line)
  if (dist <= 0) return 0; const double toward = -p->vx * tdir(ti), ms = skMaxSpd(p);
  return dist / std::max(8.0, .5 * (std::max(0.0, toward) + ms)) + (p->stun > 0 ? p->stun : 0);
}
bool skIcingRace(int ti) {
  double tDef = 99, tAtt = 99;
  for (Skater *q : SK->T[ti].on) tDef = std::min(tDef, skRaceT(q, ti));
  for (Skater *q : SK->T[1 - ti].on) tAtt = std::min(tAtt, skRaceT(q, ti));
  if (tAtt < tDef - .15) { g_fs.iceWave++; const int ut = SK->user ? SK->user->team : -1;
    pushFeed("ICING WAVED OFF", ut == 1 - ti ? "#7CFC9A" : ut == ti ? "#ff7a7a" : "#cbd5e1"); return false; }
  return true;
}
void skIcing(int t) {
  g_fs.icing++; SK->iceNoChg = t;
  Puck &P = SK->puck; P.owner = nullptr; P.vx = P.vy = 0; P.hasShot = false; P.passTo = nullptr; P.ice = -1;
  SK->phase = PH_STOP; SK->stopT = 1.3;
  SK->hasNextFo = true; SK->nextFo = {defendX(t) + tdir(t) * 20, P.y < RK.cy ? RK.cy - 22 : RK.cy + 22};
  SK->banner = {1.3, "ICING", SK->T[t].name + " - faceoff in their zone", hex("#93c5fd")};
}
// a goalie who lets in too many on too few shots gets the hook and the backup comes in (once a game)
static void skPullCheck(int gt) {
  Team &T = SK->T[gt], &O = SK->T[1 - gt];
  if (T.swapped || SK->per > 3 || T.g.out) return;
  int ga = O.score, sa = O.sog;
  if (!(ga >= 5 || (ga >= 4 && sa > 0 && (double)ga / sa > .22))) return;
  T.swapped = true;
  std::string old = T.g.nm;
  if (T.bk) { T.g.gs = gStats(T.bk); T.g.r = T.bk->r; T.g.nm = T.bk->nm; gsSplit(T.g.gs, T.g.nm); }   // Ultimate Franchise: the G2 card
  else { GS &g0 = T.g.gs; for (double *v : {&g0.agi, &g0.glv, &g0.blk, &g0.pad, &g0.chs, &g0.sta, &g0.rec, &g0.rd, &g0.gh, &g0.gl, &g0.bh, &g0.bl}) *v = std::max(50.0, *v - 6); T.g.nm = "BACKUP"; }
  T.g.ast = 100; T.g.faced = 0;
  pushFeed(upper(T.name) + " PULL " + upper(old) + " - " + upper(T.g.nm) + " IN", "#ff9800");
}

// ---------------------------------------------------------------- board battles
static double skBattleStr(const Skater *p) { return .8 + .4 * ((p->at.chk + p->at.hand) / 2 - 5) / 5; }
void skBattleStart(Skater *a, Skater *b) {
  g_fs.battles++;
  Puck &P = SK->puck; Wall w = skWall(P.x, P.y); double tx = -w.ny, ty = w.nx; if (a->team != 0 && b->team == 0) std::swap(a, b);
  P.x = w.x - w.nx * 1.2; P.y = w.y - w.ny * 1.2; P.vx = P.vy = 0; P.bz = 0; P.bvz = 0; P.passTo = nullptr; P.hasShot = false; P.roll = 0;
  for (auto pr : {std::make_pair(a, 1.0), std::make_pair(b, -1.0)}) { Skater *p = pr.first; double s = pr.second;
    p->x = P.x - w.nx * 2.2 + tx * s * 1.1; p->y = P.y - w.ny * 2.2 + ty * s * 1.1; p->vx = p->vy = 0; p->ang = std::atan2(w.ny, w.nx); p->dash = 0; p->hasDk = false; p->dkLat = 0; }
  SK->hasBat = true; SK->bat = Battle(); SK->bat.a = a; SK->bat.b = b; SK->bat.w = {w.x, w.y, w.nx, w.ny}; SK->bat.user = (a == SK->user || b == SK->user) && !g_autoplay;
  if (SK->bat.user) pushFeed("BOARD BATTLE!", "#ffd54a");
}
void skBattleUpdate(double dt, const Input &I) {
  if (!SK->hasBat) return; Battle &B = SK->bat; B.t += dt; Puck &P = SK->puck;
  if (SK->phase != PH_PLAY || !onIce(B.a) || !onIce(B.b)) { SK->hasBat = false; return; }
  double sa = skBattleStr(B.a), sb = skBattleStr(B.b);
  if (B.user) { double mx = I.mx; int sg = mx > .5 ? 1 : mx < -.5 ? -1 : 0; if (sg && sg != B.ls) { if (B.ls) B.prog += .055 * sa; B.ls = sg; }
    B.prog -= .22 * sb * dt * (.8 + .4 * std::sin(B.t * 5.3)); }
  else B.prog += (sa - sb) * .5 * dt + rand(-.6, .6) * dt;
  P.x = B.w.x - B.w.nx * 1.2; P.y = B.w.y - B.w.ny * 1.2; P.vx = P.vy = 0;
  double lim = B.user ? 3.2 : 1.3;
  if (B.prog >= 1 || B.prog <= 0 || B.t > lim) { Skater *win = B.prog >= .5 ? B.a : B.b, *lose = win == B.a ? B.b : B.a;
    P.owner = win; win->gotT = SK->gt; win->gotPass = false; P.last = win; win->vx = -B.w.nx * 11; win->vy = -B.w.ny * 11; win->ang = std::atan2(-B.w.ny, -B.w.nx);
    lose->stun = std::max(lose->stun, .35); lose->cool = .6; SK->hasBat = false; SK->batCd = SK->gt + 18;
    if (!lose->user && rnd() < .07) { SK->phase = PH_PLAY; skPenalty(lose, "HOLDING"); }   // (beaten on the wall, he grabbed him)
    if (win->user) pushFeed("WON THE BOARD BATTLE", "#7CFC9A"); else if (lose->user) pushFeed("LOST THE BATTLE", "#ff7a7a");
    sfx(S_HIT, sndAt(P.x, P.y) * .5, 1.15); }
}

// ---------------------------------------------------------------- goals
static void skBottleFly(int ti, const Puck &P) {
  if (SK->btl[ti].s != BT_NET) return;
  double s = -tdir(ti), gx = defendX(ti);
  SK->btl[ti] = {BT_FLY, gx + s * 1.4, RK.cy + 1.3, 5.2, s * rand(3, 7) + P.vx * .05, rand(-6, 6) + P.vy * .06, rand(8, 12), 0, rand(-16, 16)};
}
// a goal on the board: the score, the stats and the credit (straight away - or, under a coach's challenge, when it stands)
static void skGoalCredit(int team, Skater *sc, Skater *as, const std::string &shotNm, int shotKind, bool hadShot) {
  Puck &P = SK->puck; Team &T = SK->T[team]; T.score++; T.sog++; { int k = std::min(SK->per, 4) - 1; SK->pg[team][k]++; SK->ps[team][k]++; }
  { Goalie &gg = SK->T[1 - team].g; gg.conf = std::max(-.6, gg.conf - .2); gg.svRun = 0; }   // a goal rattles his confidence (enough that a team that keeps coming can chase even a great goalie)
#ifdef HOST_BUILD
  if (getenv("CHL_GKIND")) { Goalie &gg = SK->T[1 - team].g; const char *k = P.hasShot ? (SK->gt - P.shot.t < 1.2 ? "SHOT" : "SHOT_LATE") : P.pl ? "PASS" : P.owner ? "CARRY" : "LOOSE";
    fprintf(stderr, "GKIND %s team %d an %d p %d spr %.2f bz %.2f gx %.1f px %.1f spd %.0f gdist %.1f gy %.1f py %.1f rebound %d\n", k, team, (int)gg.hasAn, (int)gg.an.p, gg.spr, P.bz, (gg.x - defendX(1 - team)) * tdir(1 - team), (P.x - defendX(1 - team)) * tdir(1 - team), hyp(P.vx, P.vy), hyp(gg.x - defendX(1 - team), gg.y - RK.cy), gg.y - RK.cy, P.y - RK.cy, (int)(SK->gt - gg.lastSv < 2.0)); }
  if (getenv("CHL_SVDBG")) { Goalie &gg = SK->T[1 - team].g; fprintf(stderr, "GOAL read %d z %.2f off %.2f out %d spd %.0f aimY %.2f aimZ %.2f an %d p %d t %.2f age %.2f gx %.1f pass %.2f\n", (int)(gg.rid == P.id ? gg.read : -1), P.bz, P.y - gg.y, (int)gg.out, hyp(P.vx, P.vy), gg.aimY, gg.aimZ / 1.7, (int)gg.hasAn, (int)gg.an.p, gg.an.t, SK->gt - gg.aimT, (P.x - gg.x) * tdir(gg.team), P.lastPasser ? (now() - P.passT) / 1000.0 : 9.0); char b[400]; void skGoalieDbg(Goalie &, char *, int); skGoalieDbg(gg, b, 400); fprintf(stderr, "     %s\n", b); }
#endif
  if (skShort(team)) T.shg++;
  if (SK->user && onIce(SK->user) && !(SK->T[1 - team].box.size() > T.box.size())) SK->me.pm += SK->user->team == team ? 1 : -1;   // +/- (not on power-play goals)
  if (SK->ut) { bool pp = SK->T[1 - team].box.size() > T.box.size();
    if (!pp) for (Skater *q : SK->T[0].on) if (q->src && !q->src->utk.empty()) SK->utPM[q->src->utk] += team == 0 ? 1 : -1; }
  { Team &O = SK->T[1 - team]; for (size_t i = 0; i < O.box.size(); i++) if (!O.box[i].ko && O.box.size() > T.box.size()) { Skater *bp = O.box[i].p; O.box.erase(O.box.begin() + i); skBoxOut(O, 1 - team, bp); pushFeed("POWER PLAY GOAL", "#ffd54a"); break; } }
  if (SK->ut && team == 0) { if (sc && sc->src && !sc->src->utk.empty()) SK->utG[sc->src->utk]++; if (as && as->src && !as->src->utk.empty()) SK->utA[as->src->utk]++; }
  if (sc && sc->user) { SK->me.g++; SK->me.sog++; award(30); if (hadShot) fillStat(shotKind == SH_SLAP ? "slacc" : shotKind == SH_BACK ? "bha" : "sacc", .03); pushFeed(xpTag("GOAL! " + shotNm, 30), "#ffd54a"); }
  if (as && as->user) { SK->me.a++; award(10); fillStat("pass", .06); pushFeed(xpTag("ASSIST", 10), "#ffd54a"); }
  proCredit(sc, as);
  if (SK->per > 3) SK->endAfter = true;
}
// the goalie interference the review would find on a goal by `team`: 1 contact with him, 2 standing in his crease in his way
static int skGIFound(int team) { double t = SK->gt; if (t - SK->gi.kT[team] < 1.0) return 1; if (t - SK->gi.cT[team] < .25) return 2; return 0; }
void skGoal(int team) {
  if (SK->drill) { pracGoal(team); return; }
#ifdef HOST_BUILD
  if (getenv("CHL_ENDBG") && (SK->T[1 - team].g.out)) { const Puck &Q = SK->puck; fprintf(stderr, "EMPTYNET by %d dPull %d dPen %d dPenTeam %d per %d clock %.1f last %s team %d hasShot %d pl %d owner %d x %.0f\n", team, (int)SK->T[1 - team].dPull, (int)SK->dPen.on, SK->dPen.team, SK->per, SK->clock, Q.last ? Q.last->nm.c_str() : "-", Q.last ? Q.last->team : -1, (int)Q.hasShot, (int)Q.pl, (int)(Q.owner != nullptr), Q.lpx); }
#endif
  if (SK->dPen.on) skDelayedEnd(team != SK->dPen.team);   // a delayed penalty: their goal wipes it out (an own goal: it's called)
  { const Goalie &cg0 = SK->T[1 - team].g; if (!cg0.out && cg0.zone >= 0 && cg0.zone < 6 && SK->puck.hasShot) g_fs.zGoal[cg0.zone]++; }   // (tests: where it beat him)
  Puck &P = SK->puck; Team &T = SK->T[team];
  Skater *sc = P.last && P.last->team == team ? P.last : (P.hasShot && P.shot.by) ? P.shot.by : P.last;
  Skater *as = P.lastPasser && P.lastPasser->team == team && P.lastPasser != sc && now() - P.passT < 9000 ? P.lastPasser : nullptr;
  std::string shotNm = skShotName(P); int shotKind = P.shot.kind; bool hadShot = P.hasShot;
  // THE COACH'S CHALLENGE: the team scored on looks at it. Clear interference (a man ran into the goalie, or stood in
  // his crease in his way) - they usually challenge; a borderline one (a man right on top of him) now and then. Each
  // team has one challenge a game; lose it and it's a minor for delay of game
  int gk = skGIFound(team), ch = 1 - team; bool chal = false;
  if (!SK->T[ch].g.out && SK->chalLeft[ch] > 0 && g_rPen) {
    bool close = false; for (Skater *q : T.on) if (hyp(q->x - SK->T[ch].g.x, q->y - SK->T[ch].g.y) < 4.5) close = true;
    chal = gk ? rnd() < (gk == 1 ? .8 : .5) : close && rnd() < .05; }
#ifdef HOST_BUILD
  extern int g_giStat[3]; g_giStat[0]++; if (chal) g_giStat[1]++;
  if (getenv("CHL_GDBG")) { const Goalie &G = SK->T[ch].g; const Puck &Pz = SK->puck; fprintf(stderr, "GOAL pose %d an %d out %d dx %.2f ry %.2f z %.2f shot %d touched %d spd %.0f\n", G.hasAn ? (int)G.an.p : -1, (int)G.hasAn, (int)G.out, std::fabs(G.x - Pz.x), Pz.y - G.y, Pz.bz, (int)hadShot, (int)(SK->gt - G.hitT < 1.0), hyp(Pz.vx, Pz.vy)); }
  { extern int g_gzStat[6]; const Puck &Pz = SK->puck; double hz = Pz.bz; int zb = hz < .6 ? 0 : hz < 2.2 ? 1 : 2; g_gzStat[zb]++; g_gzStat[3 + (std::fabs(Pz.y - RK.cy) < 1.2 ? 0 : std::fabs(Pz.y - RK.cy) < 2.4 ? 1 : 2)]++; }   // (tests: where the goals go in)
#endif
  const int fsMan = (int)SK->T[1 - team].box.size() - (int)T.box.size();   // (tests: a power-play goal? - before the credit lets the man out)
  if (chal) { auto &R = SK->rev; R = decltype(SK->rev)(); R.on = true; R.team = team; R.kind = gk; R.gi = gk > 0; R.sc = sc; R.as = as; R.shotNm = shotNm; R.shotKind = shotKind;
    R.over = gk == 1 ? rnd() < .82 : gk == 2 ? rnd() < .65 : false; Skater *by = gk == 1 ? SK->gi.kBy[team] : SK->gi.cBy[team]; R.who = by ? (by->user ? std::string("YOU") : by->nm) : "";
    (void)hadShot; }
  else skGoalCredit(team, sc, as, shotNm, shotKind, hadShot);
  { const bool recent = SK->gt - g_fs.lastShotT < 2.5; const Goalie &cg = SK->T[1 - team].g;   // (tests: what kind of goal)
    if (cg.out || SK->T[1 - team].pulled) g_fs.gEmpty++; else if (!recent) g_fs.gNoShot++; else { g_fs.goalD[fsBin(g_fs.lastShotD)]++; g_fs.psB[(int)clamp(cg.psL * 10, 0, 9)][1]++; g_fs.mrB[cg.mrT][1]++;
      if (SK->gt - cg.lastSv < 2.5) { if (g_fs.lastShotT > cg.lastSv) g_fs.gReb++; else g_fs.gPiece++;
#ifdef HOST_BUILD
        if (getenv("CHL_REBDBG") && g_fs.lastShotT > cg.lastSv) fprintf(stderr, "REB save->shot %.2f s  shot dist %.1f  goalie cd %.2f  pose %d an %d spr %.2f  gpos x %.1f y %.1f  puck y %.1f z %.2f\n", g_fs.lastShotT - cg.lastSv, g_fs.lastShotD, cg.cd - SK->gt, (int)cg.an.p, (int)cg.hasAn, cg.spr, (cg.x - defendX(cg.team)) * tdir(cg.team), cg.y - RK.cy, P.y - RK.cy, P.bz);
#endif
      } /* (a second shot off the rebound / the first one, through him) */ if (P.shot.tip || P.shot.defl) g_fs.gTip++; if (g_fs.lastOneT) g_fs.gOne++;
      if (shotKind == SH_SLAP) g_fs.gSlap++; else if (shotKind == SH_BACK) g_fs.gBack++; else g_fs.gWrist++; }
    if (fsMan > 0) g_fs.gPP++; else if (fsMan < 0) g_fs.gSH++;
#ifdef HOST_BUILD
    if (fsMan != 0 && getenv("CHL_PPDBG")) { std::string a, b; for (Skater *q : T.on) a += std::to_string((int)q->x) + ","; for (Skater *q : SK->T[1 - team].on) b += std::to_string((int)q->x) + ",";
      fprintf(stderr, "PPGOAL %s team %d  empty %d  shot recent %d dist %.1f one %d  per %d clock %.0f  scorers [%s] others [%s] goalie %.0f\n", fsMan > 0 ? "PP" : "SH", team, (int)(cg.out || SK->T[1 - team].pulled), (int)recent, g_fs.lastShotD, (int)g_fs.lastOneT, SK->per, SK->clock, a.c_str(), b.c_str(), cg.x); }
#endif
  }
  SK->banner = {2.2, team == 0 ? "GOAL!" : "GOAL", (sc ? sc->nm : "") + (as ? "  (A: " + as->nm + ")" : ""), team == 0 ? hex("#60a5fa") : hex("#ff5252")};
  SK->gcol = team == 0 ? hex("#22c55e") : hex("#ef4444"); SK->goalT = 0;
  if (team == SK->homeTi) { sfx(S_HORN, .85, 1); sfx(S_CHEER, .8, rand(.97, 1.03)); } else sfx(S_BOO, .85, rand(.96, 1.03));   // the home crowd: cheers for theirs, boos for the road team
  { int ti = 1 - team; if ((P.hasShot && P.shot.h > .6) || P.bz > 2.4) skBottleFly(ti, P); P.owner = nullptr; P.vx *= .85; P.vy *= .85; P.hasShot = false; P.passTo = nullptr;
    SK->hasNetIn = true; SK->netIn = {ti, defendX(ti), -tdir(ti)}; P.x = defendX(ti) - tdir(ti) * .4; }
  SK->hasCel = true; SK->cel = Celeb(); SK->cel.team = team; SK->cel.sc = sc && sc->team == team ? sc : nullptr; SK->cel.as = as;
  SK->phase = PH_GOAL; SK->stopT = 4; SK->hasNextFo = true; SK->nextFo = {RK.L / 2, RK.cy};   // (4 s: long enough for the pile at the glass)
  skPullCheck(1 - team);
}
// in play: who's bothering each goalie. A man of the other team bumping him (not knocked into him), or standing in his
// crease right in his way; the goalie out of his crease himself is fair game
static void skGITrack() {
  for (int t = 0; t < 2; t++) { Goalie &g = SK->T[1 - t].g; if (g.out) continue; double gx = defendX(1 - t), d = tdir(1 - t);
    bool gIn = (g.x - gx) * d < RK.crD + .8 && std::fabs(g.y - RK.cy) < RK.post + 2;
    for (Skater *q : SK->T[t].on) { if (q->stun > 0) continue; double fx = (q->x - gx) * d;
      bool inCrease = fx > -.5 && fx < RK.crD && std::fabs(q->y - RK.cy) < RK.post + .6;
      if (gIn && gFoot(g, q->x, q->y) < .9) { SK->gi.kT[t] = SK->gt; SK->gi.kBy[t] = q; }   // (bodies actually touching: driving into his pads - standing against them is a screen)
      else if (gIn && inCrease && gFoot(g, q->x, q->y) < 1.1) { SK->gi.cT[t] = SK->gt; SK->gi.cBy[t] = q; } } }   // (in the crease, right on top of him)
}
void skResume() {
  SK->hasCel = false; SK->hasNetIn = false; SK->hasBat = false; SK->nb[0] = SK->nb[1] = NetBulge(); SK->btl[0] = SK->btl[1] = Bottle(); SK->spr.clear(); SK->gls.clear(); SK->shk = 0; SK->hstop = 0;
  for (Skater *p : skAll()) { p->wind = 0; p->hasDk = false; p->dkLat = 0; p->dkF = 0; }
  if (SK->endAfter) { skEnd(); return; }
  if (SK->nextPer) { SK->nextPer = false; SK->per++; SK->clock = SK->per > 3 ? 60 : SK_PER; SK->foN = 0; SK->tick.t = 0; }   // (a new period: the league ticker runs again)
  Pt f = SK->hasNextFo ? SK->nextFo : Pt{RK.L / 2, RK.cy}; SK->hasNextFo = false; skFaceoff(f.x, f.y);
}
void skBottleUpdate(double dt) {
  for (Bottle &b : SK->btl) { if (b.s == BT_NET) continue;
    b.x += b.vx * dt; b.y += b.vy * dt; b.a += b.va * dt;
    if (b.s == BT_FLY) { b.vz -= 32 * dt; b.z += b.vz * dt; if (b.z <= 0) { b.z = 0; if (b.vz < -5) { b.vz = -b.vz * .3; b.vx *= .6; b.vy *= .6; b.va *= .7; } else { b.vz = 0; b.s = BT_ICE; } } }
    else { double f = std::exp(-2.6 * dt); b.vx *= f; b.vy *= f; b.va *= f; }
    if (b.x < 1 || b.x > RK.L - 1) { b.vx = -b.vx * .4; b.x = clamp(b.x, 1, RK.L - 1); } if (b.y < 1 || b.y > RK.Wd - 1) { b.vy = -b.vy * .4; b.y = clamp(b.y, 1, RK.Wd - 1); }
  }
}
static void skNetHit(int ti, double y, double sp) {
  double a = clamp(std::pow(clamp((sp - 12) / 50, 0, 1.3), 1.35) * 2.3, .12, 2.4); NetBulge &o = SK->nb[ti];
  if (!o.on || a > o.a * std::exp(-3.2 * o.t)) o = {true, y, a, 0};
}
void skNetPuck(double dt) {
  Puck &P = SK->puck;
  for (auto &o : SK->nb) if (o.on) o.t += dt;
  if (!SK->hasNetIn) return; auto &G = SK->netIn;
  // the puck in the net: it hits the back netting (which gives, then pushes it back out a bit), off the side netting,
  // drops out of the air (a high one hits the mesh and falls), bounces on the ice and slides / spins around till it
  // settles - instead of stopping dead
  int n = std::max(1, (int)std::ceil((hyp(P.vx, P.vy) + std::fabs(P.bvz)) * dt / .3)); double h = dt / n, pw = RK.post - .45;
  for (int i = 0; i < n; i++) {
    P.x += P.vx * h; P.y += P.vy * h;
    P.bvz -= 32 * h; P.bz += P.bvz * h;   // gravity
    if (P.bz <= 0) { P.bz = 0; if (P.bvz < -2.5) { P.bvz = -P.bvz * .3; P.vx *= .9; P.vy *= .9; P.wob = std::max(P.wob, .5); } else P.bvz = 0; }   // onto the ice: a little hop, then flat
    double lat = P.y - RK.cy;
    if (std::fabs(lat) > pw) { double sg = sgn(lat); P.y = RK.cy + sg * pw; if (P.vy * sg > 0) { skNetHit(G.ti, lat, std::fabs(P.vy) * .6); P.vy = -P.vy * .45; P.vx *= .85; } lat = P.y - RK.cy; }
    double dep = (P.x - G.gx) * G.s, md = std::max(.6, RK.netD * .95 * std::pow(std::max(0.0, 1 - std::pow(std::fabs(lat) / RK.post, 4)), .25));
    double roof = PZ * .92 * (1 - .55 * clamp(dep / std::max(.6, RK.netD), 0, 1));   // the top netting slopes down to the back
    if (P.bz > roof) { P.bz = roof; if (P.bvz > 0) P.bvz = -P.bvz * .2; }
    if (dep > md) { P.x = G.gx + G.s * md; double vs = P.vx * G.s; if (vs > 0) { skNetHit(G.ti, lat, vs);
        // the mesh is soft and angled: it eats most of the speed and sends the puck off sideways, along the back
        double sd = std::fabs(lat) > .4 ? -sgn(lat) : (rnd() < .5 ? 1 : -1); if (rnd() < .3) sd = -sd;
        P.vx = -P.vx * .18; P.vy = P.vy * .5 + sd * std::min(vs, 70.0) * rand(.22, .38); if (P.bz > .2) P.bvz = std::min(P.bvz, 0.0) - vs * .05; P.wob = std::max(P.wob, .8); } }
    else if (dep < .35) { P.x = G.gx + G.s * .35; if (P.vx * G.s < 0) P.vx = -P.vx * .15; }   // (it stays in the net)
  }
  double f = std::exp(-(P.bz > 0 ? .3 : .8) * dt); P.vx *= f; P.vy *= f;   // sliding on the ice inside the net (slows, doesn't stop dead)
}
void skCeleb(double dt) {
  if (!SK->hasCel) return; Celeb &c = SK->cel; c.t += dt;
  Team &T = SK->T[c.team], &O = SK->T[1 - c.team]; Skater *sc = c.sc && onTeam(c.team, c.sc) ? c.sc : (T.on.empty() ? nullptr : T.on[0]); double d = tdir(c.team);
  if (sc && !c.hasTg) { c.hasTg = true; c.tgx = attackX(c.team) - d * 17; c.tgy = sc->y < RK.cy ? 3.2 : RK.Wd - 3.2; }
  if (sc && !c.gl && hyp(sc->x - c.tgx, sc->y - c.tgy) < 2.6) { c.gl = true; skGlassHit(sc->x, sc->y, .85); skShake(.2); }
  auto steer = [&](Skater *p, double tx, double ty, double sp, double k) { double dx = tx - p->x, dy = ty - p->y, m = hyp(dx, dy), v = std::min(sp, m * 2.2), a = std::min(1.0, k * dt);
    p->vx += ((m > .3 ? dx / m * v : 0) - p->vx) * a; p->vy += ((m > .3 ? dy / m * v : 0) - p->vy) * a; };
  // THE PILE: the scorer heads for the glass with his stick in the air; his teammates come flying in and crash into
  // him (and each other) against the boards - each arrival bangs the glass and shoves the pile into it - then they're
  // all hugging, sticks up, pumping
  for (size_t i = 0; i < T.on.size(); i++) { Skater *p = T.on[i];
    if (!sc) break;
    if (p == sc) steer(p, c.tgx, c.tgy, 28, 2.4);
    else { double a = i * 2.3 + c.t * .9, rr = (c.slam >> i) & 1 ? 2.1 : 3.4;   // (in the pile: right up against him)
      if (!((c.slam >> i) & 1) && c.t > .35) steer(p, sc->x, sc->y, 34, 3);   // coming in hot, straight at him
      else steer(p, sc->x + std::cos(a) * rr, sc->y + std::sin(a) * rr, 31, 2.2); }
    double dd = hyp(p->x - sc->x, p->y - sc->y);
    if (p != sc && !((c.slam >> i) & 1) && c.t > .35 && dd < 2.4) {   // the crash
      c.slam |= 1u << i; double v = hyp(p->vx, p->vy), ux = dd > .1 ? (sc->x - p->x) / dd : 0, uy = dd > .1 ? (sc->y - p->y) / dd : 0;
      sc->vx += ux * v * .35; sc->vy += uy * v * .35; p->vx *= .3; p->vy *= .3;
      sfx(S_HIT, sndAt(sc->x, sc->y) * std::min(1.0, .35 + v / 50), rand(.95, 1.1)); skShake(.08 + std::min(.1, v / 400));
      if (c.gl) skGlassHit(sc->x, sc->y, std::min(.9, .35 + v / 60)); }
    bool nr = dd < 7;
    p->wind = 0;
    double want = (p == sc && c.t > .2) || (nr && c.t > .45) ? 1 : 0; p->cel += (want - p->cel) * std::min(1.0, dt * 9); p->celPh += dt * (7 + (i % 3)); }
  for (Skater *p : O.on) { steer(p, p->x + (RK.L / 2 - p->x) * .3, p->y, 7, 1); p->wind = 0; p->cel = 0; }
  for (Skater *p : skAll()) { p->x += p->vx * dt; p->y += p->vy * dt; skBoardsP(p, 1.3, .2); double v = hyp(p->vx, p->vy); if (v > 2.5) p->ang = std::atan2(p->vy, p->vx); p->ph += v * dt * .45; }
}
void skPeriodEnd() {
  int t0 = SK->T[0].score, t1 = SK->T[1].score;
  SK->phase = PH_STOP; SK->stopT = 1.8;
  if (SK->per < 3) { SK->banner = {1.8, SK->per == 1 ? "END OF 1ST" : "END OF 2ND", "", hex("#ffffff")}; SK->nextPer = true; }
  else if (SK->per == 3 && t0 == t1) { SK->banner = {1.8, "OVERTIME", "", hex("#ffd54a")}; SK->nextPer = true; }
  else {
    if (t0 == t1) {   // a shootout after overtime: decided by the skills on the ice
      auto sk = [](Skater *p) { return (p->at.wacc + p->at.wpow + p->at.lacc + p->at.spow) / 2; };
      double a = 0, b = 0; for (Skater *p : SK->T[0].on) a += sk(p); a /= std::max<size_t>(1, SK->T[0].on.size()); for (Skater *p : SK->T[1].on) b += sk(p); b /= std::max<size_t>(1, SK->T[1].on.size());
      int w = rnd() < clamp(.5 + (a - b) * .03 + (SK->T[0].g.r - SK->T[1].g.r) * .02, .25, .75) ? 0 : 1;
      SK->T[w].score++; RS.so = true;
      SK->banner = {1.8, w == 0 ? "SHOOTOUT WIN" : "SHOOTOUT LOSS", "", w == 0 ? hex("#7CFC9A") : hex("#ff5252")};
    } else SK->banner = {1.8, "FINAL", "", hex("#ffffff")};
    SK->endAfter = true;
  }
}

// ---------------------------------------------------------------- lines
// Be a Pro: you play on the top line only; the other lines take their shifts while you sit on the bench
bool skProBench() { return SK && mode == "pro" && !SK->ut && !SK->drill && SK->T[0].lines.size() == 3 && SK->uLine >= 0 && SK->uLine < 3 && SK->T[0].lines[(size_t)SK->uLine].size() == 2; }
// how long a line stays out (game seconds): the top line plays the longest shifts, the third line the shortest
static double skShiftLen(int li) { static const double S[3] = {38, 28, 20}; return S[std::max(0, std::min(2, li))]; }
double skShiftLenPub(int li) { return skShiftLen(li); }
static double skBenchRest(const Src *src, double f) {
  if (!src || src->en < 0) return 100; double r = std::max(0.0, SK->gt - src->et - 3); static const double LG[4] = {1, 1.1, 1.2, 1.3};
  return std::min(100.0, src->en + r * 2.75 * (.7 + .6 * f) * LG[src->lg]);
}
static double skLineRest(Team &T, int i) {
  if (i == T.li) { double a = 0; for (Skater *p : T.on) a += p->st; return a / std::max<size_t>(1, T.on.size()); }
  auto &L = T.lines[i]; double a = 0; for (Src *s : L) a += skBenchRest(s, .5); return a / std::max<size_t>(1, L.size());
}
static int skNextLine(Team &T, bool force) {
  double cur = skLineRest(T, T.li); int nx = (T.li + 1) % T.lines.size();
  if (nx == 0 && skLineRest(T, 0) < 99.5) { int b = -1; double bv = -1; for (int i = 1; i < (int)T.lines.size(); i++) { if (i == T.li) continue; double v = skLineRest(T, i); if (v > bv) { bv = v; b = i; } }
    if (b >= 0 && (bv > cur || force)) nx = b; else nx = force ? nx : -1; }
  return nx;
}
static bool skChangeLine(int ti, bool fly) {
  Team &T = SK->T[ti]; if (T.lines.size() < 2 || !T.box.empty() || T.pulled) return false;
  bool pb = ti == 0 && skProBench(); Skater *U = SK->user;
  if (ti == 0 && U && !onTeam(0, U) && !(pb && SK->uBench)) return false;
  bool ut = SK->ut && ti == 0;
  std::vector<Skater *> olds; for (Skater *p : T.on) if (ut || !p->user || pb) olds.push_back(p);
  Puck &P = SK->puck; Skater *own = std::find(olds.begin(), olds.end(), P.owner) != olds.end() ? P.owner : nullptr; if (own && !fly) return false;   // on the fly the new man in his spot takes the puck
  T.li = (T.li + 1) % T.lines.size(); auto &L = T.lines[T.li];
  bool youOn = ti == 0 && U && !ut && (!pb || T.li == SK->uLine);   // Be a Pro: you are on the ice only with your line
  std::vector<Role> roles = youOn ? skMateRoles(skUserRole()) : std::vector<Role>{R_C, R_LW, R_RW};
  for (Skater *o : olds) if (o->src) { o->src->en = o->st; o->src->et = SK->gt; o->src->lg = pkT(o, PK_LUNGS); }
  (fly ? g_fs.chgFly : g_fs.chgStop)++; g_fs.shiftSum += T.lineT;
  std::vector<Skater *> nw;
  for (size_t k = 0; k < L.size(); k++) { Role r = k < roles.size() ? roles[k] : R_RW; Skater *np = skMk(ti, r, L[k], false);
    Skater *op = nullptr; for (Skater *o : olds) if (o->role == r) { op = o; break; } if (!op && k < olds.size()) op = olds[k];
    if (fly && op) { np->x = op->x; np->y = op->y; np->vx = op->vx; np->vy = op->vy; np->ang = op->ang; }
    np->lane = r == R_LW ? -tdir(ti) : r == R_RW ? tdir(ti) : 0; np->st = skBenchRest(L[k], clamp((np->at.stam - 3.5) / 6.5, 0, 1)); nw.push_back(np); }
  T.lineT = 0;
  // you get a breather on the change (a real one when you went to the bench)
  if (ti == 0 && U && !ut && !pb) { double f = clamp((U->at.stam - 3.5) / 6.5, 0, 1); U->st = std::min(100.0, U->st + (fly ? 60 : 40) * (.7 + .6 * f)); U->tired = U->st < 20; }
  if (pb) { bool wasOn = std::find(olds.begin(), olds.end(), U) != olds.end();
    if (wasOn && !youOn) { SK->uBench = true; U->vx = U->vy = 0; U->sprint = false; U->hasDk = false; U->wind = 0; BenchSpot B = skBench(); U->x = B.x; U->y = B.y + 4; if (P.owner == U) P.owner = nullptr; }
    if (youOn) { Skater *op = nullptr; for (Skater *o : olds) if (o->role == skUserRole()) op = o; if (!op && !olds.empty()) op = olds[0];
      if (fly && op) { U->x = op->x; U->y = op->y; U->vx = op->vx; U->vy = op->vy; U->ang = op->ang; } else { BenchSpot B = skBench(); U->x = B.x; U->y = B.y - 2; U->vx = U->vy = 0; }
      if (P.owner == op && op) own = op;
      SK->uBench = false; U->role = skUserRole(); U->stun = 0; U->tired = U->st < 20; } }
  if (std::find(olds.begin(), olds.end(), P.passTo) != olds.end()) P.passTo = nullptr;
  if (own) { Skater *np = nullptr; for (Skater *q : nw) if (q->role == own->role) { np = q; break; } if (!np) np = nw[0]; P.owner = np; np->gotT = SK->gt;
    if (pb && youOn && own->role == skUserRole()) { P.owner = U; U->gotT = SK->gt; } }
  if (ut) { nw[0]->user = true; nw[0]->tend = TD_USER; SK->user->user = false; SK->user = nw[0]; T.on = nw; }   // you take over the new center
  else { T.on.clear(); if (youOn) T.on.push_back(U); T.on.insert(T.on.end(), nw.begin(), nw.end()); }
  if (own && own == U && !youOn) { /* handled above */ }
  T.bench.clear(); for (size_t i = 0; i < T.lines.size(); i++) if ((int)i != T.li) T.bench.insert(T.bench.end(), T.lines[i].begin(), T.lines[i].end());
  SK->warmT = -1;
  if (ti == 0 && U && (fly || ut || pb)) pushFeed(ut ? "LINE " + istr(T.li + 1) + " ON - YOU: " + upper(SK->user->nm) : pb ? (youOn ? "YOUR LINE IS UP - BACK ON THE ICE" : "LINE " + istr(T.li + 1) + " ON - YOU ARE ON THE BENCH") : "LINE CHANGE - LINE " + istr(T.li + 1), "#93c5fd");
  return true;
}
// the CPU skates you to the bench gate
Want skBenchSteer(Skater *p) {
  BenchSpot B = skBench(); double dx = B.x - p->x, dy = B.y - p->y, d = hyp(dx, dy); if (d < .01) return Want();
  double v = skMaxSpd(p) * clamp(d / 6, .35, .9); Want w; w.vx = dx / d * v; w.vy = dy / d * v; return w;
}
// Be a Pro: TRIANGLE on the bench skips ahead to your next shift. The time is played out by the numbers (the lines on
// the ice, the goalies), you come back out fresh, and play restarts with a faceoff
void skSimShift() {
  if (!SK->uBench || SK->phase != PH_PLAY) return;
  Team &T0 = SK->T[0], &T1 = SK->T[1]; Puck &P = SK->puck; Skater *U = SK->user;
  // a power play / penalty kill going on: the sim plays at least through the end of every penalty (at power-play
  // scoring rates while it lasts) and everybody's out of the box at the restart
  double penT = 0; int pen0 = 0, pen1 = 0; for (auto &b : T0.box) { penT = std::max(penT, b.t); pen0++; } for (auto &b : T1.box) { penT = std::max(penT, b.t); pen1++; }
  int ul = SK->uLine; double need = std::max(0.0, skShiftLen(T0.li) - T0.lineT); for (int l = (T0.li + 1) % 3; l != ul; l = (l + 1) % 3) need += skShiftLen(l);
  double t = std::min(std::max({6.0, need, penT + .5}), SK->clock);
  auto ovOn = [](Team &T) { double a = 0; int n = 0; for (Skater *q : T.on) if (q->src) { a += ovSk(q->src); n++; } return n ? a / n : 75.0; };
  auto gq = [](Goalie &g) { return (g.gs.agi + g.gs.glv + g.gs.blk + g.gs.pad + g.gs.chs) / 5; };
  double edge = (ovOn(T0) - ovOn(T1)) * .035 + (gq(T0.g) - gq(T1.g)) * .012, m0 = std::exp(edge), m1 = std::exp(-edge);
  double pt = std::min(t, penT), adv = pen1 - pen0, pp0 = adv > 0 ? (adv > 1 ? 2.6 : 1.6) : adv < 0 ? .2 : 1, pp1 = adv < 0 ? (adv < -1 ? 2.6 : 1.6) : adv > 0 ? .2 : 1;   // about a 20% power play over a full minor, like the NHL (5-on-3 more); shorthanded goals are rare
  int a = poisson(.0078 * ((t - pt) + pt * pp0) * m0), b = poisson(.0078 * ((t - pt) + pt * pp1) * m1);
  if (SK->per > 3 && a + b > 0) { if (rnd() < (double)a / (a + b)) { a = 1; b = 0; } else { a = 0; b = 1; } SK->endAfter = true; }
  auto credit = [](Team &T) { std::vector<Skater *> v; for (Skater *q : T.on) if (!q->user) v.push_back(q); if (v.empty()) return;
    Skater *sc = v[(size_t)std::floor(rnd() * v.size())], *as = nullptr; if (v.size() > 1 && rnd() < .85) { do { as = v[(size_t)std::floor(rnd() * v.size())]; } while (as == sc); } proCredit(sc, as); };
  for (int i = 0; i < a; i++) { T0.score++; T0.sog++; credit(T0); } for (int i = 0; i < b; i++) { T1.score++; T1.sog++; credit(T1); }
  { int s0 = poisson(.061 * t * m0), s1 = poisson(.061 * t * m1); T0.sog += s0; T1.sog += s1; int k = std::min(SK->per, 4) - 1; SK->pg[0][k] += a; SK->pg[1][k] += b; SK->ps[0][k] += a + s0; SK->ps[1][k] += b + s1; }
  SK->clock -= t; SK->gt += t; U->st = 100; U->tired = false;
  P.owner = nullptr; P.hasShot = false; P.passTo = nullptr; P.vx = P.vy = 0; P.x = RK.L / 2; P.y = RK.cy;
  for (int ti = 0; ti < 2; ti++) { Team &T = SK->T[ti]; std::vector<Box> out = T.box; T.box.clear(); for (Box &bx : out) skBoxOut(T, ti, bx.p); }   // the penalties are over
  T0.li = (ul + 2) % 3; skChangeLine(0, false); if (T1.lines.size() >= 2) skChangeLine(1, false);
  pushFeed("SIMMED " + mmss(t) + (a || b ? "  |  " + istr(a) + "-" + istr(b) + " WHILE YOU SAT" : "  |  NO SCORING"), a > b ? "#7CFC9A" : b > a ? "#ff7a7a" : "#cbd5e1");
  if (SK->clock <= 0) { SK->clock = 0; skPeriodEnd(); return; }
  SK->phase = PH_STOP; SK->stopT = .05; SK->hasNextFo = true; SK->nextFo = {RK.L / 2, RK.cy};
}
// Be a Pro: TRIANGLE in the penalty box sims until you're out - the penalty runs out, or (a minor) they score on the
// power play. Your team kills it by the numbers; the other teams' box clocks run down too
Box *skUserBox() {
  if (!SK || !SK->user || SK->phase != PH_PLAY || !skProBench()) return nullptr;
  for (auto &b : SK->T[0].box) if (b.p == SK->user) return &b; return nullptr;
}
void skSimBox() {
  Box *ub = skUserBox(); if (!ub) return;
  Team &T0 = SK->T[0], &T1 = SK->T[1]; Puck &P = SK->puck; Skater *U = SK->user;
  bool minor = !ub->ko && !ub->ob; double rem = std::min(ub->t, SK->clock);
  auto ovOn = [](Team &T) { double a = 0; int n = 0; for (Skater *q : T.on) if (q->src) { a += ovSk(q->src); n++; } return n ? a / n : 75.0; };
  auto gq = [](Goalie &g) { return (g.gs.agi + g.gs.glv + g.gs.blk + g.gs.pad + g.gs.chs) / 5; };
  double edge = (ovOn(T0) - ovOn(T1)) * .035 + (gq(T0.g) - gq(T1.g)) * .012, m0 = std::exp(edge), m1 = std::exp(-edge);
  int adv = (int)T0.box.size() - (int)T1.box.size();   // (> 0: they have the extra man)
  double r1 = .0078 * m1 * (adv > 1 ? 2.6 : adv > 0 ? 1.6 : adv < 0 ? .2 : 1), r0 = .0078 * m0 * (adv > 0 ? .2 : adv < -1 ? 2.6 : adv < 0 ? 1.6 : 1);
  // when do they score first? (exponential wait at the power-play rate) - that ends a minor
  double tGoal = -std::log(std::max(1e-9, 1 - rnd())) / r1, t = rem; int b = 0;
  if (tGoal < rem) { t = std::max(1.0, tGoal); b = 1; }
  int a = poisson(r0 * t);   // a shorthanded goal of ours (rare)
  if (SK->per > 3 && a + b > 0) { if (a > 0 && (b == 0 || rnd() < .5)) { a = 1; b = 0; } else { a = 0; b = 1; } SK->endAfter = true; }
  auto credit = [](Team &T) { std::vector<Skater *> v; for (Skater *q : T.on) if (!q->user) v.push_back(q); if (v.empty()) return;
    Skater *sc = v[(size_t)std::floor(rnd() * v.size())], *as = nullptr; if (v.size() > 1 && rnd() < .85) { do { as = v[(size_t)std::floor(rnd() * v.size())]; } while (as == sc); } proCredit(sc, as); };
  for (int i = 0; i < a; i++) { T0.score++; T0.sog++; credit(T0); } for (int i = 0; i < b; i++) { T1.score++; T1.sog++; credit(T1); }
  { int s0 = poisson(.061 * t * m0 * (adv > 0 ? .5 : 1)), s1 = poisson(.061 * t * m1 * (adv > 0 ? 1.6 : 1)); T0.sog += s0; T1.sog += s1; int k = std::min(SK->per, 4) - 1; SK->pg[0][k] += a; SK->pg[1][k] += b; SK->ps[0][k] += a + s0; SK->ps[1][k] += b + s1; }
  SK->clock -= t; SK->gt += t;
  // the box clocks: yours ends (time up, or their goal on a minor); everyone else's runs down by t
  for (int ti = 0; ti < 2; ti++) { Team &T = SK->T[ti]; std::vector<Box> keep, out;
    for (Box &bx : T.box) { if (bx.p == U) { if (b > 0 && minor) out.push_back(bx); else { bx.t -= t; (bx.t > .01 ? keep : out).push_back(bx); } continue; } bx.t -= t; (bx.t > 0 ? keep : out).push_back(bx); }
    T.box = keep; for (Box &bx : out) skBoxOut(T, ti, bx.p); }
  for (auto &bx : T0.box) if (bx.p == U) { skBoxOut(T0, 0, U); T0.box.erase(std::remove_if(T0.box.begin(), T0.box.end(), [&](const Box &q) { return q.p == U; }), T0.box.end()); break; }   // (always out at the end)
  U->st = 100; U->tired = false;
  P.owner = nullptr; P.hasShot = false; P.passTo = nullptr; P.vx = P.vy = 0; P.x = RK.L / 2; P.y = RK.cy;
  if (SK->clock <= 0) { SK->clock = 0; skPeriodEnd(); return; }
  SK->phase = PH_STOP; SK->stopT = .05; SK->hasNextFo = true; SK->nextFo = {RK.L / 2, RK.cy};
}
bool skBenchOpen() {
  Skater *u = SK ? SK->user : nullptr; if (!u) return false; Team &T = SK->T[0];
  return SK->phase == PH_PLAY && onTeam(0, u) && T.lines.size() >= 2 && T.box.empty() && !T.pulled && (u->st < 40 || u->tired) && !(SK->benchCd > SK->gt);
}
void skBenchCheck() {
  Skater *u = SK->user; if (!u) return;
  if (!(skBenchOpen() || (SK->benchRun && SK->phase == PH_PLAY && onTeam(0, u)))) return; BenchSpot B = skBench(); if (hyp(u->x - B.x, u->y - B.y) > B.r || SK->puck.owner == u) return;
  Team &T = SK->T[0]; int nx = skProBench() ? (SK->uLine + 1) % 3 : skNextLine(T, true); if (nx < 0) { SK->benchRun = false; return; }
  T.li = (nx + T.lines.size() - 1) % T.lines.size();
  if (skChangeLine(0, true)) { SK->benchCd = SK->gt + 6; SK->lineNote = {3, T.li}; sfx(S_PASS, .4, .7); }
  SK->benchRun = false;
}
// every stoppage: the CPU changes lines after a long shift; then the FACEOFF transition
void skToFaceoff(const std::string &name, Col col, const std::string &sub) {
  SK->benchRun = false;
  if (name != "FINAL") for (int ti = 0; ti < 2; ti++) { Team &T = SK->T[ti];
    if (T.lines.size() < 2 || !T.box.empty() || T.pulled) continue;
    if (SK->iceNoChg == ti) { if (ti == 0 && SK->user && onTeam(0, SK->user)) pushFeed("ICING - NO LINE CHANGE", "#ffb300"); continue; }   // (they iced it: they stay out)
    if (ti == 0 && skProBench()) {   // Be a Pro: a long shift ends at the whistle; you come off if you're spent
      bool chg = SK->uBench ? T.lineT > skShiftLen(T.li) * .6 : (SK->user->st < 35 || SK->user->tired || T.lineT > skShiftLen(T.li) * 1.6);   // (the coach shortens a lower line's shifts)
      if (chg && skChangeLine(0, false)) SK->lineNote = {3, T.li}; else for (Skater *p : T.on) p->st = std::min(100.0, p->st + 5); continue; }
    double cur = skLineRest(T, T.li);
    if (cur < 72 || T.lineT > 45) { int nx = skNextLine(T, false);
      if (nx >= 0) { T.li = (nx + T.lines.size() - 1) % T.lines.size(); if (skChangeLine(ti, false) && ti == 0) SK->lineNote = {3, T.li}; } }
    else for (Skater *p : T.on) p->st = std::min(100.0, p->st + 5); }
  SK->iceNoChg = -1;
  SK->phase = PH_TRANS; goMode(name, [] { if (SK && SK->phase == PH_TRANS) skResume(); }, col, true, sub);
}

// ---------------------------------------------------------------- the end
void skEnd() {
  RS.valid = true; RS.hn = SK->T[0].name; RS.an = SK->T[1].name; RS.hs = SK->T[0].score; RS.as = SK->T[1].score; RS.hsh = SK->T[0].sog; RS.ash = SK->T[1].sog; RS.f = SK->me;
  afterGame(SK->T[0].score > SK->T[1].score, false);
  delete SK; SK = nullptr; feed.clear();
}
// Be a Pro: quit a game and the rest of it is simulated - mostly by the score and the time left, then the rosters'
// overalls, the goalies and how hot each team is. What your player does in the sim is worth half the XP.
std::string g_simNote;
static void skSimRest() {
  Team &T0 = SK->T[0], &T1 = SK->T[1]; double tot = 3 * SK_PER, left = SK->phase == PH_PREVIEW || SK->phase == PH_INTRO ? 1 : SK->per > 3 ? 0 : clamp(((3 - SK->per) * SK_PER + SK->clock) / tot, 0, 1);
  auto ovT = [](Team &T) { std::set<const Src *> S; for (Skater *q : T.on) if (q->src) S.insert(q->src); for (auto &L : T.lines) for (Src *q : L) if (q) S.insert(q);
    double a = 0; int n = 0; for (const Src *q : S) { a += ovSk(q); n++; } return n ? a / n : 70.0; };
  auto gq = [](Goalie &g) { return (g.gs.agi + g.gs.glv + g.gs.blk + g.gs.pad + g.gs.chs) / 5; };
  auto hot = [](int ti) { if (!CR || CR->hist.empty()) return 1.0; int n = 0, w = 0; for (int i = (int)CR->hist.size() - 1; i >= 0 && n < 5; i--, n++) w += CR->hist[i].w; double f = (double)w / n; return ti == 0 ? .9 + f * .2 : 1.1 - f * .2; };
  double edge = (ovT(T0) - ovT(T1)) * .035 + (gq(T0.g) - gq(T1.g)) * .012, m0 = std::exp(edge) * hot(0), m1 = std::exp(-edge) * hot(1);
  int a = poisson(2.8 * left * m0), b = poisson(2.8 * left * m1);
  int sa0 = a + poisson(22 * left * m0), sb0 = b + poisson(22 * left * m1); T0.score += a; T1.score += b; T0.sog += sa0; T1.sog += sb0;
  { int p0 = std::min(SK->per, 3) - 1; double w[3] = {0, 0, 0}, tw = 0; for (int k = p0; k < 3; k++) { w[k] = k == p0 && SK->phase != PH_PREVIEW && SK->phase != PH_INTRO ? SK->clock / SK_PER : 1; tw += w[k]; }   // the simmed rest, spread over the periods left
    auto pick = [&] { double r = rnd() * tw; for (int k = p0; k < 3; k++) { r -= w[k]; if (r <= 0) return k; } return 2; };
    if (SK->per <= 3 && tw > 0) { for (int i = 0; i < a; i++) SK->pg[0][pick()]++; for (int i = 0; i < b; i++) SK->pg[1][pick()]++; for (int i = 0; i < sa0; i++) SK->ps[0][pick()]++; for (int i = 0; i < sb0; i++) SK->ps[1][pick()]++; } }
  bool ot = false; if (T0.score == T1.score) { ot = true; int w = rnd() < m0 / (m0 + m1) ? 0 : 1; SK->T[w].score++; SK->pg[w][3]++; SK->ps[w][3]++; SK->T[w].sog++; SK->per = std::max(SK->per, 4); }
  int ug = 0, ua = 0; double pg, pa; proUserShare(pg, pa);
  for (int i = 0; i < a; i++) { if (rnd() < pg) ug++; else if (rnd() < pa) ua++; }
  SK->me.g += ug; SK->me.a += ua; SK->me.sog += ug + poisson(2.2 * left); award((int)jround((ug * 30 + ua * 10) / 2.0));
  if (CR && CR->phase == "reg") { PP *u = youMe(); if (u) { u->gl += ug; u->as += ua; } }
  g_simNote = left >= .99 ? "GAME SIMULATED" : "SIMMED THE LAST " + mmss(left * tot) + (ot ? " (+OT)" : "") + (ug || ua ? "  YOU " + istr(ug) + "G " + istr(ua) + "A" : "");
  skEnd();
}
void skQuit() { RS.valid = false; paused = false;
  if (SK && mode == "pro" && CR && CR->phase != "over" && CR->phase != "retired") { skSimRest(); return; }
  if (SK) afterGame(false, true); delete SK; SK = nullptr; feed.clear(); }
