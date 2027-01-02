// CHL 2026 native - the forward (skater) game: types and shared state.
// Ported from the web build's SK engine. World units are feet: the rink runs along x (0..200), its width
// along y (0..85). Team 0 is yours (defends the left net, attacks right).
#pragma once
#include "util.h"
#include "canvas.h"
#include "platform.h"
#include "audio.h"
#include <map>
#include <memory>
#include <array>
#include <functional>

extern Canvas ctx;
extern float W, H, U, safeTop;
constexpr bool IS_VITA = true;
// the frame-rate setting's two speeds: the cap and unlocked (Vita 30 / 60; Android handhelds 60 / 120)
#if defined(__ANDROID__) || defined(CHL_GODOT)
#define FPS_LO "60"
#define FPS_HI "120"
#else
#define FPS_LO "30"
#define FPS_HI "60"
#endif   // controls and hints are the Vita's (the host test build reads a virtual pad)
extern double g_nowMs;           // this frame's clock (performance.now())
inline double now() { return g_nowMs; }

// ---- rink
// The net and crease are sized to the players (who are drawn a little larger than life on the full-size rink): a
// net 8.2 ft wide and 5.3 tall on screen, a crease 4.8 ft deep that ends at the posts.
struct Rink { double L = 200, Wd = 85, cr = 28, gl = 11, netD = 2.6, cy = 42.5, post = 4.1, crS = 3.6, crD = 4.8; };
constexpr Rink RK{};
constexpr double SK_PER = 120, SK_K = .8, SK_SPR = 1.5, SK_BH = 3.6, SK_GH = 9, PG = 32, PZ = 2.92, SK_BLUE = 70, SPIN_T = .55, SK_BLK = 1.15, SK_PEN = 20;
// the goal crease, as an outline out from the middle of the goal line (x: out from the line, y: across): it starts
// at the posts, runs straight out (crS) and closes with a flat arc (crD out) (the NHL shape, but only as wide as the
// net - it ends at the posts). n points, side to side
inline int creaseOutline(double *x, double *y, int nArc = 10) {
  const double w = RK.post, sx = RK.crS, top = RK.crD, xc = (top * top - sx * sx - w * w) / (2 * (top - sx)), R = top - xc, a1 = std::atan2(w, sx - xc);
  int n = 0; x[n] = 0; y[n++] = -w;
  for (int i = 0; i <= nArc; i++) { double a = -a1 + 2 * a1 * i / nArc; x[n] = xc + std::cos(a) * R; y[n++] = std::sin(a) * R; }
  x[n] = 0; y[n++] = w; return n;
}
inline double attackX(int t) { return t == 0 ? RK.L - RK.gl : RK.gl; }
inline double defendX(int t) { return t == 0 ? RK.gl : RK.L - RK.gl; }
inline double tdir(int t) { return t == 0 ? 1 : -1; }

#include "league.h"

enum Role { R_C, R_LW, R_RW, R_X, R_F };
inline const char *roleName(Role r) { static const char *n[] = {"C", "LW", "RW", "X", "F"}; return n[r]; }

struct PkLabel { std::string n; int id = 0; Col c; double t = 0, at = -99; int uid = 0; };
struct Deke { double t = 0, s = 1, rel = -1, end = -1, d0 = 0; bool drag = false; };
struct Waypt { double x, y; };

struct Skater {
  int team = 0; Role role = R_C; Src *src = nullptr; bool user = false; std::string nm; bool star = false; Attr at;
  double x = 0, y = 0, vx = 0, vy = 0, ang = 0, stun = 0, cool = 0, dash = 0, dcd = 0, dx = 0, dy = 0, ph = 0;
  std::vector<PerkE> pks; char sh = 'L'; Tend tend = TD_REB; double lane = 0, dec = 0, poke = 0, pokeA = 0, st = 100, stT = 0;
  bool sprint = false, wantSprint = false, tired = false; double wind = 0, windT = 0, wl = 0; std::vector<double> pokes;
  double spin = 0, spinCd = 0, block = 0, blkA = 0, hitPow = 1, lostT = -9, passT = -9, hitT = -9, chopT = 0;
  double gotT = -99; bool gotPass = false; double aiCh = -1; struct { double x, y, ch, h; } windAim{0, 0, -1, .3};
  double folK = 0, folT = 0; int shK = 0, wk = 0; /* shK: the shot he just took (0 wrist, 1 slap, 2 backhand); wk: the wind-up (0 wrist pull, 1 slap backswing) */ bool hasDk = false; Deke dk; double dkCd = 0, dkLat = 0, dkF = 0; bool dkHeld = false;
  bool swOn = false, back = false; double bx = 0, by = 0; double drib = 0, dbS = 0, dbT = 0, lax = 0, laxT0 = 0, fakeA = 0, cel = 0, celPh = 0, aiMv = 0, swT = 0, aiBehind = 0; int swDir = 1; bool bot = false; double bvx = 0, bvy = 0;   /* bot: a practice drill moves him (bvx/bvy), not the AI */   /* cel: celebrating - stick up over his head (celPh: the pump) */   /* drib: protecting it (dribble window); dbS/dbT: forehand-backhand offset now / target; lax: the lacrosse cradle */ double hs = 0, hsCd = 0, hb = 0; bool turnHard = false; double sprT = 0; int dmF = 0, dmT = 0; bool kd = false; double stunMax = 0, step = 0, rgA = 0, rgT = 0, rgSp = 0;   // rg: a hard hit's ragdoll (which way he's knocked, how long since, his twist)
  double pkF = 0; PkLabel pkL; std::vector<Waypt> iw; double idel = 0; bool benchGhost = false;
  bool scrInit = false; double sx = 0, sy = 0, sv = 0, sf = 1, stopT = 0;
  int num = -1;
  Col skin; int face = 0, hair = 0, hairC = 1, brow = 0, build = 0, expr = 0, eye = 0, eyeC = 0, her = 0, herW = 100;
  double call = 0;   // a teammate calling for the puck (the "!" over his head)
  double wt = 195; int htIn = 73;   // his weight (lbs) and height (inches): momentum in a hit, how quick he gets going, how far he glides
  int sup = -1; Skater *mark = nullptr;   // the CPU's positions: his support spot in the attacking zone (0 the net front, 1 high...), the man he's covering
};

struct PortTri { float x[3], y[3], z; uint32_t c[3]; };   // a card portrait's triangle: projected (y down), per-corner colour
extern float g_portGround;   // the last portrait's ice level (projected y under his skates)
void sk3Portrait(std::vector<PortTri> &out, Col jersey, Col stripe, Col skin, bool goalie, int pose, bool rightShot, const std::string &nm, float turn);
extern std::string g_portTeam;   // the team key of the next portrait (its own logo, if you've given it one, goes on his chest)
enum Pose { GP_NONE, GP_LO, GP_KICK, GP_HI, GP_BODY, GP_DIVE, GP_POKE, GP_COVER, GP_LOOK, GP_SPRAWL, GP_SHOVE, GP_STACK, GP_PADDLE, GP_STICK };   // STACK: the two-pad stack (down on his side, pads one on the other, out toward it); PADDLE: down, the stick laid flat across the crease; STICK: standing, the stick to it   // SPRAWL: flat on the ice, hands out front, after a rebound; SHOVE: pushing a man out of his crease
struct GAnim { Pose p = GP_NONE; double s = 1, t = 0, i = .09, h = .38, o = .22; bool done = false; };
struct Goalie {
  int team = 0; double r = 5; GS gs; std::string nm; bool out = false, user = false; GSrc *src = nullptr; int ht = 74;   /* ht: his height in inches (5'10" to 6'7"): his size in the net, and how quick he moves */
  double x = 0, y = 0, vx = 0, vy = 0;
  bool hasAn = false; GAnim an; bool hasRq = false; struct { double t; Pose p; double s; } rq{0, GP_NONE, 1};
  double sv = 0, svSide = 1; Skater *pk = nullptr; double mv = 0, fum = 0, cd = 0;
  double aimY = 0, aimWY = 0, aimZ = 0, aimT = -99, hitT = -99, rqH = -1, stkOff = -99, hugK = 0, hugS = 1, slideK = 0, face = 0, trkX = 0, trkY = 0, trkV = 0, pE = 0, pEv = 0, pEt = 0, form = 0, conf = 0; int svRun = 0; bool read = true; int rid = -1, fz = -1;   // where he's reaching for (puck offset from him, 3D height) — drives the save animation
  bool hasBite = false; struct { double t, s; } bite{0, 1};
  double sprRq = 0, spr = 0, sprL = 0, sprX = 0, sprY = 0, sprVX = 0, sprVY = 0;   // the rebound sprawl: wind-up, time down, the lunge
  double ast = 100; bool broke = false; int set = 0; int faced = 0; double hot = -1, lastSv = -99;
  double lpx = 0, lpy = 0, gvx = 0, gvy = 0, gPh = 0, gYaw = 0; bool gInit = false;
  Skater *shv = nullptr; double shoveCd = 0, flashT = -99; bool pkLoose = false;   // pkLoose: the poke is at a loose puck   // shv: the man he's shoving out of his crease; flashT: when he last snagged one in his glove (the flourish)
  double pushAt = -1, pushT = 0, pushY = 0, pushV = 0;   // bit on a fake: a hard push off his skate to get back across (reflexes)   // skating, for the picture only: his smoothed velocity, stride phase, turn toward where he's going
  std::vector<PerkE> pks; double pkCd[PK_N] = {0}; double pkF = 0; PkLabel pkL;
  std::vector<Waypt> iw; double idel = 0;
  // between the saves (sk_play.cpp skGoalieRest, sk_draw3d.cpp gBody): down in his butterfly after a low save while the
  // rebound's loose in front of him, pushing across on his knees to stay square to it (dnK); each leg's own way back up
  // - one knee, then the other (legHold; lowRaw: how low the last body was); leaning to see round a screen (peek: which
  // way, in his frame); at a stoppage, standing up out of his crouch (idleK) - a couple of stick taps, a stretch, the
  // glove fixed, or head down after a goal against (idleA, idleT); a blocker save punched out to the corner (punchT)
  double dnK = 0, legHold[2] = {0, 0}, lowRaw = 0, peek = 0, idleK = 0, idleT = 0, punchT = -99; int idleA = -1;
  // GRABBING AT A LOOSE PUCK (skGoalieGrab): the glove down onto it where it'll be (covX, covY) - covT the time left till
  // it gets there; miss it and it's still loose
  double covT = 0, covX = 0, covY = 0, rqI = -1, psL = .5, bfT = 0; bool wUp = false, guess = false; int zone = -1, mrT = 0;   // rqI: how quickly the save he's reading gets there (that part of his game's rating)   // zone: where the last shot he read was going (skGoalieReact)
};
struct Box { Skater *p; double t; bool ko = false; int ob = 0; };   // ob: 1 over the boards, 2 through the glass
struct Team {
  int score = 0, sog = 0, shots = 0; std::vector<Src *> bench; std::vector<Skater *> on; Goalie g; bool pulled = false;
  Col col, stripe; std::string name, ab; bool awayKit = false; double lineT = 0; std::vector<Box> box;   // ab: the emblem key; awayKit: the white road sweater
  std::vector<std::vector<Src *>> lines; int li = 0; std::vector<Src *> allSk; Skater *extra = nullptr; double pullC = -1; Skater *prs = nullptr;
  int hits = 0, pa = 0, pc = 0, fow = 0, pen = 0, ppn = 0, shg = 0; double ppt = 0, toa = 0; bool swapped = false;
  GSrc *bk = nullptr;   // Ultimate Franchise: the G2 card (comes in if the starter is pulled)
  bool dPull = false;   // the goalie's on the bench for the extra man on a delayed penalty (back at the whistle)
};
enum ShotKind { SH_WRIST, SH_SLAP, SH_BACK, SH_MANUAL };
struct Shot { int team = 0; Skater *by = nullptr; double t = 0, spd = 0, h = .3; int flk = 0, otk = 0; bool dk = false; ShotKind kind = SH_WRIST; bool gnd = false, tip = false, defl = false, lax = false, one = false; };   // one: a one-timer
struct Puck {
  double x = RK.L / 2, y = RK.cy, vx = 0, vy = 0; Skater *owner = nullptr, *last = nullptr, *lastPasser = nullptr, *passTo = nullptr;
  bool hasShot = false; Shot shot; long chk = -1; int id = 0; int ice = -1; double bz = 0, bvz = 0, wob = 0, mag = 0; bool pl = false;
  bool tipOn = false; int8_t tipT[16]; int8_t thru[16]; int8_t sth[16]; int sthId = -1; bool saucer = false; double passT = -1e9, pp = 0;
  long lbk = -1, blk = -1; double hop = 0, roll = 0; int hopN = 0; std::map<int, int> hopR; int hopRid = -1;
  // where it was last played from, and by which team (a puck out of play: the faceoff's dot); clr: cleared from that
  // team's own end, untouched since (straight over the glass from there is delay of game)
  double lpx = RK.L / 2, lpy = RK.cy; int lpt = -1; bool clr = false;
  void clearTips() { tipOn = true; memset(tipT, -1, sizeof tipT); }
  void clearThru() { memset(thru, -1, sizeof thru); }
};
enum Phase { PH_PREVIEW, PH_INTRO, PH_FACEOFF, PH_PLAY, PH_STOP, PH_GOAL, PH_TRANS, PH_HOLD };
struct Banner { double t = 0; std::string txt, sub; Col col; };
struct Faceoff { double x = 0, y = 0, t = 0, show = 1, close = 1; int ease = 0; std::string res; };
struct Ref { double x = 0, y = 0, vx = 0, vy = 0, ang = 0, arm = 0, ph = 0; bool drop = false; };
struct Battle { Skater *a, *b; struct { double x, y, nx, ny; } w; double t = 0, prog = .5; int ls = 0; bool user = false; };
struct Celeb { int team = 0; Skater *sc = nullptr, *as = nullptr; double t = 0; bool hasTg = false; double tgx = 0, tgy = 0; bool gl = false; unsigned slam = 0; };   // slam: which teammates have crashed into the pile
struct NetBulge { bool on = false; double y = 0, a = 0, t = 0; };
enum BottleS { BT_NET, BT_FLY, BT_ICE };
struct Bottle { BottleS s = BT_NET; double x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, a = 0, va = 0; };
struct Spray { double x, y, z, vx, vy, vz, t, l; };
struct Glass { double x, y, nx, ny, a, t; };
struct HitFx { double x, y, t; bool big, me; };
struct ScratchSeg { float x0, y0, x1, y1, w, a; };
struct ScratchBatch { int id; std::vector<ScratchSeg> s; };
struct MeStats { int g = 0, a = 0, sog = 0, hits = 0, tk = 0, pim = 0, shots = 0, fow = 0, fot = 0, pass = 0, blk = 0, pm = 0, offs = 0, hitTk = 0; double toi = 0, ozt = 0, hitLoad = 0; };   // hitTk / hitLoad: hits you took, and how hard they were   // pm: plus/minus; ozt: seconds on the ice with the puck in the attacking zone   // toi: real seconds on the ice
struct PvTeam { std::string name, rec, recL; Col col, stripe; struct Row { std::string pos, nm; int g; std::vector<PerkE> pk; }; std::vector<Row> sk; Row gk; std::string gsv, gsub; bool hasG = false; };
struct Input {
  double mx = 0, my = 0, ax = 0, ay = 0, am = 0, rsx = 0, rsy = 0, rsm = 0;
  bool pass = false, xdown = false, ppass = false, block = false, check = false, chkDown = false, dk = false, dkP = false, tri = false, sprint = false, spin = false, rb = false, lb = false;
  bool hasRel = false; double relx = 0, rely = 0;
  bool lHold = false; int lpass = -1; bool rDown = false;   // rDown: R held (shot type B)   // L held: SQUARE / TRIANGLE / CIRCLE pass to the teammate under that button
};
struct Layout { double s, k, top, viewLen, viewWid, cx, cy; };
struct Pt { double x, y; };

struct Game {
  int per = 1; double clock = SK_PER; Phase phase = PH_FACEOFF; double stopT = 0, cam = RK.L / 2, camY = RK.Wd / 2;
  int pzIn[2] = {-1, -1}; double pzOut[2] = {-99, -99};   // offsides: is the puck in team t's attacking zone (-1: not known yet)
  double ozPos[2] = {-1, -1};   // when each team last set up with the puck in its attacking zone (-1: it hasn't got it there) - the CPU works it before shooting
  int iceNoChg = -1;   // the team that iced it: no line change at that whistle (the NHL's rule - the tired men stay out for the faceoff)
  // DELAYED OFFSIDE: the puck sent into the zone with an attacker already over the line - the linesman's arm is up,
  // play goes on until they've all tagged up (or the puck comes out); one of theirs plays it first and it's whistled
  struct { bool on = false; int team = 0; double t0 = 0; Skater *by = nullptr; } dOff;
  // DELAYED PENALTY: a foul by the team without the puck - the referee's arm is up and play goes on until his team
  // has the puck (or play stops); the other team pulls its goalie for the extra man meanwhile. Their goal wipes it out
  struct { bool on = false; int team = 0; Skater *p = nullptr; std::string kind; double t0 = 0; } dPen;
  int homeTi = 0; Team T[2]; Puck puck; MeStats me; int pg[2][4] = {{0}}, ps[2][4] = {{0}};   // goals and shots by period (OT is the 4th)
  double gt = 0; Banner banner; Faceoff fo; double callPass = 0;
  Skater *user = nullptr; int foN = 0; bool ftUsed = false; bool ftU[2] = {false, false};
  bool hasBat = false; Battle bat; double batCd = 0; bool hasRef = true; Ref ref; Ref offi[3];   // the linesman (he drops the puck), then the other linesman and the two referees (offi: only drawn - nothing hits them)
  struct { double t = 0; PvTeam T[2]; } pv; double introT = 0; bool tap = false;
  bool hasNextFo = false; Pt nextFo{0, 0}; bool endAfter = false, nextPer = false;
  bool hasCel = false; Celeb cel; bool hasNetIn = false; struct { int ti; double gx, s; } netIn{0, 0, 1};
  NetBulge nb[2]; Bottle btl[2]; std::vector<Spray> spr; std::vector<Glass> gls; std::vector<HitFx> fx;
  double shk = 0, hstop = 0, hitFl = 0, lx = 0, ly = 0; Col gcol; double goalT = 0;
  struct { std::vector<ScratchBatch> b; std::vector<ScratchSeg> cur; int id = 0; } scr;
  struct { bool on = false, dn = false, fire = false, aim = false; int kind = 0; double t = 0, back = 0, rest = 0, hi = 0, rx = 0, h = .25; } rs;
  struct { bool on = false; double t = 0; } xh; struct { bool dn = false, cancel = false; double t = 0, upT = -9; } ck; struct { double lT = -9, rT = -9, uT = -9, dT = -9; } fl; struct { double t = 0; } tick; double skipT = 0, fadeIn = 0; double aiFakeCd[2] = {-9, -9}, aiLaxCd[2] = {-9, -9}, lastCkPw = 0;
  // GOALIE INTERFERENCE: when each team last had a man bump the other goalie / stand in the crease in his way; the
  // coach's challenge (one a game each) and a goal under review (held back - not on the board - until the call)
  struct { double kT[2] = {-99, -99}, cT[2] = {-99, -99}; Skater *kBy[2] = {nullptr, nullptr}, *cBy[2] = {nullptr, nullptr}; } gi; int chalLeft[2] = {1, 1};
  struct { bool on = false, gi = false, over = false; int stage = 0, team = 0, kind = 0, shotKind = 0; Skater *sc = nullptr, *as = nullptr; std::string shotNm, who; } rev;   /* skipping the intro: a quick fade to black, everyone snaps into place, fade back in on the faceoff */ /* tick.t: time since this period's league ticker started */ double fakeCd = -9, laxCd = -9, dribCd = -9; struct { bool lHeld = false, moved = false, has = false; double l0 = 0, s = 0, cd = 0, ts = 0; } sw; double dimeOk = 0, stkCtrT = -9, rsCtrT = -9;   // stkCtrT / rsCtrT: when the left / right stick last sat in the middle
  double lastMx = 0, lastMy = 0; bool gcd = false; struct { double t = 0; int li = 0; } lineNote;
  std::map<const void *, std::array<int, PK_N>> pkU; double pullT = 0, benchCd = 0;
  // pose warm-up
  struct WarmItem { Key k; int d; double stride; Col col, stripe; bool star; Col skin; bool rh; };
  std::vector<WarmItem> warmQ; double warmT = -1; std::map<uint64_t, bool> warmD;
  struct { double x, y, w, h; } bugB{0, 0, 0, 0};
  std::vector<std::unique_ptr<Skater>> pool; std::vector<std::unique_ptr<Src>> srcs; std::vector<std::unique_ptr<GSrc>> gsrcs;
  // the goalie has it (skCover): in his glove (kind 0), covered with his glove or his body on the ice (1), trapped under
  // a pad (2). Play goes on round him until the referee sees it (wt: about a second) - a cover that isn't all there can
  // squirt loose (trick), a stick jabbing at it can knock it free (jab); a glove save he means to play himself goes out
  // to a teammate (play, at dec). x, y: where the puck is lying (not the glove)
  struct { bool on = false; double t = 0, dec = 0; Goalie *g = nullptr; int kind = 0; double wt = 1, trick = -1, jab = 0, x = 0, y = 0; bool play = false; } hold;
  int pkLabelId = 0; bool sim = false, drill = false;
  int uLine = 0;   // Be a Pro: the line you play on (the coach decides)
  bool benchRun = false, uBench = false; unsigned serial = 0;   // serial: every game gets its own number (caches can tell games apart)   // the CPU is skating you to the bench (D-pad RIGHT) / Be a Pro: you are on the bench between shifts   // drill: a practice drill (no clock, no opponents)
  bool ut = false; std::map<std::string, int> utG, utA, utPM;   // Ultimate Franchise: goals, assists, +/- per card player   // sim: a test run (no camera smoothing changes)
};
extern Game *SK;
// who plays: built by skStart (Quick Play) or by the mode (Ultimate Franchise cards and CPU teams)
struct Rosters {
  bool ut = false; std::vector<Src *> home, away; std::vector<std::vector<Src *>> hl, al;
  int homeTi = 0;   // which side is at home (Be a Pro road games: 1). The road team wears white; the crowd is the home team's
  std::string hab, aab;   // emblem keys (team abbreviations); empty: the name
  double hg = 5, ag = 5; std::string hn = "HOME", an = "AWAY"; Col hc, ac, hs, as; std::string hgn = "G", agn = "G"; GS hgs, ags;
  GSrc *hbk = nullptr, *abk = nullptr, *hgo = nullptr, *ago = nullptr;
  std::vector<std::unique_ptr<Src>> own; std::vector<std::unique_ptr<GSrc>> gown;   // players made for this game
};
extern bool g_rOff, g_rIce, g_rPen;   // the rules: offsides, icing, penalties (Settings; never changed during a game)
extern bool g_autoplay;   // tests: the CPU plays your skater
// tests (chl_host flow): what the games were made of - shots, saves and goals by distance and kind, line changes,
// icings, battles, penalties by kind (only counted: nothing reads them in a game)
struct FlowStat { double gPlayT = 0, gDownT = 0; long svDown = 0, svAll = 0, guesses = 0, windups = 0; double shSum = 0, gOvr = 0; long shN = 0, gN = 0, psB[10][2] = {}, mrB[6][2] = {}; long hold[3] = {}, holdSquirt = 0, holdJab = 0, holdPlay = 0, grabs = 0, grabMiss = 0, zShot[6] = {}, zGoal[6] = {}, svPart[10] = {}; double holdT = 0;   // (covers by kind and what came of them; shots and goals by the zone the read put them in; saves by what they hit)
  long bounce = 0, lifts = 0; int svK = -1; long rebK[12] = {}; long tied = 0, rebShots = 0, screened = 0, icing = 0, iceWave = 0, dPen = 0, dPenWiped = 0, dPenPull = 0, dOff = 0, dOffUp = 0, dOffCall = 0, clears = 0, dumps = 0, oop = 0, dog = 0, chgFly = 0, chgStop = 0, battles = 0, shots = 0, oneT = 0; double shiftSum = 0, lastShotD = 99, lastShotT = -99; bool lastOneT = false;
  double ppT = 0, ppZoneT = 0, pkZoneT = 0; long ppSF = 0, ppSA = 0;   // (man advantage: its time, the puck in the PP team's attacking zone / the PK team's; the shots each way)
  long shotD[4] = {}, svD[4] = {}, goalD[4] = {}, gReb = 0, gPiece = 0, gTip = 0, gOne = 0, gSlap = 0, gBack = 0, gWrist = 0, gEmpty = 0, gNoShot = 0, gPP = 0, gSH = 0;
  std::map<std::string, int> pen; };
extern FlowStat g_fs;
inline int fsBin(double d) { return d < 15 ? 0 : d < 30 ? 1 : d < 45 ? 2 : 3; }

struct Feed { std::string txt; Col col; double t = 0, y = -1; };
extern std::vector<Feed> feed;
void pushFeed(const std::string &txt, Col col);
inline void pushFeed(const std::string &txt, const char *col) { pushFeed(txt, hex(col)); }

// game options
struct QuickOpts { int diff = 1; bool autoAim = true; bool sfx = true; bool shotB = false; };   // shotB: R shoots, the right stick only aims   // what the engine reads (set from the settings and the mode)
extern QuickOpts QO;
// last finished game (result screen)
struct Result { std::string hn, an; int hs = 0, as = 0, hsh = 0, ash = 0; bool so = false; MeStats f; bool valid = false; };
extern Result RS;

// ---- engine (sk_core.cpp)
void skStart();
void skUpdate(double dt, const Pad &pad, uint32_t press);
std::vector<Skater *> skAll();
bool skInZone(const Skater *p);
Pt stickPt(const Skater *p);
Pt skATarget(const Skater *p, double mx, double my, bool &none);
Pt skAimTarget(const Skater *p);                   // where the held shot (right stick) is aimed
double skShotOpen(const Skater *u, double ty);     // the net at ty from the puck: 1 open, 0 the goalie's body is in the way, -1 off the net
bool skSweepWin(Skater *p, Skater *c); double skDribProt(const Skater *c);         // the sweep poke check: does it knock the puck loose
double skAimSpread(const Skater *u);               // the shot's spread (half angle, radians) for the aim cone
bool skBenchOpen();
struct BenchSpot { double x, y, r; };
inline BenchSpot skBench() { return {RK.L / 2 - tdir(0) * 9, RK.Wd - 7.5, 5.5}; }
double skFoWindow(const Skater *p);
double skFoEase(const Faceoff &F, double u);
int pkT(const Skater *p, int id); int pkLeftS(const Skater *p, int id);
double skSpinCost(const Skater *p);
void skResume();
void skEnd();
void skQuit();
void sfx(int id, double vol, double rate = 1, bool loop = false);
extern float g_sfxVol;   // the SFX slider, 0-1
double sndAt(double x, double y);
Col skinOf(const std::string &nm);
// a player's look: skin tone, face (one of the head pictures), hair style and colour. Everyone in the league has one
// (from his name: a few real players are listed, the rest spread by a hash); a Be a Pro player picks his own
constexpr int NSKIN = 6, NFACE = 9, NHAIR = 8, NHAIRC = 6, NBROW = 7, NBUILD = 12, NEXPR = 6, NEYE = 7, NEYEC = 7, NHER = 14;
enum { HAIR_SHORT, HAIR_BUZZ, HAIR_BALD, HAIR_FLOW, HAIR_CURLY, HAIR_LONG, HAIR_DREADS, HAIR_BRAIDS };
// brow: eyebrow style; build: the bones of the face (jaw, chin, cheeks, nose); expr: his resting expression
// eye: the shape of his eyes; eyeC: their colour; her: his heritage - the bones his face is built on as they run in
// families (the nose's bridge and base, how flat or deep the face is, the cheekbones, the lids, the mouth and chin:
// sk_draw3d.cpp HER), herW how strongly (0-100: a mixed family's middle ground)
struct Look { int skin = 0, face = 0, hair = 0, hairC = 1, brow = 0, build = 0, expr = 0, eye = 0, eyeC = 0, her = 0, herW = 100; };
Look lookOf(const std::string &nm);
void lookOverride(const std::string &nm, const Look *L);   // nullptr: back to the name's own look
void lookRandomHeritage(Look &L, unsigned h);   // the creator's RANDOMIZE: any heritage, with a skin tone, hair and eyes that go with it
Col skinTone(int i); Col hairCol(int i);
const char *faceName(int i); const char *hairName(int i); const char *hairCName(int i);
const char *browName(int i); const char *buildName(int i); const char *exprName(int i);
const char *eyeName(int i); const char *eyeCName(int i); Col eyeCol(int i); const char *herName(int i);
extern Look g_meLook; extern bool g_meLookOn;   // the user's skater in a Be a Pro game
// a big textured head turning on a stand (the Be a Pro creator): centred at (cx, cy), hgt tall
void sk3HeadPreview(double cx, double cy, double hgt, const Look &L, float yaw, bool helmet, Col helm, const float *clip = nullptr);   // clip: x, y, w, h it stays inside
// Be a Pro's player screen: the whole skater standing at ease (t: the idle's clock in seconds), his skates at (cx, by)
void sk3SkaterPreview(double cx, double by, double hgt, const Look &L, Col jersey, Col stripe, int num, const std::string &nm, bool rightShot, float yaw, double t, const float *clip = nullptr);
const char *sk3TeamPreview(double cx, double by, double hgt, const std::string &ab, bool away, float yaw, int num, double t);   // (tests)
int skNum(Skater *p);
void skFaceoff(double x, double y);
// pad state the engine reads this frame (set by main)
extern Pad g_pad; extern uint32_t g_press;
extern Touch g_touch;

// ---- drawing (sk_draw.cpp)
Layout skLayout();
Pt skW2S(const Layout &lay, double x, double y, double z = 0);
Pt skCamClamp(const Layout &lay, double x, double y);
void skDraw();
void skDrawPreview();
void skWarm(const Layout &lay, int n);
void cached(const Key &k, const std::function<void()> &fn);
void cachedScaled(const Key &k, double s, const std::function<void()> &fn);

// ---- menus, transitions, pause (ui.cpp)
enum AppState { ST_MENU, ST_PLAY, ST_RESULT };
extern AppState state; extern bool paused;
void goMode(const std::string &name, std::function<void()> fn, Col col, bool game, const std::string &sub = "");
bool trActive(); double trLeft();
void drawTrans(); void trTick();
void drawPause(); void pausePad(uint32_t press, const Pad &pad, const Touch &touch);
void drawMenu(); void menuPad(uint32_t press, const Pad &pad, const Touch &touch);
extern int pauseTab;
void tx(const std::string &t, double x, double y, double sz, Col c, Align al = AL_LEFT, bool it = false);
double fsz(double s); extern double g_txK;
extern double TXL, TXR;
void wordmark(double x, double y, double s);
