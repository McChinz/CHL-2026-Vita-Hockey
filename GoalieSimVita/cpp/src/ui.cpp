// CHL 2026 native - the pause screen, the mode transition and the shared text helpers (the menus are in menu.cpp).
#include "game.h"
#include "emblem.h"
#include "sk_int.h"
#include "menu.h"
#include "json.h"
#include "gui.h"

AppState state = ST_MENU; bool paused = false; Result RS;
double TXL = 0, TXR = 1e4;

double g_txK = 1;   // text scale (the phone screens read a touch bigger)
double fsz(double s) { return (s < .024 ? s + (.024 - s) * .4 : s) * g_txK; }
// text that always fits between TXL and TXR
void tx(const std::string &t, double x, double y, double sz, Col c, Align al, bool) {
  double px = fsz(sz) * U; ctx.align(al); ctx.baseline(BL_MIDDLE); ctx.font(px);
  double L = std::max(0.0, TXL), R = std::min((double)W, TXR), mw = al == AL_CENTER ? 2 * std::min(x - L, R - x) : al == AL_RIGHT ? x - L : R - x;
  if (mw > 8) { double w = ctx.measure(t); if (w > mw) ctx.font(px * mw / w); }
  ctx.fill(c); ctx.fillText(t, x, y);
}
void wordmark(double x, double y, double s) {
  ctx.textMid(AL_LEFT); ctx.font(s); ctx.fill("#fff"); ctx.fillText("CHL", x, y);
  double w1 = ctx.measure("CHL "); ctx.fill(ACC); ctx.quad(x + w1 - s * .12, y + s * .42, x + w1 + s * .08, y - s * .42, x + w1 + s * .2, y - s * .42, x + w1, y + s * .42);
  ctx.fill("#fff"); ctx.fillText("2026", x + w1 + s * .3, y);
}
// ---------------------------------------------------------------- transitions
struct Trans { bool on = false; double t0 = 0; std::string name, sub; std::function<void()> fn; Col col; bool game = false, done = false; double hold = 0; };
static Trans TR;
static const double TR_IN = .36, TR_LOAD = .42, TR_OUT = 1.3, TR_END = 1.68;
static double trT() { if (!TR.on) return 0; double raw = (now() - TR.t0) / 1000, Hh = TR.hold; return raw < TR_LOAD + .05 ? raw : raw < TR_LOAD + .05 + Hh ? TR_LOAD + .05 : raw - Hh; }
bool trActive() { return TR.on; }
double trLeft() { return TR.on ? std::max(0.0, TR_END - trT()) : 0; }
void goMode(const std::string &name, std::function<void()> fn, Col col, bool game, const std::string &sub) {
  if (TR.on) return; modal.on = false; TR = Trans(); TR.on = true; TR.t0 = now(); TR.name = name; TR.sub = sub; TR.fn = fn; TR.col = col; TR.game = game; TR.hold = game ? 0 : .85;
}
// the transition's clock: runs the load step under cover, then ends (called every frame, drawn or not)
void trTick() {
  if (!TR.on) return;
  double t = trT();
  if (!TR.done && t >= TR_LOAD) { TR.done = true; btns.clear(); if (TR.hold > 0) ctx.cacheClear(); auto fn = TR.fn; fn(); mFocus.clear(); mPadUsed = false; }
  if (t >= TR_END) TR.on = false;
}
void drawTrans() {
  trTick();
  if (!TR.on) return;
  double t = trT();
  if (g_guiOn) { J o = J::obj(); o["t"] = t; o["in"] = TR_IN; o["out"] = TR_OUT; o["end"] = TR_END; o["name"] = TR.name; o["sub"] = TR.sub; o["c"] = colHex(TR.col); o["game"] = TR.game;   // (the Godot app's wipe: scripts/gui/wipe.gd)
    g_trJson = o.dump(); return; }
  const int N = 6; double sk = H * .28, bw = (W + sk * 2) / N;
  auto ez = [](double k) { return 1 - std::pow(1 - clamp(k, 0, 1), 3); }; auto ei = [](double k) { return std::pow(clamp(k, 0, 1), 3); };
  static const char *cols[6] = {"#0b1024", "#121b36", "#0b1024", "#1a1430", "#0b1024", "#121b36"};
  double offs[N]; bool full = true;
  for (int i = 0; i < N; i++) { double d = i * .035; offs[i] = t < TR_OUT ? (1 - ez((t - d) / (TR_IN - .12))) * (W + sk * 2 + bw) : -ei((t - TR_OUT - d) / (TR_END - TR_OUT - .15)) * (W + sk * 2 + bw); if (std::fabs(offs[i]) >= 1) full = false; }
  (void)cols; (void)bw; (void)full;
  double cov = t < TR_OUT ? ez((t - .05) / TR_IN) : 1 - ez((t - TR_OUT) / (TR_END - TR_OUT - .1));
  { double k = clamp(t < TR_OUT ? (t - .02) / (TR_IN * .7) : cov * 1.15, 0, 1);   // a fade to deep navy, a glow of the mode's colour rising in it
    if (k >= .999) { menuBG(); menuSnow(); } else { ctx.fill(rgba(5, 8, 22, (float)k)); ctx.fillRect(0, 0, W, H); }
    softGlow(W * .5, H * .45, W * .55, H * .55, TR.col, .3 * k); softGlow(W * .78, H * .2, W * .4, H * .4, hex("#1d4ed8"), .2 * k); }
  if (cov > .05) { ctx.alpha(clamp(cov, 0, 1) * .5); ctx.fill("#dbeafe");
    for (int i = 0; i < 9; i++) { double y = H * (.12 + .09 * i), sp = std::fmod(t * 2.6 + i * .37, 1.0), len = W * (.18 + .1 * (i % 3)), x = W - sp * (W + len * 2) + len; ctx.fillRect(x, y, len, std::max(1.5, .004 * U)); }
    ctx.alpha(1); }
  if (cov < .15) return;
  ctx.alpha(clamp((cov - .15) / .5, 0, 1));
  double ent = ez((t - .12) / .4), lv = t > TR_OUT ? ei((t - TR_OUT) / .3) : 0, nx = W / 2 + (1 - ent) * W * .35 - lv * W * .45 + (t - .4) * .03 * U, ny = H * .4;
  ctx.fill(TR.col); ctx.fillRect(nx - .36 * U, ny + .055 * U, .72 * U, .008 * U);
  ctx.textMid(); ctx.fill("#fff"); ctx.fitPx(TR.name, .1 * U, W * .9); ctx.fillText(TR.name, nx, ny);
  wordmark(W / 2 - .11 * U, ny - .1 * U, .04 * U);
  if (!TR.sub.empty()) { ctx.textMid(); ctx.fill("#e2e8f0"); ctx.fitPx(TR.sub, fsz(.032) * U, W * .86); ctx.fillText(TR.sub, nx, ny + .11 * U); }
  if (!TR.game) { ctx.fill("#94a3b8"); ctx.font(fsz(.022) * U); ctx.textMid(AL_LEFT); std::string l = "LOADING" + std::string("...").substr(0, 1 + (int)std::floor(t * 4) % 3); ctx.fillText(l, W / 2 - ctx.measure("LOADING...") / 2, H * .6); }
  ctx.alpha(1);
}

// ---------------------------------------------------------------- the pause screen (broadcast style)
int pauseTab = 0;
static void togglePause() { if (state != ST_PLAY || TR.on) return; paused = !paused; mFocus = "resume"; mPadUsed = true; }
// START pauses / resumes; on the pause screen the pad moves like any menu (L / R switch tabs, O resumes)
void pausePad(uint32_t press, const Pad &pad, const Touch &touch) {
  if (press & B_START) { togglePause(); return; }
  if (!paused) return;
  if (guiOwns()) { menuPad(press, pad, touch); return; }   // (the Godot app's pause screen takes the pad itself)
  if (press & B_L) { pauseTab = (pauseTab + 3) % 4; return; }
  if (press & B_R) { pauseTab = (pauseTab + 1) % 4; return; }
  if (press & B_CIRCLE) { paused = false; return; }
  menuPad(press, pad, touch);
}
static std::string ABBR(const std::string &n) { std::string o; for (char ch : n) if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')) o += ch; o = upper(o.substr(0, 3)); return o.empty() ? "---" : o; }
// what the pause screen shows (drawPause here; the Godot app's, pauseGui): the settings, the two teams' numbers, the
// lines of your game and the controls
struct POpt { const char *id, *lb; std::string val; bool on; std::string d; };
static std::vector<POpt> pauseOpts() { extern bool g_showFps, g_texOn;
  return {
      {"ps:fps", "FRAME RATE", settings.fpsUnlock ? "UNLOCKED (" FPS_HI " MAX)" : FPS_LO " FPS CAP", settings.fpsUnlock, "Unlocked runs as fast as it can, up to " FPS_HI "."},
      {"ps:show", "SHOW FPS", g_showFps ? "ON" : "OFF", g_showFps, "Frame rate and timings in the corner."},
      {"ps:cam", "CAMERA", settings.camMode == 2 ? "HIGH" : settings.camMode == 1 ? "CLASSIC" : "BROADCAST", settings.camMode != 0, "Close behind the play / further back / overhead."},
      {"ps:tex", "TEXTURES", g_texOn ? "ON" : "OFF", g_texOn, "Off: the plain shaded look (a little faster)."},
      {"ps:aim", "SHOT ASSIST (AUTO AIM)", settings.autoAim ? "ON" : "OFF", settings.autoAim, "On: shots in the zone stay between the posts."},
      {"ps:shot", "SHOT CONTROLS", settings.shotB ? "TYPE B" : "TYPE A", settings.shotB, settings.shotB ? "R shoots (tap wrist, hold slap); X: tap pass, hold sprint." : "Right stick: up wrist, back slap; R sprints."}}; }
struct PRow { std::string n, a, b; double va, vb; };
static std::vector<PRow> pauseRows() { Team &A = SK->T[0], &B = SK->T[1];
  return {{"TOTAL SHOTS", istr(A.sog), istr(B.sog), (double)A.sog, (double)B.sog}, {"HITS", istr(A.hits), istr(B.hits), (double)A.hits, (double)B.hits},
      {"TIME ON ATTACK", mmss(A.toa), mmss(B.toa), A.toa, B.toa}, {"PASSING", pct(A.pc, A.pa), pct(B.pc, B.pa), A.pa ? (double)A.pc / A.pa : 0, B.pa ? (double)B.pc / B.pa : 0},
      {"FACEOFFS WON", istr(A.fow), istr(B.fow), (double)A.fow, (double)B.fow}, {"PENALTY MINUTES", mmss(A.pen * 120), mmss(B.pen * 120), (double)A.pen, (double)B.pen},
      {"POWERPLAYS", istr(A.ppn), istr(B.ppn), (double)A.ppn, (double)B.ppn}, {"POWERPLAY MINUTES", mmss(A.ppt * 6), mmss(B.ppt * 6), A.ppt, B.ppt},
      {"SHORTHANDED GOALS", istr(A.shg), istr(B.shg), (double)A.shg, (double)B.shg},
      {"SAVE %", svp(B.sog - B.score, B.sog), svp(A.sog - A.score, A.sog), B.sog ? (double)(B.sog - B.score) / B.sog : 0, A.sog ? (double)(A.sog - A.score) / A.sog : 0}}; }
static const std::string PHD = "\x01";
static std::vector<std::pair<std::string, std::string>> pauseLines() { Team &A = SK->T[0], &B = SK->T[1];
    std::vector<std::pair<std::string, std::string>> lines;
    if (pauseTab == 1) { auto &me = SK->me;
      lines = {{"YOUR GAME", PHD}, {"GOALS", istr(me.g)}, {"ASSISTS", istr(me.a)}, {"POINTS", istr(me.g + me.a)}, {"SHOTS ON GOAL", fmt("%d / %d shots", me.sog, me.shots)},
        {"HITS", istr(me.hits)}, {"TAKEAWAYS", istr(me.tk)}, {"FACEOFFS", fmt("%d / %d", me.fow, me.fot)}, {"PENALTY MINUTES", istr(me.pim)}, {"GOALIES", PHD},
        {"HOME GOALIE (" + A.g.nm + ")", fmt("%d SV / %d SA   ", B.sog - B.score, B.sog) + svp(B.sog - B.score, B.sog)}, {"AWAY GOALIE (" + B.g.nm + ")", fmt("%d SV / %d SA   ", A.sog - A.score, A.sog) + svp(A.sog - A.score, A.sog)}};
    } else lines = {{"FORWARD CONTROLS", PHD}, {"LEFT STICK", "skate"}, {QO.shotB ? "X (hold)" : "R (hold)", "sprint"}, {"RIGHT STICK (puck)", QO.shotB ? "aims (shot type B; X: tap pass / call, hold sprint)" : "hold up: wrist   hold back: slap   let go: shoot"}, {QO.shotB ? "R (puck)" : "RIGHT STICK SIDEWAYS", QO.shotB ? "tap: wrist   hold: slap, let go to fire" : "aims while held (blue cone = open net)"},
        {"RIGHT STICK DOWN, FLICK UP (no puck)", "check: hold it down longer for a bigger hit, let it come back to call it off"}, {"SQUARE", "deke: tap = pull it wide, hold = toe drag"}, {"TRIANGLE", "saucer pass"}, {"X", "pass (hold: power pass) / call for it"},
        {"R (hold, no puck) + RIGHT STICK", "sweep side to side: poke check"}, {"L (hold, no puck)", "skate backwards, facing up ice"}, {"SQUARE (no puck)", "drop to block shots"}, {"L (hold, with the puck)", "SQUARE / TRIANGLE / CIRCLE: pass to him"}, {"LEFT STICK: QUICK 360", "spin deke"}, {"RIGHT STICK FLICK L-R (puck)", "dribble (fake shot in their zone)"}, {"RIGHT STICK FLICK UP-DOWN", "lacrosse move (from behind the net)"}, {"X on the draw", "win the faceoff"}, {"D-PAD RIGHT (tired)", "go to the bench for a line change"}};
  return lines; }
// the Godot app's pause screen (scripts/gui/screens/pause.gd): the same, as words
void pauseGui(J &o) {
  Team &A = SK->T[0], &B = SK->T[1]; o["tab"] = pauseTab; o["mode"] = mode; o["prev"] = "ptab:" + istr((pauseTab + 3) % 4); o["next"] = "ptab:" + istr((pauseTab + 1) % 4);
  o["per"] = SK->per > 3 ? "OVERTIME" : std::string(SK->per == 1 ? "1ST" : SK->per == 2 ? "2ND" : "3RD") + " PERIOD"; o["clk"] = mmss(SK->clock);
  J &T = o["teams"]; T = J::arr();
  for (Team *t : {&A, &B}) { J e = J::obj(); e["ab"] = ABBR(t->name); e["nm"] = upper(t->name); e["sc"] = t->score; e["c"] = colHex(t->col); e["s"] = colHex(t->stripe); T.push(e); }
  if (pauseTab == 3) { J &O = o["opts"]; O = J::arr(); for (auto &q : pauseOpts()) { J e = J::obj(); e["id"] = q.id; e["lb"] = q.lb; e["v"] = q.val; e["on"] = q.on; e["d"] = q.d; O.push(e); } }
  else if (pauseTab == 0) { J &R = o["rows"]; R = J::arr(); for (auto &q : pauseRows()) { J e = J::obj(); e["n"] = q.n; e["a"] = q.a; e["b"] = q.b; e["f"] = q.va + q.vb > 0 ? q.va / (q.va + q.vb) : -1.0; R.push(e); } }
  else { J &L = o["lines"]; L = J::arr(); for (auto &q : pauseLines()) { J e = J::arr(); e.push(q.first); e.push(q.second == PHD ? std::string() : q.second); e.push(q.second == PHD); L.push(e); } }
  if (mode == "ut") o["note"] = "Quitting counts as a loss and pays no coins.";
}
void drawPause() {
  if (guiOwns()) { btns.clear(); guiFrame(); return; }   // (the Godot app draws it: gui.h)
  btns.clear();
  menuBG(); menuSnow();
  Team &A = SK->T[0], &B = SK->T[1];
  double m = .03 * U, top = safeTop + .035 * U;
  ctx.textMid(AL_LEFT); ctx.font(.026 * U); ctx.fill("#cbd5e1"); ctx.fillText("PAUSE", m, top);
  double pw = ctx.measure("PAUSE  "); ctx.fill("#fff");
  std::string per = SK->per > 3 ? "OVERTIME" : std::string(SK->per == 1 ? "1ST" : SK->per == 2 ? "2ND" : "3RD") + " PERIOD";
  ctx.fillText(ABBR(A.name) + " " + istr(A.score) + " - " + ABBR(B.name) + " " + istr(B.score) + "  |  " + mmss(SK->clock) + "  |  " + per, m + pw, top);
  ctx.fill(ACC); ctx.fillRect(m, top + .022 * U, .06 * U, .006 * U);
  const char *tabs[4] = {"HOME", "GAME STATS", "CONTROLS", "SETTINGS"}; double ty = top + .055 * U, th = .058 * U, tw = std::min(.25 * U, (W - 2 * m) / 4 - .01 * U), sk = th * .35;
  for (int k = 0; k < 4; k++) { double x = m + k * (tw + .012 * U); bool on = pauseTab == k;
    if (on) { ctx.fill("#fff"); ctx.rr(x, ty, tw, th, th / 2); ctx.fillPath(); } else glass(x, ty, tw, th, .45);
    ctx.fill(on ? "#0b1220" : "#cbd5e1"); ctx.textMid(); ctx.font(.024 * U); ctx.fillText(tabs[k], x + tw / 2, ty + th / 2 + 1); pushBtn(std::string("ptab:") + char('0' + k), x, ty, tw, th, tabs[k], true); (void)sk; }
  double bodyY = ty + th + .035 * U, footH = .06 * U, bodyH = H - bodyY - footH - .02 * U;
  struct R4 { double x, y, w, h; } L{m, bodyY, W * .44, bodyH}, R{W * .5, bodyY, W * .5 - m, bodyH};
  { double ch = std::min(L.h * .55, L.w * .45);
    glass(L.x, L.y, L.w, ch, .85);
    softGlow(L.x + L.w / 2, L.y + ch / 2, L.w * .45, ch * .5, ACC, .14);
    ctx.fill("#fff"); ctx.textMid(); ctx.font(std::min(.1 * U, L.w * .16)); ctx.fillText("RESUME", L.x + L.w / 2, L.y + ch / 2);
    pushBtn("resume", L.x, L.y, L.w, ch, "RESUME");
    double ih = std::min(.07 * U, (L.h - ch) / 2.2), y = L.y + ch + .012 * U;
    ctx.fill(rgba(148, 163, 184, .35)); ctx.fillRect(L.x + L.w * .03, y + ih, L.w * .94, 1.5);
    ctx.fill("#fca5a5"); ctx.font(.032 * U); ctx.fillText("QUIT MATCH", L.x + L.w / 2, y + ih / 2); pushBtn("quit", L.x, y, L.w, ih, "QUIT MATCH");
    if (mode == "ut") { ctx.font(.0222 * U); ctx.fill("#94a3b8"); ctx.textMid(); ctx.fillText("Quitting counts as a loss and pays no coins.", L.x + L.w / 2, L.y + ch + .012 * U + ih * 1.45); }

  }
  auto logo = [&](double x, double y, double r, Col col, Col st, const std::string &key) { drawEmblem(key, x, y, r * 1.1, col, st); };
  double hy = R.y + .04 * U, lr = .035 * U;
  if (pauseTab != 3) { logo(R.x + lr, hy, lr, A.col, A.stripe, A.ab.empty() ? A.name : A.ab); logo(R.x + R.w - lr, hy, lr, B.col, B.stripe, B.ab.empty() ? B.name : B.ab);
  ctx.font(.06 * U); ctx.fill("#e2e8f0"); ctx.textMid(AL_RIGHT); ctx.fillText(ABBR(A.name), R.x + R.w * .37, hy); ctx.textMid(AL_LEFT); ctx.fillText(ABBR(B.name), R.x + R.w * .63, hy);
  { double bx0 = R.x + R.w * .39, bx1 = R.x + R.w * .61, bh = .05 * U; ctx.fill("#e2e8f0"); ctx.rr(bx0, hy - bh / 2, bx1 - bx0, bh, bh / 2); ctx.fillPath();
    ctx.fill("#0f172a"); ctx.textMid(); ctx.font(.045 * U); ctx.fillText(fmt("%d-%d", A.score, B.score), R.x + R.w / 2, hy + 1); } }
  double ry0 = hy + .06 * U;
  if (pauseTab == 3) {   // SETTINGS: changed here mid-game, saved with the main menu settings
    extern bool g_showFps, g_texOn, g_camHigh, g_view3d;
    std::vector<POpt> O = pauseOpts();
    (void)g_view3d; double rh = std::min(.08 * U, R.h / 6), y0 = R.y, bw = R.w * .38;
    for (int k = 0; k < 6; k++) { double y = y0 + k * rh; glass(R.x, y + 2, R.w, rh - 4, .60);
      ctx.textMid(AL_LEFT); ctx.font(.024 * U); ctx.fill("#fff"); ctx.fillText(O[k].lb, R.x + .015 * U, y + rh * .36);
      ctx.font(.0175 * U); ctx.fill("#94a3b8"); ctx.fitPx(O[k].d, .0175 * U, R.w - bw - .04 * U); ctx.fillText(O[k].d, R.x + .015 * U, y + rh * .7);
      double bx = R.x + R.w - bw - .01 * U, by = y + rh * .18, bh = rh * .64; ctx.fill(O[k].on ? rgba(20, 184, 166, .9) : rgba(71, 85, 105, .7)); ctx.rr(bx, by, bw, bh, bh / 2); ctx.fillPath();
      ctx.fill("#fff"); ctx.textMid(); ctx.fitPx(O[k].val, .023 * U, bw - .02 * U); ctx.fillText(O[k].val, bx + bw / 2, by + bh / 2 + 1); pushBtn(O[k].id, bx, by, bw, bh, O[k].val); }
  } else if (pauseTab == 0) {
    std::vector<PRow> rows = pauseRows();

    double rh = std::min(.062 * U, (R.y + R.h - ry0) / rows.size());
    for (size_t k = 0; k < rows.size(); k++) { auto &r = rows[k]; double y = ry0 + k * rh, cx = R.x + R.w / 2;
      ctx.fill("#e2e8f0"); ctx.font(.021 * U); ctx.textMid(); ctx.fillText(r.n, cx, y + rh * .28);
      double lw = R.w * .6, lx = cx - lw / 2, ly = y + rh * .62; ctx.fill(rgba(148, 163, 184, .25)); ctx.fillRect(lx, ly, lw, 2);
      if (r.va + r.vb > 0) { double f = r.va / (r.va + r.vb); ctx.fill(rgba(96, 165, 250, .9)); ctx.fillRect(lx, ly, lw * f, 2); ctx.fill("#fff"); ctx.disc(lx + lw * f, ly + 1, .006 * U); }
      ctx.font(.034 * U); ctx.fill("#f8fafc"); ctx.textMid(AL_LEFT); ctx.fillText(r.a, R.x, y + rh * .55); ctx.textMid(AL_RIGHT); ctx.fillText(r.b, R.x + R.w, y + rh * .55); }
  } else {
    std::vector<std::pair<std::string, std::string>> lines = pauseLines(); const std::string &HD = PHD;
    double lh = std::min(.05 * U, (R.y + R.h - ry0) / std::max<size_t>(1, lines.size()));
    for (size_t k = 0; k < lines.size(); k++) { double y = ry0 + k * lh + lh / 2;
      if (lines[k].second == HD) { ctx.font(.026 * U); ctx.fill(ACC); ctx.textMid(AL_LEFT); ctx.fillText(lines[k].first, R.x, y); continue; }
      ctx.fill(rgba(148, 163, 184, .18)); ctx.fillRect(R.x, y + lh / 2 - 1, R.w, 1);
      ctx.font(.0228 * U); ctx.fill("#cbd5e1"); ctx.textMid(AL_LEFT); ctx.fillText(lines[k].first, R.x, y);
      ctx.fill("#fff"); ctx.textMid(AL_RIGHT); double lw = ctx.measure(lines[k].first) + .03 * U; ctx.fitPx(lines[k].second, .026 * U, R.w - lw); ctx.fillText(lines[k].second, R.x + R.w, y); }
  }
  double fy = H - footH / 2 - .012 * U; ctx.fill(rgba(2, 6, 23, .6)); ctx.fillRect(0, fy - footH / 2, W, footH);
  const char *hints[4][2] = {{"X", "SELECT"}, {"O", "RESUME"}, {"L", "PREVIOUS"}, {"R", "NEXT"}}; double hx = m;
  for (auto &h : hints) { ctx.font(.0216 * U); double bw = ctx.measure(h[0]) + .02 * U, bh2 = .034 * U;
    ctx.stroke("#e2e8f0"); ctx.lineWidth(1.5); ctx.rr(hx, fy - bh2 / 2, bw, bh2, bh2 * .3); ctx.strokePath(); ctx.fill("#e2e8f0"); ctx.textMid(); ctx.fillText(h[0], hx + bw / 2, fy + 1);
    ctx.textMid(AL_LEFT); ctx.font(.0228 * U); ctx.fillText(h[1], hx + bw + .01 * U, fy + 1); hx += bw + .02 * U + ctx.measure(h[1]) + .03 * U; }
}
