#include "hockeymon.h"
#include <ctime>
// CHL 2026 native - desktop test driver (HOST_BUILD only, never in the Vita build).
//   chl_host games N [ovr]       play N full games with the CPU driving your skater, print the averages
//   chl_host shots DIR f1 f2 ... start from the menu, play (CPU-driven), save frames f1, f2 ... as PPM
//   chl_host bench N             time the update + draw of N frames of play
#include "game.h"
#include "sk_int.h"
#include "menu.h"
#include "emblem.h"
#include "ut_int.h"
#include "pro.h"
#include "apt.h"
#include "music.h"
#include "audio.h"
#include <chrono>
#include <unistd.h>
#include <cstring>
#include <map>
#include <set>
#include <cstdlib>
#include <functional>

void frameStep(bool draw);
void appInit();
void host_shot(const char *path);
double crestCols(const std::string &key, Col prim, Col sec, Col bg, Col *C);
extern std::function<void(Pad &, Touch &)> g_hostInput;
extern long g_hostTris, g_hostGlyphs, g_hostCalls;
extern int g_hostSnd[S_COUNT];
extern int g_pulls;
extern bool g_hostRaster;

int main(int argc, char **argv) {
  { extern bool g_hq; if (getenv("CHL_HQ")) g_hq = atoi(getenv("CHL_HQ")) != 0; }   // (the Android models on the PC) setvbuf(stdout, nullptr, _IOLBF, 0);
  plat_init(); appInit();
  std::string mode = argc > 1 ? argv[1] : "games";
  if (mode == "trace") {   // chl_host trace OUT.csv [SEED] [FRAMES]: one CPU-vs-CPU quick-play game, every 3rd frame: phase, clock, puck, every skater and goalie
    ::mode = "quick"; for (auto k : FKEYS) g_stats[k] = 75; g_rng.s = argc > 3 ? strtoull(argv[3], nullptr, 10) : 777; g_autoplay = true;
    long maxF = argc > 4 ? atol(argv[4]) : 20000; FILE *o = fopen(argc > 2 ? argv[2] : "trace.csv", "w"); if (!o) return 1;
    skStart(); state = ST_PLAY; long f = 0;
    while (state == ST_PLAY && SK && f < maxF) { frameStep(false); plat_end_frame(); f++; if (!SK || f % 3) continue;
      const Game *G = SK; const Puck &P = G->puck;
      fprintf(o, "F,%ld,%d,%.2f,%d,%.1f,%.1f,%.2f,%d,%s|%s,%d,%d\n", f, (int)G->phase, G->clock, G->per, P.x, P.y, P.bz, P.owner ? P.owner->team * 10 + 1 : 0, G->banner.t > 0 ? G->banner.txt.c_str() : "", feed.empty() ? "" : feed.back().txt.c_str(), G->T[0].score, G->T[1].score);
      for (int t = 0; t < 2; t++) { for (Skater *q : G->T[t].on) fprintf(o, "S,%d,%.1f,%.1f,%d,%d,%d\n", t, q->x, q->y, q == P.owner, q->user ? 1 : 0, q->sup); const Goalie &g = G->T[t].g; fprintf(o, "G,%d,%.1f,%.1f,%d\n", t, g.x, g.y, (int)g.out); } }
    fclose(o); printf("trace: %ld frames\n", f); return 0; }
  if (mode == "flow") {   // chl_host flow N [OVR]: N CPU-vs-CPU quick-play games - how they flow, against an NHL game's numbers
    int n = argc > 2 ? atoi(argv[2]) : 50; int ovArg = argc > 3 ? atoi(argv[3]) : 75; for (auto k : FKEYS) g_stats[k] = ovArg; ::mode = "quick";
    g_rng.s = getenv("CHL_SEED") ? strtoull(getenv("CHL_SEED"), nullptr, 10) : 777; g_autoplay = true;
    std::map<std::string, long> why; long stops = 0, holds = 0, goals = 0, sog = 0, shots = 0, hits = 0, pens = 0, fo = 0, pa = 0, pc = 0, turn = 0, playF = 0, ppn = 0;
    double playT = 0, segT = 0, near12 = 0, crowd = 0, dbl = 0, mates8 = 0, ozT = 0, nzT = 0, longest = 0; std::vector<double> segs; long seg = 0;
    long frames = 0; int scoreH[16] = {0};
    for (int gi = 0; gi < n; gi++) {
      skStart(); state = ST_PLAY; long f = 0; int lastOwnTeam = -1; Phase lastPh = PH_PREVIEW; double segStart = -1;
      while (state == ST_PLAY && f < 400000) {
        Game *G = SK; if (!G) break;
        Phase ph0 = G->phase; double clk0 = G->clock; int per0 = G->per;
        frameStep(false); plat_end_frame(); f++;
        G = SK; if (!G) break;
        if (state != ST_PLAY) break;
        Phase ph = G->phase;
        if (ph0 == PH_PLAY && ph != PH_PLAY) {   // a whistle (or a goalie holding it)
          std::string w = ph == PH_GOAL ? "GOAL" : ph == PH_HOLD ? "HOLD" : G->banner.txt.empty() ? (G->per != per0 || G->clock <= 0 ? "PERIOD END" : "OTHER") : G->banner.txt;
          if (ph == PH_HOLD) holds++; else { why[w]++; stops++; if (segStart >= 0) { double L = segStart - (G->per == per0 ? G->clock : 0); if (L > 0) { segs.push_back(L); segT += L; longest = std::max(longest, L); } } segStart = -1; } }
        if (lastPh == PH_HOLD && ph == PH_STOP) { why["HOLD > FROZEN"]++; }
        if (lastPh == PH_HOLD && ph == PH_PLAY) { why["HOLD > OUTLET (no whistle)"]++; }
        if (ph == PH_PLAY && ph0 != PH_PLAY && ph0 != PH_HOLD) segStart = G->clock;
        if (ph == PH_PLAY && segStart < 0) segStart = G->clock;
        lastPh = ph;
        if (ph == PH_PLAY) {
          playF++; Puck &P = G->puck; int c12 = 0, c15 = 0;
          for (Skater *q : skAll()) { double d = hyp(q->x - P.x, q->y - P.y); if (d < 12) c12++; if (d < 15) c15++; }
          near12 += c12; if (c15 >= 4) crowd++;
          if (P.owner) { int dn = 0; for (Skater *q : G->T[1 - P.owner->team].on) if (hyp(q->x - P.owner->x, q->y - P.owner->y) < 7) dn++; if (dn >= 2) dbl++;
            if (lastOwnTeam >= 0 && lastOwnTeam != P.owner->team) turn++; lastOwnTeam = P.owner->team; }
          for (int t = 0; t < 2; t++) { auto &on = G->T[t].on; bool close = false; for (size_t i = 0; i < on.size(); i++) for (size_t j = i + 1; j < on.size(); j++) if (hyp(on[i]->x - on[j]->x, on[i]->y - on[j]->y) < 8) close = true; if (close) mates8 += .5; }
          double bx = SK_BLUE / 2; if (std::fabs(P.x - RK.L / 2) > bx) ozT++; else nzT++;
        }
        (void)clk0;
      }
      for (int t = 0; t < 2; t++) { /* last numbers are in RS */ }
      goals += RS.hs + RS.as; scoreH[std::min(15, RS.hs + RS.as)]++;
      frames += f;
      if (gi == n - 1 || true) { /* per-game team numbers come from the counters below */ }
    }
    (void)frames;
    printf("FLOW: %d CPU-vs-CPU quick-play games (OVR %d), 3 x %.0f s periods\n", n, ovArg, SK_PER);
    printf("goals/game %.2f\n", goals / (double)n);
    printf("whistles/game %.1f (goalie holds %.1f/game)\n", stops / (double)n, holds / (double)n);
    for (auto &kv : why) printf("  %-28s %6.2f /game\n", kv.first.c_str(), kv.second / (double)n);
    std::sort(segs.begin(), segs.end()); double med = segs.empty() ? 0 : segs[segs.size() / 2];
    printf("play between whistles: mean %.1f s  median %.1f s  longest %.1f s  (of clock)\n", segs.empty() ? 0 : segT / segs.size(), med, longest);
    printf("shots %.1f/game (one-timers %.1f)  by distance <15 %ld  15-30 %ld  30-45 %ld  45+ %ld\n", g_fs.shots / (double)n, g_fs.oneT / (double)n, g_fs.shotD[0], g_fs.shotD[1], g_fs.shotD[2], g_fs.shotD[3]);
    long sv = 0; for (int i = 0; i < 4; i++) sv += g_fs.svD[i]; long gl = 0; for (int i = 0; i < 4; i++) gl += g_fs.goalD[i];
    printf("saves %ld  goals off a shot %ld  -> save%% %.3f  (screened reads %.1f/game)  rebound shots %.1f/game (%.0f%% of shots; they score %.0f%%)  sticks tied up %.1f/game\n", sv, gl, sv + gl ? sv / (double)(sv + gl) : 0, g_fs.screened / (double)n, g_fs.rebShots / (double)n, 100.0 * g_fs.rebShots / std::max(1L, g_fs.shots), 100.0 * g_fs.gReb / std::max(1L, g_fs.rebShots), g_fs.tied / (double)n);
    printf("rebound shots by the save before:"); { const char *kn[12] = {"bobble", "blocker-mate", "blocker-corner", "-", "blocker-rebound", "-", "pad-kick", "pad-rebound", "mask", "chest-drop", "slow-pad", "other"}; for (int i = 0; i < 12; i++) if (g_fs.rebK[i]) printf(" %s %ld", kn[i], g_fs.rebK[i]); } printf("\n");
    for (int i = 0; i < 4; i++) { const char *nm[4] = {"<15 ft", "15-30", "30-45", "45+"}; long s0 = g_fs.svD[i], g0 = g_fs.goalD[i]; printf("  %-7s on net %5ld  goals %4ld  shooting%% %.1f\n", nm[i], s0 + g0, g0, s0 + g0 ? 100.0 * g0 / (s0 + g0) : 0); }
    printf("by his read chance:"); for (int i = 0; i < 10; i++) if (g_fs.psB[i][0] + g_fs.psB[i][1]) printf("  .%d: %ld/%ld (%.0f%%)", i, g_fs.psB[i][1], g_fs.psB[i][0] + g_fs.psB[i][1], 100.0 * g_fs.psB[i][1] / (g_fs.psB[i][0] + g_fs.psB[i][1])); printf("\n");
    { const char *mn[6] = {"read", "5-hole", "short", "height", "late", "wrong way"}; printf("by misread:"); for (int i = 0; i < 6; i++) printf("  %s %ld/%ld (%.0f%%)", mn[i], g_fs.mrB[i][1], g_fs.mrB[i][0] + g_fs.mrB[i][1], 100.0 * g_fs.mrB[i][1] / std::max(1L, g_fs.mrB[i][0] + g_fs.mrB[i][1])); printf("\n"); }
    printf("goalie down in his butterfly: %.0f%% of play, %.0f%% of saves   wind-ups %ld, he went down early on %ld\n", 100 * g_fs.gDownT / std::max(1e-9, g_fs.gPlayT), 100.0 * g_fs.svDown / std::max(1L, g_fs.svAll), g_fs.windups, g_fs.guesses);
    { const double sa = g_fs.shSum / std::max(1L, g_fs.shN); printf("shooters: shooting %.2f on the 1-10 scale (card %.0f)   goalies: %.1f OVR\n", sa, 50 + (sa - 3.5) / 6.5 * 49, g_fs.gOvr / std::max(1L, g_fs.gN)); }
    { const long hs = g_fs.hold[0] + g_fs.hold[1] + g_fs.hold[2];
      printf("goalie has it %.2f/game: in the glove %.2f, covered %.2f, under a pad %.2f (mean %.2f s to the whistle)  squirted out %.2f  jabbed loose %.2f  played out %.2f  grabs %ld missed %ld\n", (double)hs / n, (double)g_fs.hold[0] / n, (double)g_fs.hold[1] / n, (double)g_fs.hold[2] / n, g_fs.holdT / std::max(1L, hs), (double)g_fs.holdSquirt / n, (double)g_fs.holdJab / n, (double)g_fs.holdPlay / n, g_fs.grabs, g_fs.grabMiss);
      static const char *ZN[6] = {"pads/5-hole", "chest", "glove high", "blocker high", "glove low", "blocker low"};
      printf("by zone (shots read on net -> goals):"); for (int z = 0; z < 6; z++) printf("  %s %ld/%ld (%.1f%%)", ZN[z], g_fs.zGoal[z], g_fs.zShot[z], 100.0 * g_fs.zGoal[z] / std::max(1L, g_fs.zShot[z])); printf("\n");
      static const char *PN[8] = {"pad", "leg", "body", "head", "arm", "glove", "blocker", "stick"};
      printf("saves by what they hit:"); for (int z = 0; z < 8; z++) printf("  %s %ld", PN[z], g_fs.svPart[z]); printf("\n"); }
    printf("man advantage %.1f s/game: puck in the PP team's zone %.0f%%, in the PK team's %.0f%%  shots PP %.2f PK %.2f /game\n", g_fs.ppT / n, 100 * g_fs.ppZoneT / std::max(1e-9, g_fs.ppT), 100 * g_fs.pkZoneT / std::max(1e-9, g_fs.ppT), (double)g_fs.ppSF / n, (double)g_fs.ppSA / n);
    printf("goals: rebounds %ld (off him and in %ld)  tips/deflections %ld  one-timers %ld  wrist %ld slap %ld backhand %ld  no shot (scramble/bank) %ld  empty net %ld  PP %ld  SH %ld\n", g_fs.gReb, g_fs.gPiece, g_fs.gTip, g_fs.gOne, g_fs.gWrist, g_fs.gSlap, g_fs.gBack, g_fs.gNoShot, g_fs.gEmpty, g_fs.gPP, g_fs.gSH);
    printf("icings %.2f/game  line changes: on the fly %.1f, at whistles %.1f /game  mean shift %.1f s  battles %.1f/game\n", g_fs.icing / (double)n, g_fs.chgFly / (double)n, g_fs.chgStop / (double)n, g_fs.chgFly + g_fs.chgStop ? g_fs.shiftSum / (g_fs.chgFly + g_fs.chgStop) : 0, g_fs.battles / (double)n);
    printf("small men bouncing off big ones %.2f/game  stick lifts %.2f/game\n", g_fs.bounce / (double)n, g_fs.lifts / (double)n);
    printf("penalties:"); for (auto &kv : g_fs.pen) printf(" %s %.2f", kv.first.c_str(), kv.second / (double)n); printf(" /game\n");
    printf("in play: skaters within 12 ft of the puck %.2f  crowd (4+ within 15 ft) %.0f%%  carrier double-teamed %.0f%%  two mates within 8 ft %.0f%%  puck in a zone %.0f%%  turnovers/game %.1f\n",
      near12 / std::max(1L, playF), 100 * crowd / std::max(1L, playF), 100 * dbl / std::max(1L, playF), 100 * mates8 / std::max(1L, playF), 100 * ozT / std::max(1.0, ozT + nzT), turn / (double)n);
    printf("total goals: "); for (int i = 0; i < 16; i++) if (scoreH[i]) printf(" %d:%d", i, scoreH[i]); printf("\n");
    { extern long g_offN; printf("offsides %.2f/game  clears %.1f  dumps %.1f  icings waved off %.2f  out of play %.2f (delay of game %.2f) /game\n", g_offN / (double)n, g_fs.clears / (double)n, g_fs.dumps / (double)n, g_fs.iceWave / (double)n, g_fs.oop / (double)n, g_fs.dog / (double)n);
      printf("delayed offsides %.2f (tagged up %.2f, whistled %.2f)  delayed penalties %.2f (goalie pulled %.2f, wiped out by a goal %.2f) /game\n", g_fs.dOff / (double)n, g_fs.dOffUp / (double)n, g_fs.dOffCall / (double)n, g_fs.dPen / (double)n, g_fs.dPenPull / (double)n, g_fs.dPenWiped / (double)n); }
    (void)sog; (void)shots; (void)hits; (void)pens; (void)fo; (void)pa; (void)pc; (void)ppn; (void)playT; (void)seg;
    return 0;
  }
  if (mode == "games") {
    int n = argc > 2 ? atoi(argv[2]) : 10; int ovArg = argc > 3 ? atoi(argv[3]) : 50; for (auto k : FKEYS) g_stats[k] = ovArg; mode = "quick";
    g_rng.s = getenv("CHL_SEED") ? strtoull(getenv("CHL_SEED"), nullptr, 10) : 12345;
    g_autoplay = true; if (getenv("CHL_NOOFF")) g_rOff = false; if (getenv("CHL_NOICE")) g_rIce = false; if (getenv("CHL_NOPEN")) g_rPen = false;
    std::vector<int> perH, perA; long goals[2] = {0, 0}, sog[2] = {0, 0}, hits[2] = {0, 0}, pens = 0, fo = 0, frames = 0, ot = 0; int wins = 0, maxF = 0;
    for (int gi = 0; gi < n; gi++) {
      skStart(); state = ST_PLAY; long f = 0; if (getenv("CHL_PURE_AI")) SK->user->user = false;
      while (state == ST_PLAY && f < 200000) {
        Game *G = SK;
        // keep the last numbers before the game object goes away
        static int lg[2], ls[2], lh[2], lp, lf, lper;
        if (G) { for (int t = 0; t < 2; t++) { lg[t] = G->T[t].score; ls[t] = G->T[t].sog; lh[t] = G->T[t].hits; } lp = G->T[0].pen + G->T[1].pen; lf = G->T[0].fow + G->T[1].fow; lper = G->per; }
        frameStep(false); plat_end_frame(); f++;
        if (state != ST_PLAY) { for (int t = 0; t < 2; t++) { goals[t] += RS.valid ? (t ? RS.as : RS.hs) : lg[t]; sog[t] += ls[t]; hits[t] += lh[t]; } pens += lp; fo += lf; if (lper > 3) ot++; if (RS.hs > RS.as) wins++; perH.push_back(RS.valid ? RS.hs : lg[0]); perA.push_back(RS.valid ? RS.as : lg[1]); }
      }
      frames += f; maxF = std::max(maxF, (int)f);
    }
    printf("games %d (you %d OVR): goals/game %.2f (home %.2f away %.2f)  sog %.1f / %.1f  hits %.1f / %.1f  penalties %.2f  faceoffs %.1f  OT %ld  home wins %d  frames/game %ld\n",
      n, ovArg, (goals[0] + goals[1]) / (double)n, goals[0] / (double)n, goals[1] / (double)n, sog[0] / (double)n, sog[1] / (double)n, hits[0] / (double)n, hits[1] / (double)n, pens / (double)n, fo / (double)n, ot, wins, frames / n);
    { int h[12] = {0}, z = 0, six = 0, mn = 99, mx = 0; for (size_t i = 0; i < perH.size(); i++) { int t = perH[i] + perA[i]; h[std::min(11, t)]++; mn = std::min(mn, t); mx = std::max(mx, t);
        for (int v : {perH[i], perA[i]}) { if (v == 0) z++; if (v >= 6) six++; } }
      printf("totals:"); for (int i = 0; i < 12; i++) printf(" %d%s:%d", i, i == 11 ? "+" : "", h[i]); printf("  min %d max %d | a team scores 0: %.0f%%  a team scores 6+: %.1f%%\n", mn, mx, 100.0 * z / (2 * perH.size()), 100.0 * six / (2 * perH.size())); }
    { extern long g_offN; printf("offsides %ld  goalie pulls %d\n", g_offN, g_pulls); } printf("sounds:"); for (int i = 0; i < S_COUNT; i++) printf(" %d", g_hostSnd[i]); printf("\n");
    { extern int g_gzStat[6]; printf("goal heights: low %d mid %d high %d | across: middle %d between %d posts %d\n", g_gzStat[0], g_gzStat[1], g_gzStat[2], g_gzStat[3], g_gzStat[4], g_gzStat[5]); }
    { extern int g_giStat[3]; printf("goals %d, challenged %d, overturned %d\n", g_giStat[0], g_giStat[1], g_giStat[2]); extern int g_aiStat[12]; const char *nm[12] = {"dribbles", "fumbles", "fakes", "bites", "lacrosse tries", "lacrosse goals", "sweep pokes", "sweep wins", "sweep trips", "back-skate frames", "checks", "big checks"}; printf("CPU moves:"); for (int i = 0; i < 12; i++) printf(" %s %d,", nm[i], g_aiStat[i]); printf("\n"); } return 0;
  }
  if (mode == "pro") {   // chl_host pro SEASONS [LIVE_EVERY]: a whole simulated career (live CPU-played games every N days), checks each season
    int seasons = argc > 2 ? atoi(argv[2]) : 3, live = argc > 3 ? atoi(argv[3]) : 0; g_rng.s = argc > 4 ? atoi(argv[4]) : 777; ::mode = "pro";
    proNew(0, "TEST GUY", 19, 1); CR->draftDone = true; g_autoplay = true; int lastSeason = 0, liveN = 0; long steps = 0;
    while (CR && CR->phase != "retired" && CR->season <= seasons && steps++ < 200000) {
      Career &C = *CR;
      if (C.season != lastSeason) { lastSeason = C.season; }
      if (C.hasTrade) { printf("  [%s] age %d day %d %s -> %s (ovr %d ready %d): %s\n", C.trade.title.c_str(), C.age, C.day, C.L[C.trade.from].ab.c_str(), C.L[C.trade.to].ab.c_str(), proOvr(), readiness(), C.trade.why.c_str()); C.hasTrade = false; C.showTrade = false; }
      if (C.need) { negStart(true); negPush(); negAccept(); continue; }
      // spend XP on the lowest rating
      { std::string lo; int lv = 999; for (auto k : FKEYS) { int v = g_stats(k).i(50); if (v < lv) { lv = v; lo = k; } } int m; int c = proCostN(lo, 1, &m); if (m && C.xp >= c) proUpgrade(lo, 1); }
      if (C.phase == "over") {
        PP *Y = youMe(); PTeam &L = C.L[C.me];
        printf("  coach %.1f line %d cen %d offer %d fo %.0f/%.0f | ", C.coach, C.line + 1, (int)C.cen, C.cOffer, C.cFoW, C.cFoT);
        printf("SEASON %d  age %d  %s %s %d-%d  you %dG %dA  OVR %d  ready %d bar %d  xp %d cash %d  champ %s (other %s)  titles %d calder %d  NHL %dGP %dG %dA  AHL %dGP %dG %dA  players %zu  cap %.1f pay %.1f\n", C.season, C.age, proLg() ? "AHL" : "NHL", L.ab.c_str(), L.w, L.l, Y->gl, Y->as, proOvr(), readiness(), callBar(), C.xp, C.money, C.champ >= 0 ? C.L[C.champ].ab.c_str() : "-", C.ochamp >= 0 ? C.L[C.ochamp].ab.c_str() : "-", C.titles, C.calder, C.cGP, C.cG, C.cA, C.aGP, C.aG, C.aA, C.P.size(), capOf(), payroll(orgOf(C.me)));
        { int avN = 0, avA = 0, nN = 0, nA = 0; for (auto &q : C.P) if (!q->g && !q->me && q->t >= 0) { if (q->t < NA) { avN += ovQ(q.get()); nN++; } else { avA += ovQ(q.get()); nA++; } } int bs = 0, bmin = 99; for (int t = 0; t < 32; t++) { int m = 99; for (PP *q : teamS(t, false, true)) if (!q->me) m = std::min(m, ovQ(q)); bs += m; bmin = std::min(bmin, m); } printf("   avg skater OVR: NHL %d  AHL %d   weakest NHL regular: avg %d min %d\n", avN / std::max(1, nN), avA / std::max(1, nA), bs / 32, bmin); }
        int bad = 0; for (int t = 0; t < (int)C.L.size(); t++) { int s = (int)teamS(t, false, true).size(), g = (int)teamG(t).size(); if (s != 9 || g != 2) { bad++; printf("   roster %s: %d skaters %d goalies\n", C.L[t].ab.c_str(), s, g); } }
        std::vector<PP *> top; for (auto &q : C.P) if (!q->g && q->t >= 0) top.push_back(q.get()); std::sort(top.begin(), top.end(), [](PP *a, PP *b) { return a->gl + a->as > b->gl + b->as; });
        printf("   scoring leader %s %dG %dA | log: %s\n", top[0]->nm().c_str(), top[0]->gl, top[0]->as, C.log.empty() ? "" : C.log[0].s.c_str());
        proSave(); size_t n0 = C.P.size(); proLoadSlot(0); printf("   save/load: %zu -> %zu players, ovr %d\n", n0, CR ? CR->P.size() : 0, CR ? proOvr() : -1);
        { auto t0 = std::chrono::steady_clock::now(); proNextSeason(); printf("   offseason %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); } continue; }
      if (userHurt()) { proSimHealthy(); continue; }
      if (offDay()) { if (C.money >= trainCost() && (C.ci % 2)) proDoTrain(C.ci % 4); else proSkipDay(); continue; }
      if (live > 0 && (C.day % live) == 0 && C.phase == "reg" && proCanPlay()) {
        startGame(); long f = 0;
        if (SK) { double a0 = 0, a1 = 0; for (Src *q : SK->T[0].allSk) a0 += ovSk(q); for (auto &L : SK->T[1].lines) for (Src *q : L) a1 += ovSk(q); int n1 = 0; for (auto &L : SK->T[1].lines) n1 += L.size();
          if (getenv("CHL_PRODBG")) printf("    start: home %s g %.0f (%zu sk avg %.0f) away %s g %.0f (%d sk avg %.0f) adj %.2f\n", SK->T[0].name.c_str(), SK->T[0].g.gs.ovr, SK->T[0].allSk.size(), a0 / std::max<size_t>(1, SK->T[0].allSk.size()), SK->T[1].name.c_str(), SK->T[1].g.gs.ovr, n1, a1 / std::max(1, n1), g_leagueAdj ? g_leagueAdj() : 0); } while (state == ST_PLAY && f < 200000) { frameStep(false); plat_end_frame(); f++; }
        liveN++; if (liveN <= 3 || liveN % 10 == 0 || getenv("CHL_PRODBG")) printf("  live game %d: %d-%d  you %dG %dA %dSOG  +%d XP +$%d  %s\n", liveN, rs.hs, rs.as, rs.f.g, rs.f.a, rs.f.sog, rs.xp, rs.cash, rs.note.c_str());
        state = ST_MENU; screen = "main"; if (C.day == 0 && C.phase == "reg") C.day = C.day; continue; }
      { auto t0 = std::chrono::steady_clock::now(); proSimGames(1); static double mx = 0; double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); if (ms > mx) { mx = ms; printf("   slowest sim day %.1f ms\n", ms); } }
    }
    if (CR && CR->phase == "retired") printf("RETIRED (%s) at %d, %d titles, career %dG %dA in %d GP\n", CR->retWhy.c_str(), CR->age, CR->titles, CR->cG, CR->cA, CR->cGP);
    return 0;
  }
  if (mode == "proload") {   // chl_host proload SLOT GAMES: load a saved career (old saves get the AHL added) and sim on
    int slot = argc > 2 ? atoi(argv[2]) : 0, n = argc > 3 ? atoi(argv[3]) : 20; ::mode = "pro"; proLoadSlot(slot);
    if (!CR) { printf("load failed\n"); return 1; }
    printf("loaded: %zu teams, %zu players, you %s (%s) age %d OVR %d debut %d\n", CR->L.size(), CR->P.size(), CR->L[CR->me].n.c_str(), proLg() ? "AHL" : "NHL", CR->age, proOvr(), CR->debut);
    for (int i = 0; i < n && CR->phase == "reg"; i++) { if (CR->need) { negStart(true); negAccept(); } while (offDay()) proSkipDay(); proSimGames(1); }
    int bad = 0; for (int t = 0; t < (int)CR->L.size(); t++) if (teamS(t, false, true).size() < 7 || teamG(t).size() != 2) bad++;
    printf("after %d games: day %d, %s %d-%d, rosters off %d, players %zu\n", n, CR->day, CR->L[CR->me].ab.c_str(), CR->L[CR->me].w, CR->L[CR->me].l, bad, CR->P.size());
    proSave(); proLoadSlot(slot); printf("save/load again: %zu teams %zu players\n", CR ? CR->L.size() : 0, CR ? CR->P.size() : 0); return 0; }
  if (mode == "probench") {   // a Be a Pro game: how the lines rotate, time on the bench, a sim to the next shift
    g_rng.s = 31; ::mode = "pro"; proNew(1, "BENCH TEST", 9, 1); CR->draftDone = true; while (offDay()) proSkipDay(); g_autoplay = true; startGame();
    long f = 0; double onT = 0, benchT = 0, li1 = 0, li2 = 0, aw[3] = {0, 0, 0}; int sims = 0, lastLi = -1, changes = 0;
    while (state == ST_PLAY && f < 200000) { frameStep(false); plat_end_frame(); f++; if (!SK || SK->phase != PH_PLAY) continue;
      double dt = 1 / 30.0; if (SK->uBench) benchT += dt; else onT += dt; if (SK->T[0].li == 1) li1 += dt; if (SK->T[0].li == 2) li2 += dt; aw[SK->T[1].li % 3] += dt;
      if (SK->T[0].li != lastLi) { changes++; lastLi = SK->T[0].li; }
      if (SK->uBench && getenv("SIMSHIFT") && f % 7 == 0) { int a = SK->T[0].score, b = SK->T[1].score; double c = SK->clock; skSimShift(); sims++; printf("  sim shift: clock %.0f -> %.0f, score %d-%d -> %d-%d, user on %d\n", c, SK ? SK->clock : 0, a, b, SK ? SK->T[0].score : 0, SK ? SK->T[1].score : 0, SK ? (int)!SK->uBench : -1); } }
    printf("you on ice %.0fs, bench %.0fs (line2 %.0f line3 %.0f), home line changes %d, away lines %.0f/%.0f/%.0f, sims %d, final %d-%d\n", onT, benchT, li1, li2, changes, aw[0], aw[1], aw[2], sims, rs.hs, rs.as);
    proDelete(1); return 0; }
  if (mode == "benchrun") {   // D-pad RIGHT when tired: the CPU skates you to the bench; quick play and Be a Pro
    for (int pm = 0; pm < 2; pm++) { g_rng.s = 7; if (pm) { ::mode = "pro"; proNew(1, "RUN TEST", 9, 1); CR->draftDone = true; while (offDay()) proSkipDay(); } else ::mode = "quick";
      startGame(); long f = 0; uint32_t btn = 0; g_hostInput = [&](Pad &p, Touch &) { p.btn = btn; };
      while (SK && SK->phase != PH_PLAY && f < 3000) { frameStep(false); plat_end_frame(); f++; if (SK && SK->phase == PH_PREVIEW) { btn = B_CROSS; } else btn = 0; }
      for (int i = 0; i < 200; i++) { frameStep(false); plat_end_frame(); }
      Skater *u = SK->user; u->st = 15; u->tired = true; if (SK->puck.owner == u) SK->puck.owner = nullptr;
      btn = B_RIGHT; frameStep(false); plat_end_frame(); btn = 0; printf("%s: benchRun %d open %d\n", pm ? "pro" : "quick", (int)SK->benchRun, (int)skBenchOpen());
      int t = 0; for (; t < 1200 && SK && SK->benchRun; t++) { frameStep(false); plat_end_frame(); if (SK->phase != PH_PLAY) break; }
      printf("   after %d frames: benchRun %d uBench %d st %.0f li %d phase %d onIce %d\n", t, (int)SK->benchRun, (int)SK->uBench, SK->user->st, SK->T[0].li, (int)SK->phase, (int)onTeam(0, SK->user));
      skQuit(); state = ST_MENU; if (pm) proDelete(1); }
    return 0; }
  if (mode == "facedump") {   // chl_host facedump OUT.json NAME[:HERITAGE[:BLEND[:SKIN[:WEIGHT[:SIZE]]]]] ...: each player's face as the Godot app gets it
    extern void sk3FaceDump(FILE *, const std::string &, int, int, int, float, double); leagueInit(); FILE *o = fopen(argc > 2 ? argv[2] : "faces.json", "w"); if (!o) return 1;
    for (int i = 3; i < argc; i++) { std::string a = argv[i]; std::vector<std::string> f; size_t p = 0; while (true) { size_t c = a.find(':', p); f.push_back(a.substr(p, c == std::string::npos ? std::string::npos : c - p)); if (c == std::string::npos) break; p = c + 1; }
      auto num = [&](size_t j, double d) { return j < f.size() && !f[j].empty() ? atof(f[j].c_str()) : d; };
      sk3FaceDump(o, f[0], (int)num(1, -1), (int)num(2, 100), (int)num(3, -1), (float)num(4, 195), num(5, 1)); }
    fclose(o); return 0; }
  if (mode == "kitdump") { extern void sk3KitDump(FILE *); leagueInit(); FILE *o = fopen(argc > 2 ? argv[2] : "kits.json", "w"); if (!o) return 1; sk3KitDump(o); fclose(o); return 0; }   // chl_host kitdump OUT.json: every club's kits (the Godot build's sweaters)
  if (mode == "vis") {   // chl_host vis DIR [frames...]: a quick game as you'd see it (the CPU playing for you) - the faceoff, then play at the given frames (default 300 700 1200 1800)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = getenv("CHL_VSEED") ? atoi(getenv("CHL_VSEED")) : 21; ::mode = "quick";
    std::vector<int> at; for (int i = 3; i < argc; i++) at.push_back(atoi(argv[i])); if (at.empty()) at = {300, 700, 1200, 1800};
    auto F = [](int n, bool d = false) { for (int i = 0; i < n; i++) { frameStep(d); plat_end_frame(); } };
    auto SH = [&](const std::string &nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); };
    uint32_t btn = 0; g_hostInput = [&](Pad &p, Touch &) { p.btn = btn; };
    startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_FACEOFF; i++) { btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } btn = 0;
    for (int i = 0; i < 600 && SK && !(SK->phase == PH_FACEOFF && SK->fo.t > SK->fo.show + .35); i++) F(1, true); SH("v0_faceoff");
    g_autoplay = true; int fr = 0; for (int f : at) { F(f - fr, true); fr = f; SH("v_" + istr(f)); }
    skQuit(); return 0; }
  if (mode == "gholes") {   // chl_host gholes: where a shot from 30 ft out, straight on, gets past our goalie - his stance, then his butterfly - each cell what it hits (fine steps vs the game's steps: no tunnelling)
    g_rng.s = 7; ::mode = "quick";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 6000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    const double gx = defendX(0), d = tdir(0); Goalie &g0 = SK->T[0].g; Skater *c = SK->T[1].on[0];
    auto park = [&]() { SK->phase = PH_PLAY; for (int ti = 0; ti < 2; ti++) for (Skater *q : SK->T[ti].on) { q->x = RK.L / 2; q->y = RK.cy + (ti ? 20 : -20); q->vx = q->vy = 0; }
      c->x = gx + d * 30; c->y = RK.cy; c->wind = 0; SK->puck.owner = c; SK->puck.x = c->x; SK->puck.y = c->y; };
    const char *PC = "PLBHAGKS";   // pad leg body head arm glove blocker stick
    for (int pose = 0; pose < 2; pose++) {
      for (int i = 0; i < 90; i++) { park(); g0.hasAn = false; g0.hasRq = false; g0.slideK = 0; g0.hugK = 0; g0.dnK = 0; g0.aimT = -9; F(1); }
      if (pose == 1) { skGoalieAnimStart(g0, GP_LO, 1, 9); g0.aimY = 0; g0.aimWY = g0.y; g0.aimZ = (.05 * PZ * .94 + .1) * 1.7; g0.aimT = SK->gt; for (int i = 0; i < 12; i++) { park(); g0.aimT = SK->gt; F(1); } }
      printf("%s (goalie at %.1f ft out from the line, %.1f across)\n", pose ? "BUTTERFLY" : "STANCE", (g0.x - gx) * d, g0.y - RK.cy);
      const int NY = 33, NZ = 13; int open = 0, tun = 0;
      for (int iz = NZ - 1; iz >= 0; iz--) { std::string row;
        for (int iy = 0; iy < NY; iy++) {
          const double ty = RK.cy - RK.post + PUCK_R + (2 * (RK.post - PUCK_R)) * iy / (NY - 1), tz = .02 + (PZ - .1) * iz / (NZ - 1);
          int hit[2] = {-1, -1};
          for (int fine = 0; fine < 2; fine++) { const double step = fine ? .03 : .15; const double sx = gx + d * 30, sy = RK.cy, L = hyp(gx - sx, ty - sy); const int n = (int)std::ceil(L / step);
            for (int k = 1; k <= n && hit[fine] < 0; k++) { const double f = (double)k / n, x = sx + (gx - sx) * f, y = sy + (ty - sy) * f;
              hit[fine] = skGoalieTouch(g0, x, y, tz, PUCK_R, nullptr, nullptr); } }
          if (hit[1] >= 0 && hit[0] < 0) tun++;
          if (hit[1] < 0) open++;
          row += hit[1] < 0 ? '.' : PC[hit[1] & 7]; }
        printf("  %4.2f |%s|\n", .02 + (PZ - .1) * iz / (NZ - 1), row.c_str()); }
      printf("  open %d of %d cells (%.0f%%)  missed by the game's steps (tunnelling): %d\n", open, NY * NZ, 100.0 * open / (NY * NZ), tun); }
    skQuit(); return 0; }
  if (mode == "gclip") {   // chl_host gclip DIR FRAMES [SEED]: a CPU-vs-CPU game watched from in front of whichever goalie the play is coming at - every frame with the puck in his end (for a GIF of goalies at work)
    std::string dir = argc > 2 ? argv[2] : "."; const int want = argc > 3 ? atoi(argv[3]) : 300; g_rng.s = argc > 4 ? atoi(argv[4]) : 21; ::mode = "quick";
    auto F = [](int n, bool d = false) { for (int i = 0; i < n; i++) { frameStep(d); plat_end_frame(); } };
    uint32_t btn = 0; g_hostInput = [&](Pad &p, Touch &) { p.btn = btn; };
    startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_FACEOFF; i++) { btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } btn = 0;
    g_autoplay = true; int kept = 0; static char cam[96];
    for (int f = 0; f < 200000 && kept < want && SK; f++) {
      const Puck &P = SK->puck; int ti = P.x < RK.L / 2 ? 0 : 1; const Goalie &g = SK->T[ti].g; const double gx = defendX(ti), d = tdir(ti);
      const bool stop = getenv("CHL_GCSTOP") && (SK->phase == PH_STOP || SK->phase == PH_GOAL) && (P.x - gx) * d < 60;
      const bool near = (SK->phase == PH_PLAY || stop) && (P.x - gx) * d < 48 && !g.out;
      if (!near) { F(1); continue; }
      snprintf(cam, sizeof cam, "%d,%.2f,%.2f,6.5,3.0,%.2f,0", ti, d * 26, (P.y - g.y) * .35, (P.y - g.y) * .25); setenv("CHL_CAMG", cam, 1);
      g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; char nm[64]; snprintf(nm, sizeof nm, "/g%05d.ppm", kept); host_shot((dir + nm).c_str());
      if (getenv("CHL_GCLOG")) printf("GC %05d t%d pose %d an %.2f low %.2f dn %.2f lh %.2f %.2f peek %.2f idle %.2f/%d ph %d slide %.2f hug %.2f push %.2f v %.1f set %d shot %d puck %.0f,%.0f,%.1f d %.0f\n", kept, ti, g.hasAn ? (int)g.an.p : -1, g.hasAn ? g.an.t : -1, g.lowRaw, g.dnK, g.legHold[0], g.legHold[1], g.peek, g.idleK, g.idleA, (int)SK->phase, g.slideK, g.hugK, g.pushT, hyp(g.gvx, g.gvy), g.set, (int)P.hasShot, P.x, P.y, P.bz, hyp(P.x - g.x, P.y - g.y));
      kept++; }
    unsetenv("CHL_CAMG"); printf("gclip: %d frames\n", kept); skQuit(); return 0; }
  if (mode == "gshots") {   // chl_host gshots DIR: the faceoff ring, play, the line-change reminder, the run to the bench, the pause settings, the career bench
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 11; ::mode = "quick";
    auto F = [](int n, bool d = false) { for (int i = 0; i < n; i++) { frameStep(d); plat_end_frame(); } };
    auto SH = [&](const char *nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %s phase %d\n", nm, SK ? (int)SK->phase : -1); };
    uint32_t btn = 0; g_hostInput = [&](Pad &p, Touch &) { p.btn = btn; };
    startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_FACEOFF; i++) { btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } btn = 0;
    for (int i = 0; i < 600 && SK && !(SK->phase == PH_FACEOFF && SK->fo.t > SK->fo.show + .35); i++) F(1, true); SH("g1_faceoff");
    g_autoplay = true; F(900, true); SH("g2_play"); g_autoplay = false;
    for (int i = 0; i < 3000 && SK && SK->phase != PH_PLAY; i++) F(1, true);
    SK->user->st = 15; SK->user->tired = true; if (SK->puck.owner == SK->user) SK->puck.owner = nullptr; F(2, true); SH("g3_tired");
    btn = B_RIGHT; F(1, true); btn = 0; F(40, true); SH("g4_tobench");
    paused = true; pauseTab = 3; F(3, true); SH("g5_settings"); paused = false; skQuit(); state = ST_MENU;
    ::mode = "pro"; proNew(1, "BENCH SHOT", 9, 1); CR->draftDone = true; while (offDay()) proSkipDay(); g_autoplay = true; startGame();
    for (int i = 0; i < 6000 && SK && !SK->uBench; i++) { if (SK->phase == PH_PLAY && i > 600) { SK->user->st = 10; SK->user->tired = true; SK->benchRun = true; if (SK->puck.owner == SK->user) SK->puck.owner = nullptr; } F(1, i % 4 == 0); }
    F(60, true); SH("g6_bench"); skQuit(); proDelete(1); return 0; }
  if (mode == "proflow") {   // the menu flow by button ids: new career in file 3, draft, hub, a game, quit (sim the rest), continue
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(true); plat_end_frame(); } };
    auto P = [&](const char *id) { uiTap(id); F(40); printf("%-12s -> state %d mode %s screen %s%s\n", id, (int)state, ::mode.c_str(), screen.c_str(), CR ? (" | " + CR->L[CR->me].ab + " day " + istr(CR->day)).c_str() : ""); };
    F(5); P("mode:pro"); proDelete(2); P("pslot:2"); P("look:hair:1"); P("pfinish"); P("pname"); P("key:j"); P("key:o"); P("key:_"); P("key:^"); P("key:^"); P("key:d"); P("key:o"); P("namego"); P("ppos:L"); P("psh:R"); P("pnum:10"); P("pdiff:2"); P("pgo"); F(300); P("draftdone");
    while (offDay()) P("skipday"); P("play"); F(200); { uiTap("resume"); paused = true; uiTap("quit"); paused = false; F(5); printf("after quit: screen %s xp %d note %s\n", screen.c_str(), rs.xp, rs.note.c_str()); }
    P("nav:main"); P("sim1"); P("nav:modes"); P("cont"); P("nav:upg"); P("nav:main"); P("nav:office"); P("nav:main");
    printf("career %s #%d diff %d pos %c sh %c line %d coach %.1f\n", CR->nm.c_str(), CR->num, CR->diff, CR->pos, CR->sh, CR->line, CR->coach); proDelete(2); return 0; }
  if (mode == "sfx") {   // chl_host sfx DIR: the synthesized sounds as WAVs
    std::string dir = argc > 2 ? argv[2] : "."; au_synth_all(); extern bool au_dump(int id, const char *path);
    const char *nm[] = {"slap", "wrist", "pass", "save", "skate", "stop", "grunt1", "grunt2", "grunt3", "hit", "post", "amb", "cheer", "boo", "horn"};
    for (int i = 0; i < S_COUNT; i++) au_dump(i, (dir + "/" + nm[i] + ".wav").c_str()); return 0; }
  if (mode == "music") {   // chl_host music OUT.wav: the soundtrack through the real mixer (CHL_ASSETS points at the assets)
    std::string outp = argc > 2 ? argv[2] : "music.wav"; au_synth_all(); mus_init(); { int u = 0, n = mus_tracks(&u); printf("tracks %d (your own %d)\n", n, u); }
    if (getenv("CHL_MUSUSER")) { int u = 0, n = mus_tracks(&u); for (int i = 0; i < 40 && u; i++) { g_nowMs += 50; mus_frame(true); mus_pump(); MusNow m = mus_now(); if (m.idx >= n - u) { printf("user track up: %s - %s\n", m.artist.c_str(), m.title.c_str()); break; } mus_skip(); for (int k = 0; k < 20; k++) mus_pump(); } }
    std::vector<int16_t> all; int16_t buf[1024]; double t = 0; int lastIdx = -2; std::string lastErr;
    auto run = [&](double secs, bool want) { for (double e = 0; e < secs; e += 512.0 / 48000) { g_nowMs = t * 1000; mus_frame(want); mus_pump(); au_mix(buf, 512, 48000); all.insert(all.end(), buf, buf + 1024); t += 512.0 / 48000;
        MusNow m = mus_now(); if (m.idx != lastIdx) { lastIdx = m.idx; printf("%6.2fs now playing: %s - %s (%d)\n", t, m.artist.c_str(), m.title.c_str(), m.idx); }
        if (m.err != lastErr) { lastErr = m.err; if (!m.err.empty()) printf("%6.2fs error: %s\n", t, m.err.c_str()); } } };
    run(9, true); printf("-- skip\n"); mus_skip(); run(2, true); printf("-- a game starts\n"); run(1.5, false); printf("-- back to the menus\n"); run(9, true);
    FILE *f = fopen(outp.c_str(), "wb"); uint32_t n = (uint32_t)all.size() * 2, v; fwrite("RIFF", 1, 4, f); v = 36 + n; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); v = 16; fwrite(&v, 4, 1, f);
    uint16_t a = 1, c = 2, b = 16, ba = 4; fwrite(&a, 2, 1, f); fwrite(&c, 2, 1, f); v = 48000; fwrite(&v, 4, 1, f); v = 48000 * 4; fwrite(&v, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&b, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&n, 4, 1, f); fwrite(all.data(), 2, all.size(), f); fclose(f);
    for (int s = 0; s < (int)(all.size() / 96000); s++) { double e = 0; for (int i = 0; i < 96000; i++) e += (double)all[(size_t)s * 96000 + i] * all[(size_t)s * 96000 + i]; printf("%d:%.0f ", s, std::sqrt(e / 96000)); } printf("\n");
    // the popup over the main menu and in the apartment (frames advance the clock; the mixer runs between them)
    if (argc > 3) { std::string dir = argv[3]; ::mode = "quick"; state = ST_MENU; screen = "modes"; mus_skip();
      auto step = [&](int n) { for (int i = 0; i < n; i++) { frameStep(true); plat_end_frame(); for (int k = 0; k < 3; k++) { mus_pump(); au_mix(buf, 512, 48000); } } };
      auto shot = [&](const std::string &nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); };
      step(40); shot("m0_menu_popup"); settings.music = false; step(30); settings.music = true; step(25); shot("m1_menu_rising"); step(200); shot("m2_menu_gone"); screen = "settings"; step(20); shot("m3_settings"); }
    return 0; }
  if (mode == "mech") {   // chl_host mech DIR: the rebound sprawl and a ragdolled skater, posed and rendered
    std::string dir = argc > 2 ? argv[2] : "."; ::mode = "quick"; g_rng.s = 5; skStart(); state = ST_PLAY; g_autoplay = true;
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(true); plat_end_frame(); } };
    while (SK && SK->phase != PH_PLAY) F(1);
    F(30); Game &G = *SK; Goalie &g = G.T[1].g; Puck &P = G.puck; double d = tdir(1), gx = defendX(1); printf("gx %.1f d %.0f cy %.1f\n", gx, d, RK.cy);
    P.owner = nullptr; P.x = gx + d * 12; P.y = RK.cy + 5; P.vx = d * 3; P.vy = 0; P.hasShot = false;
    Skater *a = G.T[0].on[0]; a->x = gx + d * 13; a->y = RK.cy + 3; a->vx = a->vy = 0;
    g.x = gx + d * 1.5; g.y = RK.cy; extern void skSprawlTest(Goalie &g); skSprawlTest(g);
    Skater *b = G.T[0].on.size() > 1 ? G.T[0].on[1] : a; b->x = gx + d * 16; b->y = RK.cy - 6; b->stun = 1.6; b->kd = true; b->rgA = 1.2; b->rgT = .6; b->rgSp = .5;
    for (int k = 0; k < 3; k++) { if (SK) { SK->cam = gx + d * 14; SK->camY = RK.cy; } g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/mech" + istr(k) + ".ppm").c_str()); printf("shot mech%d: spr %.2f an %d p %d k-time %.2f phase %d\n", k, g.spr, (int)g.hasAn, (int)g.an.p, g.an.t, (int)G.phase); for (int i = 0; i < 6; i++) { if (SK) { SK->cam = gx + d * 14; SK->camY = RK.cy; } frameStep(false); plat_end_frame(); } if (!SK) break; }
    return 0; }
  if (mode == "menushots") {   // chl_host menushots DIR: the main menu (with each kind of 3D hero), the UT hub, settings
    std::string dir = argv[2]; auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(true); plat_end_frame(); } };
    auto shot = [&](const std::string &nm) { F(6); g_hostRaster = true; F(1); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %s screen %s\n", nm.c_str(), screen.c_str()); };
    state = ST_MENU; ::mode = "quick"; screen = "modes"; shot("m0_fresh");
    { HeroSpec h; h.nm = "Sam Quick"; h.j = hex("#1e88e5"); h.s = hex("#ffffff"); h.num = 44; h.tag = "SAM QUICK  |  71 OVR  |  QUICK PLAY"; setQuickHero(h); } shot("m1_quick");
    ::mode = "pro"; proEnter(); proNew(1, "Alex Ryan", 19, 1, 'C', 'R'); CR->draftDone = true; proSave(); setLast("pro", 1); ::mode = "quick"; screen = "modes"; shot("m2_pro"); { extern int g_heroPose; for (int k = 0; k < 5; k++) { g_heroPose = k; shot("hp_sk" + istr(k)); } g_heroPose = -1; }
    utNew(2, "TEST CLUB"); setLast("ut", 2); ::mode = "quick"; screen = "modes"; shot("m3_ut"); { extern int g_heroPose; for (int k = 0; k < 4; k++) { g_heroPose = k; shot("hp_g" + istr(k)); } g_heroPose = -1; }
    ::mode = "ut"; screen = "main"; shot("u0_hub");
    ::mode = "quick"; screen = "settings"; shot("s0_settings");
    proDelete(1); return 0; }
  if (mode == "uishots") {   // chl_host uishots DIR: every menu screen - Ultimate Franchise, the Be a Pro phone and its apps, quick play, practice, the pause menu
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 77;
    uint32_t btn = 0, prs = 0; Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128;
    g_hostInput = [&](Pad &p, Touch &t) { p = pd; p.btn = btn | prs; prs = 0; t.n = 0; };
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(true); plat_end_frame(); } };
    auto shot = [&](const std::string &nm) { F(16); g_hostRaster = true; F(1); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %-20s mode %-8s screen %s\n", nm.c_str(), ::mode.c_str(), screen.c_str()); };
    auto press = [&](uint32_t b) { prs = b; F(2); };
    state = ST_MENU; ::mode = "quick"; screen = "modes"; F(5); mPadUsed = true; mFocus = "mode:ut"; shot("m_focus_ut");
    mFocus = "cont"; F(3); press(B_LEFT); F(3); printf("left off the panel -> %s (want mode:pro)\n", mFocus.c_str()); mPadUsed = false;
    state = ST_MENU; ::mode = "ut"; screen = "utslots"; shot("u00_slots");
    utNew(2, "TEST CLUB"); UT->coins = 4200; UT->inv = {0, 1, 3}; state = ST_MENU; ::mode = "ut"; screen = "main"; shot("u01_hub");
    mPadUsed = true; mFocus = "ut:roster"; shot("u01b_hub_focus"); mPadUsed = false;
    for (auto sc : {"utpacks", "utinv", "utroster", "utopp", "utcamp", "utcup"}) { screen = sc; shot(std::string("u_") + sc); }
    { screen = "utroster"; F(3); uiTap("ur:0"); F(3); mPadUsed = true; printf("card menu nav:"); for (int k = 0; k < 6; k++) { press(B_DOWN); F(2); printf(" %s", mFocus.c_str()); } printf("\n");
      press(B_UP); F(2); press(B_UP); F(2); printf("  up x2: %s\n", mFocus.c_str()); uiTap("um:x"); F(3);
      mFocus = "ur:0"; F(2); press(B_TRIANGLE); F(20); press(B_TRIANGLE); F(4); printf("triangle twice: menu %d focus %s ->", (int)utMenuOn(), mFocus.c_str()); for (int k = 0; k < 5; k++) { press(B_DOWN); F(2); printf(" %s", mFocus.c_str()); } printf("\n");
      uiTap("um:x"); F(3); mPadUsed = false; screen = "main"; }
    ::mode = "quick"; screen = "main"; shot("q01_quick"); screen = "name"; nameFor = "ut"; pname = "BEARS"; shot("q02_name");
    ::mode = "practice"; screen = "main"; shot("q03_practice");
    ::mode = "quick"; screen = "main"; startGame(); F(30); g_autoplay = true; for (int i = 0; i < 300; i++) { frameStep(false); plat_end_frame(); } g_autoplay = false;
    press(B_START); shot("g0_pause"); press(B_R); shot("g1_pause"); press(B_R); press(B_R); shot("g3_pause"); press(B_START); skQuit(); F(60); state = ST_MENU;
    ::mode = "pro"; screen = "proslots"; shot("p00_slots");
    proEnter(); proNew(1, "ALEX RYAN", 19, 1); CR->draftDone = true; CR->money = 40000; proSimGames(12); printf("after 12 sims: +/- %d coach %.1f line %d msg [%s]\n", CR->st.pm, CR->coach, CR->line, CR->coachMsg.c_str()); proSimGames(20); printf("texts %d unread %d\n", (int)CR->texts.size(), proUnreadTexts()); for (int i = 0; i + 1 < (int)CR->texts.size(); i++) proAnswerText(i, i % 3); { proSave(); size_t n0 = CR->texts.size(); double c0 = proTeamChem(); proLoadSlot(1); printf("reload: texts %d/%d unread %d chem %.2f/%.2f\n", (int)CR->texts.size(), (int)n0, proUnreadTexts(), proTeamChem(), c0); } proSave(); screen = "main"; aptReset(); F(40);
    press(B_START); shot("p01_phone"); mFocus = "app:3"; shot("p01b_phone_focus");
    for (int i = 0; i < 14; i++) { uiTap("app:" + istr(i)); shot("p_app" + istr(i)); uiTap("ph:close"); F(3); }
    CR->phase = "retired"; CR->retWhy = "age"; screen = "retired"; shot("p_retired");
    proDelete(1);
    return 0; }
  if (mode == "utperf") {   // chl_host utperf: what each Ultimate Franchise screen costs a frame
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(true); plat_end_frame(); } };
    { extern bool g_hostRaster; g_hostRaster = false; } utNew(2, "TEST CLUB"); UT->coins = 4200; { size_t n0 = UT->cards.size(); for (int i = 0; i < 30; i++) { UCard c; c.u = 1000 + i; c.p = UT->cards[(size_t)i % n0].p; c.r = i % 7; UT->cards.push_back(c); } }
    state = ST_MENU; ::mode = "ut";
    for (auto sc : {"main", "utroster", "utinv", "utpacks"}) { screen = sc; F(8); g_hostTris = g_hostGlyphs = g_hostCalls = 0; F(1);
      g_hostTris = g_hostGlyphs = g_hostCalls = 0; auto tcpu = [] { timespec q; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &q); return q.tv_sec * 1000.0 + q.tv_nsec / 1e6; }; int nf = 200; double t0 = tcpu(); for (int i = 0; i < nf; i++) frameStep(true); double ms = (tcpu() - t0) / nf;
      if (std::string(sc) == "utroster" && getenv("CHL_SHOT")) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot(getenv("CHL_SHOT")); }
      printf("%-10s per frame: tris %6ld glyphs %5ld calls %5ld  cache %zu  cpu %.2f ms\n", sc, g_hostTris / nf, g_hostGlyphs / nf, g_hostCalls / nf, ctx.cacheSize(), ms); }
    return 0; }
  if (mode == "gport") {   // chl_host gport OUT.ppm [pose turn]: the goalie as the menus draw him (a card portrait), full length
    int pose = argc > 3 ? atoi(argv[3]) : 0; float tn = argc > 4 ? (float)atof(argv[4]) : .3f;
    state = ST_MENU; ::mode = "quick"; screen = "blank";
    HeroSpec h; h.nm = "Card"; h.j = hex("#003e7e"); h.s = hex("#9cc3ff"); h.goalie = true;
    g_hostRaster = true; plat_begin_frame(0xff201208); ctx.fill("#1e293b"); ctx.fillRect(0, 0, W, H);
    model3D(W / 2, H * .97, H * .9, h, pose, tn); ctx.frame(); plat_end_frame(); host_shot(argv[2]); return 0; }
  if (mode == "glovezoom") {   // chl_host glovezoom OUT.ppm [dx dy turn]: the goalie's trapper, close up (menu portrait)
    double dx = argc > 3 ? atof(argv[3]) : 0, dy = argc > 4 ? atof(argv[4]) : 0; float tn = argc > 5 ? (float)atof(argv[5]) : .3f;
    state = ST_MENU; ::mode = "quick"; screen = "blank";
    HeroSpec h; h.nm = "Zoom"; h.j = hex("#c8102e"); h.s = hex("#111111"); h.goalie = true;
    g_hostRaster = true; plat_begin_frame(0xff201208); ctx.fill("#335"); ctx.fillRect(0, 0, W, H);
    model3D(W / 2 + dx * W, H * 3.4 + dy * H, H * 4.2, h, 0, tn); ctx.frame(); plat_end_frame(); host_shot(argv[2]); return 0; }
  if (mode == "hmsheet") {   // chl_host hmsheet DIR: all 60 Hockeymon cards (two sheets), the packs, and pack-value odds
    std::string dir = argc > 2 ? argv[2] : ".";
    for (int sh = 0; sh < 2; sh++) { g_hostRaster = true; plat_begin_frame(0xff201208); ctx.fill("#0b1220"); ctx.fillRect(0, 0, W, H);
      double cw = W / 10.0 - 6, ch = cw * 1.4;
      for (int i = 0; i < 30; i++) { int id = sh * 30 + i; hmDrawCard(3 + (i % 10) * (cw + 6), 4 + (i / 10) * (ch + 6), cw, ch, id, id % 11 == 5 ? 1 : id % 17 == 9 ? 2 : 0); }
      ctx.frame(); plat_end_frame(); host_shot((dir + "/hm" + std::to_string(sh) + ".ppm").c_str()); }
    { g_hostRaster = true; plat_begin_frame(0xff201208); ctx.fill("#0b1220"); ctx.fillRect(0, 0, W, H); for (int k = 0; k < 3; k++) hmDrawPack(40 + k * 300, 40, 220, 330, k);
      for (int i = 0; i < 6; i++) hmDrawMon(i * 9, 60 + i * 150, 460, 120); ctx.frame(); plat_end_frame(); host_shot((dir + "/hmpacks.ppm").c_str()); }
    for (int k = 0; k < 3; k++) { int N = 20000; double sum = 0; int be = 0, big = 0; for (int n = 0; n < N; n++) { int v = 0; for (auto &c : hmRoll(k)) v += hmValue(c.id, c.v); sum += v; if (v >= hmPack(k).price * 100) be++; if (v >= hmPack(k).price * 1000) big++; }
      printf("%-14s $%d: average %s (%.0f%%)  break even %.1f%%  10x %.2f%%\n", hmPack(k).n, hmPack(k).price, hmCash((int)(sum / N)).c_str(), sum / N / hmPack(k).price, 100.0 * be / N, 100.0 * big / N); }
    return 0; }
  if (mode == "hmshots") {   // chl_host hmshots DIR: Be a Pro's Hockeymon app (shop, the door, opening, collection, a card) and Pong on the console
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 99;
    uint32_t prs = 0; Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128;
    g_hostInput = [&](Pad &p, Touch &t) { p = pd; p.btn |= prs; prs = 0; t.n = 0; };
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(true); plat_end_frame(); } };
    auto shot = [&](const std::string &nm) { F(10); g_hostRaster = true; F(1); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %s\n", nm.c_str()); };
    state = ST_MENU; proEnter(); proNew(1, "ALEX RYAN", 19, 1); CR->draftDone = true; CR->money = 900; proSave(); screen = "main"; aptReset(); F(40);
    prs = B_START; F(3); uiTap("app:13"); shot("h0_shop");
    uiTap("hm:buy:0"); uiTap("hm:buy:0"); uiTap("hm:buy:1"); uiTap("hm:buy:2"); printf("money after buying %d, pending %d %d %d\n", CR->money, CR->hmPend[0], CR->hmPend[1], CR->hmPend[2]);
    uiTap("ph:close"); F(3); prs = B_START; F(3); proSimGames(1); printf("after a game: door %d %d %d arrived %d\n", CR->hmDoor[0], CR->hmDoor[1], CR->hmDoor[2], CR->hmArrived);
    screen = "main"; F(20); prs = B_START; F(3); uiTap("app:13"); shot("h1_door");
    uiTap("hm:open:2"); uiTap("hm:rev"); uiTap("hm:rev"); uiTap("hm:rev"); shot("h2_opening"); uiTap("hm:revall"); shot("h3_opened"); uiTap("hm:done");
    uiTap("hm:open:0"); uiTap("hm:revall"); uiTap("hm:done"); uiTap("hm:open:0"); uiTap("hm:revall"); uiTap("hm:done"); uiTap("hm:open:1"); uiTap("hm:revall"); uiTap("hm:done");
    uiTap("hm:tab:2"); shot("h4_collection"); printf("owned %d/60 value %s opened %d dups %s\n", proHmOwned(), hmCash(proHmValue()).c_str(), CR->hmOpened, hmCash(proHmDupValue()).c_str());
    { int id = -1; for (int i = 0; i < HM_N; i++) if (CR->hmCnt[i][0] + CR->hmCnt[i][1] + CR->hmCnt[i][2]) { id = i; break; } uiTap("hm:mon:" + istr(id)); shot("h5_card"); int m0 = CR->money; uiTap("hm:sell:" + istr(id) + ":" + istr(CR->hmCnt[id][0] ? 0 : 1)); printf("sold: money %d -> %d cents %d\n", m0, CR->money, CR->hmCents); uiTap("hm:back"); }
    uiTap("ph:close"); F(3); prs = B_START; F(3); screen = "main";
    HOME.sel[HS_CONSOLE] = 1; HOME.own[HS_CONSOLE] = 3; aptDirty(); F(20); aptView(4.4, 8.6, 3.14159, -.85); F(3); printf("look at console: %d (want %d)\n", aptLook(), APT_CONSOLE); shot("h6_console");
    prs = B_CROSS; F(2); pd.btn = B_UP; F(30); pd.btn = 0; F(60); shot("h7_pong"); prs = B_CIRCLE; F(3); printf("after O: look %d\n", aptLook());
    proDelete(1); return 0; }
  if (mode == "volslide") {   // chl_host volslide: the SFX / MUSIC sliders under the pad
    ::mode = "quick"; state = ST_MENU; screen = "settings"; setVolume(false, 50, false); setVolume(true, 50, false);
    uint32_t btn = 0, prs = 0; Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128;
    g_hostInput = [&](Pad &p, Touch &t) { p = pd; p.btn = btn | prs; prs = 0; t.n = 0; };
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(true); plat_end_frame(); usleep(33000); } };
    F(10); mPadUsed = true; mFocus = "set:sfx"; F(2);
    prs = B_RIGHT; F(1); F(5); printf("dpad tap right: sfx %d (want 51)\n", settings.sfxV);
    prs = 2; F(3); printf("R: sfx %d (want 61)\n", settings.sfxV); prs = 1; F(3); printf("L: sfx %d (want 51)\n", settings.sfxV);
    btn = B_LEFT; F(9); printf("held left .3s: sfx %d\n", settings.sfxV); F(15); printf("held left .8s: sfx %d\n", settings.sfxV); F(30); printf("held left 1.8s: sfx %d\n", settings.sfxV); btn = 0; F(3);
    printf("focus still %s\n", mFocus.c_str());
    mFocus = "set:music"; F(2); pd.lx = 250; F(2); pd.lx = 128; F(3); printf("stick nudge: music %d (want 51)\n", settings.musV);
    pd.lx = 250; F(45); pd.lx = 128; F(3); printf("stick held 1.5s: music %d  focus %s\n", settings.musV, mFocus.c_str());
    prs = B_CROSS; F(3); printf("X: music %d (muted)\n", settings.musV); prs = B_CROSS; F(3); printf("X again: music %d\n", settings.musV);
    prs = B_DOWN; F(3); printf("down: focus %s\n", mFocus.c_str());
    return 0; }
  if (mode == "proexit") {   // chl_host proexit: the phone's EXIT BE A PRO app lands on the main menu
    g_rng.s = 3; ::mode = "pro"; state = ST_MENU; proEnter(); proNew(1, "EXIT TEST", 9, 1); CR->draftDone = true; proSave(); screen = "main";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(true); plat_end_frame(); } }; F(60);
    printf("before: mode %s screen %s world %d\n", ::mode.c_str(), screen.c_str(), (int)proAptWorld());
    uiTap("app:15"); F(90); printf("after: mode %s screen %s state %d world %d apt %d\n", ::mode.c_str(), screen.c_str(), (int)state, (int)proAptWorld(), (int)aptReady());
    proDelete(1); return 0; }
  extern const char *PK_N3x(int k);
  if (mode == "drills") {   // chl_host drills DIR: the new practice drills, played with the pad - the menu, and a picture of each
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 3;
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    auto SH = [&](const std::string &nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; long fr = 0; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    for (int i = 0; i < 40; i++) { frameStep(true); plat_end_frame(); } state = ST_MENU; ::mode = "practice"; ::screen = "main"; pracKind = 3; for (int i = 0; i < 20; i++) { frameStep(true); plat_end_frame(); } printf("menu %s %s %d\n", ::mode.c_str(), ::screen.c_str(), (int)state); SH("menu");
    auto stick = [&](double wx, double wy, int &sx, int &sy) { double m = hyp(wx, wy); if (m < 1e-6) { sx = sy = 128; return; } wx /= m; wy /= m; sx = (int)(128 + wy * 127); sy = (int)(128 - wx * 127); };
    int k0 = argc > 3 ? atoi(argv[3]) : 3, k1 = argc > 4 ? atoi(argv[4]) : 9;
    for (int k = k0; k < k1; k++) {
      pracKind = k; pracOv = 70; startGame(); for (int i = 0; i < 3000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
      Skater *u = SK->user; Puck &P = SK->puck; std::string last;
      for (int f = 0; f < 2400 && SK; f++) { fr++; pd.btn = 0; pd.rx = pd.ry = 128; pd.lx = pd.ly = 128;
        Skater *b = SK->T[1].on.empty() ? nullptr : SK->T[1].on[0];
        if (k == 3 && b) { stick(b->x - u->x - std::cos(0.0) * 4.6, b->y - u->y, pd.lx, pd.ly); if (hyp(b->x - u->x, b->y - u->y) < 6) { pd.btn = B_R; pd.rx = (fr / 5) % 2 ? 250 : 5; } }
        if (k == 4) { stick(1, 0, pd.lx, pd.ly); int q = (int)(fr % 14); if (q < 6) pd.rx = q < 3 ? 0 : 255; }
        if (k == 5 && b) { stick(b->x - u->x, b->y - u->y, pd.lx, pd.ly); int q = (int)(fr % 40); if (hyp(b->x - u->x, b->y - u->y) < 9) pd.ry = q < 30 ? 255 : q < 33 ? 0 : 128; }
        if (k == 6) { double ax = attackX(0); if (u->x < ax - 26) stick(1, 0, pd.lx, pd.ly); int q = (int)(fr % 90); if (q < 6) pd.rx = q < 3 ? 0 : 255; else if (q > 20 && q < 30) pd.ry = 0; }
        if (k == 7) { int q = (int)(fr % 70); if (q < 6) pd.ry = q < 3 ? 0 : 255; }
        if (k == 8 && b) { pd.btn = B_L; stick(b->x - u->x, b->y - u->y, pd.lx, pd.ly); if (hyp(b->x - u->x, b->y - u->y) < 7) { pd.btn |= B_R; pd.rx = (fr / 5) % 2 ? 250 : 5; } }
        F(1); if (SK && SK->banner.t > 0 && SK->banner.txt != last) { last = SK->banner.txt; printf("  [%s] %s\n", PK_N3x(k), last.c_str()); }
        if (k == 6 && f % 90 == 45 && SK) printf("    f%d x%.0f y%.0f own=%d shots=%d gx=%.1f bite=%d ph=%d\n", f, u->x, u->y, P.owner == u, SK->me.shots, SK->T[1].g.x, (int)SK->T[1].g.hasBite, (int)SK->phase);
        if (f == 120) SH("drill" + istr(k)); }
      skQuit(); }
    return 0; }
  extern long g_host3d;
  if (mode == "perf") {   // chl_host perf [N]: CPU time per frame (simulation + building the 3D scene, no rasterising) over N autoplayed games, by situation
    int n = argc > 2 ? atoi(argv[2]) : 2; g_rng.s = 5; ::mode = "quick"; g_autoplay = true; g_hostRaster = false; long tri0 = g_host3d, drawn = 0;
    struct St { double sum = 0, mx = 0; long n = 0; std::vector<double> v; } st[5]; const char *nm[5] = {"in play", "goal / celebration", "faceoffs, stoppages", "crowd at the net (6+ within 15 ft)", "sim only (no draw), in play"};
    auto now_ms = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    long cap = argc > 3 ? atol(argv[3]) : 6000;
    for (int gi = 0; gi < n; gi++) { startGame(); long fr = 0;
      while (state == ST_PLAY && SK && fr++ < cap) {
        int k = SK->phase == PH_PLAY ? 0 : SK->phase == PH_GOAL ? 1 : 2;
        if (k == 0) { int c = 0; for (int t = 0; t < 2; t++) { double gx = defendX(t); for (int u = 0; u < 2; u++) for (Skater *q : SK->T[u].on) if (hyp(q->x - gx, q->y - RK.cy) < 15) c++; if (c >= 6) k = 3; } }
        static long fc = 0; bool drawIt = (++fc % 4) != 3; long tb = g_host3d; double t0 = now_ms(); frameStep(drawIt); plat_end_frame(); double dtm = now_ms() - t0; drawn += drawIt; if (dtm > 2.5) printf("  spike %.1f ms  frame %ld phase %d banner '%s' replay %d\n", dtm, fr, (int)SK->phase, SK ? SK->banner.txt.c_str() : "", 0);
        int kk = drawIt ? k : 4; if (!drawIt && k != 0) continue; St &S = st[kk]; S.sum += dtm; S.n++; S.mx = std::max(S.mx, dtm); S.v.push_back(dtm); } }
    { extern long g_clSleep[4]; printf("cloth: %ld calls, %ld not ready, %ld moved, %ld settling\n", g_clSleep[0], g_clSleep[1], g_clSleep[2], g_clSleep[3]); extern double g_clDbg[3]; printf("  moved: shape %.0f fast %.0f turn %.0f\n", g_clDbg[0], g_clDbg[1], g_clDbg[2]); extern double g_clMs; printf("  cloth time %.3f ms per drawn frame\n", drawn ? g_clMs / drawn : 0.0);
      extern double g_skMs, g_skSimMs; extern long g_skSims, g_skCalls; printf("  skater jerseys: %.3f ms per drawn frame (stepping the cloth %.3f ms), %.1f jerseys and %.2f cloth steps per drawn frame\n", drawn ? g_skMs / drawn : 0.0, drawn ? g_skSimMs / drawn : 0.0, drawn ? (double)g_skCalls / drawn : 0.0, drawn ? (double)g_skSims / drawn : 0.0); }
    printf("3D triangles per drawn frame: %ld\n", drawn ? (long)((g_host3d - tri0) / drawn) : 0L);
    for (int k = 0; k < 5; k++) { St &S = st[k]; if (!S.n) continue; std::sort(S.v.begin(), S.v.end()); printf("%-38s %6ld frames  avg %.3f ms  p99 %.3f ms  max %.3f ms\n", nm[k], S.n, S.sum / S.n, S.v[(size_t)(S.v.size() * .99)], S.mx); }
    return 0; }
  if (mode == "gi") {   // chl_host gi: goalie interference and the coach's challenge - a man on the goalie / in his crease / clean, goals scored
    g_rng.s = 17; ::mode = "quick"; g_rOff = false; g_rIce = false; auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    const char *nm[3] = {"bumping the goalie", "standing in his crease", "clean (nobody near him)"};
    for (int sc = 0; sc < 3; sc++) { int goals = 0, chal = 0, over = 0, stands = 0, pens = 0, n = 0;
      for (int k = 0; k < 14; k++) {
        g_autoplay = true; startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_PLAY; i++) F(1);
        Goalie &g = SK->T[1].g; double gx = defendX(1), d = tdir(1);
        Skater *cr = SK->T[0].on[1], *sh = SK->T[0].on[0]; for (Skater *q : SK->T[1].on) { q->x = RK.L * .45; q->y = 5; }
        for (int f = 0; f < 40; f++) {   // hold the crasher where the scenario wants him, the goalie set
          g.x = gx + d * 1.2; g.y = RK.cy + 1.6; SK->phase = PH_PLAY; SK->clock = 600;
          if (sc == 0) { cr->x = g.x + d * 1.8; cr->y = g.y + .6; } else if (sc == 1) { cr->x = gx + d * 2.8; cr->y = RK.cy + 2.6; } else { cr->x = gx + d * 30; cr->y = RK.cy + 20; }
          cr->vx = cr->vy = 0; cr->stun = 0; F(1); }
        int s0 = SK->T[0].score, p0 = SK->T[1].pen; Puck &P = SK->puck; P.owner = nullptr; P.x = gx + d * 6; P.y = RK.cy - 3.55; P.bz = 2.55; P.bvz = 0; P.vx = -d * 80; P.vy = 0; P.hasShot = true; P.shot = Shot(); P.shot.team = 0; P.shot.by = sh; P.shot.spd = 80; P.last = sh;
        for (int i = 0; i < 8 && SK->phase == PH_PLAY; i++) { if (sc == 0) { cr->x = g.x + d * 1.8; cr->y = g.y + .6; } F(1); }   // (top corner, away from him)
        if (SK->phase != PH_GOAL && SK->T[0].score == s0 && !SK->rev.on) { skQuit(); continue; }
        n++; bool rv = SK->rev.on; chal += rv; bool ov = SK->rev.over;
        for (int i = 0; i < 1500 && SK && (SK->phase == PH_GOAL || SK->phase == PH_STOP); i++) F(1);
        bool counted = SK->T[0].score > s0; goals += counted; if (rv && !counted) over++; if (rv && counted) stands++; pens += SK->T[1].pen > p0;
        (void)ov; skQuit(); }
      printf("%-26s %2d goals scored: %2d challenged, %2d overturned (NO GOAL), %2d stood (minor to the challengers %d), %2d on the board\n", nm[sc], n, chal, over, stands, pens, goals); }
    return 0; }
  if (mode == "tablelook") {   // chl_host tablelook: in build mode, standing round the coffee table looking down at it - what does it pick?
    g_rng.s = 99; ::mode = "pro"; state = ST_MENU; proEnter(); proNew(1, "ALEX RYAN", 19, 1); CR->draftDone = true; screen = "main"; aptReset();
    auto F = [](int n, bool d = true) { for (int i = 0; i < n; i++) { frameStep(d); plat_end_frame(); } }; F(30); aptBuild = true;
    for (int lv = 0; lv < 3; lv++) { HOME.lvlOwn = 7; HOME.lvl = lv; aptDirty(); F(3); printf("apartment level %d:\n", lv);
    if (argc > 2) { aptView(3.0, 7.0, 0, -.45); F(3); g_hostRaster = true; F(1); g_hostRaster = false; host_shot((std::string(argv[2]) + "/lv" + istr(lv) + ".ppm").c_str()); }
    struct V { double x, y, a, p; const char *nm; } vs[] = {{7.7, 10.2, -1.57, -.75, "couch side, looking down"}, {7.7, 10.2, -1.57, -.5, "couch side, looking a bit down"}, {10.6, 7.0, 3.14, -.7, "end, looking down"},
      {7.7, 3.6, 1.57, -.7, "TV side, looking down"}, {7.7, 9.3, -1.57, -1.0, "right over it, looking straight down"},
      {7.7, 13.0, -1.57, -.55, "from across the room (6 ft back)"}, {2.0, 7.0, 0, -.5, "from the TV wall (5.7 ft back)"}, {3.0, 7.0, 0, -.3, "TV side, looking past it at the couch"}};
    for (auto &v : vs) { aptView(v.x, v.y, v.a, v.p); F(2); int id = aptLook(); printf("%-38s -> %d (%s)\n", v.nm, id, id >= APT_SLOT + HS_FLOOR && id < APT_SLOT + HS_FLOOR + HOME_NR ? "a FLOOR" : id == APT_SLOT + HS_TABLE ? "THE TABLE" : id == APT_SLOT + HS_COUCH ? "the couch" : "other"); } }
    // aiming at the table from all round the room (where you can stand), 3 to 8 ft back
    { int ok = 0, n = 0, fl = 0; for (double r = 3; r <= 8; r += 1) for (int k = 0; k < 16; k++) { double a = k * PI / 8, x = 7.7 + std::cos(a) * (r + 1.2), y = 7.0 + std::sin(a) * (r + 1.2);
        aptView(x, y, 0, 0); F(1); double ex = 0, ey = 0; aptEye(ex, ey); double dx = 7.7 - ex, dy = 7.0 - ey, dh = hyp(dx, dy); if (dh < 1.5) continue;
        aptView(ex, ey, std::atan2(dy, dx), std::atan2(1.4 - 5.4, dh)); F(1); int id = aptLook(); n++; ok += id == APT_SLOT + HS_TABLE; fl += id >= APT_SLOT + HS_FLOOR && id < APT_SLOT + HS_FLOOR + HOME_NR; if (id != APT_SLOT + HS_TABLE && r < 9) printf("    from %.1f,%.1f (%.1f ft): id %d (slot %d)\n", ex, ey, dh, id, id - APT_SLOT); }
      printf("  aiming at the table from %d spots round the room: the table %d, a floor %d, other %d\n", n, ok, fl, n - ok - fl); }
    { aptView(5.6, 7.0, 0, std::atan2(1.6 - 5.4, 6.2)); F(1); int id = aptLook(); printf("  across the table at the couch (from the table's TV-side edge): %s\n", id == APT_SLOT + HS_COUCH ? "the couch" : id == APT_SLOT + HS_TABLE ? "THE TABLE (stealing it)" : "other"); }
    proDelete(1); return 0; }
  if (mode == "tables") {   // chl_host tables DIR: the four coffee tables, bought and in place (and the junk on top of the old one)
    std::string dir = argv[2]; g_rng.s = 99; ::mode = "pro"; state = ST_MENU; proEnter(); proNew(1, "ALEX RYAN", 19, 1); CR->draftDone = true; CR->money = 900000; screen = "main"; aptReset();
    for (int i = 0; i < APT_NHD; i++) aptDoor(i);
    auto F = [](int n, bool d = true) { for (int i = 0; i < n; i++) { frameStep(d); plat_end_frame(); } }; F(60);
    for (int v = 0; v < 4; v++) { int r = v ? homeBuy(HS_TABLE, v) : 0; if (v == 1) HOME.junk |= 8; F(5); aptView(12.5, 3.5, 2.55, -.55); F(3); g_hostRaster = true; F(1); g_hostRaster = false; host_shot((dir + "/t" + istr(v) + ".ppm").c_str());
      printf("table %d: %s  buy %d  sel %d  money %d\n", v, HSLOT[HS_TABLE].o[(size_t)v].n, r, HOME.sel[HS_TABLE], CR->money); }
    proSave(); HOME = Home(); proLoadSlot(1); printf("after save/load: table %d\n", HOME.sel[HS_TABLE]); proDelete(1); return 0; }
  if (mode == "aptv") {   // chl_host aptv DIR LVL ALL "x y yaw pitch name" ...: quick views of an apartment (ALL 1: every upgrade at its best)
    std::string dir = argv[2]; g_rng.s = 99; ::mode = "pro"; state = ST_MENU; proEnter(); proNew(1, "ALEX RYAN", 19, 1); CR->draftDone = true; CR->money = 900000; screen = "main"; aptReset();
    int lvl = atoi(argv[3]); for (int l = 1; l <= lvl; l++) homeMove(l); if (atoi(argv[4])) { for (int sl = 0; sl < HOME_NS; sl++) { if (sl >= HS_PAINT && sl < HS_PAINT + HOME_NR) continue; homeBuy(sl, (int)HSLOT[sl].o.size() - 1); } for (int sl = HS_PAINT; sl < HS_PAINT + HOME_NR; sl++) homeBuy(sl, 1); for (int b = 0; b < APT_NJUNK; b++) aptThrow(b); }
    for (int i = 0; i < APT_NHD; i++) aptDoor(i);
    auto F = [](int n, bool d = true) { for (int i = 0; i < n; i++) { frameStep(d); plat_end_frame(); } }; F(60);
    for (int a = 5; a < argc; a++) { double x, y, yaw, pit; char nm[64]; if (sscanf(argv[a], "%lf %lf %lf %lf %63s", &x, &y, &yaw, &pit, nm) != 5) continue; aptView(x, y, yaw, pit); F(3); g_hostRaster = true; F(1); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); }
    printf("lvl %d tris %d\n", HOME.lvl, aptTris()); proDelete(1); return 0; }
  if (mode == "apt") {   // chl_host apt DIR: the apartment hub - views, build mode, the phone and its apps, the stores, the door, calls, the post-game
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 99; ::mode = "pro"; state = ST_MENU; proEnter();
    proNew(1, "ALEX RYAN", 19, 1); CR->draftDone = true; CR->money = 40000; proSave(); screen = "main"; aptReset();
    uint32_t btn = 0, prs = 0; Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128;
    g_hostInput = [&](Pad &p, Touch &t) { p = pd; p.btn = btn | prs; prs = 0; t.n = 0; };
    auto F = [](int n, bool d = true) { for (int i = 0; i < n; i++) { frameStep(d); plat_end_frame(); } };
    auto shot = [&](const std::string &nm) { F(14); g_hostRaster = true; F(1); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %-26s screen %-8s look %d\n", nm.c_str(), screen.c_str(), aptLook()); };
    auto press = [&](uint32_t b) { prs = b; F(2); };
    auto V = [&](double x, double y, double yaw, double pit, const char *nm) { aptView(x, y, yaw, pit); shot(nm); };
    F(40); printf("loaded: screen %s ready %d tris %d\n", screen.c_str(), (int)aptReady(), aptTris());
    V(3.5, 2.6, .85, -.05, "a00_spawn"); V(13.5, 12.0, -2.4, -.12, "a01_living"); V(16.0, 3.0, 0.0, -.1, "a03_kitchen"); V(10.0, 20.0, 2.6, -.2, "a06_bedroom"); V(24.0, 19.0, .4, -.15, "a07_office");
    V(3.5, 5.5, -1.5708, -.12, "a09_jersey"); V(17.0, 20.0, 3.14159, -.05, "a05_hall_door");
    // build mode: the couch store, then walls (drywall -> paint) and floors in a couple of rooms, the counter
    aptView(6.5, 7.0, 0, -.25); press(B_LEFT); F(4); shot("a10_build_couch"); press(B_CROSS); shot("a11_store_couch"); uiTap("hb:0:2"); uiTap("hcol:2"); shot("a11b_pick_couch"); uiTap("hpick:ok"); printf("couch sel %d col %d\n", HOME.sel[0], HOME.col[0]); uiTap("ph:close"); F(4);
    aptView(6.0, 4.0, -1.5708, 0); F(2); printf("wall look %d (drywall living = %d)\n", aptLook(), APT_SLOT + HS_WALL); press(B_CROSS); shot("a12_store_drywall"); uiTap("hb:" + istr(HS_WALL) + ":1"); uiTap("ph:close"); F(4);
    printf("wall look now %d (paint living = %d)\n", aptLook(), APT_SLOT + HS_PAINT); press(B_CROSS); shot("a13_store_paint"); uiTap("hb:" + istr(HS_PAINT) + ":2"); uiTap("hcol:9"); shot("a13b_pick_paint"); uiTap("hpick:ok"); uiTap("ph:close"); F(4);
    aptView(9, 7, 3.14159, -.7); F(2); printf("floor look %d\n", aptLook()); uiTap("hb:" + istr(HS_FLOOR) + ":2"); uiTap("hcol:1"); uiTap("hpick:ok"); homeBuy(HS_TV, 3); homeBuy(HS_ENT, 3);
    homeBuy(HS_WALL + 1, 1); homeBuy(HS_PAINT + 1, 1); homeBuy(HS_FLOOR + 1, 3);
    V(13.5, 12.0, -2.4, -.12, "a14_living_upgraded"); V(16.0, 3.0, 0.0, -.1, "a15_kitchen_upgraded");
    aptView(29.0, 5.0, 0, -.35); F(2); printf("counter look %d\n", aptLook()); press(B_CROSS); for (int i : {2, 3, 6, 7, 0}) { uiTap("hc:" + istr(i)); uiTap("hcol:" + istr(i % 5)); uiTap("hpick:ok"); } shot("a16_store_counter"); uiTap("ph:close"); F(4);
    V(29.5, 5.5, 0.15, -.3, "a17_counter_items"); press(B_LEFT);
    // junk: the laundry (with its confirm)
    aptView(16.5, 5.0, 2.23, -1.0); F(2); printf("junk look %d\n", aptLook()); press(B_CROSS); F(4); uiTap("mdl:yes"); F(4); printf("junk bits %d\n", HOME.junk);
    // the computer: move to the corner unit, put in a recliner and an island
    aptView(29.0, 21.0, 1.35, -.25); F(2); printf("pc look %d\n", aptLook()); press(B_CROSS); shot("a20_computer"); uiTap("pc:1"); F(40);
    printf("moved: lvl %d money %d ready %d tris %d | kept: couch %d/%d floor %d/%d paint %d/%d junk %d counter %d %d\n", HOME.lvl, CR->money, (int)aptReady(), aptTris(), HOME.sel[0], HOME.col[0], HOME.sel[HS_FLOOR], HOME.col[HS_FLOOR], HOME.sel[HS_PAINT], HOME.col[HS_PAINT], HOME.junk, HOME.ctr[0], HOME.ctr[1]);
    homeBuy(HS_RECL, 2); homeBuy(HS_ISLE, 2); V(15.5, 3.0, 2.3, -.15, "a21_corner_living"); V(22.0, 2.0, .5, -.25, "a22_corner_kitchen"); V(10.0, 24.0, 2.6, -.2, "a23_corner_bedroom");
    printf("home bonus: fstam %.2f pass %.2f edge %.2f sacc %.2f  (gearPts fstam %.2f)\n", homePts("fstam"), homePts("pass"), homePts("edge"), homePts("sacc"), gearPts("fstam"));
    // the bathroom, the office chair, the radio
    V(17.0, 22.0, 1.5708, -.1, "a24_corner_bath_door"); aptDoor(2); F(40); V(17.0, 21.5, 1.5708, -.25, "a25_corner_bath"); V(18.6, 26.2, -2.6, -.3, "a26_bath_inside");
    V(37.0, 25.5, 1.2, -.3, "a27_office_chair");
    aptView(3.0, 4.0, -2.2, -.3); F(2); printf("radio look %d (want %d)\n", aptLook(), APT_RADIO); { MusNow m0 = mus_now(); press(B_CROSS); F(4); printf("radio: music %d idx %d -> %d\n", (int)settings.music, m0.idx, mus_now().idx); } shot("a28_radio");
    aptView(5.7, 2.6, -1.5708, -.25); F(2); printf("switch look %d (want %d)\n", aptLook(), APT_LIGHT); press(B_CROSS); F(3); printf("living lights on %d\n", (int)aptLightOn(0)); V(9.0, 9.0, -2.0, -.1, "a29_lights_off"); press(B_CROSS); F(2); aptLight(0); F(2);
    // the penthouse: everything in it
    CR->money += 300000; aptView(37.0, 25.5, 1.3, -.25); F(2); printf("pc look %d\n", aptLook()); press(B_CROSS); shot("a30_computer3"); uiTap("pc:2"); F(40);
    printf("penthouse: lvl %d money %d ready %d tris %d | kept: couch %d/%d floor %d/%d paint %d/%d recl %d isle %d\n", HOME.lvl, CR->money, (int)aptReady(), aptTris(), HOME.sel[0], HOME.col[0], HOME.sel[HS_FLOOR], HOME.col[HS_FLOOR], HOME.sel[HS_PAINT], HOME.col[HS_PAINT], HOME.sel[HS_RECL], HOME.sel[HS_ISLE]);
    for (int sl : {HS_ISLE, HS_BAR, HS_GAME, HS_CAVE, HS_BED, HS_RECL, HS_COUCH}) homeBuy(sl, 3);
    V(20.0, 2.0, .35, -.2, "a31_pent_kitchen"); V(46.0, 20.0, -.9, -.15, "a32_cave_bar"); V(46.0, 9.0, 1.2, -.2, "a33_cave_pool"); V(51.0, 10.5, 1.5708, -.05, "a34_cave_seats");
    V(51.0, 12.0, -1.5708, .15, "a35_cave_banner"); V(9.0, 22.5, 2.3, -.3, "a36_pent_bed"); aptDoor(2); F(40); V(17.0, 27.5, 1.5708, -.3, "a37_pent_bath");
    homeBuy(HS_BAR, 2); homeBuy(HS_GAME, 2); homeBuy(HS_CAVE, 1); V(46.0, 20.0, -.9, -.15, "a38_cave_v2"); homeBuy(HS_GAME, 1); homeBuy(HS_CAVE, 2); V(46.0, 9.0, 1.2, -.2, "a39_cave_v2b");
    for (int sl : {HS_BAR, HS_GAME, HS_CAVE}) homeBuy(sl, 3);
    // walk: through the office into the cave (collision sanity)
    aptView(30.0, 20.0, 0, 0); for (int i = 0; i < 200; i++) { pd.ly = 0; F(1); } pd.ly = 128; { double x, y; aptPos(x, y); printf("walked to %.1f %.1f (cave starts at 44)\n", x, y); }
    // the phone: every app
    aptReset(); F(4); press(B_START); F(20); shot("b00_phone");
    for (int i = 0; i < 14; i++) { uiTap("app:" + istr(i)); shot("b1" + std::string(i < 10 ? "0" : "") + istr(i) + "_app"); press(B_CIRCLE); F(4); if (screen != "main") printf("  app %d: O left screen %s\n", i, screen.c_str()); }
    press(B_START); F(4); printf("phone closed: world %d\n", (int)proAptWorld());
    // an incoming call (contract talks)
    CR->need = true; F(10); shot("b20_call"); press(B_CROSS); F(6); shot("b21_call_answered"); printf("after answering: screen %s\n", screen.c_str()); CR->need = false; press(B_START); F(4);
    // the door: play a game, then the post-game screens and the couch
    aptView(3.5, 3.4, -1.5708, -.1); F(2); press(B_CROSS); shot("b30_door"); press(B_CIRCLE); F(4); printf("after O at the door: world %d\n", (int)proAptWorld());
    startGame(); printf("game started: apartment ready %d\n", (int)aptReady());
    g_autoplay = true; double t0 = plat_now_ms(); int fr = 0; while (state == ST_PLAY && fr < 60000) { frameStep(false); plat_end_frame(); fr++; } g_autoplay = false; (void)t0;
    printf("game over after %d frames: state %d screen %s  score %d-%d  you %dG %dA %d shots %d pass %d blk %.0fs toi\n", fr, (int)state, screen.c_str(), rs.hs, rs.as, rs.f.g, rs.f.a, rs.f.shots, rs.f.pass, rs.f.blk, rs.f.toi);
    printf("by period: %d %d %d %d | %d %d %d %d  shots %d %d %d | %d %d %d\n", rs.pg[0][0], rs.pg[0][1], rs.pg[0][2], rs.pg[0][3], rs.pg[1][0], rs.pg[1][1], rs.pg[1][2], rs.pg[1][3], rs.ps[0][0], rs.ps[0][1], rs.ps[0][2], rs.ps[1][0], rs.ps[1][1], rs.ps[1][2]);
    CR->cOffer = 1; CR->coachMsg = "You're winning draws. Want to take the middle?"; shot("c00_result"); uiTap("pres:next"); F(30); shot("c01_skills"); uiTap("pres:next"); F(45); shot("c01b_goals"); uiTap("pres:next"); F(60); shot("c02_couch"); printf("sitting %d\n", (int)aptSitting()); press(B_CROSS); F(10); printf("stood: sitting %d world %d\n", (int)aptSitting(), (int)proAptWorld());
    printf("season: gp %d g %d a %d sh %d pass %d blk %d toi %.1f  | yearly goals %d\n", CR->st.gp, CR->st.g, CR->st.a, CR->st.sh, CR->st.pass, CR->st.blk, CR->st.toi, (int)CR->yr.goals.size());
    proDelete(1); return 0; }
  if (mode == "skate4") {   // chl_host skate4: four live Be a Pro games (CPU-played) - how fast do skating / edges / the coach move
    g_rng.s = 77; ::mode = "pro"; proNew(1, "SKATE TEST", 9, 1, getenv("CHL_POS") ? getenv("CHL_POS")[0] : (char)67); CR->draftDone = true; if (getenv("CHL_LINE")) CR->line = atoi(getenv("CHL_LINE")); int ng = argc > 2 ? atoi(argv[2]) : 4;
    for (int gi = 0; gi < ng; gi++) { while (offDay()) proSkipDay(); startGame(); g_autoplay = true; int fr = 0; while (state == ST_PLAY && fr < 60000) { frameStep(false); plat_end_frame(); fr++; }
      g_autoplay = false; if (getenv("CHL_LINE")) CR->line = atoi(getenv("CHL_LINE")); uiTap("pres:skip"); for (int i = 0; i < 5; i++) { frameStep(false); plat_end_frame(); }
      printf("game %d: skate %d (%.2f) edge %d  toi %.0fs  coach %.1f line %d  pm %d ozt %.0f tk %d fo %d/%d\n", gi + 1, (int)g_stats("skate").i(), CR->sxp["skate"], (int)g_stats("edge").i(), rs.f.toi, CR->coach, CR->line + 1, rs.f.pm, rs.f.ozt, rs.f.tk, rs.f.fow, rs.f.fot);
      state = ST_MENU; screen = "main"; }
    proDelete(1); return 0; }
  if (mode == "shotanim") {   // chl_host shotanim DIR: wind-ups and follow-throughs - wrist, slap, backhand (CHL_CAMNEAR for a close camera)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 9; ::mode = "quick";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    auto SH = [&](const std::string &nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    const char *nm[3] = {"wrist", "slap", "back"};
    for (int k = 0; k < 3; k++) {
      for (Skater *q : SK->T[1].on) { q->x = RK.L * .3; q->y = 5; } Skater *u = SK->user; u->x = attackX(0) - 34; u->y = RK.cy + (k == 2 ? (u->sh == 'R' ? -6.0 : 6.0) : 0); u->vx = u->vy = 0; u->ang = 0;
      SK->puck.owner = u; SK->rs = decltype(SK->rs)(); SK->rsCtrT = SK->gt; u->gotT = SK->gt - 5; SK->phase = PH_PLAY; F(6);
      int fr = 0; auto snap = [&] { SH(std::string("s_") + nm[k] + "_" + (fr < 10 ? "0" : "") + istr(fr)); fr++; };
      if (k == 1) { pd.ry = 255; for (int i = 0; i < 18; i++) { F(1); if (i % 2) snap(); } }
      else { pd.ry = 0; pd.rx = k == 2 ? (u->sh == 'R' ? 255 : 0) : 128; for (int i = 0; i < 12; i++) { F(1); if (i % 2) snap(); } }
      pd.ry = 128; pd.rx = 128; for (int i = 0; i < 26; i++) { F(1); if (i % 2 == 0) snap(); }
      printf("%s: shot %d kind %d frames %d\n", nm[k], (int)SK->puck.hasShot, (int)SK->puck.shot.kind, fr);
      for (int i = 0; i < 2000 && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0; }
    skQuit(); return 0; }
  if (mode == "hitaudit") {   // chl_host hitaudit DIR: the goalie's drawn body vs the body the puck is tested against, pixel by pixel, from the shooter's eye
    // (straight on from far out with a long lens - nearly the puck's own straight path. Green: both; red: drawn but the puck
    // would go through; blue: the puck would hit something you can't see)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 3; ::mode = "quick";
    extern bool g_hideGoalies, g_gaitFreeze, g_noUpdate; extern void sk3Ray(double, double, double *, double *);
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    g_autoplay = true; startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_PLAY; i++) F(1);
    struct PoseT { const char *nm; Pose p; double side; double vx, vy; int push; };
    std::vector<PoseT> poses = {{"stance", GP_NONE, 1, 0, 0, 0}, {"butterfly", GP_LO, 1, 0, 0, 0}, {"glove_high", GP_HI, 1, 0, 0, 0}, {"blocker_high", GP_HI, -1, 0, 0, 0},
      {"kick", GP_KICK, 1, 0, 0, 0}, {"dive", GP_DIVE, 1, 0, 0, 0}, {"body", GP_BODY, 1, 0, 0, 0}, {"shuffle_push", GP_NONE, 1, 0, 6, 1}, {"skating", GP_NONE, 1, -20, 2, 0}};
    Goalie &g = SK->T[1].g; double tot = 0;
    for (auto &po : poses) {
      for (Skater *q : skAll()) { q->x = RK.L * .5; q->y = 3; q->vx = q->vy = 0; } SK->ref.x = RK.L * .5; SK->ref.y = RK.Wd - 3; SK->puck.owner = nullptr; SK->puck.x = RK.L * .5; SK->puck.y = 4; SK->puck.vx = SK->puck.vy = 0;
      SK->phase = PH_PLAY; g.hasAn = false; g.hasRq = false; g.hasBite = false; g.pushT = 0; g.x = defendX(1) - 2.5; g.y = RK.cy; g.face = 0; g.gYaw = 0; g.gvx = g.gvy = 0; g.hugK = 0; g.slideK = 0;
      g_gaitFreeze = false; F(3);
      if (po.p != GP_NONE) { skGoalieAnimStart(g, po.p, po.side, 2); F(po.p == GP_DIVE ? 7 : 9); }
      g_gaitFreeze = true; g.gvx = po.vx; g.gvy = po.vy; g.gPh = PI / 2; if (po.push) g.pushT = 1; if (po.vx) g.gYaw = 0;
      SK->phase = PH_STOP; SK->stopT = 99;
      setenv("CHL_CAMG", "1,-160,0,1.9,1.9", 1); setenv("CHL_ZOOM", "13", 1);
      for (Skater *q : skAll()) { q->x = RK.L * .5; q->y = 3; } SK->ref.x = RK.L * .5; SK->ref.y = RK.Wd - 3;
      frameStep(true); plat_end_frame(); g_noUpdate = true;   // (the camera moves in; then nothing moves while we look)
      g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/a_" + po.nm + ".ppm").c_str());
      g_hideGoalies = true; g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; g_hideGoalies = false; host_shot((dir + "/b_" + po.nm + ".ppm").c_str());
      g_noUpdate = false;
      // the physics, along each pixel's line of sight
      FILE *f = fopen((dir + "/c_" + po.nm + ".txt").c_str(), "w"); int Wd = (int)W, Ht = (int)H;
      for (int py = 0; py < Ht; py += 2) for (int px = 0; px < Wd; px += 2) { double o[3], d[3]; sk3Ray(px + .5, py + .5, o, d);
          double t0 = (g.x - 7 - o[0]) / d[0], t1 = (g.x + 6 - o[0]) / d[0]; bool hit = false;
          bool ice = o[2] + d[2] * ((g.x - o[0]) / d[0]) < 0;   // (looking at the ice under him: his reflection / shadow, not him)
          int part = -1; for (double t = t0; t < t1 && !hit; t += .04) { double x = o[0] + d[0] * t, y = o[1] + d[1] * t, z = o[2] + d[2] * t; if (z < 0) break; part = skGoalieTouch(g, x, y, z / 1.7, 0, nullptr, nullptr); hit = part >= 0; }
          if (hit) fprintf(f, "%d %d %d\n", px, py, part); else if (ice) fprintf(f, "%d %d i\n", px, py); }
      fclose(f); unsetenv("CHL_CAMG"); unsetenv("CHL_ZOOM"); g_gaitFreeze = false; tot++; printf("pose %s done\n", po.nm); }
    skQuit(); return 0; }
  if (mode == "celeb") {   // chl_host celeb DIR: a goal and the celebration (sticks up, the pile at the boards); then fakes vs goalies' reflexes (the push)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 11; ::mode = "quick";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    auto SH = [&](const std::string &nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    if (argc > 3) { Puck &P = SK->puck; SK->T[1].g.out = true; Skater *sc = SK->T[0].on[0];
      for (size_t i = 0; i < SK->T[0].on.size(); i++) { Skater *q = SK->T[0].on[i]; q->x = attackX(0) - 22 - i * 7; q->y = RK.cy + (i % 2 ? -12.0 : 10.0) - i * 2; q->vx = 12; q->vy = 0; }   // a real offensive-zone goal: everybody's close
      P.owner = nullptr; P.x = attackX(0) - 14; P.y = RK.cy + 1; P.bz = .3; P.vx = 75; P.vy = 1; P.hasShot = true; P.shot = Shot(); P.shot.team = 0; P.shot.by = sc; P.shot.spd = 75; P.last = sc;
      for (int i = 0; i < 300 && SK->phase != PH_GOAL; i++) F(1);
      int fr = 0; unsigned maxSlam = 0; for (int i = 0; i < 200 && SK->phase == PH_GOAL; i++) { F(1); if (i % 3 == 0) SH("cel" + istr(fr++)); if (SK->hasCel) maxSlam = std::max(maxSlam, SK->cel.slam); }
      printf("celebration: %d frames, pile-ins (bits) %u\n", fr, maxSlam); SK->T[1].g.out = false; for (int i = 0; i < 1500 && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0; }
    // fakes vs reflexes
    auto unbox = [&] { for (int t = 0; t < 2; t++) { for (auto &b : SK->T[t].box) SK->T[t].on.push_back(b.p); SK->T[t].box.clear(); } };
    for (double agi : {40.0, 70.0, 99.0}) { int bit = 0, pushed = 0; double tRec = 0, gap0 = 0, gap1 = 0;
      for (int k = 0; k < 40; k++) { unbox(); SK->phase = PH_PLAY; Skater *u = SK->user; u->x = attackX(0) - 24; u->y = RK.cy + 9; u->vx = u->vy = 0; u->ang = 0; u->st = 100; SK->puck.owner = u; SK->fakeCd = -9; SK->rs.dn = false; SK->hasBat = false;
        Goalie &g = SK->T[1].g; g.gs.agi = agi; g.gs.rd = 45; g.hasBite = false; g.pushAt = -1; g.pushT = 0; g.hasAn = false; for (Skater *q : SK->T[1].on) q->x = RK.L * .3; F(20);
        double line = g.y; pd.rx = 0; F(3); pd.rx = 255; bool b = false, did = false; double tF = SK->gt, gmax = 0, tPush = 0;
        for (int i = 0; i < 50; i++) { F(1); if (i == 0) pd.rx = 128; if (g.hasBite || g.pushAt > 0 || g.pushT > 0) b = true; if (b) gmax = std::max(gmax, std::fabs(g.y - line)); if (g.pushT > 0 && !did) { did = true; tPush = SK->gt - tF; } }
        if (!b) continue; bit++; pushed += did; tRec += tPush; gap0 += gmax; gap1 += std::fabs(g.y - line); }
      printf("reflexes %3.0f: bit %d/40, pushed back %d (%.0f%%), push started %.2fs after the fake, off his line %.1f ft at worst -> %.1f ft a second later\n", agi, bit, pushed, bit ? 100.0 * pushed / bit : 0, pushed ? tRec / pushed : 0, bit ? gap0 / bit : 0, bit ? gap1 / bit : 0); }
    if (argc > 3) { unbox(); SK->phase = PH_PLAY; Skater *u = SK->user; u->x = attackX(0) - 24; u->y = RK.cy + 9; u->vx = u->vy = 0; u->ang = 0; SK->puck.owner = u; SK->fakeCd = -9; SK->rs.dn = false;
      Goalie &g = SK->T[1].g; g.gs.agi = 99; g.gs.rd = 40; for (Skater *q : SK->T[1].on) q->x = RK.L * .3; F(20); g_rng.s = 3;
      pd.rx = 0; F(3); pd.rx = 255; F(3); pd.rx = 128; for (int i = 0; i < 30; i++) { F(1); if (i % 2 == 0) SH("push" + istr(i / 2)); } printf("push frames: pushed %d\n", (int)(g.pushT > 0 || g.pushAt > 0)); }
    skQuit(); return 0; }
  if (mode == "netpuck") {   // chl_host netpuck DIR: a goal, then what the puck does in the net (trace + pictures)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 5; ::mode = "quick";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    auto SH = [&](const std::string &nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); };
    g_autoplay = true; startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_PLAY; i++) F(1);
    for (int k = 0; k < 2; k++) {
      Puck &P = SK->puck; Goalie &g = SK->T[1].g; g.out = true;   // (an empty net, so it goes in)
      for (Skater *q : SK->T[0].on) q->x = RK.L * .5; for (Skater *q : SK->T[1].on) q->x = RK.L * .5;
      P.owner = nullptr; P.x = attackX(0) - 14; P.y = RK.cy + (k ? -2.5 : 1); P.bz = k ? 2.4 : .3; P.bvz = k ? 1.5 : 0; P.vx = 75; P.vy = k ? -2 : 3; P.hasShot = true; P.shot = Shot(); P.shot.team = 0; P.shot.by = SK->T[0].on[0]; P.shot.spd = 75; P.last = P.shot.by;
      int sc0 = SK->T[0].score; int f0 = -1;
      for (int i = 0; i < 400; i++) { F(1); if (SK->T[0].score > sc0) { if (f0 < 0) f0 = i; double t = (i - f0) / 60.0;
          if (i % 3 == 0 && t < 2.6) printf("  %s t %.2f  depth %.2f  lat %+.2f  height %.2f  speed %.1f\n", k ? "HIGH" : "LOW ", t, (P.x - attackX(0)), P.y - RK.cy, P.bz, hyp(P.vx, P.vy));
          if (!k && i % 4 == 0 && t < 1.6) SH("net" + istr(i)); if (t > 2.6) break; } }
      for (int i = 0; i < 600 && SK->phase != PH_PLAY; i++) F(1); g.out = false; }
    skQuit(); return 0; }
  if (mode == "gflap") {   // chl_host gflap DIR: the jersey's cloth in motion - a shuffle post to post, a butterfly, back up (CHL_CAMG picks the camera)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 7; ::mode = "quick"; extern bool gClothMoving(int);
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 6000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    double dx0 = defendX(0), d0 = tdir(0); int shot = 0;
    for (int f = 0; f < 160; f++) { SK->phase = PH_PLAY; for (int ti = 0; ti < 2; ti++) for (Skater *q : SK->T[ti].on) { q->x = RK.L / 2; q->y = RK.cy + (ti ? 20 : -20); q->vx = q->vy = 0; }
      Skater *c = SK->T[1].on[0]; double yy = f < 100 ? 13 * std::sin((f - 30) * .16) : 13 * std::sin(70 * .16); c->x = dx0 + d0 * 42; c->y = RK.cy + yy; SK->puck.owner = c; SK->puck.x = c->x; SK->puck.y = c->y;
      Goalie &g0 = SK->T[0].g; if (f == 112) { g0.hasAn = true; g0.an.p = GP_LO; g0.an.s = 1; g0.an.t = 0; g0.an.i = .18; g0.an.h = .7; g0.an.o = .35; }
      if (f >= 50 && f % 2 == 0) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; char nm[64]; snprintf(nm, sizeof nm, "%s/f%03d.ppm", dir.c_str(), shot++); host_shot(nm);
        extern float gClothMv(int, int); printf("f%d gt %.2f goalie %.1f,%.1f v %.1f cloth moving %d  mv %.4f %.4f %.4f\n", f, SK->gt, g0.x, g0.y, hyp(g0.gvx, g0.gvy), (int)gClothMoving(0), gClothMv(0, 0), gClothMv(0, 1), gClothMv(0, 2)); }
      else { frameStep(true); plat_end_frame(); } }
    skQuit(); return 0; }
  if (mode == "skcloth") {   // chl_host skcloth DIR: your skater's jersey - standing, from six sides (s0..s5), then skating off, turning, stopping (m00..)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 7; ::mode = "quick";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    auto SH = [&](const std::string &nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 6000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    auto away = [&] { for (int ti = 0; ti < 2; ti++) for (Skater *q : SK->T[ti].on) if (q != SK->user) { q->x = RK.L * (ti ? .8 : .2); q->y = RK.cy + (ti ? 25 : -25); q->vx = q->vy = 0; } };
    Skater *u = SK->user; double ra = atof(getenv("CHL_SKR") ? getenv("CHL_SKR") : "13");
    for (int i = 0; i < 60; i++) { SK->phase = PH_PLAY; SK->clock = 600; away(); u->x = RK.L * .5; u->y = RK.cy; u->vx = u->vy = 0; u->ang = 0; SK->puck.owner = u; F(1); }
    for (int k = 0; k < 6; k++) { double a = k * PI / 3; char cs[96]; snprintf(cs, sizeof cs, "%.2f,%.2f,%.2f,%.2f", ra * std::cos(a), ra * std::sin(a), getenv("CHL_SKZ") ? atof(getenv("CHL_SKZ")) : 5.0, getenv("CHL_SKT") ? atof(getenv("CHL_SKT")) : 4.2); setenv("CHL_CAMU", cs, 1);
      SK->phase = PH_PLAY; away(); u->x = RK.L * .5; u->y = RK.cy; u->vx = u->vy = 0; u->ang = 0; SH("s" + istr(k)); }
    // in motion: skate off to the right, cut up, then let go and glide to a stop - the camera alongside
    u->y = 12; u->x = RK.L * .4; F(1); u->y = 12; u->x = RK.L * .4; u->vx = u->vy = 0;
    int shot = 0; double cdx = 1, cdy = 0; for (int f = 0; f < 130; f++) { SK->phase = PH_PLAY; SK->clock = 600; away(); SK->puck.owner = u;
      pd.lx = f < 40 ? 255 : f < 62 ? 200 : 128; pd.ly = f >= 40 && f < 62 ? 20 : 128;
      { double v = hyp(u->vx, u->vy); if (v > 2) { double k = .12; cdx += (u->vx / v - cdx) * k; cdy += (u->vy / v - cdy) * k; double l = hyp(cdx, cdy); cdx /= l; cdy /= l; } }
      const double ca = -.95, ox = (cdx * std::cos(ca) - cdy * std::sin(ca)) * ra, oy = (cdx * std::sin(ca) + cdy * std::cos(ca)) * ra;   // (alongside him, a little in front)
      char cs[96]; snprintf(cs, sizeof cs, "%.2f,%.2f,%.2f,%.2f", ox, oy, 4.6, getenv("CHL_SKT") ? atof(getenv("CHL_SKT")) : 4.0); setenv("CHL_CAMU", cs, 1);
      if (f >= 20 && f % 3 == 0) { SH(std::string("m") + (shot < 10 ? "0" : "") + istr(shot)); shot++; printf("m%d: v %.1f at %.0f,%.0f cam %.1f,%.1f\n", shot - 1, hyp(u->vx, u->vy), u->x, u->y, ox, oy); } else F(1); }
    skQuit(); return 0; }
  if (mode == "gstance") {   // chl_host gstance OUT.ppm: our goalie set in his ready stance, square to the puck at the top of the slot (CHL_CAMG picks the camera)
    std::string out = argc > 2 ? argv[2] : "gstance.ppm"; g_rng.s = 7; ::mode = "quick";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 6000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    if (getenv("CHL_GHT")) SK->T[0].g.ht = atoi(getenv("CHL_GHT"));
    printf("goalie %s ht %d / %s ht %d\n", SK->T[0].g.nm.c_str(), SK->T[0].g.ht, SK->T[1].g.nm.c_str(), SK->T[1].g.ht);
    double dx0 = defendX(0), d0 = tdir(0);
    for (int i = 0; i < 90; i++) { SK->phase = PH_PLAY; for (int ti = 0; ti < 2; ti++) for (Skater *q : SK->T[ti].on) { q->x = RK.L / 2 + (ti ? 30 : -30) * 0 + q->y * 0; q->y = RK.cy + (ti ? 20 : -20); q->vx = q->vy = 0; }
      Skater *c = SK->T[1].on[0]; c->x = dx0 + d0 * 62; c->y = RK.cy; SK->puck.owner = c; SK->puck.x = c->x; SK->puck.y = c->y; Goalie &g0 = SK->T[0].g; g0.hasAn = false; g0.slideK = 0; g0.hugK = 0; g0.aimT = -9; F(1); }
    if (getenv("CHL_GFLASH")) SK->T[0].g.flashT = SK->gt - atof(getenv("CHL_GFLASH"));   // (the glove flourish, this long after the catch)
    if (getenv("CHL_GSET")) SK->T[1].on[0]->wind = atof(getenv("CHL_GSET"));             // (the shooter winding up: he gets set)
    g_hostRaster = true; frameStep(true); plat_end_frame(); host_shot(out.c_str()); skQuit(); return 0; }
  if (mode == "goaliedump") {   // chl_host goaliedump OUT.bin: our goalie's gear, captured for the Godot build (tools/export_godot.py)
    std::string out = argc > 2 ? argv[2] : "goalie.bin"; g_rng.s = 7; ::mode = "quick";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 6000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    SK->T[0].g.ht = 74; double dx0 = defendX(0), d0 = tdir(0);
    for (int i = 0; i < 90; i++) { SK->phase = PH_PLAY; for (int ti = 0; ti < 2; ti++) for (Skater *q : SK->T[ti].on) { q->x = RK.L / 2; q->y = RK.cy + (ti ? 20 : -20); q->vx = q->vy = 0; }
      Skater *c = SK->T[1].on[0]; c->x = dx0 + d0 * 62; c->y = RK.cy; c->wind = 0; c->fakeA = 0; SK->puck.owner = c; SK->puck.x = c->x; SK->puck.y = c->y; Goalie &g0 = SK->T[0].g; g0.hasAn = false; g0.slideK = 0; g0.hugK = 0; g0.aimT = -9; F(1); }
    extern void sk3GoalieDump(const char *); sk3GoalieDump(out.c_str()); skQuit(); return 0; }
  if (mode == "gsaves") {   // chl_host gsaves DIR: our goalie making saves (glove side and blocker side, high and low, one at his chest) from his stance, each caught at five moments (CHL_CAMG picks the camera)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 7; ::mode = "quick";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 6000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    double dx0 = defendX(0), d0 = tdir(0);
    auto hold = [&]() { SK->phase = PH_PLAY; for (int ti = 0; ti < 2; ti++) for (Skater *q : SK->T[ti].on) { q->x = RK.L / 2; q->y = RK.cy + (ti ? 20 : -20); q->vx = q->vy = 0; }
      Skater *c = SK->T[1].on[0]; c->x = dx0 + d0 * 62; c->y = RK.cy; SK->puck.owner = c; SK->puck.x = c->x; SK->puck.y = c->y; };
    struct SV { const char *nm; double off, hh; Pose p; };
    const char *only = getenv("CHL_GSV");
    std::vector<SV> svs = {SV{"a_hiP", 2.6, 1.0, GP_HI}, SV{"b_hiN", -2.6, 1.0, GP_HI}, SV{"c_loP", 2.2, .1, GP_LO}, SV{"d_loN", -2.2, .1, GP_LO}, SV{"e_mid", .5, .6, GP_HI},
      SV{"f_stackP", 3.6, .2, GP_STACK}, SV{"g_stackN", -3.6, .2, GP_STACK}, SV{"h_padP", 3.0, .02, GP_PADDLE}, SV{"i_padN", -3.0, .02, GP_PADDLE}, SV{"j_stick", -.6, .02, GP_STICK}, SV{"k_stickP", .9, .02, GP_STICK}, SV{"l_diveG", 3.8, 1.0, GP_DIVE}};
    for (SV sv : svs) {
      if (only && !strstr(only, sv.nm)) continue;
      Goalie &g0 = SK->T[0].g;
      for (int i = 0; i < 60; i++) { hold(); g0.hasAn = false; g0.hasRq = false; g0.slideK = 0; g0.hugK = 0; g0.aimT = -9; F(1); }
      skGoalieAnimStart(g0, sv.p, sv.off > 0 ? 1 : -1, .38); g0.aimY = sv.off; g0.aimWY = g0.y + sv.off; g0.aimZ = (std::min(1.3, std::max(0.0, sv.hh)) * PZ * .94 + .1) * 1.7; g0.aimT = SK->gt;
      int at = 0; for (int f : {3, 6, 10, 18, 34}) { hold(); F(f - at); at = f; g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + sv.nm + "_" + istr(f) + ".ppm").c_str()); } }
    skQuit(); return 0; }
  if (mode == "gcrease") {   // chl_host gcrease DIR: one of theirs parked in our goalie's crease (the shove), one skating straight into him (no going through), a carrier walking in on him (the poke)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 5; ::mode = "quick";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    auto SH = [&](const std::string &nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 6000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    const double dx0 = defendX(0), d0 = tdir(0); Goalie &g = SK->T[0].g; Skater *c = SK->T[1].on[0], *q = SK->T[1].on[1];
    auto park = [&](bool carrier) { SK->phase = PH_PLAY; for (int ti = 0; ti < 2; ti++) for (Skater *o : SK->T[ti].on) if (o != c && o != q) { o->x = RK.L / 2; o->y = RK.cy + (ti ? 20 : -20); o->vx = o->vy = 0; }
      if (!carrier) { c->x = dx0 + d0 * 40; c->y = RK.cy + 8; c->vx = c->vy = 0; SK->puck.owner = c; SK->puck.x = c->x; SK->puck.y = c->y; } };
    // 1: the shove
    for (int i = 0; i < 40; i++) { park(false); q->x = dx0 + d0 * 4.5; q->y = RK.cy - 6; q->vx = q->vy = 0; F(1); }
    int shoved = -1; for (int i = 0; i < 400 && shoved < 0; i++) { park(false); q->x = g.x + d0 * 2.6; q->y = g.y - 1.6; q->vx = q->vy = 0; F(1);
      if (g.hasAn && g.an.p == GP_SHOVE) { shoved = i; } }
    printf("shove: started after %d frames\n", shoved);
    for (int f = 0; f < 14; f++) { park(false); F(1); if (f == 5) SH("shove_a"); if (f == 9) SH("shove_b");
      if (f == 13) printf("shove: the man is now %.1f ft from him (v %.1f)\n", hyp(q->x - g.x, q->y - g.y), hyp(q->vx, q->vy)); }
    // 2: skating straight into him
    for (int i = 0; i < 30; i++) { park(false); q->x = g.x + d0 * 14; q->y = g.y + .3; q->vx = q->vy = 0; g.shoveCd = 99; F(1); }
    double mind = 99; for (int i = 0; i < 60; i++) { park(false); q->vx = -d0 * 22; q->vy = 0; F(1); mind = std::min(mind, hyp(q->x - g.x, q->y - g.y)); if (i == 30) SH("crash"); }
    printf("crash: closest %.2f ft (his oval is 2.4 deep)\n", mind); g.shoveCd = 0;
    // 3: the poke - a carrier walking in on him
    q->x = RK.L / 2; q->y = 3; int pokes = 0, won = 0;
    for (int trial = 0; trial < 12; trial++) { int poked = -1;
      for (int i = 0; i < 300 && poked < 0; i++) { park(true); SK->puck.owner = c; c->wind = 0; c->x = g.x + d0 * std::max(3.4, 12 - i * .12); c->y = g.y + 1.2; c->vx = -d0 * 7; c->vy = 0; SK->puck.x = c->x; SK->puck.y = c->y; SK->puck.hasShot = false;
        F(1); if (g.hasAn && g.an.p == GP_POKE) poked = i; }
      if (poked < 0) continue; pokes++; if (pokes == 1) { F(4); SH("poke"); }
      for (int i = 0; i < 16; i++) { park(true); F(1); } if (SK->puck.owner != c) won++; g.hasAn = false; F(30); }
    printf("poke: thrown %d times in 12 walk-ins, knocked it away %d\n", pokes, won);
    skQuit(); return 0; }
  if (mode == "gskate") {   // chl_host gskate DIR: goalies skating - to the crease in the intro, shuffling across it in play (CHL_CAMG for a close camera)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 7; ::mode = "quick";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    auto SH = [&](const std::string &nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); Goalie &g = SK->T[1].g;
      printf("%s: goalie speed %.1f yaw %.2f phase %.2f at %.0f,%.0f\n", nm.c_str(), hyp(g.gvx, g.gvy), g.gYaw, std::fmod(g.gPh, 2 * PI), g.x, g.y); };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 4000 && SK && SK->phase == PH_PREVIEW; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    bool dense = getenv("CHL_GSKD") != nullptr; for (int k = 0; k < (dense ? 36 : 6); k++) { F(dense ? 1 : 4); SH("intro" + istr(k)); }
    for (int i = 0; i < 4000 && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    // in play: a carrier walks the puck across the top of the crease, the goalie shuffles with him
    Skater *c = SK->user; for (Skater *q : SK->T[1].on) { q->x = RK.L * .3; q->vx = q->vy = 0; } F(10);
    for (int k = 0; k < 40; k++) { SK->phase = PH_PLAY; SK->puck.owner = c; c->x = attackX(0) - 22; c->y = RK.cy - 14 + k * .7; c->vx = 0; c->vy = 22; c->ang = 0; for (Skater *q : SK->T[1].on) { q->x = RK.L * .3; } F(1); if (dense ? k % 2 == 1 : k % 8 == 7) SH("shuffle" + istr(dense ? k / 2 : k / 8)); }
    skQuit(); return 0; }
  if (mode == "v07d") {   // chl_host v07d DIR: skipping the intro (goalies in their creases, the fade), the right-stick check, the zone fake
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 77; ::mode = "quick";
    auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    auto SH = [&](const std::string &nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 4000 && SK && SK->phase == PH_PREVIEW; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    // 1. skip the intro half a second in
    F(30); double gx[2], gy[2]; for (int t = 0; t < 2; t++) { Goalie &g = SK->T[t].g; gx[t] = g.iw.empty() ? g.x : g.iw.back().x; gy[t] = g.iw.empty() ? g.y : g.iw.back().y; }
    printf("intro: phase %d, goalies at %.0f,%.0f / %.0f,%.0f, heading to %.0f,%.0f / %.0f,%.0f\n", (int)SK->phase, SK->T[0].g.x, SK->T[0].g.y, SK->T[1].g.x, SK->T[1].g.y, gx[0], gy[0], gx[1], gy[1]);
    pd.btn = B_CROSS; F(1); pd.btn = 0; F(6); SH("skip_fadeout"); printf("  pressed X: phase %d skipT %.2f\n", (int)SK->phase, SK->skipT);
    F(8); printf("  after the fade-out: phase %d fadeIn %.2f, goalies %.1f / %.1f ft from their creases, speed %.1f / %.1f\n", (int)SK->phase, SK->fadeIn,
      hyp(SK->T[0].g.x - gx[0], SK->T[0].g.y - gy[0]), hyp(SK->T[1].g.x - gx[1], SK->T[1].g.y - gy[1]), hyp(SK->T[0].g.vx, SK->T[0].g.vy), hyp(SK->T[1].g.vx, SK->T[1].g.vy));
    F(4); SH("skip_fadein"); F(30); SH("skip_faceoff"); printf("  faceoff: fadeIn %.2f\n", SK->fadeIn);
    for (int i = 0; i < 4000 && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    auto unbox = [&] { for (int t = 0; t < 2; t++) { for (auto &b : SK->T[t].box) SK->T[t].on.push_back(b.p); SK->T[t].box.clear(); } };
    auto setup = [&](double dx) { unbox(); SK->phase = PH_PLAY; SK->clock = 600; Skater *u = SK->user, *c = SK->T[1].on[1]; u->x = RK.L * .5; u->y = RK.cy; u->vx = u->vy = 0; u->ang = 0; u->st = 100; u->dash = 0; u->stun = 0; u->hsCd = 0;
      c->x = u->x + dx; c->y = u->y; c->vx = c->vy = 0; c->stun = 0; SK->puck.owner = c; SK->ck = decltype(SK->ck)(); SK->hasBat = false; return u; };
    // 2. the check: down for 0.7 s then flick up; down then let it come back; a quick down-up; and O does nothing now
    Skater *u = setup(9); pd.ry = 255; F(42); SH("check_loading"); double t0 = SK->ck.t; pd.ry = 128; F(1); pd.ry = 0; F(1); pd.ry = 128; F(1);
    printf("check: held down %.2fs, flick up -> dash %.2f stamina %.0f\n", t0, u->dash, u->st);
    u = setup(9); pd.ry = 255; F(42); pd.ry = 128; F(30); printf("held down, let it come back: dash %.2f stamina %.0f loading %d\n", u->dash, u->st, (int)SK->ck.dn);
    u = setup(9); pd.ry = 255; F(4); pd.ry = 0; F(2); pd.ry = 128; F(1); printf("quick down-up (bump): dash %.2f stamina %.0f\n", u->dash, u->st);
    u = setup(9); pd.btn = B_CIRCLE; F(40); pd.btn = 0; F(2); printf("O held and let go: dash %.2f stamina %.0f\n", u->dash, u->st);
    // 3. the fake in their zone: a quick left-right in close; then from the blue line (too far: a dribble)
    int bites = 0, fakes = 0;
    for (int k = 0; k < 20; k++) { unbox(); SK->phase = PH_PLAY; u = SK->user; u->x = attackX(0) - 28; u->y = RK.cy + 6; u->vx = u->vy = 0; u->ang = 0; u->st = 100; SK->puck.owner = u; SK->fakeCd = -9; SK->rs.dn = false; SK->hasBat = false; SK->T[1].g.hasBite = false; SK->T[1].g.gs.rd = 50;
      for (Skater *q : SK->T[1].on) { q->x = RK.L * .3; } F(2); pd.rx = 0; F(3); pd.rx = 255; F(3); pd.rx = 128; F(1); fakes += u->fakeA > 0; bites += SK->T[1].g.hasBite; if (k == 0) { F(3); SH("fake_stick"); } F(10); }
    printf("fake from 28 ft: stick move %d / 20, goalie bit %d / 20; feed now shows:", fakes, bites); for (auto &f : feed) printf(" [%s]", f.txt.c_str()); printf("\n");
    unbox(); u = SK->user; u->x = attackX(0) - 62; u->y = RK.cy; SK->puck.owner = u; SK->fakeCd = -9; SK->dribCd = -9; SK->rs.dn = false; double st0 = u->st; F(2); pd.rx = 0; F(3); pd.rx = 255; F(3); pd.rx = 128; F(1);
    printf("flick from 62 ft (in the zone, too far for a fake): fakeA %.2f drib %.2f stamina %.0f -> %.0f\n", u->fakeA, u->drib, st0, u->st);
    skQuit(); return 0; }
  if (mode == "simbox") {   // chl_host simbox: Be a Pro - you take a penalty, TRIANGLE in the box sims until you're out (time up, or their PP goal)
    g_rng.s = 0x51ab1e5ull; auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    ::mode = "pro"; proNew(1, "SIM BOX", 19, 1); CR->draftDone = true; while (offDay()) proSkipDay();
    uint32_t hb = 0; g_hostInput = [&](Pad &p, Touch &t) { p.btn = hb; p.lx = p.ly = p.rx = p.ry = 128; t.n = 0; };
    int done = 0, byGoal = 0, sh = 0, onAfter = 0, inBoxAfter = 0; double tot = 0;
    for (int game = 0; game < 12 && done < 60; game++) {
      g_autoplay = true; startGame();
      while (state == ST_PLAY && SK && done < 60) { F(1); if (!SK) break;
        if (SK->phase == PH_PLAY && !SK->uBench && onTeam(0, SK->user) && SK->T[0].box.empty() && SK->T[1].box.empty() && SK->clock > 40 && rnd() < .03) {
          skPenalty(SK->user, "HOOKING"); for (int i = 0; i < 3000 && SK && SK->phase != PH_PLAY; i++) F(1);
          if (!SK || !skUserBox()) continue;
          int s0 = SK->T[0].score, s1 = SK->T[1].score; double c0 = SK->clock, pen = skUserBox()->t;
          g_autoplay = false; hb = 0; F(1); hb = B_TRIANGLE; F(1); hb = 0; g_autoplay = true; done++; if (done == 1) printf("  (proBench %d)\n", (int)skProBench());   // (the button, through the game's own input path)
          if (!SK) break;
          bool goal = SK->T[1].score > s1; byGoal += goal; sh += SK->T[0].score - s0; tot += c0 - SK->clock; onAfter += onTeam(0, SK->user); inBoxAfter += skUserBox() != nullptr;
          if (done <= 6) printf("  %ds left in the box: simmed %.1fs, score +%d/+%d %s  -> you on the ice %d, still in the box %d, boxes %zu/%zu, phase %d\n", (int)std::ceil(pen), c0 - SK->clock, SK->T[0].score - s0, SK->T[1].score - s1,
            goal ? "(their PP goal let you out)" : "(served it)", (int)onTeam(0, SK->user), (int)(skUserBox() != nullptr), SK->T[0].box.size(), SK->T[1].box.size(), (int)SK->phase); } }
      while (state == ST_PLAY) F(1); for (int i = 0; i < 30; i++) { frameStep(true); plat_end_frame(); } uiTap("pres:skip"); F(30); while (offDay()) proSkipDay(); }
    printf("%d sims from the box: %d ended by their power-play goal (%.0f%%), %d shorthanded goals for you, avg %.1fs simmed; on the ice after %d/%d, still boxed %d\n", done, byGoal, done ? 100.0 * byGoal / done : 0, sh, done ? tot / done : 0, onAfter, done, inBoxAfter);
    proDelete(1); return 0; }
  if (mode == "simpp") {   // chl_host simpp: Be a Pro - on the bench during a power play / penalty kill, TRIANGLE sims through it
    g_rng.s = 41; auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    ::mode = "pro"; proNew(1, "SIM PP", 19, 1); CR->draftDone = true; while (offDay()) proSkipDay();
    int done = 0, a0 = 0, a1 = 0, totPP = 0, ppG = 0; double ppT = 0;
    for (int game = 0; game < 6 && done < 24; game++) {
      g_autoplay = true; startGame();
      while (state == ST_PLAY && SK && done < 24) { F(1); if (!SK) break;
        if (SK->phase == PH_PLAY && SK->uBench && SK->T[0].box.empty() && SK->T[1].box.empty() && SK->clock > 60 && rnd() < .02) {
          int who = done % 3 == 2 ? 0 : 1; Team &T = SK->T[who]; Skater *q = nullptr; for (Skater *x : T.on) if (!x->user) { q = x; break; }
          if (!q) continue; skPenalty(q, "HOOKING"); F(2);
          if (!(SK && SK->phase == PH_PLAY)) { for (int i = 0; i < 3000 && SK && SK->phase != PH_PLAY; i++) F(1); }
          if (!SK || !SK->uBench || (SK->T[0].box.empty() && SK->T[1].box.empty())) continue;
          int s0 = SK->T[0].score, s1 = SK->T[1].score; double c0 = SK->clock, pen = 0; for (int t = 0; t < 2; t++) for (auto &b : SK->T[t].box) pen = std::max(pen, b.t);
          int b0 = (int)SK->T[0].box.size(), b1 = (int)SK->T[1].box.size(), on0 = (int)SK->T[0].on.size(), on1 = (int)SK->T[1].on.size();
          skSimShift(); done++;
          if (!SK) break;
          int dg = (SK->T[0].score - s0) - (SK->T[1].score - s1); totPP++; ppT += c0 - SK->clock; if (b1 > b0) ppG += SK->T[0].score - s0; else ppG += SK->T[1].score - s1;
          if (done <= 6) printf("  %s %ds left on it: simmed %.0fs  score +%d/+%d  box %d/%d -> %zu/%zu  skaters %d/%d -> %zu/%zu  you on the ice %d  phase %d\n", b1 > b0 ? "POWER PLAY" : "PENALTY KILL", (int)pen, c0 - SK->clock, SK->T[0].score - s0, SK->T[1].score - s1,
            b0, b1, SK->T[0].box.size(), SK->T[1].box.size(), on0, on1, SK->T[0].on.size(), SK->T[1].on.size(), (int)!SK->uBench, (int)SK->phase);
          (void)dg; a0 += SK->T[0].score - s0; a1 += SK->T[1].score - s1; } }
      while (state == ST_PLAY) F(1); for (int i = 0; i < 30; i++) { frameStep(true); plat_end_frame(); } uiTap("pres:skip"); F(30); while (offDay()) proSkipDay(); }
    printf("%d sims through penalties, %.0fs simmed in all; the team with the advantage scored %d (%.2f a sim)\n", totPP, ppT, ppG, totPP ? (double)ppG / totPP : 0);
    proDelete(1); return 0; }
  if (mode == "ticker") {   // chl_host ticker DIR: Be a Pro's AROUND THE LEAGUE ticker - pictures through period 1, then the finals it showed vs the standings
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 31;
    auto F = [](int n, bool d = false) { for (int i = 0; i < n; i++) { frameStep(d); plat_end_frame(); } };
    auto SH = [&](const std::string &nm) { g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %s tick %.1f per %d\n", nm.c_str(), SK ? SK->tick.t : -1, SK ? SK->per : 0); };
    ::mode = "pro"; proNew(1, "TICKER TEST", 19, 1); CR->draftDone = true; while (offDay()) proSkipDay();
    g_autoplay = true; startGame(); for (int i = 0; i < 4000 && SK && (SK->phase == PH_PREVIEW || SK->phase == PH_INTRO); i++) F(1);
    for (double at : {0.3, 2.0, 7.0, 14.0, 30.0}) { while (SK && SK->tick.t < at) F(1); SH("tk_p1_" + istr((int)(at * 10))); }
    std::vector<std::string> now; proTonight(.5, now); printf("halfway through:\n"); for (auto &x : now) printf("  %s\n", x.c_str());
    std::vector<std::string> fin; proTonight(2, fin);
    std::map<std::string, int> abI; for (size_t i = 0; i < CR->L.size(); i++) abI[CR->L[i].ab] = (int)i;
    std::vector<int> gf0; for (auto &t : CR->L) gf0.push_back(t.gf);
    while (SK && SK->per < 2) F(1); while (SK && SK->tick.t < 3) F(1); SH("tk_p2_start");
    while (state == ST_PLAY) F(1);
    int ok = 0, bad = 0; for (auto &x : fin) { char a[8], b[8]; int sa, sb; if (sscanf(x.c_str(), "%7s %d %7s %d", a, &sa, b, &sb) != 4) { bad++; continue; }
      int ia = abI[a], ib = abI[b]; bool m = CR->L[ia].gf - gf0[ia] == sa && CR->L[ib].gf - gf0[ib] == sb; (m ? ok : bad)++; if (!m) printf("  MISMATCH %s: books %d-%d\n", x.c_str(), CR->L[ia].gf - gf0[ia], CR->L[ib].gf - gf0[ib]); }
    printf("finals shown vs the standings: %d match, %d don't (of %zu games)\n", ok, bad, fin.size()); for (auto &x : fin) printf("  %s\n", x.c_str());
    proDelete(1); return 0; }
  if (mode == "flick") {   // chl_host flick: right-stick flicks with the puck - dribble (protection, fumbles), the zone fake, the lacrosse odds
    g_rng.s = 21; ::mode = "quick"; auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    auto unbox = [&] { for (int t = 0; t < 2; t++) { for (auto &b : SK->T[t].box) SK->T[t].on.push_back(b.p); SK->T[t].box.clear(); } };
    auto setup = [&](double x, double y) { unbox(); SK->phase = PH_PLAY; SK->clock = 600; Skater *u = SK->user; u->x = x; u->y = y; u->vx = u->vy = 0; u->ang = 0; u->stun = 0; u->st = 100; u->lax = 0; u->drib = 0; u->dbT = u->dbS = 0;
      SK->puck.owner = u; SK->puck.hasShot = false; SK->puck.bz = 0; u->gotT = SK->gt - 5; SK->rs.dn = false; SK->rsCtrT = SK->gt; SK->hasBat = false; for (Skater *q : SK->T[1].on) { q->x = RK.L * .25; q->vx = q->vy = 0; } return u; };
    auto flickLR = [&] { pd.ry = 128; pd.rx = 0; F(3); pd.rx = 255; F(3); pd.rx = 128; F(3); };
    auto flickUD = [&] { pd.rx = 128; pd.ry = 0; F(3); pd.ry = 255; F(3); pd.ry = 128; F(2); };
    // 1. a dribble in the neutral zone
    Skater *u = setup(RK.L * .5, RK.cy); F(5); flickLR(); printf("dribble: drib %.2f dbS %.2f still has it %d shot %d\n", u->drib, u->dbS, (int)(SK->puck.owner == u), (int)SK->puck.hasShot);
    // 2. how much it protects against pokes (straight to the rolls), low and high hands
    for (double hand : {3.0, 6.5, 10.0}) { int a = 0, b = 0, sa = 0, sb = 0, N = 4000; Skater *c = SK->T[1].on[0]; u->at.hand = hand;
      for (int k = 0; k < N; k++) { for (int dr = 0; dr < 2; dr++) { u = setup(RK.L * .5, RK.cy); u->at.hand = hand; u->drib = dr ? .5 : 0; c->x = u->x + 3; c->y = u->y; c->pokes.clear(); c->hasDk = false;
          g_rPen = false; bool w = skPoke(c, u, .42); (dr ? b : a) += w; c->pokes.clear(); SK->puck.owner = u; bool w2 = skSweepWin(c, u); (dr ? sb : sa) += w2; } }
      g_rPen = true; printf("hand %4.1f: CPU poke %4.1f%% -> %4.1f%% while dribbling   sweep poke %4.1f%% -> %4.1f%%\n", hand, 100.0 * a / N, 100.0 * b / N, 100.0 * sa / N, 100.0 * sb / N); }
    // 3. fumbles over 100 dribbles
    for (double hand : {3.0, 10.0}) { int fum = 0; for (int k = 0; k < 100; k++) { u = setup(RK.L * .5, RK.cy); u->at.hand = hand; SK->dribCd = -9; flickLR(); fum += SK->puck.owner != u; } printf("hand %4.1f: fumbled %d of 100 dribbles\n", hand, fum); }
    // 4. in the offensive zone: the fake, stamina, cooldown; a second flick right away is a dribble
    u = setup(attackX(0) - 30, RK.cy + 8); SK->fakeCd = -9; F(3); double st0 = u->st; flickLR(); printf("zone flick: fake cooldown %.1fs stamina %.0f -> %.0f shot %d\n", SK->fakeCd - SK->gt, st0, u->st, (int)SK->puck.hasShot);
    st0 = u->st; SK->dribCd = -9; flickLR(); printf("  again right away: cooldown %.1fs stamina %.0f -> %.0f drib %.2f (a dribble)\n", SK->fakeCd - SK->gt, st0, u->st, u->drib);
    // 5. lacrosse odds from behind the net: hands 3 / 6.5 / 10 against a weak / average / great goalie
    Goalie &g = SK->T[1].g; double rd0 = g.gs.rd;
    for (double rd : {40.0, 70.0, 99.0}) for (double hand : {3.0, 6.5, 10.0}) { int gl = 0, sv = 0, lost = 0, N = 400, nf = 0;
      for (int k = 0; k < N; k++) { u = setup(attackX(0) + 6, RK.cy + 4); u->at.hand = hand; g.gs.rd = rd; SK->laxCd = -9; SK->T[0].score = 0; int sog0 = SK->T[0].sog;
        u->ang = PI / 2; F(2); flickUD(); if (!(u->lax > 0) && SK->puck.owner == u) { if (nf++ < 3 && hand == 3.0 && rd == 40.0) printf("  no start: x %.1f y %.1f stun %.2f phase %d hasDk %d dn %d spin %.2f blk %.2f user %d bat %d bench %d cool %.2f lax %.2f\n", (u->x - attackX(0)), u->y - RK.cy, u->stun, (int)SK->phase, (int)u->hasDk, (int)SK->rs.dn, u->spin, u->block, (int)(SK->user == u), (int)SK->hasBat, (int)SK->benchRun, u->cool, u->lax); continue; } F(30);
        if (SK->T[0].score) gl++; else if (SK->T[0].sog > sog0) sv++; else lost++; if (SK->phase != PH_PLAY) { SK->hasCel = false; SK->hasNetIn = false; } }
      printf("goalie %2.0f, hands %4.1f: lacrosse %5.1f%% goals  %5.1f%% stopped  %5.1f%% lost it  (%d didn't start)\n", rd, hand, 100.0 * gl / N, 100.0 * sv / N, 100.0 * lost / N, nf); }
    g.gs.rd = rd0;
    // 6. a normal wrist shot from the slot still works, and a sideways flick in the slot never shoots
    u = setup(attackX(0) - 25, RK.cy); F(3); pd.ry = 0; F(8); pd.ry = 128; F(3); printf("wrist from the slot: shot %d\n", (int)(SK->puck.hasShot || SK->puck.owner != u));
    int shots = 0; for (int k = 0; k < 30; k++) { u = setup(attackX(0) - 25, RK.cy); SK->fakeCd = -9; F(2); pd.rx = 0; pd.ry = 128 - 40; F(3); pd.rx = 255; F(3); pd.rx = 128; pd.ry = 128; F(4); shots += SK->puck.hasShot; } printf("slightly-up sideways flicks in the slot: %d of 30 became shots\n", shots);
    skQuit(); return 0; }
  if (mode == "sweep") {   // chl_host sweep N: the bug sweep - a pad bot plays N quick-play games, then N Be a Pro games (with the
    // post-game flow), checking the game's invariants every frame; prints every kind of violation it sees (first few of each)
    int n = argc > 2 ? atoi(argv[2]) : 3; g_rng.s = 777; long fr = 0; std::map<std::string, int> bad; long frames = 0; std::set<std::string> feedSeen;
    auto flag = [&](const std::string &k, const std::string &d) { if (bad[k]++ < 3) printf("  !! %s: %s (t %.1f per %d phase %d)\n", k.c_str(), d.c_str(), SK ? SK->clock : 0, SK ? SK->per : 0, SK ? (int)SK->phase : -1); };
    auto fin = [](double v) { return std::isfinite(v); };
    int lastSc[2] = {0, 0}, base[2] = {0, 0}; int lastPer = 1; double lastClock = 1e9;
    auto check = [&] {
      if (!SK || state != ST_PLAY) return; Game &G = *SK; frames++; for (auto &f : feed) { std::string k = f.txt; for (auto &c : k) if (isdigit((unsigned char)c)) c = '#'; feedSeen.insert(k); }
      for (int t = 0; t < 2; t++) { Team &T = G.T[t];
        if (!base[t] && G.phase == PH_PLAY && T.box.empty()) base[t] = (int)T.on.size();
        if (G.phase == PH_PLAY && base[t] && ((int)T.on.size() < base[t] - 2 || (int)T.on.size() > base[t] + 1 || (int)(T.on.size() + T.box.size()) < base[t] - 1)) { std::string d = istr(t) + ": " + istr((int)T.on.size()) + " box"; for (auto &b : T.box) d += fmt(" [%s t%.1f ko%d ob%d]", b.p->nm.c_str(), b.t, (int)b.ko, b.ob); d += fmt(" bench %d lineT %.1f pen %d", (int)G.benchRun, T.lineT, T.pen); flag("skaters on ice", d); }
        for (size_t i = 0; i < T.on.size(); i++) { Skater *q = T.on[i];
          for (size_t j = i + 1; j < T.on.size(); j++) if (T.on[j] == q) flag("duplicate skater", q->nm);
          for (auto &b : T.box) if (b.p == q) flag("in the box and on the ice", q->nm);
          if (!fin(q->x) || !fin(q->y) || !fin(q->vx) || !fin(q->vy)) flag("NaN skater", q->nm);
          else if (q->x < -8 || q->x > RK.L + 8 || q->y < -8 || q->y > RK.Wd + 8) flag("skater off the rink", q->nm + fmt(" %.1f,%.1f", q->x, q->y));
          if (hyp(q->vx, q->vy) > 80) flag("skater too fast", q->nm + fmt(" %.0f", hyp(q->vx, q->vy)));
          if (q->st < -0.01 || q->st > 100.01) flag("stamina out of range", fmt("%.1f", q->st));
          if (q->team != t) flag("wrong team", q->nm); }
        if (!fin(T.g.x) || !fin(T.g.y)) flag("NaN goalie", istr(t));
        if (T.score < lastSc[t]) flag("score went down", istr(t));
        lastSc[t] = T.score; }
      Puck &P = G.puck; if (!fin(P.x) || !fin(P.y) || !fin(P.vx) || !fin(P.vy) || !fin(P.bz)) flag("NaN puck", "");
      else if (G.phase == PH_PLAY && (P.x < -12 || P.x > RK.L + 12 || P.y < -12 || P.y > RK.Wd + 12)) flag("puck off the rink", fmt("%.1f,%.1f", P.x, P.y));
      if (P.owner) { bool on = false; for (int t = 0; t < 2; t++) for (Skater *q : G.T[t].on) on |= q == P.owner; if (!on && G.phase == PH_PLAY) flag("puck owner not on the ice", P.owner->nm); }
      if (!G.user) flag("no user skater", "");
      if (G.clock < -0.01) flag("negative clock", fmt("%.2f", G.clock));
      if (G.per < lastPer) flag("period went back", ""); lastPer = G.per; (void)lastClock;
    };
    g_hostInput = [&](Pad &p, Touch &) {
      fr++; if (!SK || state != ST_PLAY) { if (fr % 30 == 0) p.btn = B_CROSS; return; }
      Game &G = *SK; Skater *u = G.user; if (!u) return;
      auto stick = [&](double wx, double wy, int &sx, int &sy) { double m = hyp(wx, wy); if (m < 1e-6) { sx = sy = 128; return; } wx /= m; wy /= m; sx = 128 + (int)(wy * 127); sy = 128 - (int)(wx * 127); };
      if (G.phase == PH_PREVIEW || G.phase == PH_INTRO) { if (fr % 20 == 0) p.btn = B_CROSS; return; }
      if (G.phase == PH_FACEOFF) { double drop = G.fo.show + G.fo.close; if (std::fabs(G.fo.t - drop) < .03 || fr % 37 == 0) p.btn = B_CROSS; return; }
      Puck &P = G.puck; bool mine = P.owner == u; int r = (int)(fr % 1000);
      if (mine) { double ax = attackX(0), dn = hyp(ax - u->x, RK.cy - u->y); stick(ax - 12 - u->x, RK.cy - u->y, p.lx, p.ly);
        if (r % 113 < 30) { p.lx = (unsigned char)(128 + 127 * std::cos(fr * .3)); p.ly = (unsigned char)(128 + 127 * std::sin(fr * .3)); }   // rolling the stick
        if (dn > 60) p.btn |= B_R;
        if (dn < 40 && (fr / 12) % 3 == 0) p.ry = (fr / 36) % 2 ? 25 : 230;
        if (fr % 89 == 0) p.btn |= B_SQUARE; if (fr % 151 == 0) p.btn |= B_TRIANGLE; if (fr % 131 == 0) p.btn |= B_CROSS; if (fr % 211 < 10) p.btn |= B_L | (fr % 211 == 5 ? B_SQUARE : 0);
        if (fr % 997 == 0) p.btn |= B_RIGHT;
        { int q = (int)(fr % 173); if (q < 6) { p.rx = q < 3 ? 0 : 255; p.ry = 128; } }   // flicks: dribble / fake
        if ((u->x - attackX(0)) * tdir(0) > 1) { int q = (int)(fr % 97); if (q < 6) { p.ry = q < 3 ? 0 : 255; p.rx = 128; } else if (q < 40) stick(0, RK.cy - u->y, p.lx, p.ly); } }   // behind the net: lacrosse
      else { stick(P.x - u->x, P.y - u->y, p.lx, p.ly); if (hyp(P.x - u->x, P.y - u->y) > 25) p.btn |= B_R;
        if (P.owner && P.owner->team == 1 && hyp(P.owner->x - u->x, P.owner->y - u->y) < 8) { int k = (int)(fr / 30) % 3;
          if (k == 0) { int q = (int)(fr % 30); p.ry = q < 18 ? 255 : q < 21 ? 0 : 128; if (fr % 23 == 0) p.btn |= B_CROSS; } else if (k == 1) { p.btn |= B_R | B_L; p.rx = (fr / 6) % 2 ? 250 : 5; } else { p.ry = (fr % 40) < 25 ? 255 : 128; if (fr % 7 == 0) p.btn |= B_CROSS; } }   // checks: right stick down then up (or let back: cancelled)
        if (fr % 301 == 0) p.btn |= B_SQUARE; if (fr % 41 == 0) p.btn |= B_CROSS; if ((fr / 90) % 4 == 1) p.btn |= B_L;
        if (G.hasBat && G.bat.user) p.lx = (fr / 3) % 2 ? 255 : 0; }
    };
    auto play = [&](const char *what) { long f = 0; lastSc[0] = lastSc[1] = 0; base[0] = base[1] = 0; lastPer = 1;
      while (state == ST_PLAY && f < 260000) { check(); frameStep((f % 50) == 0); plat_end_frame(); f++; }
      printf("%s (%d v %d): %d-%d you %dG %dA %d SOG %d hits %d TK %d PIM, %ld frames%s\n", what, base[0], base[1], RS.hs, RS.as, RS.f.g, RS.f.a, RS.f.sog, RS.f.hits, RS.f.tk, RS.f.pim, f, f >= 260000 ? "  (STUCK?)" : ""); };
    for (int gi = 0; gi < n; gi++) { ::mode = "quick"; skStart(); state = ST_PLAY; play("quick"); }
    ::mode = "pro"; proEnter(); proNew(1, "SWEEP TEST", 19, 1); CR->draftDone = true; proSave();
    for (int gi = 0; gi < n; gi++) { while (offDay()) proSkipDay(); startGame(); play("pro"); for (int i = 0; i < 30; i++) { frameStep(true); plat_end_frame(); } uiTap("pres:skip"); for (int i = 0; i < 30; i++) { frameStep(true); plat_end_frame(); }
      printf("  after: screen %s state %d texts %zu chem %.0f inj risk x%.2f (took %.1f hits/g)\n", screen.c_str(), (int)state, CR->texts.size(), proTeamChem(), injRisk().hits, injRisk().hitsPG); }
    for (auto &t : CR->texts) printf("  text [%d] %s: %s\n", t.kind, t.from.c_str(), t.body.c_str());
    printf("feed lines seen: %zu kinds\n", feedSeen.size()); for (auto &f : feedSeen) printf("  feed: %s\n", f.c_str());
    printf("sweep: %ld frames checked, %zu kinds of violation\n", frames, bad.size()); for (auto &b : bad) printf("  %5d x %s\n", b.second, b.first.c_str());
    proDelete(1); return 0; }
  if (mode == "poke") {   // chl_host poke: the sweep poke check (hold L, sweep the right stick) against a stationary carrier, at low and high stickhandling
    g_rng.s = 9; ::mode = "quick"; auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(false); plat_end_frame(); } };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    auto unbox = [&] { for (int t = 0; t < 2; t++) { for (auto &b : SK->T[t].box) SK->T[t].on.push_back(b.p); SK->T[t].box.clear(); } };
    for (double hand : {3.0, 6.0, 9.0}) for (int mode2 = 0; mode2 < 3; mode2++) {   // 0: sweep through the puck, 1: sweep low at his skates (stick far out), 2: hack: 3 sweeps in a row
      int won = 0, trips = 0, N = 60;
      for (int k = 0; k < N; k++) {
        unbox(); SK->phase = PH_PLAY; SK->clock = 600; Skater *u = SK->user, *c = SK->T[1].on[1]; u->at.hand = hand; u->pokes.clear(); u->pks.clear(); u->stun = 0; u->block = 0;
        u->x = RK.L * .4; u->y = RK.cy; u->vx = u->vy = 0; u->ang = 0; SK->sw = decltype(SK->sw)();
        double cx = u->x + (mode2 == 1 ? 4.2 : 6.3); int pen0 = SK->T[0].pen;
        auto pin = [&] { c->x = cx; c->y = u->y + (mode2 == 1 ? 0 : 0); c->vx = c->vy = 0; c->ang = PI; c->stun = 0; c->hasDk = false; c->spin = 0; SK->puck.owner = c; u->x = RK.L * .4; u->y = RK.cy; u->vx = u->vy = 0; u->ang = 0; };
        pin(); pd.btn = B_R; pd.rx = 128; F(2);
        int reps = mode2 == 2 ? 3 : 1; bool got = false;
        for (int rp = 0; rp < reps && !got; rp++) { for (int i = 0; i <= 6; i++) { pin(); pd.rx = (unsigned char)(i * 42); F(1); } for (int i = 6; i >= 0; i--) { if (SK->puck.owner == c) pin(); pd.rx = (unsigned char)(i * 42 + 3); F(1); if (SK->puck.owner != c) got = true; } F(14); if (SK->puck.owner != c) got = true; }
        if (SK->T[0].pen > pen0) trips++; else if (got) won++;
        pd.btn = 0; pd.rx = 128; F(3); unbox(); }
      printf("hand %.0f %-22s won %2d / %d  tripping %2d\n", hand, mode2 == 0 ? "through the puck" : mode2 == 1 ? "too close (his skates)" : "hacking (3 sweeps)", won, N, trips); }
    if (argc > 2) { std::string dir = argv[2]; unbox(); SK->phase = PH_PLAY; Skater *u = SK->user, *c = SK->T[1].on[1];   // pictures: the blade out left, centre, right
      for (int k = 0; k < 3; k++) { u->x = RK.L * .5; u->y = RK.cy; u->vx = u->vy = 0; u->ang = 0; c->x = u->x + 6.3; c->y = u->y; c->ang = PI; c->vx = c->vy = 0; SK->puck.owner = c; pd.btn = B_R; pd.rx = (unsigned char)(k == 0 ? 0 : k == 1 ? 128 : 255);
        frameStep(true); plat_end_frame(); u->x = RK.L * .5; u->y = RK.cy; c->x = u->x + 6.3; c->y = u->y; g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/sweep" + istr(k) + ".ppm").c_str());
        printf("blade %d at %.1f,%.1f (him %.1f,%.1f) swOn %d\n", k, u->bx - u->x, u->by - u->y, u->x, u->y, (int)u->swOn); } pd.btn = 0; pd.rx = 128; F(2); }
    // SQUARE blocks; R alone (no right stick) is a sprint, not a poke; holding L skates backwards, facing up ice
    unbox(); SK->phase = PH_PLAY; Skater *u = SK->user; u->block = 0; u->st = 100; SK->sw = decltype(SK->sw)(); SK->puck.owner = SK->T[1].on[1];
    pd.btn = B_SQUARE; F(1); pd.btn = 0; F(1); printf("square: block %.2f\n", u->block); F(80);
    u->x = RK.L * .5; u->y = RK.cy; u->vx = u->vy = 0; u->st = 100; pd.btn = B_R; pd.rx = 128; pd.lx = 128; pd.ly = 0; F(40); printf("R, no right stick: speed %.1f sprinting %d swOn %d\n", hyp(u->vx, u->vy), (int)u->sprint, (int)u->swOn);
    pd.btn = 0; F(60); u->x = RK.L * .7; u->y = RK.cy; u->vx = u->vy = 0;
    double sp0 = 0; { pd.lx = 128; pd.ly = 0; F(90); sp0 = hyp(u->vx, u->vy); }   // forward top speed (toward +x)
    u->x = RK.L * .7; u->vx = u->vy = 0; u->ang = 0; pd.btn = B_L; pd.lx = 128; pd.ly = 255; F(90);   // hold L, skate back toward his own net (-x)
    printf("hold L, skating toward his own net: vx %.1f (forward top %.1f), facing %.0f deg (0 = up ice)  back %d\n", u->vx, sp0, wrapA(u->ang) * 180 / PI, (int)u->back);
    pd.lx = 255; pd.ly = 128; F(40); printf("  ...then sideways: vy %.1f, facing %.0f deg\n", u->vy, wrapA(u->ang) * 180 / PI);
    pd.btn = 0; pd.lx = 128; pd.ly = 255; F(60); printf("let go of L: facing %.0f deg back %d\n", wrapA(u->ang) * 180 / PI, (int)u->back); pd.lx = pd.ly = 128;
    skQuit(); return 0; }
  if (mode == "fxshots") {   // chl_host fxshots DIR: snow off the skates - a hard stop, then a hard turn (frames as it happens)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 5; ::mode = "quick"; auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(true); plat_end_frame(); } };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; };
    startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    auto stick = [&](double a, double m) { pd.lx = (unsigned char)clamp(128 + std::cos(a) * m * 127, 0, 255); pd.ly = (unsigned char)clamp(128 + std::sin(a) * m * 127, 0, 255); };
    g_hostRaster = true; Skater *u = SK->user; u->x = RK.L * .35; u->y = RK.cy; u->vx = u->vy = 0; u->st = 100; SK->puck.owner = nullptr; SK->puck.x = 5; SK->puck.y = 5;
    stick(0, 1); pd.btn = B_R; F(30); printf("speed %.1f at %.0f,%.0f\n", hyp(u->vx, u->vy), u->x, u->y); stick(PI, 1); for (int i = 0; i < 12; i++) { F(1); printf(" spr %zu turnHard %d\n", SK->spr.size(), (int)u->turnHard); host_shot((dir + "/stop" + std::to_string(i) + ".ppm").c_str()); }
    stick(PI / 2, 1); F(30); for (int i = 0; i < 24; i++) { stick(PI / 2 - i * .13, 1); F(1); if (i % 2 == 0) host_shot((dir + "/turn" + std::to_string(i / 2) + ".ppm").c_str()); }
    return 0; }
  if (mode == "hstop") {   // chl_host hstop: hard stops - rolling the stick around vs snapping it back; a check called off with X
    g_rng.s = 5; ::mode = "quick"; auto F = [](int n) { for (int i = 0; i < n; i++) { frameStep(true); plat_end_frame(); } };
    Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; uint32_t prs = 0; g_hostInput = [&](Pad &p, Touch &t) { p = pd; t.n = 0; (void)prs; };
    startGame(); for (int i = 0; i < 4000 && SK && SK->phase != PH_PLAY; i++) { pd.btn = (i % 20 == 0) ? B_CROSS : 0; F(1); } pd.btn = 0;
    auto stick = [&](double a, double m) { pd.lx = (unsigned char)clamp(128 + std::cos(a) * m * 127, 0, 255); pd.ly = (unsigned char)clamp(128 + std::sin(a) * m * 127, 0, 255); };
    Skater *u = SK->user; int stops = 0; double lastHs = 0;
    auto count = [&] { if (SK->user != u) { printf("  user switched!\n"); u = SK->user; } if (u->hs > lastHs + .1) stops++; lastHs = u->hs; };
    auto reset = [&] { u = SK->user; SK->phase = PH_PLAY; u->x = RK.L * .3; u->y = RK.cy; u->vx = u->vy = 0; u->st = 100; u->hsCd = 0; SK->puck.owner = nullptr; SK->puck.x = 5; SK->puck.y = 5; };
    // 1: skate, then roll the stick around in circles (fast and slow), 6 s
    reset(); stick(-PI / 2, 1); for (int i = 0; i < 30; i++) { F(1); if (i % 10 == 0) printf("  f%d ph %d spd %.1f x %.1f stun %.2f lx %d g_pad.lx %d\n", i, (int)SK->phase, hyp(u->vx, u->vy), u->x, u->stun, pd.lx, (int)g_pad.lx); } stops = 0;
    int ph0 = 0; for (int i = 0; i < 360; i++) { SK->clock = 600; ph0 += SK->phase == PH_PLAY; stick(i * (i < 180 ? .2 : .35), 1); F(1); count(); }
    printf("rolling the stick: %d hard stops (%d/360 frames in play)\n", stops, ph0);
    // 2: skate one way, snap it back through the middle, 5 times
    int snaps = 0; for (int k = 0; k < 5; k++) { reset(); stick(-PI / 2, 1); F(40); stops = 0; if (k<2) printf("  speed %.1f phase %d user %p same %d stun %.2f\n", hyp(u->vx, u->vy), (int)SK->phase, (void*)SK->user, (int)(SK->user==u), u->stun); stick(-PI / 2, .1); F(1); stick(PI / 2, 1); for (int i = 0; i < 10; i++) { F(1); count(); } snaps += stops > 0; }
    printf("snapping it back: %d of 5 hard stops\n", snaps);
    // 3: a quick flip around the rim (no centre) in 4 frames
    int flips = 0; for (int k = 0; k < 5; k++) { reset(); stick(-PI / 2, 1); F(40); stops = 0; for (int i = 1; i <= 4; i++) { stick(-PI / 2 + PI * i / 4, 1); F(1); count(); } for (int i = 0; i < 8; i++) { F(1); count(); } flips += stops > 0; }
    printf("fast flip around the rim: %d of 5 hard stops\n", flips);
    // 5: right stick already pushed (e.g. from stick-checking), then a pass arrives: no shot until the stick comes back through centre
    auto give = [&] { SK->puck.owner = u; SK->puck.x = u->x; SK->puck.y = u->y; SK->puck.hasShot = false; u->gotT = SK->gt; u->gotPass = true; };
    int fired = 0; for (int k = 0; k < 5; k++) { reset(); stick(0, 0); pd.rx = 128 + (k % 2 ? 120 : -120); pd.ry = 128 + (k * 30 - 60); F(20); give(); for (int i = 0; i < 40; i++) { F(1); if (SK->puck.owner != u || SK->puck.hasShot) { fired++; break; } } }
    printf("pass arrives with the right stick already held: %d of 5 shot\n", fired);
    int flick = 0; for (int k = 0; k < 5; k++) { reset(); stick(0, 0); pd.rx = pd.ry = 128; F(5); give(); F(10); for (int i = 0; i < 6; i++) { pd.ry = (unsigned char)(128 + i * 25); F(1); } for (int i = 0; i < 6; i++) { pd.ry = (unsigned char)(255 - i * 40); F(1); } pd.ry = 0; F(2); pd.ry = 128; F(10); flick += SK->puck.owner != u || SK->puck.hasShot; }
    printf("fresh right-stick shot after the catch: %d of 5 shot\n", flick);
    pd.rx = pd.ry = 128;
    // 4: load a check (hold O), tap X: called off, no dash, stamina kept
    reset(); stick(0, 0); F(5); double st0 = u->st; pd.btn = B_CIRCLE; F(20); printf("  loading: ck.dn %d t %.2f owner team %d\n", (int)SK->ck.dn, SK->ck.t, SK->puck.owner ? SK->puck.owner->team : -1); pd.btn = B_CIRCLE | B_CROSS; F(1); pd.btn = B_CIRCLE; F(5); pd.btn = 0; F(10);
    printf("check called off: dash %.2f  stamina %.0f -> %.0f  ck.dn %d\n", u->dash, st0, u->st, (int)SK->ck.dn);
    reset(); st0 = u->st; pd.btn = B_CIRCLE; F(20); pd.btn = 0; F(2); printf("check let go: dash %.2f stamina %.0f -> %.0f\n", u->dash, st0, u->st);
    skQuit(); return 0; }
  if (mode == "v08") { extern bool BJS_active(); extern int slRollT(); extern int slPayT(const int *); extern bool g_camHigh;   // chl_host v08 DIR: a road game (white sweaters, emblems), the casino, the settings, the phone
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 31;
    auto F = [](int n, bool d = true) { for (int i = 0; i < n; i++) { frameStep(d); plat_end_frame(); } };
    auto SH = [&](const std::string &nm) { F(2); g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %s screen %s\n", nm.c_str(), screen.c_str()); };
    ::mode = "pro"; proNew(1, "ROAD TEST", 9, 1); CR->draftDone = true; while (offDay()) proSkipDay();
    for (int k = 0; k < 30 && !proAway(); k++) { proSimGames(1); while (offDay()) proSkipDay(); }
    printf("away %d vs %s\n", (int)proAway(), CR->L[CR->opp].ab.c_str());
    state = ST_MENU; screen = "main"; startGame(); F(30); SH("r0_preview");
    for (int i = 0; i < 3000 && SK && SK->phase != PH_FACEOFF; i++) { if (SK->phase == PH_PREVIEW) SK->tap = true; F(1); }
    for (int i = 0; i < 600 && SK && !(SK->phase == PH_FACEOFF && SK->fo.t > SK->fo.show + .35); i++) F(1); SH("r1_faceoff");
    g_camHigh = true; F(4); SH("r2_high"); g_camHigh = false;
    printf("homeTi %d T0 %s away %d T1 %s away %d\n", SK->homeTi, SK->T[0].ab.c_str(), (int)SK->T[0].awayKit, SK->T[1].ab.c_str(), (int)SK->T[1].awayKit);
    paused = true; pauseTab = 0; F(3); SH("r3_pause"); paused = false; skQuit(); state = ST_MENU; F(10);
    screen = "main"; uiTap("app:14"); F(5); CR->money = 5000; uiTap("cas:bet:2"); uiTap("cas:deal"); F(10); SH("c1_blackjack");
    for (int k = 0; k < 6 && BJS_active(); k++) uiTap("cas:hit"); if (BJS_active()) uiTap("cas:stand"); F(4); SH("c2_bj_done");
    uiTap("cas:tab:1"); uiTap("cas:spin"); F(8); SH("c3_spinning"); F(90); SH("c4_slots");
    { long tot = 0; int n = 20000; for (int k = 0; k < n; k++) { int r[3]; for (int i = 0; i < 3; i++) r[i] = slRollT(); tot += slPayT(r); } printf("slots RTP %.3f\n", tot / (double)n); }
    uiTap("app:0"); screen = "main"; F(5); ::mode = "pro";
    state = ST_MENU; ::mode = "quick"; screen = "settings"; F(5); SH("s1_settings");
    ::mode = "pro"; screen = "main"; proDelete(1); return 0; }
  if (mode == "lookof") {   // chl_host lookof NAME: the look the game gives a player (with any looks.txt lines applied)
    Look L = lookOf(argc > 2 ? argv[2] : "x"); printf("skin %d face %s hair %s haircol %s brows %s structure %s expr %s eyes %s eyecol %s heritage %s (%d%%)\n", L.skin + 1, faceName(L.face), hairName(L.hair), hairCName(L.hairC), browName(L.brow), buildName(L.build), exprName(L.expr), eyeName(L.eye), eyeCName(L.eyeC), herName(L.her), L.herW); return 0; }
  if (mode == "kits") {   // chl_host kits DIR: every club's sweater, standing - eight clubs a page, at home (top) and on the road
    std::string dir = argc > 2 ? argv[2] : "."; state = ST_MENU; screen = "modes"; leagueInit(); for (int i = 0; i < 2; i++) { frameStep(true); plat_end_frame(); }
    const int per = 8; const int nt = (int)TDP.size();
    for (int pg = 0; pg * per < nt; pg++) { g_hostRaster = true; plat_begin_frame(0xff3b291e); ctx.fill(hex("#1f2633")); ctx.fillRect(0, 0, W, H);
      for (int k = 0; k < per && pg * per + k < nt; k++) { const std::string ab = TDP[pg * per + k].ab;
        for (int a = 0; a < 2; a++) { const double cx = W / (double)per * (k + .5), by = H * (a ? .97 : .48);
          const char *st = sk3TeamPreview(cx, by, H * .42, ab, a == 1, a ? 3.0f : .35f, 10 + k, 1.3);
          if (!a) { ctx.align(AL_CENTER); ctx.font(.03 * U); ctx.fill(hex("#f1f5f9")); ctx.fillText(ab, cx, H * .035); ctx.font(.02 * U); ctx.fill(hex("#94a3b8")); ctx.fillText(st, cx, H * .07); } } }
      ctx.flush(); host_shot((dir + "/kits" + std::to_string(pg) + ".ppm").c_str()); }
    return 0; }
  if (mode == "headturn") {   // chl_host headturn DIR: one bare head (face 0, bald) from the front round to the side, and a skater's in his helmet
    std::string dir = argc > 2 ? argv[2] : "."; state = ST_MENU; screen = "modes"; for (int i = 0; i < 2; i++) { frameStep(true); plat_end_frame(); }
    for (int pg = 0; pg < 2; pg++) { g_hostRaster = true; plat_begin_frame(0xff3b291e); ctx.fill(hex("#334155")); ctx.fillRect(0, 0, W, H);
      const float yaws[4] = {0, .7f, 1.57f, 2.6f};
      for (int k = 0; k < 4; k++) { Look L; L.face = pg ? 3 : 0; L.skin = pg ? 3 : 0; L.hair = HAIR_BALD; L.hairC = 1; L.eyeC = pg ? 4 : 0;
        sk3HeadPreview(W / 4.0 * (k + .5), H * .6, H * 1.0, L, yaws[k], false, hex("#1e3a8a")); }
      ctx.flush(); host_shot((dir + "/turn" + std::to_string(pg) + ".ppm").c_str()); }
    return 0; }
  if (mode == "faces") {   // chl_host faces DIR: the six faces close up, bare-headed (light and dark skin) and in a helmet, turned a little
    std::string dir = argc > 2 ? argv[2] : "."; state = ST_MENU; screen = "modes"; for (int i = 0; i < 2; i++) { frameStep(true); plat_end_frame(); }
    for (int pg = 0; pg < 2; pg++) { g_hostRaster = true; plat_begin_frame(0xff3b291e); ctx.fill(hex("#334155")); ctx.fillRect(0, 0, W, H);
      for (int f = 0; f < NFACE; f++) for (int r = 0; r < 2; r++) { Look L; L.face = f; L.skin = pg == 0 ? (r ? 4 : 0) : (r ? 2 : 1); L.hair = (f * 3 + r) % NHAIR; L.hairC = (f + r * 2) % NHAIRC;
          sk3HeadPreview(W / 6.0 * (f + .5), H / 2.0 * (r + .5), H * .46, L, (float)(pg == 0 ? .3 : -.5), pg == 1, hex("#1e3a8a")); }
      ctx.flush(); host_shot((dir + "/faces" + std::to_string(pg) + ".ppm").c_str()); }
    for (int pg = 0; pg < 2; pg++) { g_hostRaster = true; plat_begin_frame(0xff3b291e); ctx.fill(hex("#334155")); ctx.fillRect(0, 0, W, H);   // close up: three to a page
      for (int k = 0; k < 3; k++) { Look L; L.face = pg * 3 + k; L.skin = k == 1 ? 3 : 0; L.hair = k; L.hairC = 1; sk3HeadPreview(W / 3.0 * (k + .5), H * .62, H * 1.25, L, .25f, false, hex("#1e3a8a")); }
      ctx.flush(); host_shot((dir + "/big" + std::to_string(pg) + ".ppm").c_str()); }
    extern uint32_t g_previewShape;
    for (int pg = 0; pg < 2; pg++) { g_hostRaster = true; plat_begin_frame(0xff3b291e); ctx.fill(hex("#334155")); ctx.fillRect(0, 0, W, H);   // one face, twelve builds
      for (int k = 0; k < 12; k++) { Look L; L.face = pg ? 6 + k % 3 : 0; L.skin = k % 4 == 3 ? 3 : 0; L.hair = HAIR_BUZZ; L.hairC = 1; g_previewShape = k ? skHash("p" + std::to_string(k + pg * 20)) | 1u : 0;
        sk3HeadPreview(W / 6.0 * (k % 6 + .5), H / 2.0 * (k / 6 + .55), H * .5, L, .35f, pg == 1 && k >= 6, hex("#1e3a8a")); }
      g_previewShape = 0; ctx.flush(); host_shot((dir + "/shape" + std::to_string(pg) + ".ppm").c_str()); }
    for (int pg = 0; pg < 5; pg++) { g_hostRaster = true; plat_begin_frame(0xff3b291e); ctx.fill(hex("#334155")); ctx.fillRect(0, 0, W, H);   // brows, structures, expressions, eye shapes, eye colours: each in turn
      int n = pg == 0 ? NBROW : pg == 1 ? NBUILD : pg == 2 ? NEXPR : pg == 3 ? NEYE : NEYEC;
      for (int k = 0; k < n; k++) for (int r = 0; r < 2; r++) { Look L; L.face = r ? 2 : 0; L.skin = r ? 3 : 0; L.hair = HAIR_BUZZ; L.hairC = r ? 0 : 2; L.brow = pg == 0 ? k : 0; L.build = pg == 1 ? k : 0; L.expr = pg == 2 ? k : 0; L.eye = pg == 3 ? k : 0; L.eyeC = pg == 4 ? k : pg == 3 ? 4 : 0;
        sk3HeadPreview(W / (double)n * (k + .5), H / 2.0 * (r + .6), H * .62, L, .15f, false, hex("#1e3a8a"));
        ctx.font(.02 * U); ctx.fill(hex("#ffffff")); ctx.align(AL_CENTER); ctx.fillText(pg == 0 ? browName(k) : pg == 1 ? buildName(k) : pg == 2 ? exprName(k) : pg == 3 ? eyeName(k) : eyeCName(k), W / (double)n * (k + .5), H / 2.0 * r + .04 * U); }
      ctx.flush(); host_shot((dir + "/var" + std::to_string(pg) + ".ppm").c_str()); }
    return 0; }
  if (mode == "crestaudit") {   // chl_host crestaudit DIR: each club's jersey crest as worn, on its home and its road sweater (and any that still blend in)
    std::string dir = argc > 2 ? argv[2] : "."; state = ST_MENU; screen = "modes"; for (int i = 0; i < 2; i++) { frameStep(true); plat_end_frame(); }
    for (int lg = 0; lg < 2; lg++) { g_hostRaster = true; plat_begin_frame(0xff3b291e); ctx.fill(hex("#64748b")); ctx.fillRect(0, 0, W, H);
      for (int i = 0; i < NT; i++) { std::string row = lg ? AHL_TD[i] : TD[i]; std::vector<std::string> f; size_t p = 0; while (true) { size_t q = row.find('|', p); f.push_back(row.substr(p, q == std::string::npos ? std::string::npos : q - p)); if (q == std::string::npos) break; p = q + 1; }
        Col col = hex(f[4]), st = hex(f[5]); for (int aw = 0; aw < 2; aw++) { Col bg = aw ? hex("#f4f6f9") : (lum(col) > .78 ? col : col); Col C[ECN]; double bad = crestCols(f[0], col, st, bg, C);
          int cell = i * 2 + aw; double cw = W / 8.0, ch = H / 8.0, x0 = (cell % 8) * cw, y0 = (cell / 8) * ch; ctx.fill(bg); ctx.fillRect(x0 + 2, y0 + 2, cw - 4, ch - 4);
          double R = ch * .4, cx = x0 + cw * .4, cy = y0 + ch / 2; for (auto &t : emblemTrisLite(f[0])) ctx.rawTri(cx + t.x[0] * R, cy - t.y[0] * R, cx + t.x[1] * R, cy - t.y[1] * R, cx + t.x[2] * R, cy - t.y[2] * R, C[t.c].pack());
          ctx.font(.018 * U); ctx.fill(lum(bg) > .5 ? hex("#111111") : hex("#ffffff")); ctx.fillText(f[0], x0 + cw * .72, cy);
          if (bad > .25) printf("blends: %s %s %.2f\n", f[0].c_str(), aw ? "road" : "home", bad);
          if (getenv("CHL_CRK") && f[0] == getenv("CHL_CRK")) { Col C0[ECN]; emblemCols(f[0], col, st, C0); double ar[ECN] = {0}; size_t q = 0, nt = emblemTrisLite(f[0]).size(); for (auto &t : emblemTrisLite(f[0])) { if (q++ < nt * 11 / 20) ar[t.c] += std::fabs((t.x[1] - t.x[0]) * (t.y[2] - t.y[0]) - (t.x[2] - t.x[0]) * (t.y[1] - t.y[0])); }
            for (int k = 0; k < ECN; k++) printf("  %d: %.0f %.0f %.0f area %.3f\n", k, C0[k].r, C0[k].g, C0[k].b, ar[k]); } } }
      ctx.flush(); host_shot((dir + (lg ? "/crest_ahl.ppm" : "/crest_nhl.ppm")).c_str()); }
    return 0; }
  if (mode == "emblems") {   // chl_host emblems DIR: every club's emblem - the NHL and the AHL on a page each, then eight to a page, large
    std::string dir = argc > 2 ? argv[2] : "."; state = ST_MENU; screen = "modes";
    for (int i = 0; i < 2; i++) { frameStep(true); plat_end_frame(); }
    std::vector<std::vector<std::string>> rows;
    for (int lg = 0; lg < 2; lg++) for (int i = 0; i < NT; i++) { std::string row = lg ? AHL_TD[i] : TD[i]; std::vector<std::string> f; size_t p = 0; while (true) { size_t q = row.find('|', p); f.push_back(row.substr(p, q - p)); if (q == std::string::npos) break; p = q + 1; } rows.push_back(f); }
    auto page = [&](const std::string &nm, int i0, int n, int cols, double R, double dx, double dy, double x0, double y0) {
      g_hostRaster = true; plat_begin_frame(0xff3b291e); ctx.fill(hex("#cbd5e1")); ctx.fillRect(0, 0, W, H);
      for (int k = 0; k < n; k++) { const auto &f = rows[(size_t)(i0 + k)]; double cx = x0 + (k % cols) * dx, cy = y0 + (k / cols) * dy;
        drawEmblem(f[0], cx, cy, R, hex(f[4].c_str()), hex(f[5].c_str())); ctx.fill("#0f172a"); ctx.font(R > 60 ? 18 : 13); ctx.textMid(); std::string nick = f[2].rfind(f[1] + " ", 0) == 0 ? f[2].substr(f[1].size() + 1) : f[2]; ctx.fillText(f[0] + (R > 60 ? "  " + nick : ""), cx, cy + R * 1.16 + 8); }
      ctx.flush(); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); };
    { auto t0 = std::chrono::steady_clock::now(); for (auto &f : rows) emblemTris(f[0]); for (auto &f : rows) emblemTrisLite(f[0]); printf("building all %zu emblems (both kinds): %.1f ms\n", rows.size(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); }
    { size_t tot = 0, mx = 0; std::string mk; for (auto &f : rows) { size_t n = emblemTris(f[0]).size(); tot += n; if (n > mx) { mx = n; mk = f[0]; } } printf("emblem triangles: %.0f on average, most %zu (%s)\n", (double)tot / rows.size(), mx, mk.c_str());
      tot = 0; mx = 0; for (auto &f : rows) { size_t n = emblemTrisLite(f[0]).size(); tot += n; if (n > mx) { mx = n; mk = f[0]; } } printf("jersey crests: %.0f on average, most %zu (%s)\n", (double)tot / rows.size(), mx, mk.c_str()); }
    page("emblems_nhl", 0, NT, 8, 46, 115, 130, 78, 62); page("emblems_ahl", NT, NT, 8, 46, 115, 130, 78, 62);
    for (int pg = 0; pg < 2 * NT / 8; pg++) page("emblems_big" + istr(pg), pg * 8, 8, 4, 92, 235, 262, 125, 118);
    return 0; }
  if (mode == "creator") {   // chl_host creator DIR: a new Be a Pro career - the look (step 1) and the player screen (step 2, his idle)
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 4242; ::mode = "pro"; state = ST_MENU; srand(7);
    auto shot = [&](const std::string &nm) { for (int i = 0; i < 6; i++) { frameStep(true); plat_end_frame(); } { frameStep(false); plat_end_frame(); } g_hostRaster = true; { frameStep(true); plat_end_frame(); } g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %s (%s) focus %s\n", nm.c_str(), screen.c_str(), mFocus.c_str()); };
    proDelete(2); screen = "proslots"; uiTap("pslot:2"); shot("k00_look");
    uiTap("look:hair:1"); uiTap("look:hair:1"); uiTap("look:build:1"); uiTap("cturn:1"); for (int i = 0; i < 40; i++) { frameStep(true); plat_end_frame(); } shot("k01_look_turned");
    uiTap("chelm"); shot("k02_helmet"); uiTap("chelm"); uiTap("prand"); shot("k03_random");
    uiTap("pfinish"); shot("k04_info_noname");
    uiTap("pname"); printf("name screen: %s\n", screen.c_str()); for (const char *k : {"key:a", "key:l", "key:e", "key:x", "key:_", "key:^", "key:r", "key:y", "key:a", "key:n"}) uiTap(k); uiTap("namego");
    uiTap("pnum:10"); uiTap("pnum:1"); uiTap("psh:R"); uiTap("ppos:L"); shot("k05_info");
    for (int k = 0; k < 4; k++) { for (int i = 0; i < 40; i++) { frameStep(true); plat_end_frame(); } shot("k06_idle" + istr(k)); }
    uiTap("pname"); uiTap("namecancel"); printf("after cancel: %s name '%s'\n", screen.c_str(), pname.c_str());
    uiTap("pinfoback"); printf("back to look: %s\n", screen.c_str()); uiTap("pfinish"); uiTap("pgo"); printf("started: %s career %s #%d %c %c hair %d\n", screen.c_str(), CR ? CR->nm.c_str() : "-", CR ? CR->num : 0, CR ? CR->pos : '-', CR ? CR->sh : '-', CR ? CR->look.hair : -1);
    proDelete(2); return 0; }
  if (mode == "hair") {   // chl_host hair DIR: every hair style, front and side, on the creator's bust
    std::string dir = argc > 2 ? argv[2] : "."; ::mode = "pro"; state = ST_MENU; extern double g_creatorYaw;
    pname = "Hair Test"; nameFor = "pro"; screen = "pronew";
    auto shot = [&](const std::string &nm) { for (int i = 0; i < 3; i++) { frameStep(true); plat_end_frame(); } { frameStep(false); plat_end_frame(); } g_hostRaster = true; { frameStep(true); plat_end_frame(); } g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); };
    for (int k = 0; k < 4; k++) uiTap("look:skin:1");
    for (int st = 0; st < NHAIR; st++) { for (int y = 0; y < 3; y++) { g_creatorYaw = y == 0 ? .35 : y == 1 ? 1.6 : 2.9; shot("h" + istr(st) + "_" + istr(y)); } uiTap("look:hair:1"); }
    return 0; }
  if (mode == "v07") {   // chl_host v07 DIR: the creator, team goals, messages, the back button
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 777; ::mode = "pro"; state = ST_MENU;
    uint32_t prs = 0; Pad pd; pd.btn = 0; pd.lx = pd.ly = pd.rx = pd.ry = 128; g_hostInput = [&](Pad &p, Touch &t) { p = pd; p.btn = prs; prs = 0; t.n = 0; };
    auto press = [&](uint32_t b) { prs = b; for (int i = 0; i < 2; i++) { frameStep(true); plat_end_frame(); } };
    auto shot = [&](const std::string &scr, const std::string &nm) { if (!scr.empty()) screen = scr; for (int i = 0; i < 16; i++) { frameStep(true); plat_end_frame(); } { frameStep(false); plat_end_frame(); } g_hostRaster = true; { frameStep(true); plat_end_frame(); } g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %s (%s)\n", nm.c_str(), screen.c_str()); };
    pname = "Alex Ryan"; nameFor = "pro"; shot("pronew", "c00_new");
    uiTap("look:skin:1"); uiTap("look:skin:1"); uiTap("look:skin:1"); uiTap("look:skin:1"); uiTap("look:hair:1"); uiTap("look:hair:1"); uiTap("look:hair:1"); uiTap("look:hair:1"); shot("pronew", "c01_dark_curly");
    uiTap("look:face:1"); uiTap("look:face:1"); uiTap("look:face:1"); uiTap("look:hair:-1"); uiTap("look:skin:-1"); uiTap("look:skin:-1"); uiTap("look:skin:-1"); uiTap("look:skin:-1"); uiTap("look:hairc:1"); uiTap("look:hairc:1"); uiTap("look:hairc:1"); shot("pronew", "c02_beard_flow");
    uiTap("look:face:-1"); uiTap("look:hair:1"); uiTap("look:hair:1"); uiTap("look:hairc:1"); uiTap("look:hairc:1"); shot("pronew", "c03_long_red");
    uiTap("look:hair:-1"); uiTap("look:hair:-1"); uiTap("look:hair:-1"); shot("pronew", "c04_bald");
    uiTap("pgo"); printf("career look: skin %d face %d hair %d hc %d  lookOf %d\n", CR->look.skin, CR->look.face, CR->look.hair, CR->look.hairC, lookOf(CR->nm).hair);
    { Look n = lookOf("Darnell Nurse"), m = lookOf("Connor McDavid"); printf("Nurse skin %d hair %d | McDavid skin %d hair %d face %d\n", n.skin, n.hair, m.skin, m.hair, m.face);
      int cnt[NSKIN] = {}, hc[NHAIR] = {}; for (int i = 0; i < 2000; i++) { Look q = lookOf(genName()); cnt[q.skin]++; hc[q.hair]++; } printf("skin spread:"); for (int k : cnt) printf(" %d", k); printf("  hair:"); for (int k : hc) printf(" %d", k); printf("\n"); }
    CR->draftDone = true; screen = "main"; proSimGames(3);
    // a challenge text, taken on, then played out over sims
    for (int k = 0; k < 40 && CR->tgoals.size() < 2; k++) { proSimGames(1); for (int i = (int)CR->texts.size() - 1; i >= 0; i--) if (CR->texts[(size_t)i].gk >= 0 && CR->texts[(size_t)i].ans == -1) { proAnswerText(i, k % 2 ? 2 : 0); break; } }
    printf("team goals: %d (on %d)  texts %d unread %d\n", (int)CR->tgoals.size(), proTeamGoalsOn(), (int)CR->texts.size(), proUnreadTexts());
    for (auto &g : CR->tgoals) printf("  %s: %s  pr %d/%d left %d st %d xp %d $%d\n", g.from.c_str(), tgoalText(g).c_str(), g.pr, g.tg, g.left, g.st, g.xp, g.cash);
    { PText t; t.from = CR->tgoals.empty() ? "Mathieu Joseph" : CR->tgoals[0].from; t.kind = 3; t.day = CR->day; t.season = CR->season; t.gk = 2; t.gt = 9; t.gn = 3; t.body = "The goalie coach says you never shoot. Prove him wrong: 9 shots on goal in 3 games.";
      t.opt[0] = "You're on."; t.opt[1] = "Not this time."; t.opt[2] = "Easy. Make it worth my while."; CR->texts.push_back(t); }
    { TGoal g; g.from = "Leon Draisaitl"; g.k = 0; g.tg = 2; g.pr = 1; g.games = 3; g.left = 2; CR->tgoals.push_back(g); TGoal d = g; d.from = "Zach Hyman"; d.k = 3; d.tg = 6; d.pr = 7; d.st = 1; CR->tgoals.push_back(d); TGoal f = g; f.from = "Evan Bouchard"; f.k = 6; f.tg = 3; f.pr = 1; f.st = 2; CR->tgoals.push_back(f); }
    screen = "main"; uiTap("app:10"); shot("", "c05_msgs");
    press(B_CIRCLE); for (int i = 0; i < 4; i++) { frameStep(true); plat_end_frame(); } printf("after O in Messages: screen %s inPhoneApp %d\n", screen.c_str(), (int)proInPhone());
    uiTap("app:12"); for (int i = 0; i < 4; i++) { frameStep(true); plat_end_frame(); } printf("My Team: screen %s\n", screen.c_str());
    press(B_CIRCLE); for (int i = 0; i < 4; i++) { frameStep(true); plat_end_frame(); } printf("after O in My Team: screen %s inPhoneApp %d\n", screen.c_str(), (int)proInPhone());
    uiTap("app:9"); shot("", "c06_goals");
    proSave(); proDelete(0); return 0; }
  if (mode == "proshots") {   // chl_host proshots DIR: render every Be a Pro / practice screen to DIR/*.ppm
    std::string dir = argc > 2 ? argv[2] : "."; g_rng.s = 4242; ::mode = "pro"; state = ST_MENU;
    auto shot = [&](const std::string &scr, const std::string &nm) { screen = scr; for (int i = 0; i < 16; i++) { frameStep(true); plat_end_frame(); } { frameStep(false); plat_end_frame(); } g_hostRaster = true; { frameStep(true); plat_end_frame(); } g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %s (%s)\n", nm.c_str(), screen.c_str()); };
    screen = "proslots"; shot("proslots", "p00_slots_empty");
    { extern std::string pFirst, pLast; extern int pField; pFirst = "Alex"; pLast = "Ry"; pField = 1; nameFor = "pro"; shot("name", "p00b_name"); }
    pname = "Alex Ryan"; nameFor = "pro"; shot("pronew", "p01_new");
    proNew(0, "ALEX RYAN", 19, 1); setLast("pro", 0); { extern double proBusyT; (void)proBusyT; }
    for (int i = 0; i < 3; i++) { frameStep(false); plat_end_frame(); }
    uiTap("pslot:0"); for (int i = 0; i < 30; i++) { { frameStep(false); plat_end_frame(); } } shot("draft", "p02_draft");
    CR->draftDone = true; proSimGames(10); for (int i = 0; i < 30 && !offDay(); i++) proSimGames(1);
    shot("main", "p03_hub"); CR->xp = 5000; CR->money = 3000; shot("upg", "p04_upgrades"); uiTap("utab:1"); shot("upg", "p05_perks"); uiTap("utab:0");
    shot("train", "p06_train"); shot("shop", "p07_shop"); uiTap("gcat:3"); shot("shop", "p07b_shop_helm"); uiTap("gcat:5"); shot("shop", "p07c_shop_chest"); uiTap("gcat:0"); shot("office", "p08_office"); uiTap("off:neg"); shot("neg", "p09_neg"); shot("ntc", "p10_ntc"); uiTap("nav:treq"); uiTap("tq:3"); uiTap("tq:7"); shot("treq", "p11_treq");
    shot("toff", "p12_offers"); uiTap("nav:sched"); shot("sched", "p13_sched");
    for (int t = 0; t < 9; t++) { uiTap("stab:" + istr(t)); shot("stand", "p14_stand" + istr(t)); }
    uiTap("slg:1"); for (int t : {3, 4, 7}) { uiTap("stab:" + istr(t)); shot("stand", "p14_ahl" + istr(t)); } uiTap("slg:0");
    CR->hasTrade = true; CR->trade.from = CR->me; CR->trade.to = orgOf(CR->me); CR->trade.title = "CALLED UP"; CR->trade.why = "12 points in 20 games forced the " + CR->L[orgOf(CR->me)].n + "' hand. Welcome to the NHL!"; CR->trade.ret.clear(); shot("trade", "p15_callup"); CR->hasTrade = false;
    CR->hasTrade = true; CR->trade.from = CR->me; CR->trade.to = (CR->me + 5) % 32; CR->trade.why = "The team made an offer your club could not refuse."; CR->trade.ret = {"Some Guy", "Other Guy"}; CR->trade.title = "TRADE ALERT"; shot("trade", "p15_trade"); CR->hasTrade = false;
    ::mode = "pro"; while (offDay()) proSkipDay(); startGame(); printf("game started %d\n", SK != nullptr); for (int i = 0; i < 400; i++) { frameStep(false); plat_end_frame(); } g_autoplay = true; for (int i = 0; i < 1500; i++) { frameStep(false); plat_end_frame(); } g_hostRaster = true; { frameStep(true); plat_end_frame(); } g_hostRaster = false; host_shot((dir + "/p20_game.ppm").c_str());
    skQuit(); for (int i = 0; i < 5; i++) { frameStep(false); plat_end_frame(); } g_hostRaster = true; { frameStep(true); plat_end_frame(); } g_hostRaster = false; host_shot((dir + "/p21_result.ppm").c_str()); printf("result %s\n", screen.c_str());
    proSimGames(80); proSimGames(10); proSimGames(10); proSimGames(10); proSimGames(10); shot("main", "p16_hub_po"); uiTap("nav:stand"); shot("stand", "p17_bracket"); uiTap("slg:0"); shot("stand", "p17_bracket_nhl"); uiTap("slg:1");
    for (int i = 0; i < 20 && CR->phase == "po"; i++) proSimGames(5); shot("main", "p18_hub_over");
    ::mode = "quick"; shot("modes", "p19_mainmenu");
    CR->phase = "retired"; CR->retWhy = "age"; shot("retired", "p22_retired");
    ::mode = "practice"; g_autoplay = false; shot("main", "q00_practice");
    for (int k = 0; k < 3; k++) { pracKind = k; startGame(); g_autoplay = true; for (int i = 0; i < 260; i++) { frameStep(false); plat_end_frame(); } g_hostRaster = true; { frameStep(true); plat_end_frame(); } g_hostRaster = false; host_shot((dir + "/q0" + istr(k + 1) + "_drill.ppm").c_str()); skQuit(); state = ST_MENU; }
    return 0;
  }
  if (mode == "script") {   // chl_host script DIR "tokens": wN wait, X O SQ TR U D L R LB RB ST press, tX,Y tap, hX,Y,N hold, sNAME shot, auto, menu (wait for the menus), focus
    std::string dir = argc > 2 ? argv[2] : "."; std::string sc = argc > 3 ? argv[3] : ""; g_rng.s = 99;
    std::vector<std::string> tk; { std::string cur; for (char ch : sc) { if (ch == ' ') { if (!cur.empty()) tk.push_back(cur); cur.clear(); } else cur += ch; } if (!cur.empty()) tk.push_back(cur); }
    uint32_t hold = 0; int stickX = 128, stickY = 128, rX = 128, rY = 128; float tx_ = -1, ty_ = -1; int tn = 0; g_hostRaster = false;
    g_hostInput = [&](Pad &p, Touch &t) { p.btn = hold; p.lx = stickX; p.ly = stickY; p.rx = rX; p.ry = rY; if (tn > 0) { t.n = 1; t.p[0] = {7, tx_, ty_}; tn--; } };
    auto step = [&](int n) { for (int i = 0; i < n; i++) frameStep(true); };
    std::map<std::string, uint32_t> B = {{"X", B_CROSS}, {"O", B_CIRCLE}, {"SQ", B_SQUARE}, {"TR", B_TRIANGLE}, {"U", B_UP}, {"D", B_DOWN}, {"L", B_LEFT}, {"R", B_RIGHT}, {"LB", B_L}, {"RB", B_R}, {"ST", B_START}};
    step(5);
    for (auto &s : tk) {
      if (s[0] == 'w' && isdigit(s[1])) step(atoi(s.c_str() + 1));
      else if (B.count(s)) { hold = B[s]; step(1); hold = 0; step(2); }
      else if (s[0] == 't' && isdigit(s[1])) { tx_ = atof(s.c_str() + 1); ty_ = atof(strchr(s.c_str(), ',') + 1); tn = 2; step(3); }
      else if (s[0] == 'h' && isdigit(s[1])) { const char *c1 = strchr(s.c_str(), ','); tx_ = atof(s.c_str() + 1); ty_ = atof(c1 + 1); tn = atoi(strchr(c1 + 1, ',') + 1); step(tn + 2); }
      else if (s == "qsprint") printf("sprint %d puck %d\n", SK && SK->user ? (int)SK->user->sprint : -1, SK && SK->user ? (int)(SK->puck.owner == SK->user) : -1);
      else if (s[0] == 's') { g_hostRaster = true; step(1); g_hostRaster = false; std::string p = dir + "/" + s.substr(1) + ".ppm"; host_shot(p.c_str()); printf("shot %s  state %d mode %s screen %s focus %s coins %.0f\n", s.c_str() + 1, (int)state, ::mode.c_str(), screen.c_str(), mFocus.c_str(), UT ? UT->coins : -1.0); }
      else if (s.rfind("rs", 0) == 0 && s.size() > 2 && isdigit(s[2])) { rX = atoi(s.c_str() + 2); rY = atoi(strchr(s.c_str(), ',') + 1); step(1); }   // rsX,Y: hold the right stick there
      else if (s.rfind("ls", 0) == 0 && s.size() > 2 && isdigit(s[2])) { stickX = atoi(s.c_str() + 2); stickY = atoi(strchr(s.c_str(), ',') + 1); step(1); }
      else if (s == "auto") g_autoplay = true;
      else if (s == "noauto") g_autoplay = false;
      else if (s == "Lon") hold |= B_L; else if (s == "Loff") hold &= ~B_L;
      else if (s == "Ron") hold |= B_R; else if (s == "Roff") hold &= ~B_R;
      else if (s == "Xon") hold |= B_CROSS; else if (s == "Xoff") hold &= ~B_CROSS;
      else if (s == "waitgtop") { long n = 0; g_autoplay = true;   // until the away goalie is out at the top of his crease, set, with the puck coming at him
        while (SK && n++ < 60000) { const Goalie &q = SK->T[1].g; double d = std::fabs(q.x - SK->puck.x); if (SK->phase == PH_PLAY && std::fabs(q.x - (RK.L - RK.gl)) > RK.crD - .9 && d > 28 && d < 50 && std::fabs(q.mv) < 1 && !q.hasAn && !q.hasRq && SK->puck.owner && SK->puck.owner->team == 0) break; step(1); }
        printf("goalie top after %ld frames depth %.1f\n", n, SK ? std::fabs(SK->T[1].g.x - (RK.L - RK.gl)) : 0); }
      else if (s == "gdbg") { extern void skGoalieDbg(Goalie &, char *, int); char b[300]; if (SK) { skGoalieDbg(SK->T[1].g, b, sizeof b); printf("%s\n", b); } }
      else if (s.rfind("waitdist", 0) == 0) { double lim = atof(s.c_str() + 8); long n = 0; g_autoplay = true;   // until the puck is carried in on the away net, closer than N ft
        while (SK && n++ < 60000) { double gx = RK.L - RK.gl, dd = hyp(SK->puck.x - gx, SK->puck.y - RK.cy); if (SK->phase == PH_PLAY && SK->puck.owner && SK->puck.owner->team == 0 && SK->puck.x < gx && dd < lim) break; step(1); }
        printf("dist<%g after %ld frames, goalie %.1f ft out\n", lim, n, SK ? (RK.L - RK.gl) - SK->T[1].g.x : 0); }
      else if (s.rfind("waitside", 0) == 0) { int sg = s[8] == 'L' ? 1 : -1; long n = 0; g_autoplay = true;   // until the puck is carried on one side of the away net, 20-40 ft out
        while (SK && n++ < 80000) { double gx = RK.L - RK.gl, ex = gx - SK->puck.x, ey = (SK->puck.y - RK.cy) * sg, dd = hyp(ex, ey); const Goalie &q = SK->T[1].g;
          if (SK->phase == PH_PLAY && SK->puck.owner && SK->puck.owner->team == 0 && ex > 6 && ey > 12 && dd < 40 && dd > 18 && !q.hasAn && !q.hasRq && std::fabs(q.mv) < 1.5) break; step(1); }
        if (SK) printf("side %c after %ld frames: goalie y %+.1f face %.0f deg\n", s[8], n, SK->T[1].g.y - RK.cy, SK->T[1].g.face * 57.3); }
      else if (s == "waitgoal") { long n = 0; g_autoplay = true; while (SK && n++ < 60000 && SK->phase != PH_GOAL) step(1); printf("goal after %ld frames\n", n); }
      else if (s == "waitpuck") { long n = 0; g_autoplay = true; while (SK && n++ < 20000 && !(SK->phase == PH_PLAY && SK->puck.owner == SK->user && skInZone(SK->user))) step(1); g_autoplay = false; printf("puck after %ld frames\n", n); }
      else if (s.rfind("press", 0) == 0) { uint32_t keep = hold; hold |= B[s.substr(5)]; step(1); hold = keep; step(1); }
      else if (s == "rot") { for (int i = 0; i <= 12; i++) { double a = i / 12.0 * 2 * PI; stickX = 128 + (int)(120 * std::cos(a)); stickY = 128 + (int)(120 * std::sin(a)); step(1); } stickX = stickY = 128; step(1); }
      else if (s == "who") { if (SK) printf("  puck owner %s  spin %.2f  feed:", SK->puck.owner ? SK->puck.owner->nm.c_str() : "-", SK->user ? SK->user->spin : -1); for (auto &f : feed) printf(" [%s]", f.txt.c_str()); printf("\n"); }
      else if (s.rfind("cstat", 0) == 0) { int N = atoi(s.c_str() + 5), own = 0, call = 0; bool shot = false; g_autoplay = true;
        for (int i = 0; i < N && SK; i++) { frameStep(i % 50 == 0 && !shot); plat_end_frame(); if (SK && SK->puck.owner == SK->user) { own++; bool any = false; for (Skater *q : SK->T[0].on) if (q->call > 0) any = true; if (any) { call++; if (!shot && call == 30) { shot = true; g_hostRaster = true; frameStep(true); g_hostRaster = false; host_shot((dir + "/call.ppm").c_str()); } } } }
        printf("owned %d frames, a teammate calling in %d\n", own, call); }
      else if (s == "calls") { if (SK) for (Skater *q : SK->T[0].on) printf("  %s role %d call %.2f mate0 %d\n", q->nm.c_str(), (int)q->role, q->call, skMateFor(0) == q); }
      else if (s == "menu") { long n = 0; while (state == ST_PLAY && n++ < 200000) { frameStep(false); plat_end_frame(); } step(30); printf("game over after %ld frames: screen %s  rs %d-%d cash %d\n", n, screen.c_str(), rs.hs, rs.as, rs.cash); }
      else if (s == "focus") { printf("focus %s  btns", mFocus.c_str()); for (auto &b : btns) printf(" %s", b.id.c_str()); printf("\n"); }
    }
    return 0;
  }
  if (mode == "portcrest") {   // chl_host portcrest FILE TEAM: a card portrait drawn big (his crest, from your own logo), and the 2D logo beside it
    std::vector<PortTri> M; g_portTeam = argv[3]; sk3Portrait(M, hex("#1d3a8a"), hex("#ffffff"), skinTone(0), false, 4, false, "TEST PLAYER", 0); g_portTeam.clear();
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; for (auto &q : M) for (int i = 0; i < 3; i++) { x0 = std::min(x0, q.x[i]); x1 = std::max(x1, q.x[i]); y0 = std::min(y0, q.y[i]); y1 = std::max(y1, q.y[i]); }
    plat_begin_frame(0xff202020); g_hostRaster = true; double k = 1500 / (y1 - y0);   // (zoomed on his chest)
    for (auto &q : M) ctx.rawTri3((float)(330 + (q.x[0] - (x0 + x1) / 2) * k), (float)(-280 + (q.y[0] - y0) * k), q.c[0], (float)(330 + (q.x[1] - (x0 + x1) / 2) * k), (float)(-280 + (q.y[1] - y0) * k), q.c[1], (float)(330 + (q.x[2] - (x0 + x1) / 2) * k), (float)(-280 + (q.y[2] - y0) * k), q.c[2]);
    drawEmblem(argv[3], 760, 140, 110, hex("#1d3a8a"), hex("#ffffff"), 1); drawEmblem(argv[3], 760, 330, 40, hex("#1d3a8a"), hex("#ffffff"), 1); drawEmblem(argv[3], 760, 430, 14, hex("#1d3a8a"), hex("#ffffff"), 1);
    ctx.frame(); host_shot(argv[2]); return 0; }
  if (mode == "utview") {   // chl_host utview DIR: the 3D card viewer at several tilts, rarities and both sides
    std::string dir = argc > 2 ? argv[2] : "."; utNew(2, "TEST CLUB"); UTX &X = *UT; state = ST_MENU; ::mode = "ut"; screen = "utroster";
    const UTPDef *star = nullptr; for (auto *P : UT_CUR) if (P->pos == 'F' && (!star || P->ov > star->ov)) star = P;
    auto shot = [&](int r, int rx, int ry, double base, const std::string &nm) {
      X.cards.push_back({X.n++, star->k, r}); utExOpen(X.cards.back().u, 40, 60, 80); utEx.t0 = now() - 2000;
      g_pad.rx = rx; g_pad.ry = ry; double a = (rx - 128) / 127.0, b = (ry - 128) / 127.0; auto dz = [](double v) { return std::fabs(v) < .16 ? 0.0 : (v - (v > 0 ? .16 : -.16)) / .84; };
      utEx.yaw = -dz(a) * .6; utEx.pitch = dz(b) * .42; utEx.base = utEx.baseT = base; utEx.latch = true;
      for (int i = 0; i < 3; i++) { utEx.lt = now(); frameStep(true); plat_end_frame(); }
      utEx.lt = now(); g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %s\n", nm.c_str()); utExOnF = false; };
    { extern void utTestSheet(const std::string &k, int r0, int r1); for (int pass = 0; pass < 2; pass++) { g_hostRaster = true; plat_begin_frame(0); utTestSheet(star->k, pass ? 3 : 0, pass ? 4 : 2); ctx.frame(); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/sheet" + istr(pass) + ".ppm").c_str()); } }
    shot(0, 128, 128, 0, "v0_worn_flat"); shot(3, 40, 90, 0, "v1_rare_tilt"); shot(4, 220, 160, 0, "v2_epic_tilt"); shot(5, 60, 200, 0, "v3_leg_tilt");
    shot(6, 30, 60, 0, "v4_secret_tilt"); shot(6, 200, 128, 0, "v5_secret_tilt2"); shot(5, 128, 128, 1.3, "v6_flipping"); shot(5, 90, 150, PI, "v7_back");
    return 0; }
  if (mode == "utopen") {   // chl_host utopen DIR: frames of the pack opening (by pack and best rarity) and the foil shop
    std::string dir = argc > 2 ? argv[2] : "."; utNew(2, "TEST CLUB"); UTX &X = *UT; X.coins = 99999; state = ST_MENU; ::mode = "ut";
    auto shotAt = [&](double tt, const std::string &nm) { screen = "utopen"; utOpenOn = true; for (int i = 0; i < 3; i++) { utOpen.t0 = now() - tt * 1000; frameStep(true); plat_end_frame(); }
      utOpen.t0 = now() - tt * 1000; g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %s\n", nm.c_str()); };
    for (int t : {1, 3, 4}) { X.inv.push_back(t); utInvOpen(t); utOpen.all = false; utOpen.done = false;
      if (t == 3) for (auto &o : utOpen.cards) o.c.r = std::min(o.c.r, 3);   // a modest Elite pack
      for (double tt : {.5, 1.0, 1.25, 1.55, 1.8, 1.95, 2.15, 4.0}) shotAt(tt, "o" + istr(t) + "_" + istr((int)(tt * 100))); }
    X.inv.push_back(1); utInvOpen(1); for (auto &o : utOpen.cards) o.c.r = 6; for (double tt : {1.3, 1.6}) shotAt(tt, "osecret_" + istr((int)(tt * 100)));
    utOpenOn = false; screen = "utpacks"; for (int i = 0; i < 17; i++) { frameStep(true); plat_end_frame(); } g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/shop.ppm").c_str());
    X.inv = {0, 1, 2, 3, 4, 5}; screen = "utinv"; for (int i = 0; i < 17; i++) { frameStep(true); plat_end_frame(); } g_hostRaster = true; frameStep(true); plat_end_frame(); g_hostRaster = false; host_shot((dir + "/inv.ppm").c_str());
    return 0; }
  if (mode == "utsim") {   // chl_host utsim: a new file's OVR, pack odds (AHL / NHL / NHL stars) and a training camp run
    utNew(2, "TEST CLUB"); UTX &X = *UT; printf("new file: team OVR %d, cards:", utTeamOv(X)); for (auto &c : X.cards) printf(" %s(%d)", c.p.c_str(), utOv(c)); printf("\n");
    for (int t = 0; t < 6; t++) { int n = 0, nhl = 0, star = 0, ahl = 0, leg = 0, maxSt = 0, ahlTop = 0; double ov = 0;
      for (int k = 0; k < 6000; k++) { size_t c0 = X.cards.size(); X.inv.push_back(t); utInvOpen(t); utOpenOn = false; int st = 0;
        for (size_t i = c0; i < X.cards.size(); i++) { const UTPDef *P = UTM(X.cards[i].p); n++; ov += utOv(X.cards[i]); if (P->leg) leg++; else if (P->ahl) { ahl++; if (P->ov >= 67) ahlTop++; } else { nhl++; if (P->ov >= 85) { star++; st++; } } }
        maxSt = std::max(maxSt, st); X.cards.resize(c0); }
      printf("%-9s cards %5d  AHL %5.1f%% (AHL stars 67+ %4.1f%%)  NHL %5.1f%%  NHL stars %5.2f%% (max %d/pack)  legends %4.1f%%  avg card OVR %.1f\n", UT_PACKS[t].n, n, 100.0 * ahl / n, 100.0 * ahlTop / n, 100.0 * nhl / n, 100.0 * star / n, maxSt, 100.0 * leg / n, ov / n); }
    // camp: send the 2nd-best forward, play 3 games
    for (auto *P : UT_AHL) if (P->pos == 'F' && P->ov == 64) { X.cards.push_back({X.n++, P->k, 0}); break; }   // a spare forward
    UCard c0 = X.cards[0]; int before = utOv(c0); std::string why; printf("camp ok: %d %s\n", utCampOk(c0, &why), why.c_str());
    utCampStart(c0.u, 1); printf("camp started: left %d, in lineup %d, full %d\n", X.campLeft, (int)(std::find(X.ro.begin(), X.ro.end(), c0.u) != X.ro.end()), utFull(X));
    for (int g = 0; g < 3; g++) { utPickSet(X.opp[1]); utAfter(true, false); }
    printf("after 3 games: left %d, OVR %d -> %d, trained bits %d, again ok %d (%s)\n", X.campLeft, before, utOv(c0), X.tm[c0.p], utCampOk(c0, &why), why.c_str());
    if (argc > 2) { std::string dir = argv[2]; state = ST_MENU; ::mode = "ut";
      auto shot = [&](const std::string &scr, const std::string &nm) { screen = scr; for (int i = 0; i < 16; i++) { frameStep(true); plat_end_frame(); } { frameStep(false); plat_end_frame(); } g_hostRaster = true; { frameStep(true); plat_end_frame(); } g_hostRaster = false; host_shot((dir + "/" + nm + ".ppm").c_str()); printf("shot %s (%s)\n", nm.c_str(), screen.c_str()); };
      shot("main", "u00_hub"); shot("utpacks", "u01_shop"); utCampSel = X.cards[1].u; shot("utcamp", "u02_camp_pick"); utCampStart(X.cards[1].u, 0); shot("utcamp", "u03_camp_on");
      utMenuOnF = true; utMenu = UMenu(); utMenu.u = X.cards[2].u; utMenu.x = W * .1; utMenu.y = H * .2; utMenu.w = .3 * U; shot("utroster", "u04_menu"); utMenuOnF = false;
      X.inv.push_back(5); X.inv.push_back(1); shot("utinv", "u05_inv"); utInvOpen(5); utOpen.all = true; utOpen.t0 = 0; shot("utopen", "u06_cup_pack"); }
    utSave(); return 0; }
  if (mode == "utcheck") {   // card ratings, salaries, perks and CPU team OVRs, to compare with the legacy build
    std::vector<std::string> keys; for (size_t i = 0; i < UTP.size(); i += 7) keys.push_back(UTP[i].k);
    for (auto &k : keys) for (int r : {0, 3, 6}) { UCard c{1, k, r}; const URat &R = utRat(c); std::string s = k + " r" + istr(r) + " ovr " + istr(R.ovr) + " ar " + R.ar + " sal " + fixed(utSal(c), 1) + " |";
      if (R.goalie) for (auto q : UT_GK) s += " " + istr(R.get(q)); else { for (auto q : UT_SK) s += " " + istr(R.get(q)); s += " " + istr(R.rt.bhp) + " " + istr(R.rt.bha); }
      s += " pk"; for (auto &e : pkCard(c)) s += std::string(" ") + PERKS[e.id].id + istr(e.t); printf("%s\n", s.c_str()); }
    for (int cap : {24, 40, 1000}) { UTX X; X.hasCap = true; X.cap = cap; for (size_t i = 0, u = 1; i < UTP.size(); i += 11, u++) if (!UTP[i].dr) X.cards.push_back({(int)u, UTP[i].k, (int)(i % 7)});
      utAuto(X); std::string s = "auto " + istr(cap) + ":"; for (int u : X.ro) s += " " + istr(u); printf("%s  team %d pay %.1f\n", s.c_str(), utTeamOv(X), utPay(X)); }
    for (int i = 0; i < 40; i++) { UOpp o; o.ov = 50 + i; o.seed = 1000003.0 * i + 17; printf("opp %d %.0f %d\n", o.ov, o.seed, utOppOv(o)); }
    return 0;
  }
  if (mode == "shots") {
    std::string dir = argc > 2 ? argv[2] : "."; std::vector<int> want; for (int i = 3; i < argc; i++) want.push_back(atoi(argv[i]));
    g_rng.s = 777; long fr = 0;
    // menu: wait, then X to start; then the CPU plays your skater (the screens are what you'd see)
    g_hostInput = [&](Pad &p, Touch &) { if (fr == 20 || fr == 21) p.btn = 0; if (fr == 22) p.btn = B_CROSS; if (fr > (getenv("CHL_LATE") ? 140 : 60)) g_autoplay = true; };
    int maxf = want.empty() ? 0 : *std::max_element(want.begin(), want.end());
    for (fr = 0; fr <= maxf; fr++) {
      g_hostRaster = std::find(want.begin(), want.end(), (int)fr) != want.end();
      frameStep(true);
      for (int w : want) if (w == fr) { std::string p = dir + "/f" + istr(fr) + ".ppm"; host_shot(p.c_str());
        printf("frame %ld: state %d phase %d  tris %ld glyphs %ld calls %ld  cache %zu (%.1f MB)\n", fr, (int)state, SK ? (int)SK->phase : -1, g_hostTris, g_hostGlyphs, g_hostCalls, ctx.cacheSize(), ctx.cacheBytes() / 1048576.0); }
      g_hostTris = g_hostGlyphs = g_hostCalls = 0;
    }
    return 0;
  }
  if (mode == "human") {   // a scripted player on the pad: faceoffs on time, stick shots, slap shots, dekes, passes, checks
    int n = argc > 2 ? atoi(argv[2]) : 5; g_rng.s = 4242; long tot[6] = {0};
    int phase = 0; long fr = 0;
    g_hostInput = [&](Pad &p, Touch &) {
      if (!SK || state != ST_PLAY) return;
      Game &G = *SK; Skater *u = G.user; if (!u) return;
      auto stick = [&](double wx, double wy, int &sx, int &sy) { double m = hyp(wx, wy); if (m < 1e-6) { sx = sy = 128; return; } wx /= m; wy /= m; sx = 128 + (int)(wy * 127); sy = 128 - (int)(wx * 127); };   // world -> stick (screen up = +x)
      if (G.phase == PH_PREVIEW || G.phase == PH_INTRO) { if (fr % 20 == 0) p.btn = B_CROSS; return; }
      if (G.phase == PH_FACEOFF) { double drop = G.fo.show + G.fo.close; if (std::fabs(G.fo.t - drop) < .03) p.btn = B_CROSS; return; }
      Puck &P = G.puck; bool mine = P.owner == u;
      if (mine) {
        double ax = attackX(0), dn = hyp(ax - u->x, RK.cy - u->y);
        stick(ax - 12 - u->x, RK.cy - u->y, p.lx, p.ly);
        if (dn > 60) p.btn |= B_R;
        // shooting stick: push up (wrist) or pull back (slap), slide it sideways to aim, let go to shoot
        if (dn < 38) { phase++; int k = phase % 30; bool sl = (phase / 30) % 3 == 2; if (k >= 3 && k < (sl ? 20 : 10)) { p.ry = sl ? 230 : 25; p.rx = 128 + ((phase / 30) % 2 ? 80 : -80) * (k > 5); } }
        else phase = 0;
        if (fr % 97 == 0) p.btn |= B_SQUARE;
        if (fr % 151 == 0) p.btn |= B_TRIANGLE;
        if (fr % 173 == 0) p.btn |= B_CROSS;
      } else {
        stick(P.x - u->x, P.y - u->y, p.lx, p.ly);
        if (hyp(P.x - u->x, P.y - u->y) > 25) p.btn |= B_R;
        if (P.owner && P.owner->team == 1 && hyp(P.owner->x - u->x, P.owner->y - u->y) < 8) { if ((fr / 40) % 2 == 0) { if ((fr / 8) % 3 == 0) p.btn |= B_CIRCLE; } else { p.btn |= B_R | B_L; p.rx = (fr / 6) % 2 ? 250 : 5; } }
        if (fr % 301 == 0) p.btn |= B_SQUARE;   // a block
        if (G.hasBat && G.bat.user) p.lx = (fr / 3) % 2 ? 255 : 0;
      }
    };
    for (int gi = 0; gi < n; gi++) { skStart(); state = ST_PLAY; long f = 0;
      while (state == ST_PLAY && f < 200000) { if (SK) { tot[3] = SK->me.shots; } frameStep(false); plat_end_frame(); f++; fr++; }
      tot[0] += RS.f.g; tot[1] += RS.f.a; tot[2] += RS.f.sog; tot[4] += RS.f.hits; tot[5] += RS.f.fow; printf("game %d: %d-%d  you %dG %dA %d SOG %d hits  faceoffs %d/%d\n", gi, RS.hs, RS.as, RS.f.g, RS.f.a, RS.f.sog, RS.f.hits, RS.f.fow, RS.f.fot); }
    return 0;
  }
  if (mode == "pause") {   // a game, then START and the pause tabs
    std::string dir = argc > 2 ? argv[2] : "."; long fr = 0; g_rng.s = 99;
    g_hostInput = [&](Pad &p, Touch &) { if (fr == 22) p.btn = B_CROSS; if (fr > 60) g_autoplay = true; if (fr == 700) p.btn = B_START; if (fr == 720) p.btn = B_R; if (fr == 740) p.btn = B_R; };
    for (fr = 0; fr <= 760; fr++) { g_hostRaster = fr == 710 || fr == 730 || fr == 750; frameStep(true); if (fr == 710 || fr == 730 || fr == 750) { std::string p = dir + "/p" + istr(fr) + ".ppm"; host_shot(p.c_str()); } }
    return 0;
  }
  if (mode == "bench") {
    int n = argc > 2 ? atoi(argv[2]) : 600; g_rng.s = 5; g_autoplay = true; skStart(); state = ST_PLAY;
    for (int i = 0; i < 400; i++) { frameStep(false); plat_end_frame(); }   // past the preview and the intro into play
    auto t0 = std::chrono::steady_clock::now(); long tris = 0;
    g_hostRaster = getenv("CHL_RASTER") != nullptr;
    for (int i = 0; i < n && state == ST_PLAY; i++) { frameStep(true); tris += g_hostTris; g_hostTris = 0; }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    extern long g_host3d; printf("%d frames, %.2f ms/frame on this PC (incl. the software rasterizer), %ld tris/frame (+%ld GPU 3D), cache %zu blocks %.1f MB\n", n, ms / n, tris / n, g_host3d / n, ctx.cacheSize(), ctx.cacheBytes() / 1048576.0);
    return 0;
  }
  return 0;
}
