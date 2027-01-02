// CHL 2026 native - forward engine internals shared by sk_core.cpp and sk_play.cpp
#pragma once
#include "game.h"

struct SkD { double sp, gk, acc, ai, poke, hit, uacc, carry, thru, thruS, blk, gap; };
const SkD &SKD();
struct Wall { double x, y, nx, ny; };
extern double skHint;


Skater *skMk(int team, Role role, Src *src, bool user);
void skRefSnap();
void skPreviewStart();
void skIntroTick(double dt);
void skIntroBegin();
bool skWantPull(int ti);
void skCheckPull(int ti);
bool skBoards0(double &x, double &y, double &vx, double &vy, double r, double bounce, bool isPuck);
bool skBoardsP(Skater *o, double r, double b);
bool skBoardsPuck(double r, double bounce);
bool skNetBox(double &x, double &y, double &vx, double &vy, double r, double bounce, bool isPuck);
double skTilt(int t);
double skMaxSpd(const Skater *p);
bool skShort(int t);
bool onIce(const Skater *p);
bool onTeam(int ti, const Skater *p);
int alIndex(const std::vector<Skater *> &AL, const Skater *p);
void skRelease(Skater *p);
void skTagIcing(Skater *p);
void skShoot(Skater *p, double dx, double dy, double charge, ShotKind kind, double h, bool kindGiven = true);
void skAutoShot(Skater *p, ShotKind kind, double charge);
bool skLaneBlocked(const Skater *p, const Skater *to);
void skPass(Skater *p, Skater *to, double pw = 0, bool sau = false);
void skClear(Skater *p, double tx, double ty, double spd, double lift, bool dump);   // a clear or a dump: sent somewhere, to nobody
Pt skFoSpot(double x, double y, int team);   // the faceoff dot for a stoppage there (an attacker's own play in his attacking zone: outside the line)
double skShiftLenPub(int li);
double skBlueX(int t);
bool skSpin(Skater *p);
double skDekeSide(const Skater *p, double mx, double my);
bool skDeke(Skater *p, double s);
void skDekeUpdate(Skater *p, double dt);
bool skPoke(Skater *p, Skater *c, double base);
double skStam(Skater *p, bool want, bool moving, double dt);
std::string skShotName(const Puck &P);
bool skBlock(Skater *p);
bool skStartCheck(Skater *p, double dx, double dy, double pw = 1);
double skLaneOpen(double ax, double ay, double bx, double by, int team, const Skater *skip = nullptr);
double skShotQ(int team, double x, double y);
void skAIShot(Skater *p, ShotKind kind);
Skater *skBestPassTarget(Skater *p, double dirx, double diry);
void skShake(double a);
Wall skWall(double x, double y);
void skGlassHit(double x, double y, double a);
void skSpray(Skater *p, double v);
void skSprayUpd(double dt);
void skHit(Skater *a, Skater *b);
void skPenalty(Skater *p, const char *kind, bool now = false);   // now: called at once (delay of game) - otherwise delayed while the other team has the puck
void skDelayedTick();                  // a delayed penalty, each frame of play
void skDelayedEnd(bool goalByOther);   // play stopped (or a goal): the penalty's called - or wiped out by their goal
void skDelayPull(int ti, bool on);     // the goalie to the bench for the extra man on a delayed penalty / back
void skBoxOut(Team &T, int ti, Skater *p);
void skBoxTick(double dt);
void skRefUpdate(double dt);
void skPkFire(Skater *p, int id, int t = 0);
double fqSl(const Src *q);
double fqWr(const Src *q);
int pkTg(const Goalie *g, int id);
int pkCanG(const Goalie *g, int id);
void pkSpendG(Goalie *g, int id);
int skDefJobPub(Skater *p, Team &T, Skater *car, double ownX);
// sk_play.cpp
struct Want { double vx = 0, vy = 0; bool glide = false; };
Input skInput();
Want skUserControl(Skater *p, Input &I, double dt);
Want skAI(Skater *p, double dt);
Want skBenchSteer(Skater *p);
void skSimShift(); Box *skUserBox(); void skSimBox();   // TRIANGLE: sim to your next shift (bench) / out of the box
bool skProBench();
Role skUserRole();                                  // your role on the ice: C, or (Be a Pro, moved / signed as a winger) your wing
std::vector<Role> skMateRoles(Role ur);             // your two linemates' roles
void skPosLine(std::vector<Src *> &L, const std::vector<Role> &roles);   // put a line's players in the slots that fit them (centers in the middle)
bool skFoRings(double &x, double &y, double &R, double &Rt, double &hb, double &rg);
void skGoalie(Goalie &g, double dt);
void skGoalieRest(double dt);
void skGlovePocket(Goalie &g, double &x, double &y, double &z);   // (sk_draw3d.cpp) where a caught puck sits in his trapper
void skHoldTick(double dt);   // the goalie has it: the second before the whistle (sk_play.cpp)   // every phase: the goalies between saves (legs back up, the rebound crouch, stoppages)
bool skGoalieSave(Goalie &g);
// the goalie's body as physics (sk_draw3d.cpp: the same pose the 3D view draws). Returns the part the puck touches or -1
enum { GT_PAD, GT_LEG, GT_BODY, GT_HEAD, GT_ARM, GT_GLOVE, GT_BLOCKER, GT_STICK };
int skGoalieTouch(Goalie &g, double x, double y, double zp, double r, double *nrm, double *aux);
double goalieEager(const Goalie &g);   // (1 a weak goalie, down early and often; 0 a great one, patient on his feet)
void skGoalieBody(Goalie &g);   // (his body for this tick, worked out now: what he looks like decides some of what he does)
constexpr double PUCK_R = .26;   // the puck's radius (an NHL puck is small: 3 inches across)
void skHoldUpdate(double dt);
void skTouchFrame();
Skater *skMateFor(int btn);
struct J; std::string colHex(Col c);   // (the Godot app's HUD, hud.cpp: what it draws, as words and numbers)
void hudGui(J &o); void hudPreview(J &o);
void skCallsUpdate(double dt);
bool skTouchOn(int side, double &sx, double &sy, double &cx, double &cy);
void skPuckJolt(double sp, double k);
void skGoalieReact(Goalie &g, double px, double py, double pvx, double pvy, double h);
void skGoalieAnimStart(Goalie &g, Pose pose, double side, double hold = -1);
Pose poseOf(const char *s);
