// CHL 2026 native - PRACTICE (skaters), ported from the legacy drills: a skating slalom through gates (best time),
// a shooting drill against a goalie (goals / shots) and aim training (hit all four corners in the fewest shots),
// each with a 50 / 70 / 99 OVR skater. Goalie drills come with goalie mode.
#include "pro.h"
#include "sk_int.h"
#include "platform.h"

int pracKind = 0, pracOv = 70;
static std::map<std::string, std::string> pracBest; static bool bestLoaded = false;
extern bool g_view3d; Pt sk3Proj(double x, double y, double z); double sk3Scale(double x, double y, double z);
constexpr int PRK_N = 9;
static const char *PK_N3[PRK_N] = {"SKATING GATES", "SHOOTING", "AIM TRAINING", "POKE CHECK", "DRIBBLING", "CHECKING", "FAKE AND SHOOT", "LACROSSE", "BACK-CHECKING"};
static const char *PK_D3[PRK_N] = {"A slalom up the ice: pass every gate in order. Clip a cone and you lose speed. Best time counts.",
  "You and a goalie. Score as many as you can - every shot counts against your percentage.",
  "Four targets in the corners of an empty net. Hit all four in as few shots as you can.",
  "Hold R, sweep the right stick through his puck. 5 pokes - don't hack his skates.",
  "Get it past three defenders reaching in. Flick the right stick left-right to dribble.",
  "Right stick down to load it, flick up to hit. Land 5 - hold longer for a big one.",
  "In their zone, flick left-right to fake. Get him to bite, then shoot.",
  "Behind the net: flick the right stick up-down. It goes in about 1 in 3, at best.",
  "He's coming. Hold L to skate backwards, keep the gap, take it off him."};
const char *PK_N3x(int k) { return PK_N3[k]; }
static std::string bestKey(int k, int ov) { static const char *K[PRK_N] = {"skate", "shoot", "aim", "poke", "drib", "check", "fake", "lax", "back"}; return std::string(K[k]) + istr(ov); }
static void loadBest() {
  if (bestLoaded) return; bestLoaded = true; std::string s; bool ok = false;
  if (plat_read_file(plat_data_dir() + "chl_prac.json", s)) { J o = J::parse(s, &ok); if (ok && o.isObj()) for (size_t i = 0; i < o.k.size(); i++) pracBest[o.k[i]] = o.a[i].str(); }
}
static void saveBest() { J o = J::obj(); for (auto &e : pracBest) o[e.first] = e.second; plat_write_file(plat_data_dir() + "chl_prac.json", o.dump()); }

// ---------------------------------------------------------------- the drill on the ice
struct Gate { double x, y, w; };
static struct Drill { int k = 0; double t = 0, wait = 0, idle = 0; bool run = false, inStop = false; int gi = 0, shots = 0, goals = 0, seenShots = 0, tries = 0, big = 0, pens = 0, seenHits = 0; double t0 = 0; bool wasBite = false, wasLax = false, wasPoke = false; std::vector<Skater *> bots; double bcd[4] = {0, 0, 0, 0}; std::vector<Gate> gates; std::vector<Pt> cones; struct Tg { int s; bool hi, hit; }; std::vector<Tg> tg; } D;
static void pracReset() {
  Skater *u = SK->user; Puck &P = SK->puck; double ax = attackX(0), d = tdir(0);
  P.vx = P.vy = 0; P.hasShot = false; P.passTo = nullptr; P.bz = 0; P.bvz = 0; P.wob = 0; P.ice = -1; P.lastPasser = nullptr;
  u->vx = u->vy = 0; u->stun = 0; u->dash = 0; u->st = 100; u->tired = false; u->ang = d > 0 ? 0 : PI; u->hasDk = false; u->wind = 0;
  auto goalieSet = [&] { Goalie &g = SK->T[1].g; g.x = defendX(1) + tdir(1) * 2; g.y = RK.cy; g.vx = g.vy = 0; g.hasAn = false; g.cd = 0; g.hasBite = false; g.pushAt = -1; g.pushT = 0; };
  for (Skater *b : D.bots) { b->vx = b->vy = 0; b->stun = 0; b->dash = 0; b->bvx = b->bvy = 0; b->hasDk = false; }
  SK->fakeCd = -9; SK->laxCd = -9; SK->dribCd = -9; SK->ck = decltype(SK->ck)(); SK->sw = decltype(SK->sw)(); u->pokes.clear(); u->lax = 0; u->drib = 0;
  Skater *own = u;   // who starts with the puck
  if (D.k == 0) { u->x = 24; u->y = RK.cy; D.gi = 0; D.run = false; D.t = 0; }
  else if (D.k == 1 || D.k == 6) { u->x = D.k == 6 ? ax - d * 34 : RK.L / 2; u->y = RK.cy + (D.k == 6 ? rand(-8, 8) : 0); goalieSet(); }
  else if (D.k == 7) { u->x = ax + d * 6.5; u->y = RK.cy + (rnd() < .5 ? -4.5 : 4.5); u->ang = PI / 2 * (u->y < RK.cy ? 1 : -1); goalieSet(); }
  else if (D.k == 3 || D.k == 5) { u->x = RK.L / 2 - d * 9; u->y = RK.cy; Skater *b = D.bots[0]; b->x = RK.L / 2 + d * 1; b->y = RK.cy + rand(-10, 10); b->bvy = (rnd() < .5 ? -1 : 1) * (D.k == 3 ? 7 : 13); b->ang = d > 0 ? PI : 0; own = b; }   /* checking: he has the puck, so a hit is a clean hit, not interference */
  else if (D.k == 4) { u->x = 24; u->y = RK.cy; double ys[3] = {-5, 6, -3}; for (int i = 0; i < 3; i++) { Skater *b = D.bots[(size_t)i]; b->x = 60 + i * 36; b->y = RK.cy + ys[i]; b->ang = PI; } D.run = false; D.t = 0; }
  else if (D.k == 8) { double ox = defendX(0); u->x = ox + d * 62; u->y = RK.cy; u->ang = d > 0 ? 0 : PI; Skater *b = D.bots[0]; b->x = ox + d * 110; b->y = RK.cy + rand(-14, 14); b->ang = d > 0 ? PI : 0; b->bvx = -d * rand(13, 15.5); b->bvy = 0; own = b; }
  else { u->x = ax - d * 24; u->y = RK.cy + rand(-6, 6); }
  if (own) { P.owner = own; P.x = own->x; P.y = own->y; P.last = own; } else { P.owner = nullptr; P.x = 5; P.y = 5; P.last = nullptr; }
  SK->phase = PH_PLAY; SK->hold.on = false; D.inStop = false; D.idle = 0; D.seenShots = SK->me.shots; D.seenHits = SK->me.hits; D.wasBite = false; D.wasLax = false; D.wasPoke = false;
}
void pracSetup() {
  SK->drill = true; D = Drill(); D.k = pracKind; SK->hasRef = false;
  Skater *u = SK->user; double v = rt2at(pracOv);
  Attr &a = u->at; a.spd = a.agl = a.deke = a.pass = a.wacc = a.wpow = a.lacc = a.spow = a.chk = a.hand = a.stam = a.fo = a.poise = a.bhp = a.bha = v; u->pks.clear();
  std::vector<Skater *> spare; for (Skater *q : SK->T[1].on) spare.push_back(q);   // (the drills' other skaters: some of the CPU team, moved by the drill)
  for (int ti = 0; ti < 2; ti++) { Team &T = SK->T[ti]; T.on.clear(); T.lines.clear(); T.bench.clear(); T.allSk.clear(); T.box.clear(); }
  SK->T[0].on.push_back(u); SK->T[0].name = "PRACTICE"; SK->T[1].name = D.k == 0 ? "GATES" : D.k == 2 ? "TARGETS" : D.k == 1 || D.k == 6 || D.k == 7 ? "GOALIE" : "DRILL";
  int nb = D.k == 4 ? 3 : (D.k == 3 || D.k == 5 || D.k == 8) ? 1 : 0;
  for (int i = 0; i < nb && i < (int)spare.size(); i++) { Skater *b = spare[(size_t)i]; b->bot = true; double bv = rt2at(70); Attr &ba = b->at; ba.hand = ba.deke = ba.chk = ba.spd = ba.agl = bv; SK->T[1].on.push_back(b); D.bots.push_back(b); }
  SK->T[0].g.out = true; SK->T[1].g.out = !(D.k == 1 || D.k == 6 || D.k == 7);
  if (D.k == 0) { for (int i = 0; i < 8; i++) D.gates.push_back({40.0 + i * 16, RK.cy + (i % 2 ? 13 : -13), 7}); D.gates.push_back({178, RK.cy, 9});
    for (int i = 0; i < 7; i++) D.cones.push_back({48.0 + i * 16, RK.cy + (i % 2 ? -4 : 4)}); }
  if (D.k == 2) for (int s : {-1, 1}) for (bool hi : {false, true}) D.tg.push_back({s, hi, false});
  SK->clock = SK_PER; pracReset();
}
static void finish(const std::string &txt, Col c, double wait) { SK->banner = {wait, txt, "", c}; SK->phase = PH_STOP; D.inStop = true; D.wait = wait; }
static void backDone();
// a drill done: timed ones keep the best time; then it starts over
static void done(const char *what, const std::string &res) {
  (void)what; std::string k = bestKey(D.k, pracOv); auto it = pracBest.find(k); bool timed = D.k == 4; double tt = D.k == 4 ? D.t : SK->gt - D.t0;
  std::string val = timed ? fixed(tt, 2) + "s" : res + "  " + fixed(tt, 1) + "s";
  bool nb = it == pracBest.end() || atof(val.c_str()) < atof(it->second.c_str()) || (!timed && tt < atof(it->second.substr(it->second.rfind("  ") + 2).c_str()));
  if (nb) { pracBest[k] = val; saveBest(); }
  finish((nb ? "NEW BEST  " : "DONE  ") + val, hex("#7CFC9A"), 2.2); D.goals = 0; D.big = 0; D.tries = 0; D.t0 = SK->gt + 2.2; }
bool pracUpdate(double dt) {
  if (!SK->drill) return false;
  if (SK->phase == PH_PREVIEW || SK->phase == PH_INTRO || SK->phase == PH_FACEOFF || SK->phase == PH_TRANS) pracReset();
  if (SK->phase != PH_PLAY) {   // a whistle (save frozen, icing, a goal): go again after a beat
    if (!D.inStop) { D.inStop = true; D.wait = SK->phase == PH_HOLD ? .9 : .7; }
    D.wait -= dt; SK->gt += dt; for (auto &f : feed) f.t += dt; if (SK->banner.t > 0) SK->banner.t -= dt;
    if (D.wait <= 0) pracReset(); return true;
  }
  Skater *u = SK->user; Puck &P = SK->puck;
  if (SK->me.shots != D.seenShots) { D.shots += SK->me.shots - D.seenShots; D.seenShots = SK->me.shots; }
  if (D.k == 0) {
    if (!D.run && u->x > 30) { D.run = true; D.t = 0; }
    if (D.run) D.t += dt;
    for (auto &c : D.cones) { double dx = u->x - c.x, dy = u->y - c.y, dd = hyp(dx, dy); if (dd < 1.6 && dd > 0) { u->x = c.x + dx / dd * 1.6; u->y = c.y + dy / dd * 1.6; u->vx *= .55; u->vy *= .55; } }
    if (D.gi < (int)D.gates.size()) { const Gate &G = D.gates[D.gi];
      if (std::fabs(u->x - G.x) < 1.5 && std::fabs(u->y - G.y) < G.w / 2) { D.gi++; sfx(S_PASS, .5, 1.3);
        if (D.gi >= (int)D.gates.size()) { std::string k = bestKey(0, pracOv), t = fixed(D.t, 2) + "s"; auto it = pracBest.find(k);
          bool nb = it == pracBest.end() || atof(t.c_str()) < atof(it->second.c_str()); if (nb) { pracBest[k] = t; saveBest(); }
          finish((nb ? "NEW BEST  " : "FINISHED  ") + t, hex("#7CFC9A"), 2.2); } } }
  } else if (D.k == 3) {   // POKE CHECK: he weaves across in front of you
    Skater *b = D.bots[0]; if (b->y < RK.cy - 16) b->bvy = std::fabs(b->bvy); if (b->y > RK.cy + 16) b->bvy = -std::fabs(b->bvy);
    b->x += (RK.L / 2 + tdir(0) * 1 - b->x) * std::min(1.0, dt * 2); b->ang = tdir(0) > 0 ? PI : 0;
    bool pk = u->pokeA > 0; if (pk && !D.wasPoke) D.tries++; D.wasPoke = pk;
    if (P.owner != b) { D.goals++; if (D.goals >= 5) done("poke", "5 POKES"); else finish("POKE CHECK!  " + istr(D.goals) + " / 5", hex("#7CFC9A"), .8); }
  } else if (D.k == 4) {   // DRIBBLING: the three reach in when you go by
    if (!D.run && u->x > 30) { D.run = true; D.t = 0; } if (D.run) D.t += dt;
    for (size_t i = 0; i < D.bots.size(); i++) { Skater *b = D.bots[i]; D.bcd[i] -= dt; double dd = hyp(u->x - b->x, u->y - b->y); b->ang = std::atan2(u->y - b->y, u->x - b->x);
      if (P.owner == u && dd < 4.6 && D.bcd[i] <= 0) { D.bcd[i] = 1.1; b->pokeA = .28; if (rnd() < .6 * skDribProt(u)) { skRelease(u); P.vx = (b->x > u->x ? -1 : 1) * 6; P.vy = (u->y - b->y) * 3; finish(u->drib > 0 ? "POKED - BAD LUCK" : "POKED AWAY - DRIBBLE AS HE REACHES IN", hex("#f87171"), 1.0); return false; } } }
    if (P.owner == u && u->x > RK.L - 40) done("drib", fixed(D.t, 2) + "s");
    else if (!P.owner && hyp(P.vx, P.vy) < 3) { D.idle += dt; if (D.idle > 1) pracReset(); }
  } else if (D.k == 5) {   // CHECKING: he crosses in front of you, back and forth
    Skater *b = D.bots[0]; if (b->stun <= 0) { if (b->y < RK.cy - 18) b->bvy = std::fabs(b->bvy); if (b->y > RK.cy + 18) b->bvy = -std::fabs(b->bvy); b->bvx = (RK.L / 2 + tdir(0) * 1 - b->x) * 2; }
    if (SK->me.hits > D.seenHits) { D.seenHits = SK->me.hits; D.goals++; bool big = SK->lastCkPw > 1.2; D.big += big;
      if (D.goals >= 5) done("check", "5 HITS (" + istr(D.big) + " BIG)"); else finish(std::string(big ? "BIG HIT!  " : "HIT  ") + istr(D.goals) + " / 5", hex(big ? "#fbbf24" : "#7CFC9A"), .9); }
  } else if (D.k == 7) {   // LACROSSE: count the tries; a goal is pracGoal
    bool lx = u->lax > 0; if (lx && !D.wasLax) D.tries++; D.wasLax = lx;
    if (D.wasLax && !lx && P.owner != u && !P.hasShot) { D.idle += dt; if (D.idle > 1.2) finish("NO GOAL  " + istr(D.goals) + " / " + istr(D.tries), hex("#94a3b8"), .8); }
    else if (P.owner == u && u->lax <= 0) D.idle = 0;
    if (!P.owner && !P.hasShot && hyp(P.vx, P.vy) < 3 && !D.wasLax) { D.idle += dt; if (D.idle > 1.4) pracReset(); }
  } else if (D.k == 8) {   // BACK-CHECKING: the rush; stop it before the circles
    Skater *b = D.bots[0]; double ox = defendX(0), d = tdir(0); b->bvy = std::sin(D.t * 1.3 + b->x) * 6; D.t += dt;
    if (P.owner != b) { D.goals++; D.tries++; if (D.tries >= 10) backDone(); else finish("STOPPED HIM!  " + istr(D.goals) + " / " + istr(D.tries), hex("#7CFC9A"), 1.1); }
    else if ((b->x - ox) * d < 32 || ((u->x - b->x) * d > 4 && hyp(u->x - b->x, u->y - b->y) > 8)) { D.tries++; if (D.tries >= 10) backDone(); else finish(std::string((b->x - ox) * d < 32 ? "HE GOT IN  " : "BEATEN WIDE  ") + istr(D.goals) + " / " + istr(D.tries), hex("#f87171"), 1.1); }
  } else {
    if (D.k == 6) { bool bt = SK->T[1].g.hasBite; if (bt && !D.wasBite) { D.big++; } D.wasBite = bt;
      if (P.owner == u && (u->x - attackX(0)) * tdir(0) > -3) { finish("TOO DEEP - SHOOT FROM THE SLOT", hex("#f87171"), .9); return false; } }
    if (!P.owner && !P.hasShot && hyp(P.vx, P.vy) < 3) { D.idle += dt; if (D.idle > 1.4) pracReset(); } else D.idle = 0;   // a dead puck: go again
    if (P.hasShot && std::fabs(P.x - RK.L / 2) > RK.L / 2 - 4) pracReset();
  }
  return false;
}
// back-checking: a set of 10 rushes; the best is the most stopped
static void backDone() { std::string k = bestKey(8, pracOv); auto it = pracBest.find(k); bool nb = it == pracBest.end() || D.goals > atoi(it->second.c_str());
  if (nb) { pracBest[k] = istr(D.goals) + " / 10"; saveBest(); } finish((nb ? "NEW BEST  " : "SET DONE  ") + istr(D.goals) + " / 10 STOPPED", hex("#7CFC9A"), 2.2); D.goals = 0; D.tries = 0; }
// a penalty in a drill: called and counted (a trip in the poke drill), the rep starts over
void pracPenalty(Skater *p, const char *kind) { (void)p; D.pens++; finish(std::string(kind) + "!  (" + istr(D.pens) + ")", hex("#f87171"), 1.0); }
// a puck in the net during a drill
void pracGoal(int team) {
  (void)team; Puck &P = SK->puck; double z = P.bz;
  if (D.k == 2) {
    bool hi = z > PZ * .5, lo = z < PZ * .42; int side = P.y < RK.cy ? -1 : 1; bool corner = std::fabs(std::fabs(P.y - RK.cy) - (RK.post - 1.3)) < 1.6;
    Drill::Tg *T = nullptr; for (auto &t : D.tg) if (!t.hit && t.s == side && ((t.hi && hi) || (!t.hi && lo))) { T = &t; break; }
    if (T && corner) { T->hit = true; sfx(S_POST, .6, 1.2); bool all = true; for (auto &t : D.tg) if (!t.hit) all = false;
      if (all) { std::string k = bestKey(2, pracOv); auto it = pracBest.find(k); bool nb = it == pracBest.end() || D.shots < atoi(it->second.c_str()); if (nb) { pracBest[k] = istr(D.shots) + " shots"; saveBest(); }
        finish(std::string(nb ? "NEW BEST!  " : "ALL FOUR!  ") + istr(D.shots) + " SHOTS", hex("#7CFC9A"), 2); for (auto &t : D.tg) t.hit = false; D.shots = 0; return; }
      finish("TARGET!", hex("#fbbf24"), .6); }
    else finish("MISSED THE TARGET", hex("#94a3b8"), .7);
  } else if (D.k == 7) { D.goals++; sfx(S_CHEER, .5, 1.05); auto k = bestKey(7, pracOv); auto it = pracBest.find(k); if (it == pracBest.end() || D.goals > atoi(it->second.c_str())) { pracBest[k] = istr(D.goals) + " / " + istr(std::max(D.goals, D.tries)); saveBest(); }
    finish("LACROSSE GOAL!  " + istr(D.goals) + " / " + istr(D.tries), hex("#7CFC9A"), 1.2);
  } else { D.goals++; sfx(S_CHEER, .5, 1.05); { std::string k = bestKey(D.k == 6 ? 6 : 1, pracOv); auto it = pracBest.find(k); if (it == pracBest.end() || D.goals >= atoi(it->second.c_str())) { pracBest[k] = istr(D.goals) + " / " + istr(std::max(D.goals, D.shots)); saveBest(); } }
    finish("GOAL!  " + istr(D.goals) + " / " + istr(std::max(D.goals, D.shots)), hex("#7CFC9A"), 1.2); }
}
static Pt pj(const Layout &lay, double x, double y, double z) { return g_view3d ? sk3Proj(x, y, z) : skW2S(lay, x, y, z); }
static double ps(const Layout &lay, double x, double y) { return g_view3d ? sk3Scale(x, y, 0) : lay.s; }
static void cone(const Layout &lay, double x, double y, double h, double r, Col c) {
  Pt b = pj(lay, x, y, 0), t = pj(lay, x, y, h); double rr = r * ps(lay, x, y);
  ctx.fill(c); ctx.beginPath(); ctx.moveTo(t.x, t.y); ctx.lineTo(b.x + rr, b.y); ctx.lineTo(b.x - rr, b.y); ctx.closePath(); ctx.fillPath();
  ctx.fill(rgba(255, 255, 255, .7)); ctx.fillRect(b.x - rr * .55, (b.y + t.y) / 2 - 1, rr * 1.1, 2);
}
void pracDraw(const Layout &lay) {
  if (!SK->drill) return;
  if (D.k == 0) {
    for (size_t i = 0; i < D.gates.size(); i++) { const Gate &G = D.gates[i]; Col c = (int)i < D.gi ? rgba(34, 197, 94, .45) : (int)i == D.gi ? hex("#f97316") : rgba(249, 115, 22, .55);
      if ((int)i == D.gi) { Pt a = pj(lay, G.x, G.y - G.w / 2, 0), b = pj(lay, G.x, G.y + G.w / 2, 0); ctx.stroke(rgba(249, 115, 22, .7)); ctx.lineWidth(3); ctx.line(a.x, a.y, b.x, b.y); }
      for (int s : {-1, 1}) cone(lay, G.x, G.y + s * G.w / 2, 2.4, .55, c); }
    for (auto &c : D.cones) cone(lay, c.x, c.y, 1.8, .6, hex("#ef4444"));
  }
  if (D.k == 2) { double ax = attackX(0);
    for (auto &T : D.tg) { if (T.hit) continue; Pt q = pj(lay, ax, RK.cy + T.s * (RK.post - 1.3), T.hi ? PZ * .75 : PZ * .2); double r = std::max(5.0, .9 * ps(lay, ax, RK.cy));
      ctx.fill(rgba(251, 191, 36, .9)); ctx.disc(q.x, q.y, r); ctx.fill("#b91c1c"); ctx.disc(q.x, q.y, r * .55); ctx.fill("#fff"); ctx.disc(q.x, q.y, r * .22); } }
  int hit = 0; for (auto &t : D.tg) hit += t.hit;
  std::string t = D.k == 0 ? "GATE " + istr(std::min(D.gi + 1, (int)D.gates.size())) + " / " + istr(D.gates.size()) + "    " + fixed(D.t, 2) + "s"
    : D.k == 2 ? "TARGETS " + istr(hit) + " / 4    SHOTS " + istr(D.shots)
    : D.k == 3 ? "POKES " + istr(D.goals) + " / 5    SWEEPS " + istr(D.tries) + "    TRIPS " + istr(D.pens)
    : D.k == 4 ? "DRIBBLE PAST ALL THREE    " + fixed(D.t, 2) + "s"
    : D.k == 5 ? "HITS " + istr(D.goals) + " / 5    BIG " + istr(D.big)
    : D.k == 6 ? "GOALS " + istr(D.goals) + " / " + istr(std::max(D.goals, D.shots)) + "    HE BIT " + istr(D.big)
    : D.k == 7 ? "LACROSSE GOALS " + istr(D.goals) + " / " + istr(D.tries) + " TRIES"
    : D.k == 8 ? "STOPPED " + istr(D.goals) + " / " + istr(D.tries) : "GOALS " + istr(D.goals) + " / " + istr(std::max(D.goals, D.shots));
  auto it = pracBest.find(bestKey(D.k, pracOv)); t += "    |    " + istr(pracOv) + " OVR" + (it != pracBest.end() ? "    |    BEST " + it->second : "");
  ctx.font(.026 * U); double tw = ctx.measure(t) + .04 * U; ctx.fill(rgba(8, 12, 24, .78)); ctx.rr(W / 2 - tw / 2, safeTop + .02 * U, tw, .05 * U, .025 * U); ctx.fillPath();
  ctx.fill("#fff"); ctx.textMid(); ctx.fillText(t, W / 2, safeTop + .045 * U);
}

// ---------------------------------------------------------------- the menu
void drawPractice() {
  loadBest();
  double w = std::min(W - 24.0, 1.7 * U), x = (W - w) / 2, y = safeTop + .02 * U;
  tx("PRACTICE", W / 2, y + .05 * U, .075, hex("#fff"), AL_CENTER, true);
  tx("Skater drills  |  goalie drills come with goalie mode", W / 2, y + .11 * U, .026, "#94a3b8", AL_CENTER, 700);
  double cw = (w - .04 * U) / 3, ch = .165 * U, cy0 = y + .14 * U;
  for (int k = 0; k < PRK_N; k++) { double cx = x + (k % 3) * (cw + .02 * U), cy = cy0 + (k / 3) * (ch + .012 * U); bool on = pracKind == k;
    if (on) glassTop(cx, cy, cw, ch, hex("#ea580c"), .85); else glass(cx, cy, cw, ch, .6);
    tx(PK_N3[k], cx + cw / 2, cy + .03 * U, .024, hex(on ? "#fff" : "#cbd5e1"), AL_CENTER, true);
    txWrap(PK_D3[k], cx + cw / 2, cy + .068 * U, .0145, cw - .03 * U, hex("#94a3b8"), AL_CENTER, 700, 2);
    std::string b = "BEST  "; bool any = false; for (int ov : {50, 70, 99}) { auto it = pracBest.find(bestKey(k, ov)); if (it == pracBest.end()) continue; b += (any ? "   " : "") + istr(ov) + ": " + it->second; any = true; }
    tx(any ? b : std::string("BEST  -"), cx + cw / 2, cy + ch - .025 * U, .014, "#ffd54a", AL_CENTER, 800);
    pushBtn("pk:" + istr(k), cx, cy, cw, ch, PK_N3[k]); }
  double oy = cy0 + 3 * (ch + .012 * U) + .01 * U, ow = .2 * U; tx("SKATER", x, oy + .03 * U, .024, "#cbd5e1", AL_LEFT, 800);
  int k = 0; for (int ov : {50, 70, 99}) { ui("pov:" + istr(ov), x + .14 * U + k * (ow + .015 * U), oy, ow, .06 * U, istr(ov) + " OVR", pracOv == ov ? "#ea580c" : "#334155", true, .026); k++; }
  double by = oy + .08 * U, bw = std::min(.5 * U, w / 2 - .02 * U);
  ui("pstart", W / 2 - bw - .01 * U, by, bw, .09 * U, "START DRILL", "#16a34a", true, .04);
  ui("nav:modes", W / 2 + .01 * U, by, bw, .09 * U, "MAIN MENU", "#475569", true, .04);
  footHints({{"D-PAD", "MOVE"}, {"X", "SELECT"}, {"START", "PAUSE / QUIT A DRILL"}});
}
bool pracTap(const std::string &id) {
  if (mode != "practice") return false;
  if (id.rfind("pk:", 0) == 0) { pracKind = clamp(atoi(id.c_str() + 3), 0, PRK_N - 1); return true; }
  if (id.rfind("pov:", 0) == 0) { pracOv = atoi(id.c_str() + 4); return true; }
  if (id == "pstart") { startGame(); return true; }
  return false;
}
