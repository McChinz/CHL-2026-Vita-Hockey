// CHL 2026 native - Ultimate Franchise screens: the hub, opponents, the shop, inventory, pack opening, the roster
// with the card menu, the examine view (the card grows and flips to every rating, perks and his line with your
// team), Road to the Cup. Ported from the legacy build: same layout, sizes, colours and animation timings.
#include "ut_int.h"
#include "emblem.h"
#include "sk_int.h"
#include "gui.h"
#include "json.h"

bool utOpenOn = false; UOpen utOpen;
bool utMenuOnF = false; UMenu utMenu;
bool utExOnF = false; UEx utEx;
int utSel = 0, utPage = 0, utSwap = -1; bool utSell = false, utSwapFocus = false;
bool utExOn() { return utExOnF; }
bool utMenuOn() { return utMenuOnF; }
static struct { double t = -1e9; std::string s; } utMsg;
void utFlash(const std::string &s) { utMsg.t = now(); utMsg.s = s; }

// ---------------------------------------------------------------- pieces
static void star5(double x, double y, double r) {   // the legend star (the font has no glyph for it)
  ctx.beginPath(); for (int i = 0; i < 10; i++) { double a = -PI / 2 + i * PI / 5, rr = i % 2 ? r * .45 : r; if (i) ctx.lineTo(x + std::cos(a) * rr, y + std::sin(a) * rr); else ctx.moveTo(x + std::cos(a) * rr, y + std::sin(a) * rr); }
  ctx.closePath(); ctx.fillPath();
}
static void utCoin(double x, double y, double r) {
  ctx.fill("#b45309"); ctx.disc(x, y + r * .12, r); ctx.fill("#fbbf24"); ctx.disc(x, y, r); ctx.fill("#fde68a"); ctx.disc(x, y, r * .62);
  ctx.fill("#d97706"); ctx.font(r * 1.05); ctx.textMid(); ctx.fillText("C", x, y + 1);
}
static void utCoins(double xr, double y, double n) {   // right-aligned coin counter
  std::string s = fmtN(n); double px = .036 * U; ctx.font(px); double w = ctx.measure(s), r = px * .42;
  glass(xr - w - r * 2 - .03 * U, y - px * .75, w + r * 2 + .04 * U, px * 1.5, .80);
  ctx.fill("#fde68a"); ctx.textMid(AL_RIGHT); ctx.fillText(s, xr - .012 * U, y + 1); utCoin(xr - w - r - .022 * U, y, r);
}
static std::pair<Col, Col> utColOf(const UTPDef *P) {
  if (P && P->leg) return {hex("#1c1917"), hex("#fbbf24")};
  if (P && P->t >= 0) return {hex(teamCol(P->t)), hex(teamStr(P->t))};
  return {hex("#334155"), hex("#ffffff")};
}
static void pkBadge(int id, int t, double bx, double by, double r) {
  if (id < 0 || id >= PK_N) return; const PerkDef &q = PERKS[id];
  ctx.fill(rgba(2, 6, 23, .8)); ctx.disc(bx, by, r * 1.28); ctx.fill(TIERC[t]); ctx.disc(bx, by, r * 1.16); ctx.fill(q.col); ctx.disc(bx, by, r * .92);
  ctx.fill("#0b1220"); ctx.textMid(); double px = r * .9; ctx.font(px); double w = ctx.measure(q.ab); if (w > r * 1.5) ctx.font(px * r * 1.5 / w); ctx.fillText(q.ab, bx, by + 1);
}
// ---------------------------------------------------------------- card art: the real 3D player, posed, over a backdrop
struct PortC { std::vector<PortTri> t; float x0 = 0, y0 = 0, x1 = 1, y1 = 1; };
static std::map<std::string, PortC> PCACHE;
static const PortC &utPortrait(const UTPDef *P, int pose, Col j, Col st, Col skin) {
  std::string key = P->nm + "|" + istr(P->t) + "|" + istr(pose) + (P->leg ? "L" : "");
  auto it = PCACHE.find(key); if (it != PCACHE.end()) return it->second;
  if (PCACHE.size() > 40) PCACHE.clear();   // (a few MB at most)
  PortC &pc = PCACHE[key]; unsigned hh = skHash(P->nm);
  g_portTeam = P->t >= 0 && !P->leg ? teamDef(P->t).ab : std::string();
  sk3Portrait(pc.t, j, st, skin, P->pos == 'G', pose, hh % 3 == 0, P->nm, (float)(((int)(hh >> 4) % 7 - 3) * .12)); g_portTeam.clear();
  pc.x0 = pc.y0 = 1e9f; pc.x1 = pc.y1 = -1e9f;
  for (auto &t : pc.t) for (int k = 0; k < 3; k++) { pc.x0 = std::min(pc.x0, t.x[k]); pc.x1 = std::max(pc.x1, t.x[k]); pc.y0 = std::min(pc.y0, t.y[k]); pc.y1 = std::max(pc.y1, t.y[k]); }
  return pc;
}
// fit him in a box (cx: centre, by: where his skates touch, maxW x maxH)
static bool g_cardSmall = false;   // a small card (the roster, lists): fine print that wouldn't show is left off, and the model's specks with it
static void utDrawPortrait(const PortC &pc, double cx, double by, double maxW, double maxH) {
  if (pc.t.empty()) return; double sw = pc.x1 - pc.x0, sh = pc.y1 - pc.y0, k = std::min(maxW / std::max(1e-3, sw), maxH / std::max(1e-3, sh)), mx = (pc.x0 + pc.x1) / 2;
  double minA = 0;   // (no culling: the head and other small parts are made of small triangles too)   // (a triangle under half a pixel adds nothing at this size)
  for (auto &t : pc.t) if (!minA || std::fabs((t.x[1] - t.x[0]) * (t.y[2] - t.y[0]) - (t.x[2] - t.x[0]) * (t.y[1] - t.y[0])) * .5 >= minA) ctx.rawTri3((float)(cx + (t.x[0] - mx) * k), (float)(by + (t.y[0] - pc.y1) * k), t.c[0], (float)(cx + (t.x[1] - mx) * k), (float)(by + (t.y[1] - pc.y1) * k), t.c[1], (float)(cx + (t.x[2] - mx) * k), (float)(by + (t.y[2] - pc.y1) * k), t.c[2]);
}
// everything printed or worn onto a card stays on the card: inside this box (inset past the rounded corners)
static double CLX0, CLY0, CLX1, CLY1;
static void clipBox(double w, double h) { double m = w * .026; CLX0 = m; CLY0 = m; CLX1 = w - m; CLY1 = h - m; }
static void cRect(double x, double y, double w, double h) { double x0 = std::max(x, CLX0), y0 = std::max(y, CLY0), x1 = std::min(x + w, CLX1), y1 = std::min(y + h, CLY1); if (x1 > x0 && y1 > y0) ctx.fillRect(x0, y0, x1 - x0, y1 - y0); }
static void fillClip(std::vector<std::pair<double, double>> P, double x0, double y0, double x1, double y1);
static bool clipSeg(double &ax, double &ay, double &bx, double &by, double x0, double y0, double x1, double y1);
static void cDisc(double cx, double cy, double r, int n = 14) { if (g_cardSmall) n = std::min(n, r < 3 ? 5 : 8); std::vector<std::pair<double, double>> P; for (int i = 0; i < n; i++) { double a = i * 2 * PI / n; P.push_back({cx + std::cos(a) * r, cy + std::sin(a) * r}); } fillClip(P, CLX0, CLY0, CLX1, CLY1); }
static void cLine(double ax, double ay, double bx, double by) { if (clipSeg(ax, ay, bx, by, CLX0, CLY0, CLX1, CLY1)) ctx.line(ax, ay, bx, by); }
// six backdrops, picked per card
static void utBackdrop(int kind, double x, double y, double w, double h, Col a, Col b, unsigned seed) {
  auto R = [&](int i) { unsigned v = seed * 2654435761u + (unsigned)i * 40503u; v ^= v >> 13; v *= 1274126177u; return (v >> 8) / 16777216.0; };
  double ox0 = CLX0, oy0 = CLY0, ox1 = CLX1, oy1 = CLY1; CLX0 = x; CLY0 = y; CLX1 = x + w; CLY1 = y + h;   // nothing spills off the art
  struct Rs { double a, b, c, d; ~Rs() { CLX0 = a; CLY0 = b; CLX1 = c; CLY1 = d; } } rs_{ox0, oy0, ox1, oy1};
  auto Q = [&](double ax, double ay, double bx, double by, double cx2, double cy2, double dx, double dy) { fillClip({{ax, ay}, {bx, by}, {cx2, cy2}, {dx, dy}}, CLX0, CLY0, CLX1, CLY1); };
  Grad g = gLin(0, (float)y, 0, (float)(y + h));
  switch (kind % 6) {
    case 0: { g.add(0, hex("#0b1020")); g.add(1, shade(a, -.6)); ctx.fill(g); ctx.fillRect(x, y, w, h);   // the arena at night: out-of-focus lights
      for (int i = 0; i < 26; i++) { double r = w * (.02 + .07 * R(i)); ctx.fill(rgba(i % 3 ? 255 : (int)(a.r * 255), i % 3 ? 236 : (int)(a.g * 255), i % 3 ? 200 : (int)(a.b * 255), .07 + .16 * R(i + 50))); cDisc(x + w * R(i + 100), y + h * .62 * R(i + 200), r); } } break;
    case 1: { g.add(0, hex("#9fb4c8")); g.add(.55, hex("#dfe8f0")); g.add(1, hex("#f6f9fc")); ctx.fill(g); ctx.fillRect(x, y, w, h);   // on the ice: boards, glass, spray
      ctx.fill(shade(a, -.1)); ctx.fillRect(x, y + h * .5, w, h * .05); ctx.fill(hex("#f8fafc")); ctx.fillRect(x, y + h * .55, w, h * .03);
      ctx.fill(rgba(255, 255, 255, .85)); for (int i = 0; i < 18; i++) { double sx = x + w * (.15 + .7 * R(i)), sy = y + h * (.75 + .2 * R(i + 9)), l = w * (.05 + .12 * R(i + 30)); Q(sx, sy, sx + l, sy - l * .35, sx + l, sy - l * .3, sx, sy + 2); } } break;
    case 2: { g.add(0, shade(a, .1)); g.add(1, shade(a, -.55)); ctx.fill(g); ctx.fillRect(x, y, w, h);   // team stripes
      ctx.fill(rgba((int)(b.r * 255), (int)(b.g * 255), (int)(b.b * 255), .22)); for (int i = -2; i < 6; i++) { double sx = x + i * w * .28; Q(sx, y + h, sx + w * .12, y + h, sx + w * .55, y, sx + w * .43, y); } } break;
    case 3: { g.add(0, hex("#020617")); g.add(1, hex("#111827")); ctx.fill(g); ctx.fillRect(x, y, w, h);   // spotlights
      for (int i = 0; i < 3; i++) { double sx = x + w * (.2 + .3 * i); ctx.fill(rgba(255, 250, 230, .1 + .05 * i)); Q(sx - w * .03, y, sx + w * .03, y, sx + w * .3 - i * w * .2, y + h, sx - w * .1 - i * w * .05, y + h); }
      ctx.fill(rgba(255, 255, 255, .12)); cDisc(x + w / 2, y + h * .95, w * .45, 20); } break;
    case 4: { g.add(0, shade(a, -.35)); g.add(1, hex("#0b1220")); ctx.fill(g); ctx.fillRect(x, y, w, h);   // the crowd: rows of tiny faces
      for (int r = 0; r < 9; r += g_cardSmall ? 2 : 1) for (int i = 0; i < 16; i += g_cardSmall ? 2 : 1) { double px = x + w * (i + .5 * (r & 1)) / 15.5, py = y + h * (.05 + r * .07); unsigned v = (unsigned)(r * 31 + i * 17) + seed;
        ctx.fill(rgba(v % 3 ? (int)(a.r * 255) : 230, v % 3 ? (int)(a.g * 255) : 230, v % 3 ? (int)(a.b * 255) : 230, .25)); cDisc(px, py, w * .022, 8); } } break;
    default: { g.add(0, shade(b, -.2)); g.add(1, shade(a, -.4)); ctx.fill(g); ctx.fillRect(x, y, w, h);   // a burst
      ctx.fill(rgba(255, 255, 255, .09)); for (int i = 0; i < 14; i++) { double a0 = i * PI / 7, cx = x + w / 2, cy = y + h * .45; fillClip({{cx, cy}, {cx + std::cos(a0) * w, cy + std::sin(a0) * w}, {cx + std::cos(a0 + .2) * w, cy + std::sin(a0 + .2) * w}}, CLX0, CLY0, CLX1, CLY1); } } break;
  }
}
// each copy's own texture over the art (so copies of one card differ): halftone dots, fine hatching, ripples or a
// crackle of light lines - faint, and only on the art
static void utArtTex(double x, double y, double w, double h, unsigned vs) {
  if (!vs || g_cardSmall) return; double ox0 = CLX0, oy0 = CLY0, ox1 = CLX1, oy1 = CLY1; CLX0 = x; CLY0 = y; CLX1 = x + w; CLY1 = y + h; int k = (int)((vs >> 3) % 5);
  auto R = [&](int i) { unsigned v = vs * 2246822519u + (unsigned)i * 3266489917u; v ^= v >> 15; v *= 668265263u; v ^= v >> 13; return (v >> 8) / 16777216.0; };
  if (k == 0) { ctx.fill(rgba(255, 255, 255, .07)); double s = w * .05; for (double yy = y + s * .5; yy < y + h; yy += s) for (double xx = x + s * .5 + (((int)((yy - y) / s)) & 1) * s * .5; xx < x + w; xx += s) cRect(xx, yy, w * .008, w * .008); }
  else if (k == 1) { ctx.stroke(rgba(255, 255, 255, .06)); ctx.lineWidth(std::max(1.0, w * .003)); for (double t = -h; t < w; t += w * .04) cLine(x + t, y + h, x + t + h * .6, y); }
  else if (k == 2) { ctx.stroke(rgba(255, 255, 255, .07)); ctx.lineWidth(std::max(1.0, w * .003)); double cx = x + w * R(1), cy = y + h * R(2); for (int r = 1; r < 14; r++) { double rr = w * .09 * r; for (int i = 0; i < 24; i++) { double a0 = i * PI / 12, a1 = (i + 1) * PI / 12; cLine(cx + std::cos(a0) * rr, cy + std::sin(a0) * rr, cx + std::cos(a1) * rr, cy + std::sin(a1) * rr); } } }
  else if (k == 3) { ctx.stroke(rgba(255, 255, 255, .09)); ctx.lineWidth(std::max(1.0, w * .003)); for (int i = 0; i < 26; i++) { double ax = x + w * R(i), ay = y + h * R(i + 40), a = R(i + 80) * 2 * PI, l = w * (.05 + .12 * R(i + 120)); cLine(ax, ay, ax + std::cos(a) * l, ay + std::sin(a) * l); } }
  CLX0 = ox0; CLY0 = oy0; CLX1 = ox1; CLY1 = oy1;
}
// card stock: a fine grain and a scatter of fibres over everything (cards should feel printed, not flat)
static void utGrain(double x, double y, double w, double h, unsigned seed, float amt) {
  if (g_cardSmall) return;
  auto R = [&](int i) { unsigned v = seed * 747796405u + (unsigned)i * 2891336453u; v ^= v >> 15; v *= 2246822519u; v ^= v >> 13; return (v >> 8) / 16777216.0; };
  double ox0 = CLX0, oy0 = CLY0, ox1 = CLX1, oy1 = CLY1; CLX0 = std::max(CLX0, x); CLY0 = std::max(CLY0, y); CLX1 = std::min(CLX1, x + w); CLY1 = std::min(CLY1, y + h);
  for (int i = 0; i < 70; i++) { double px = x + w * R(i), py = y + h * R(i + 300), l = w * (.01 + .03 * R(i + 600)); bool lt = i & 1;
    ctx.fill(lt ? rgba(255, 255, 255, .05f * amt) : rgba(0, 0, 0, .07f * amt)); cRect(px, py, l, std::max(1.0, w * .004)); }
  ctx.fill(rgba(255, 255, 255, .03f * amt)); for (int i = 0; i < 9; i++) { double py = y + h * i / 9.0; cRect(x, py, w, std::max(1.0, w * .003)); }
  CLX0 = ox0; CLY0 = oy0; CLX1 = ox1; CLY1 = oy1;
}
// worn: everything a card goes through in a shoebox - creases, stains, scratches, pin holes, chipped edges, ink rubbed
// off. The seed is the copy's own, so no two worn cards are worn the same way.
static void utWear(double w, double h, unsigned seed, double tx0, double ty0, double tw, double th) {
  auto R = [&](int i) { unsigned v = seed * 2654435761u + (unsigned)i * 97u; v ^= v >> 13; v *= 1274126177u; v ^= v >> 16; return (v >> 8) / 16777216.0; };
  ctx.fill(rgba(150, 118, 70, .3 + .16 * R(990))); ctx.rr(0, 0, w, h, w * .07); ctx.fillPath();   // yellowed and faded (some more than others)
  int nst = 2 + (int)(R(991) * 4);
  for (int i = 0; i < nst; i++) { double cx = w * R(i), cy = h * R(i + 10), r = w * (.06 + .14 * R(i + 20)); ctx.fill(rgba(96, 70, 38, .2 + .1 * R(i + 30))); cDisc(cx, cy, r); ctx.fill(rgba(110, 82, 44, .16)); cDisc(cx + r * .3, cy - r * .2, r * .7); }   // stains
  int ncr = 1 + (int)(R(992) * 3);
  for (int i = 0; i < ncr; i++) { bool vert = R(i + 40) < .5; double p = (vert ? w : h) * (.2 + .6 * R(i + 50)), t = std::max(1.0, w * .007);
    ctx.fill(rgba(245, 236, 215, .5)); if (vert) cRect(p, 0, t, h); else cRect(0, p, w, t);
    ctx.fill(rgba(40, 30, 20, .3)); if (vert) cRect(p + t, 0, std::max(1.0, w * .006), h); else cRect(0, p + t, w, std::max(1.0, w * .006)); }   // creases
  ctx.stroke(rgba(240, 230, 210, .45)); ctx.lineWidth(std::max(1.0, w * .005));
  int nsc = (8 + (int)(R(993) * 12)) / (g_cardSmall ? 2 : 1);
  for (int i = 0; i < nsc; i++) { double x1 = w * R(i + 60), y1 = h * R(i + 80), a = R(i + 100) * PI, l = w * (.06 + .25 * R(i + 120)); cLine(x1, y1, x1 + std::cos(a) * l, y1 + std::sin(a) * l); }   // scratches
  // chipped corners and nicked edges: the paper core showing through, on the card
  ctx.fill(rgba(225, 212, 188, .9));
  for (int i = 0; i < 4; i++) { if (R(i + 150) < .3) continue; double sx = (i & 1) ? -1 : 1, sy = (i & 2) ? -1 : 1, cx = (i & 1) ? CLX1 : CLX0, cy = (i & 2) ? CLY1 : CLY0, r = w * (.04 + .06 * R(i + 140));
    ctx.beginPath(); ctx.moveTo(cx, cy); ctx.lineTo(cx + sx * r, cy); ctx.lineTo(cx, cy + sy * r); ctx.closePath(); ctx.fillPath(); }
  for (int i = 0; i < 10; i++) { double ex = R(i + 160) < .5 ? CLX0 : CLX1 - w * .02, ey = CLY0 + w * .06 + (CLY1 - CLY0 - w * .16) * R(i + 170); cRect(ex, ey, w * .02, h * (.01 + .03 * R(i + 180))); }
  // pin holes (a thumbtack on a bedroom wall), and on some a torn notch
  int nh = (int)(R(994) * 3.2);
  for (int i = 0; i < nh; i++) { double hx = CLX0 + w * .06 + (CLX1 - CLX0 - w * .12) * R(i + 800), hy = CLY0 + w * .06 + (h * .3) * R(i + 810) + (i ? h * .5 : 0), r = w * (.012 + .008 * R(i + 820));
    ctx.fill(rgba(235, 225, 205, .85)); cDisc(hx, hy, r * 1.6, 10); ctx.fill(rgba(8, 6, 4, 1)); cDisc(hx, hy, r, 10); }
  if (R(995) < .35) { double ty = CLY0 + (CLY1 - CLY0) * (.3 + .4 * R(996)), d = w * (.05 + .04 * R(997)); bool left = R(998) < .5; double ex = left ? CLX0 : CLX1, s = left ? 1 : -1;
    ctx.fill(rgba(225, 212, 188, .95)); ctx.beginPath(); ctx.moveTo(ex, ty - d * .6); ctx.lineTo(ex + s * d, ty); ctx.lineTo(ex, ty + d * .5); ctx.closePath(); ctx.fillPath(); }
  // the ink: specks rubbed out of the name and the strip
  int nk = (60 + (int)(R(999) * 60)) / (g_cardSmall ? 3 : 1);
  for (int i = 0; i < nk; i++) { double px = tx0 + tw * R(i + 200), py = ty0 + th * R(i + 400), r = w * (.004 + .01 * R(i + 600)); ctx.fill(rgba(i % 3 ? 20 : 200, i % 3 ? 24 : 190, i % 3 ? 36 : 170, .55 + .35 * R(i + 700))); cDisc(px, py, r, 6); }
}
// each copy's own print: a finish worked into the frame (glitter, etched lines, a sheen or a pinstripe), so cards of the
// same rarity - even the same player - differ
static void utFinish(double w, double h, double b, int r, unsigned vs) {
  if (r == 0 || r == 6 || !vs) return;
  auto R = [&](int i) { unsigned v = vs * 747796405u + (unsigned)i * 2891336453u; v ^= v >> 15; v *= 2246822519u; v ^= v >> 13; return (v >> 8) / 16777216.0; };
  double fx0 = CLX0, fy0 = CLY0, fx1 = CLX1, fy1 = CLY1, in = 0;   // the frame band: between the clip box and the inner panel
  (void)in; int kind = (int)(vs % 4);
  if (kind == 0) {   // glitter
    for (int i = 0; i < (g_cardSmall ? 24 : 80); i++) { int sd = i % 4; double t = R(i), a = R(i + 100), x, y;
      if (sd == 0) { x = fx0 + (fx1 - fx0) * t; y = fy0 + (b - fy0) * a; } else if (sd == 1) { x = fx0 + (fx1 - fx0) * t; y = h - b + (fy1 - h + b) * a; }
      else if (sd == 2) { y = fy0 + (fy1 - fy0) * t; x = fx0 + (b - fx0) * a; } else { y = fy0 + (fy1 - fy0) * t; x = w - b + (fx1 - w + b) * a; }
      ctx.fill(rgba(255, 255, 255, .4 + .5 * R(i + 500))); cRect(x, y, w * .008, w * .008); } }
  else if (kind == 1) {   // etched diagonal lines along the frame
    ctx.stroke(rgba(255, 255, 255, .32)); ctx.lineWidth(std::max(1.0, w * .004));
    for (double t = 0; t < 1; t += g_cardSmall ? .07 : .025) { double x = fx0 + (fx1 - fx0) * t; cLine(x, fy0, x + b * .8, b); cLine(x, h - b, x + b * .8, fy1); double y = fy0 + (fy1 - fy0) * t; cLine(fx0, y, b, y + b * .8); cLine(w - b, y, fx1, y + b * .8); } }
  else if (kind == 2) {   // a sheen sweeping the top and bottom bars
    double c = w * (.2 + .6 * R(1)); for (int k = 0; k < 4; k++) { ctx.fill(rgba(255, 255, 255, .08 + .04 * k)); double hw = w * (.16 - .035 * k); cRect(c - hw, fy0, hw * 2, b - fy0); cRect(w - c - hw, h - b, hw * 2, fy1 - h + b); } }
  else {   // a pinstripe inside the frame
    ctx.fill(rgba(255, 255, 255, .28)); double t = std::max(1.0, w * .004), m = fx0 + (b - fx0) * .5; cRect(m, m, w - 2 * m, t); cRect(m, h - m - t, w - 2 * m, t); cRect(m, m, t, h - 2 * m); cRect(w - m - t, m, t, h - 2 * m); }
}
// a full card at (0,0), width w (height 1.4w). Static, so it is cached under the current translate.
static void utCardFace(const UCard &c, double w) {
  static UTPDef dflt; if (dflt.nm.empty()) { dflt.nm = "?"; dflt.pos = 'F'; dflt.ov = 50; dflt.t = -1; }
  const UTPDef *P = UTM(c.p); if (!P) P = &dflt;
  const RarDef &R = RAR[c.r]; double h = w * 1.4; int o = utOv(c); bool sec = c.r == 6; auto cl = utColOf(P); Col skin = skinOf(P->nm);   /* (his look, as everywhere else) */
  g_cardSmall = w < 150; struct SmallReset { ~SmallReset() { g_cardSmall = false; } } sr_;
  clipBox(w, h); unsigned vs = c.u ? ((unsigned)c.u * 2654435761u) ^ 0x9e3779b9u : 0;   // this copy's own seed (0: a card that isn't anyone's yet)
  Grad g = gLin(0, 0, 0, h); g.add(0, hex(R.c)); g.add(1, hex(R.d)); ctx.fill(g); ctx.rr(0, 0, w, h, w * .07); ctx.fillPath();
  double b = w * .045, ix = b, iy = b, iw = w - 2 * b, ih = h - 2 * b;
  unsigned hs = skHash(P->nm) * 7u + (unsigned)c.r * 131u + (unsigned)P->t * 17u; int pose = (int)(hs % (P->pos == 'G' ? 8 : 5)), bg = (int)((hs >> 5) % 6);
  const PortC &PT = utPortrait(P, pose, cl.first, cl.second, skin);
  if (sec) {
    // full art: the player fills the card over light rays
    Grad g2 = gLin(0, iy, 0, iy + ih); g2.add(0, hex("#3b0764")); g2.add(1, hex("#be185d")); ctx.fill(g2); ctx.rr(ix, iy, iw, ih, w * .05); ctx.fillPath();
    double cx = w / 2, cy = h * .42, Rr = w * .95; ctx.fill(rgba(255, 236, 250, .13));
    for (int i = 0; i < 12; i++) { double a0 = i / 12.0 * PI * 2, a1 = a0 + .16;
      auto C = [&](double x, double y) { return Pt{clamp(x, ix, ix + iw), clamp(y, iy, iy + ih)}; };
      Pt p0 = C(cx, cy), p1 = C(cx + std::cos(a0) * Rr, cy + std::sin(a0) * Rr), p2 = C(cx + std::cos(a1) * Rr, cy + std::sin(a1) * Rr);
      ctx.beginPath(); ctx.moveTo(p0.x, p0.y); ctx.lineTo(p1.x, p1.y); ctx.lineTo(p2.x, p2.y); ctx.closePath(); ctx.fillPath(); }
    ctx.fill(rgba(255, 255, 255, .16)); ctx.disc(cx, cy, w * .3);
    utDrawPortrait(PT, w * .5, h * .9, iw * 1.25, h * .82);
    Grad g3 = gLin(0, h * .64, 0, h * .8); g3.add(0, rgba(20, 4, 30, 0)); g3.add(1, rgba(20, 4, 30, .95)); ctx.fill(g3); ctx.fillRect(ix, h * .64, iw, h * .16); ctx.fill(rgba(20, 4, 30, .95)); ctx.fillRect(ix, h * .8, iw, h * .2 - b);
    ctx.fill("#fff"); for (int i = 0; i < 7; i++) { double sx = ix + w * .06 + ((i * 53) % 97) / 97.0 * (iw - w * .12), sy = iy + h * .2 + ((i * 31) % 61) / 61.0 * ih * .4, s = w * (.012 + (i % 3) * .008);
      ctx.quad(sx, sy - s * 2.4, sx + s, sy, sx, sy + s * 2.4, sx - s, sy); }
  } else {
    ctx.fill("#0b1220"); ctx.rr(ix, iy, iw, ih, w * .05); ctx.fillPath();
    double ay = h * .16, ah = h * .56; Grad g2 = gLin(0, ay, 0, ay + ah); g2.add(0, shade(cl.first, .25)); g2.add(1, shade(cl.first, -.55)); ctx.fill(g2); ctx.fillRect(ix, ay, iw, ah);
    utBackdrop(bg, ix, ay, iw, ah, cl.first, cl.second, hs ^ (vs * 7u)); utArtTex(ix, ay, iw, ah, vs); utGrain(ix, ay, iw, ah, hs ^ vs, 1);
    utDrawPortrait(PT, w * .5, ay + ah + h * .16, iw * 1.15, ah * 1.18);   // big: the knees down sit behind the name panel
    ctx.fill(R.c); ctx.fillRect(ix, ay + ah - 2, iw, std::max(2.0, h * .012));
    ctx.fill("#0b1220"); ctx.fillRect(ix, ay + ah, iw, h * .2);
    if (c.r >= 4) { ctx.stroke(R.c); ctx.lineWidth(std::max(1.5, w * .018)); ctx.rr(ix + w * .02, iy + w * .02, iw - w * .04, ih - w * .04, w * .04); ctx.strokePath(); }
  }
  ctx.baseline(BL_MIDDLE);
  // OVR + position, top left
  ctx.fill("#fff"); ctx.font(w * .25); ctx.align(AL_LEFT); ctx.fillText(istr(o), ix + w * .04, iy + h * .075);
  { double ow = ctx.measure(istr(o)); std::string ps = P->pos == 'G' ? "G" : posName(natPos(P->nm)); ctx.font(w * (ps.size() > 1 ? .075 : .1)); ctx.fill(R.c); ctx.fillText(ps, ix + w * .06 + ow, iy + h * .1); }   // his natural position (he can play anywhere)
  // club / legend tag, top right
  ctx.align(AL_RIGHT);
  if (P->leg) { ctx.fill("#fbbf24"); star5(ix + iw - w * .1, iy + h * .07, w * .065); ctx.font(w * .075); ctx.align(AL_RIGHT); ctx.fillText("LEGEND", ix + iw - w * .04, iy + h * .135); }
  else { ctx.fill("#e2e8f0"); ctx.font(w * .13); ctx.fillText(P->t >= 0 ? teamDef(P->t).ab : "", ix + iw - w * .05, iy + h * .075);
    if (P->ahl) { ctx.font(w * .06); ctx.fill("#fbbf24"); ctx.fillText("AHL", ix + iw - w * .05, iy + h * .148); } }
  // perks: a badge each, down the right side of the art
  { auto pk = pkCard(c); double r = w * .064; for (size_t i = 0; i < pk.size(); i++) pkBadge(pk[i].id, pk[i].t, ix + iw - r * 1.3 - w * .03, iy + h * .2 + r * 1.3 + i * (r * 2.8), r); }
  // name
  double ny = h * .815; ctx.fill("#fff"); ctx.baseline(BL_MIDDLE);
  utFitTx(upper(utLast(P->nm)), w / 2, ny, w * .15, iw - w * .08, AL_CENTER);
  ctx.fill("#cbd5e1"); { std::string first = P->nm.substr(0, P->nm.find(' ')); utFitTx(upper(first), w / 2, ny - h * .072, w * .08, iw - w * .1, AL_CENTER); }
  // rarity strip
  double sy = h - b - h * .085; ctx.fill(sec ? rgba(255, 122, 200, .95) : hex(R.c)); ctx.fillRect(ix + w * .06, sy, iw - w * .12, h * .07);
  ctx.fill(c.r <= 1 ? "#1e293b" : "#0b1220"); utFitTx(sec ? "SECRET  FULL ART" : R.n, w / 2, sy + h * .036, w * .085, iw - w * .16, AL_CENTER);
  utGrain(0, 0, w, h, hs ^ 77u ^ vs, c.r == 0 ? 2.f : 1.f);
  utFinish(w, h, b, c.r, vs);
  if (vs) { ctx.fill(rgba(255, 255, 255, .6)); ctx.font(w * .034); ctx.align(AL_LEFT); ctx.baseline(BL_MIDDLE); char sn[16]; snprintf(sn, sizeof sn, "No. %04u", (vs >> 7) % 10000); ctx.fillText(sn, ix + w * .035, sec ? h * .6 : h * .695); }   // its serial
  if (c.r == 0) utWear(w, h, hs ^ vs, ix + w * .04, ny - h * .11, iw - w * .08, h - ny + h * .11 - b);   // WORN: it looks it, ink and all - each copy its own way
}
static void utCardBack(double w, bool txt = true) {
  double h = w * 1.4; ctx.fill("#0f172a"); ctx.rr(0, 0, w, h, w * .07); ctx.fillPath();
  Grad g = gLin(0, 0, 0, h); g.add(0, hex("#1e293b")); g.add(1, hex("#0b1024")); ctx.fill(g); ctx.rr(w * .05, w * .05, w * .9, h - w * .1, w * .05); ctx.fillPath();
  ctx.fill(rgba(242, 107, 91, .22)); for (int i = 0; i < 5; i++) ctx.fillRect(w * .05, h * (.12 + i * .04), w * .9, h * .01); for (int i = 0; i < 5; i++) ctx.fillRect(w * .05, h * (.72 + i * .04), w * .9, h * .01);
  glass(w * .05, h * .4, w * .9, h * .2, .90);
  if (txt) wordmarkC(w / 2, h / 2, w * .14); else { ctx.fill(ACC); ctx.fillRect(w * .3, h * .47, w * .4, h * .06); }
  ctx.stroke(rgba(255, 255, 255, .25)); ctx.lineWidth(std::max(1.0, w * .012)); ctx.rr(w * .08, w * .08, w * .84, h - w * .16, w * .04); ctx.strokePath();
}
struct UCR_ { int u; double x, y, w, h; }; static std::vector<UCR_> UCR;   // the cards drawn this frame (for hold-to-flip)
static void utDrawCard(const UCard *c, double x, double y, double w, bool back = false) {
  if (!back && c && c->u && !utExOnF) UCR.push_back({c->u, x, y, w, w * 1.4});
  ctx.save(); ctx.translate(std::round(x), std::round(y)); int wr = (int)std::round(w);
  if (back) cached(Key("utb") << wr, [&] { utCardBack(wr); }); else { UCard cc = *c; cached(Key("utc") << c->p << c->r << c->u << wr << utBoostSum(c->p) << (utOnCamp(c->u) ? 1 : 0), [&] { utCardFace(cc, wr); }); }
  ctx.restore();
  if (!back && c->r == 6) {   // twinkle
    double t = now() / 1000, h = w * 1.4; ctx.fill("#fff");
    for (int i = 0; i < 4; i++) { double a = .5 + .5 * std::sin(t * 3 + i * 1.7); if (a < .3) continue; double sx = x + w * (.45 + .4 * ((i * 37) % 11) / 11.0), sy = y + h * (.25 + .35 * ((i * 23) % 7) / 7.0), s = w * .025 * a;
      ctx.alpha(a); ctx.quad(sx, sy - s * 3, sx + s, sy, sx, sy + s * 3, sx - s, sy); ctx.quad(sx - s * 3, sy, sx, sy - s, sx + s * 3, sy, sx, sy + s); }
    ctx.alpha(1);
  }
}
// a card mid-flip: squeezed horizontally, simple shapes only
static void utCardFlip(const UCard &c, double x, double y, double w, double sx, bool back) {
  double h = w * 1.4, cw = std::max(1.0, w * sx), cx = x + w / 2 - cw / 2;
  if (back) { ctx.fill("#0f172a"); ctx.fillRect(cx, y, cw, h); ctx.fill("#1e293b"); ctx.fillRect(cx + cw * .06, y + w * .05, cw * .88, h - w * .1); ctx.fill(ACC); ctx.fillRect(cx + cw * .3, y + h * .47, cw * .4, h * .06); }
  else { const RarDef &R = RAR[c.r]; ctx.fill(R.c); ctx.fillRect(cx, y, cw, h); ctx.fill(c.r == 6 ? "#6b1a5e" : "#0b1220"); ctx.fillRect(cx + cw * .05, y + w * .05, cw * .9, h - w * .1); ctx.fill(R.c); ctx.fillRect(cx + cw * .06, y + h * .86, cw * .88, h * .07); }
}
// ---------------------------------------------------------------- packs: foil art, in parts so the top can rip off
static int packLvl(int t) { static const int L[6] = {0, 1, 2, 3, 4, 3}; return L[std::max(0, std::min(5, t))]; }
static Col withA(Col c, double a) { c.a = (float)a; return c; }
static const char *RAINBOW[6] = {"#ff5f6d", "#ffc371", "#fff57a", "#7affb0", "#6ac8ff", "#c38bff"};
// a line segment clipped to a box (Liang-Barsky); false when nothing is left
static bool clipSeg(double &ax, double &ay, double &bx, double &by, double x0, double y0, double x1, double y1) {
  double t0 = 0, t1 = 1, dx = bx - ax, dy = by - ay, p[4] = {-dx, dx, -dy, dy}, q[4] = {ax - x0, x1 - ax, ay - y0, y1 - ay};
  for (int i = 0; i < 4; i++) { if (p[i] == 0) { if (q[i] < 0) return false; continue; } double r = q[i] / p[i];
    if (p[i] < 0) { if (r > t1) return false; if (r > t0) t0 = r; } else { if (r < t0) return false; if (r < t1) t1 = r; } }
  double nx = ax + t0 * dx, ny = ay + t0 * dy; bx = ax + t1 * dx; by = ay + t1 * dy; ax = nx; ay = ny; return true;
}
static void sparkle(double x, double y, double s, Col c) { ctx.fill(c); ctx.quad(x, y - s * 3, x + s, y, x, y + s * 3, x - s, y); ctx.quad(x - s * 3, y, x, y - s, x + s * 3, y, x, y + s); }
// the foil: brushed metal on every pack, then silver stripes, a diamond lattice, prismatic bands and sparkles,
// and a gold sunburst on the Legends pack. Only what falls between ya and yb is drawn.
static void packFoil(int lvl, double w, double h, double ya, double yb) {
  auto L = [&](double ax, double ay, double bx, double by, Col c, double lw) { if (!clipSeg(ax, ay, bx, by, w * .015, ya, w * .985, yb)) return; ctx.stroke(c); ctx.lineWidth(lw); ctx.line(ax, ay, bx, by); };
  for (int i = 0; i < 30; i++) { double y = h * (.055 + i * .03); L(0, y, w, y, rgba(255, 255, 255, i % 2 ? .03 : .055), std::max(1.0, w * .004)); }
  if (lvl >= 1) for (int i = -12; i <= 12; i++) { double x = w * i / 6.0; L(x, 0, x + h / 1.7, h, rgba(255, 255, 255, i % 2 ? .05 : .09), std::max(1.0, w * .012)); }
  if (lvl >= 2) for (int i = -12; i <= 12; i++) { double x = w * i / 6.0; L(x + h / 1.7, 0, x, h, rgba(190, 225, 255, .08), std::max(1.0, w * .008)); }
  if (lvl >= 3) { for (int i = 0; i < 12; i++) { double x = -h * .7 + i * w * .2; L(x, 0, x + h * .7, h, withA(hex(RAINBOW[i % 6]), .12), w * .07); }
    for (int i = 0; i < 9; i++) { double sx = w * (.12 + .76 * ((i * 37) % 13) / 13.0), sy = h * (.1 + .8 * ((i * 53) % 17) / 17.0); if (sy > ya + w * .05 && sy < yb - w * .05 && !(sy > h * .18 && sy < h * .32) && !(sy > h * .43 && sy < h * .65)) sparkle(sx, sy, w * .012, rgba(255, 255, 255, .75)); } }
  if (lvl >= 4) { double cx = w / 2, cy = h * .42; for (int i = 0; i < 28; i++) { double a = i / 28.0 * PI * 2; L(cx, cy, cx + std::cos(a) * w, cy + std::sin(a) * w, rgba(255, 226, 140, i % 2 ? .1 : .2), w * .035); }
    for (int i = 0; i < 14; i++) { double sx = w * (.08 + .84 * ((i * 41) % 19) / 19.0), sy = h * (.08 + .84 * ((i * 29) % 23) / 23.0); if (sy > ya + w * .05 && sy < yb - w * .05 && !(sy > h * .18 && sy < h * .32) && !(sy > h * .43 && sy < h * .65)) sparkle(sx, sy, w * .014, rgba(255, 240, 190, .85)); }
    L(w * .045, 0, w * .045, h, rgba(255, 210, 90, .7), w * .012); L(w * .955, 0, w * .955, h, rgba(255, 210, 90, .7), w * .012); }
}
// part 0: the whole pack, 1: below the tear (the body), 2: the strip that rips off
static const double PK_TEAR = .15;
static void utPackArt(const PackDef &pk, double w, int lvl, int part = 0) {
  double h = w * 1.45, ty = h * PK_TEAR, za = h * .012; Col c = hex(pk.col); const int n = 10, nz = 14;
  auto tear = [&](int i) { return ty + (i % 2 ? -za : za); };
  Grad g = gLin(0, 0, w, h); g.add(0, shade(c, lvl >= 4 ? .5 : .35)); g.add(1, shade(c, -.45)); ctx.fill(g);
  ctx.beginPath();
  if (part != 1) { ctx.moveTo(0, h * .05); for (int i = 0; i <= n; i++) ctx.lineTo(w * i / n, i % 2 ? 0 : h * .05); }
  if (part == 2) { for (int i = nz; i >= 0; i--) ctx.lineTo(w * i / nz, tear(i)); }
  else { if (part == 1) { ctx.moveTo(0, tear(0)); for (int i = 1; i <= nz; i++) ctx.lineTo(w * i / nz, tear(i)); }
    ctx.lineTo(w, h * .95); for (int i = n; i >= 0; i--) ctx.lineTo(w * i / n, i % 2 ? h : h * .95); }
  ctx.closePath(); ctx.fillPath();
  double ya = part == 1 ? ty + za : h * .05, yb = part == 2 ? ty - za : h * .95;
  packFoil(lvl, w, h, ya, yb);
  // the glossy highlight (split at the tear)
  double xl = w * .15 * (.3 * h - ty) / (.25 * h), xr = w * .4 - w * .3 * (ty - h * .05) / (h * .9);
  ctx.fill(rgba(255, 255, 255, .14)); ctx.beginPath();
  if (part == 0) { ctx.moveTo(w * .15, h * .05); ctx.lineTo(w * .4, h * .05); ctx.lineTo(w * .1, h * .95); ctx.lineTo(0, h * .95); ctx.lineTo(0, h * .3); }
  else if (part == 1) { ctx.moveTo(xl, ty + za); ctx.lineTo(xr, ty + za); ctx.lineTo(w * .1, h * .95); ctx.lineTo(0, h * .95); ctx.lineTo(0, h * .3); }
  else { ctx.moveTo(w * .15, h * .05); ctx.lineTo(w * .4, h * .05); ctx.lineTo(xr, ty - za); ctx.lineTo(xl, ty - za); }
  ctx.closePath(); ctx.fillPath();
  ctx.fill(rgba(0, 0, 0, .25)); if (part != 1) ctx.fillRect(0, h * .07, w, h * .02); if (part != 2) ctx.fillRect(0, h * .91, w, h * .02);
  if (part == 2) return;
  if (part == 1) { ctx.fill(rgba(0, 0, 0, .35)); ctx.beginPath(); ctx.moveTo(0, tear(0)); for (int i = 1; i <= nz; i++) ctx.lineTo(w * i / nz, tear(i)); for (int i = nz; i >= 0; i--) ctx.lineTo(w * i / nz, tear(i) + h * .018); ctx.closePath(); ctx.fillPath(); }
  wordmarkC(w / 2, h * .25, w * .15);
  ctx.fill("#fff"); ctx.baseline(BL_MIDDLE); utFitTx(pk.n, w / 2, h * .5, w * .2, w * .86, AL_CENTER);
  ctx.fill(rgba(255, 255, 255, .85)); utFitTx("PACK", w / 2, h * .6, w * .12, w * .8, AL_CENTER);
  glass(w * .18, h * .7, w * .64, h * .11, .55); ctx.fill("#fff"); utFitTx(istr(pk.k) + (pk.k > 1 ? " CARDS" : " CARD"), w / 2, h * .755, w * .1, w * .6, AL_CENTER);
  if (pk.leg) { ctx.fill("#fde68a"); star5(w / 2, h * .39, w * .07); }
}
// the moving shine across the foil (not cached): brighter and prismatic on the fancy packs
static void packSheen(int t, double x, double y, double w, double ya = .05, double yb = .95) {
  int lvl = packLvl(t); if (lvl < 1) return; double h = w * 1.45, tt = now() / 1000 * (.3 + lvl * .05) + t * .37, ph = tt - std::floor(tt), cx = -w * .6 + ph * w * 2.4;
  for (int k = -4; k <= 4; k++) { double ax = cx + k * w * .02, ay = 0, bx = ax + h * .5, by = h; if (!clipSeg(ax, ay, bx, by, w * .02, h * ya, w * .98, h * yb)) continue;
    Col c = lvl >= 3 ? hex(RAINBOW[(k + 4) % 6]) : rgba(255, 255, 255, 1); ctx.stroke(withA(c, (.05 + lvl * .035) * (1 - std::abs(k) / 5.0))); ctx.lineWidth(w * .022); ctx.line(x + ax, y + ay, x + bx, y + by); }
}
static void packAt(int t, double x, double y, double pw, int part = 0) {
  ctx.save(); ctx.translate(std::round(x), std::round(y)); int p = (int)std::round(pw); cached(Key("upk") << t << p << part, [&] { utPackArt(UT_PACKS[t], p, packLvl(t), part); }); ctx.restore();
  if (part == 0) packSheen(t, std::round(x), std::round(y), std::round(pw)); else if (part == 1) packSheen(t, std::round(x), std::round(y), std::round(pw), PK_TEAR + .02);
}
static void utHead(const std::string &t, const std::string &sub) {
  double m = .035 * U, ty = safeTop + .05 * U;   // (the bar across the top: an accent tick, the title, the line under it - as the Godot app's)
  gradRect(0, 0, W, safeTop + .13 * U, Col(2, 4, 8), .9, Col(2, 4, 8), 0, true); ctx.fill(ACC); ctx.fillRect(m, ty - .028 * U, 4, .056 * U);
  ctx.baseline(BL_MIDDLE); ctx.fill("#fff"); utFitTx(t, m + .02 * U, ty, .055 * U, W * .55, AL_LEFT);
  if (!sub.empty()) { ctx.fill("#dbe2ea"); utFitTx(sub, m + .022 * U, ty + .045 * U, fsz(.02) * U, W * .6, AL_LEFT); }
  if (UT) utCoins(W - m, ty, UT->coins);
}
// a toast that slides down from the top centre (clear of every screen's buttons), then fades away
static void utToast() {
  double a = (now() - utMsg.t) / 1000; if (utMsg.s.empty() || a > 2.6) return;
  double k = clamp(std::min(a / .22, (2.6 - a) / .35), 0, 1), e = 1 - std::pow(1 - k, 3);
  double px = fsz(.024) * U; ctx.font(px); double tw = ctx.measure(utMsg.s), mx = W - .12 * U; if (tw > mx - .06 * U) { px *= (mx - .06 * U) / tw; ctx.font(px); }
  double h = safeTop + .075 * U, y0 = -(1 - e) * h;
  { double pw = std::min(W - .06 * U, tw + .08 * U), ph = .058 * U, pxx = (W - pw) / 2, py = y0 + safeTop + .012 * U;   // a floating pill
    glass(pxx, py, pw, ph, .94); ctx.stroke(rgba(251, 191, 36, .7)); ctx.lineWidth(1.5); ctx.rr(pxx + 1, py + 1, pw - 2, ph - 2, ph * .3); ctx.strokePath();
    ctx.alpha(std::min(1.0, e * 1.4)); ctx.fill("#fff"); ctx.textMid(); ctx.font(px); ctx.fillText(utMsg.s, W / 2, py + ph / 2 + 1); ctx.alpha(1); }
}
static std::string firstWords(const std::string &nm) { size_t p = nm.rfind(' '); return p == std::string::npos ? "" : nm.substr(0, p); }
static std::string nickOf(const std::string &nm) { size_t p = nm.rfind(' '); return p == std::string::npos ? nm : nm.substr(p + 1); }

// ---------------------------------------------------------------- Road to the Cup
static void drawCupTables(const Cup &C2, double x, double y, double w, double h) {
  double gap = .02 * U, tw = (w - gap) / 2;
  for (int d = 0; d < 2; d++) {
    double tx0 = x + d * (tw + gap), rh = (h - .06 * U) / 8; auto ord = cupStand(C2, d);
    glass(tx0, y, tw, h, .88);
    tx(d ? "NORTH DIVISION" : "SOUTH DIVISION", tx0 + .02 * U, y + .03 * U, .02, ACC, AL_LEFT);
    tx("W-L", tx0 + tw * .76, y + .03 * U, .018, "#94a3b8", AL_CENTER); tx("PTS", tx0 + tw - .025 * U, y + .03 * U, .018, "#94a3b8", AL_RIGHT);
    for (size_t k = 0; k < ord.size(); k++) { const CupTeam &t = C2.T[ord[k]]; double ry = y + .055 * U + k * rh; const char *const *cl = UT_COLS[t.col % 12];
      if (t.me) { ctx.fill(rgba(251, 191, 36, .16)); ctx.fillRect(tx0, ry, tw, rh); }
      if (k == 4) { ctx.fill(rgba(242, 107, 91, .6)); ctx.fillRect(tx0 + .01 * U, ry - 1, tw - .02 * U, 2); }     // playoff line
      ctx.fill(cl[0]); ctx.fillRect(tx0 + .012 * U, ry + rh * .2, .008 * U, rh * .6);
      TXR = tx0 + tw * .66; tx(istr(k + 1) + ". " + upper(t.nm), tx0 + .03 * U, ry + rh / 2, .019, t.me ? "#fbbf24" : "#e2e8f0", AL_LEFT); TXR = 1e4;
      tx(istr(t.w) + "-" + istr(t.l), tx0 + tw * .76, ry + rh / 2, .019, "#cbd5e1", AL_CENTER); tx(istr(cupPts(t)), tx0 + tw - .025 * U, ry + rh / 2, .021, "#fff", AL_RIGHT); }
  }
}
static void drawCupBracket(const Cup &C2, double x, double y, double w, double h) {
  glass(x, y, w, h, .88);
  double cw = (w - .08 * U) / 3, bh = .085 * U;
  for (int r = 0; r < 3; r++) {
    const std::vector<CupMatch> *R = r < (int)C2.br.size() ? &C2.br[r] : nullptr; int n = r == 0 ? 4 : r == 1 ? 2 : 1; double cx = x + .02 * U + r * (cw + .02 * U);
    tx(CUP_RN[r], cx, y + .03 * U, .018, ACC, AL_LEFT);
    for (int i = 0; i < n; i++) {
      double cyy = y + .06 * U + (h - .08 * U) * (i + .5) / n - bh / 2;
      glass(cx, cyy, cw, bh, .95);
      if (!R || i >= (int)R->size()) { tx("TBD", cx + cw / 2, cyy + bh / 2, .02, "#64748b", AL_CENTER); continue; }
      const CupMatch &M = (*R)[i];
      for (int j = 0; j < 2; j++) { int ti = j ? M.b : M.a, sc = j ? M.sb : M.sa; const CupTeam &t = C2.T[ti]; double yy = cyy + bh * (j ? .72 : .28); bool won = M.w == ti, lost = M.w >= 0 && !won;
        if (t.me) { ctx.fill(rgba(251, 191, 36, .18)); ctx.fillRect(cx, cyy + bh * j / 2, cw, bh / 2); }
        TXR = cx + cw - .05 * U; tx(upper(t.nm), cx + .012 * U, yy, .017, lost ? "#64748b" : t.me ? "#fbbf24" : "#fff", AL_LEFT); TXR = 1e4;
        if (M.w >= 0) tx(istr(sc), cx + cw - .012 * U, yy, .019, won ? "#fff" : "#64748b", AL_RIGHT); }
    }
  }
  if (C2.champ >= 0) tx("CHAMPION: " + upper(C2.T[C2.champ].nm), x + w / 2, y + h - .025 * U, .022, hex("#fbbf24"), AL_CENTER, true);
}
static void drawUTCup(UTX &X) {
  double m = .03 * U;
  if (!X.cup) {
    utHead("ROAD TO THE CUP", "A SHORT SEASON WITH YOUR CURRENT LINEUP");
    double w = std::min(W - 2 * m, 1.3 * U), x = (W - w) / 2, y = safeTop + .16 * U, h = .42 * U;
    glassTop(x, y, w, h, hex("#d97706"), .85);
    TXL = x; TXR = x + w - .03 * U;
    const std::string ln[4] = {"16 teams, two divisions of 8. A 20-game season: everyone in your division twice, 6 from the other.",
      "The top 4 in each division make the playoffs: single-game quarterfinal, semifinal and Cup Final.",
      "Every game pays coins like an EVEN match. Win the Cup and 3 STANDARD packs go to your INVENTORY.",
      "Your lineup LOCKS when the run starts and stays that way until it ends. Opponents are rated around your OVR (" + istr(utTeamOv(X)) + ")."};
    for (int i = 0; i < 4; i++) txWrap(ln[i], x + .035 * U, y + .07 * U + i * .085 * U, .024, w - .07 * U, hex("#cbd5e1"), AL_LEFT, 700, 2);
    TXL = 0; TXR = 1e4;
    double bw = .42 * U, by = y + h + .04 * U;
    ui("cup:new", W / 2 - bw - .015 * U, by, bw, .085 * U, "START A RUN", "#d97706", utFull(X), .036);
    ui("ut:hub", W / 2 + .015 * U, by, bw, .085 * U, "BACK", "#475569", true, .036);
    return;
  }
  Cup &C2 = *X.cup; const CupTeam &me = C2.T[0]; std::string rec = istr(me.w) + "-" + istr(me.l);
  utHead("ROAD TO THE CUP", C2.phase == "reg" ? "REGULAR SEASON   |   GAME " + istr(std::min(C2.g + 1, CUP_N)) + " / " + istr(CUP_N) + "   |   RECORD " + rec : C2.phase == "po" ? std::string("PLAYOFFS   |   ") + CUP_RN[std::min(C2.rd, 2)] + "   |   SEASON " + rec : "RUN OVER   |   SEASON " + rec);
  double lw = W * .62, top = safeTop + .12 * U, bot = H - .04 * U;
  if (C2.phase == "reg" || !C2.hasBr) drawCupTables(C2, m, top, lw, bot - top); else drawCupBracket(C2, m, top, lw, bot - top);
  // right panel: next game / result
  double rx = m + lw + .03 * U, rw = W - rx - m;
  glass(rx, top, rw, bot - top, .88);
  TXL = rx; TXR = rx + rw - .02 * U;
  UOpp op; bool hasOp = cupOppPick(X, op);
  if (C2.phase != "done" && hasOp) {
    const char *const *cl = UT_COLS[op.col % 12]; { Col c0 = hex(cl[0]); ctx.fill(rgba((int)c0.r, (int)c0.g, (int)c0.b, .62f)); ctx.rr(rx + 4, top + 4, rw - 8, .16 * U - 4, .016 * U); ctx.fillPath(); }
    tx(C2.phase == "reg" ? "NEXT GAME" : CUP_RN[std::min(C2.rd, 2)], rx + .025 * U, top + .03 * U, .02, cl[1], AL_LEFT);
    tx(upper(firstWords(op.nm)), rx + .025 * U, top + .07 * U, .022, "#fff", AL_LEFT); tx(upper(nickOf(op.nm)), rx + .025 * U, top + .12 * U, .045, hex("#fff"), AL_LEFT, true);
    tx("OPPONENT OVR", rx + .025 * U, top + .21 * U, .02, "#94a3b8", AL_LEFT); tx(istr(op.tov), rx + rw - .03 * U, top + .21 * U, .04, hex("#fff"), AL_RIGHT, true);
    tx("YOUR TEAM OVR", rx + .025 * U, top + .27 * U, .02, "#94a3b8", AL_LEFT); tx(istr(cupLockOv(C2.lock)), rx + rw - .03 * U, top + .27 * U, .04, hex("#fff"), AL_RIGHT, true);
    ui("cup:play", rx + .02 * U, top + .33 * U, rw - .04 * U, .085 * U, "PLAY", "#d97706", true, .036);
    // the locked lineup
    tx("LINEUP LOCKED FOR THIS RUN", rx + .025 * U, top + .455 * U, .018, "#fbbf24", AL_LEFT);
    auto ln = [&](int i) { if (i >= (int)C2.lock.size() || !C2.lock[i].on || !UTM(C2.lock[i].p)) return std::string("-"); return upper(utLast(UTM(C2.lock[i].p)->nm)); };
    for (int l = 0; l < 3; l++) tx("L" + istr(l + 1) + "  " + ln(l * 3) + "  " + ln(l * 3 + 1) + "  " + ln(l * 3 + 2), rx + .025 * U, top + .495 * U + l * .035 * U, .017, "#cbd5e1", AL_LEFT);
    tx("G  " + ln(9) + "  /  " + ln(10), rx + .025 * U, top + .495 * U + 3 * .035 * U, .017, "#cbd5e1", AL_LEFT);
  } else {
    bool champ = C2.champ == 0;
    tx(champ ? "CUP CHAMPIONS!" : "RUN OVER", rx + rw / 2, top + .06 * U, .05, hex(champ ? "#fbbf24" : "#fff"), AL_CENTER, true);
    txWrap(champ ? "3 STANDARD packs are waiting in your INVENTORY." : C2.out + (C2.champ >= 0 ? ". The Cup went to the " + C2.T[C2.champ].nm + "." : ""), rx + rw / 2, top + .15 * U, .024, rw - .05 * U, hex("#cbd5e1"), AL_CENTER, 700, 3);
    ui("cup:new", rx + .02 * U, top + .27 * U, rw - .04 * U, .085 * U, "NEW RUN", "#d97706", utFull(X), .034);
    if (champ || !X.inv.empty()) ui("ut:inv", rx + .02 * U, top + .37 * U, rw - .04 * U, .07 * U, "INVENTORY (" + istr(X.inv.size()) + ")", "#16a34a", !X.inv.empty(), .028);
  }
  TXL = 0; TXR = 1e4;
  ui("ut:hub", rx + .02 * U, bot - .09 * U, rw - .04 * U, .07 * U, "BACK", "#475569", true, .028);
  if (C2.phase != "done") ui("cup:quit", rx + .02 * U, bot - .17 * U, rw - .04 * U, .065 * U, "ABANDON RUN", "#7f1d1d", true, .024);
}

// ---------------------------------------------------------------- TRAINING CAMP: the card, the stat groups, what each would do
static void drawUTCamp(UTX &X) {
  if (X.campLeft > 0) utCampSel = X.campU;
  UCard *c = utCard(utCampSel); const UTPDef *P = c ? UTM(c->p) : nullptr;
  utHead("TRAINING CAMP", "3 GAMES AWAY FROM THE LINEUP  |  ONE STAT GROUP IMPROVES  |  ONCE PER PLAYER PER RARITY");
  double m = .035 * U, top = safeTop + .15 * U, cw = std::min(.3 * U, (H - top - .2 * U) / 1.4);
  if (!c || !P) {
    tx("PICK A PLAYER: MY ROSTER > TAP A CARD > TRAINING CAMP", W / 2, H * .42, .026, "#cbd5e1", AL_CENTER);
    tx("Upgrade a card's rarity and it can go to camp again. Grind any card - even an AHL depth guy - to the top.", W / 2, H * .5, .019, "#94a3b8", AL_CENTER);
    double bw = .4 * U; ui("ut:roster", W / 2 - bw - .015 * U, H - .12 * U, bw, .075 * U, "MY ROSTER", "#16a34a", true, .032);
    ui("ut:hub", W / 2 + .015 * U, H - .12 * U, bw, .075 * U, "BACK", "#475569", true, .034); return; }
  utDrawCard(c, m, top, cw);
  bool G = P->pos == 'G'; const CampGrp *gr = G ? UT_CGK : UT_CSK; int ng = G ? 3 : 4, amt = utCampAmt(c->r); const URat &R = utRat(*c);
  double rx = m + cw + .04 * U, rw = W - rx - m, y = top;
  TXL = rx; TXR = rx + rw;
  tx(upper(P->nm) + "   |   " + RAR[c->r].n + "   |   OVR " + istr(utOv(*c)), rx, y + .02 * U, .028, hex("#fff"), AL_LEFT, true); y += .06 * U;
  std::string why; bool ok = utCampOk(*c, &why);
  if (X.campLeft > 0) { tx("AT CAMP: " + std::string(gr[std::max(0, std::min(X.campG, ng - 1))].n) + " +" + istr(utCampAmt(X.campR)) + "   |   " + istr(X.campLeft) + " GAME" + (X.campLeft > 1 ? "S" : "") + " LEFT", rx, y, .024, "#5eead4", AL_LEFT, true); y += .05 * U; }
  else tx(ok ? "CHOOSE WHAT HE WORKS ON (+" + istr(amt) + " TO EVERY STAT IN THE GROUP AT " + RAR[c->r].n + ")" : why, rx, y, .02, ok ? "#cbd5e1" : "#ff9a7a", AL_LEFT), y += .045 * U;
  { std::string tr; auto it = X.tm.find(c->p); for (int r = 0; r < 7; r++) if (it != X.tm.end() && (it->second >> r & 1)) tr += (tr.empty() ? "" : ", ") + std::string(RAR[r].n);
    tx("TRAINED AT: " + (tr.empty() ? std::string("NOTHING YET") : tr), rx, y, .018, "#94a3b8", AL_LEFT); y += .045 * U; }
  TXL = 0; TXR = 1e4;
  double bh = .085 * U, gp = .014 * U;
  for (int g = 0; g < ng; g++) { std::string st; int now2 = 0, nn = 0;
    for (int k = 0; k < gr[g].nk; k++) { int v = R.get(gr[g].k[k]); if (std::string(gr[g].k[k]).rfind("bh", 0) == 0) continue; now2 += v; nn++; }
    int av = nn ? (int)jround((double)now2 / nn) : 0; st = std::string(gr[g].n) + "   " + istr(av) + " > " + istr(std::min(99, av + amt));
    ui("ucg:" + istr(g), rx, y, rw, bh, st, X.campLeft > 0 && X.campG == g ? "#0f766e" : "#334155", ok, .026); y += bh + gp; }
  double bw = .4 * U; ui("ut:roster", W / 2 - bw - .015 * U, H - .12 * U, bw, .075 * U, "MY ROSTER", "#334155", true, .032);
  ui("ut:hub", W / 2 + .015 * U, H - .12 * U, bw, .075 * U, "BACK", "#475569", true, .034);
  bool has = false; for (auto &b : btns) if (b.id == mFocus) has = true; if (!has) mFocus = ok ? "ucg:0" : "ut:hub";
}

// ---------------------------------------------------------------- the pack inventory (cup prizes and bought packs)
static void drawUTInv(UTX &X) {
  utHead("INVENTORY", "PACKS YOU OWN - OPEN THEM WHENEVER YOU LIKE");
  double m = .035 * U, top = safeTop + .14 * U, th = H - top - .18 * U;
  std::map<int, int> cnt; for (int t : X.inv) cnt[t]++; std::vector<int> ks; for (auto &e : cnt) ks.push_back(e.first);
  if (ks.empty()) tx("NO PACKS YET - BUY THEM IN THE SHOP OR WIN ROAD TO THE CUP", W / 2, H * .45, .024, "#94a3b8", AL_CENTER);
  int n = std::max(3, (int)ks.size()); double gap = .025 * U, tw = (W - 2 * m - gap * (n - 1)) / n, x00 = m + ((n - (int)ks.size()) * (tw + gap)) / 2;
  for (size_t i = 0; i < ks.size(); i++) { int t = ks[i]; const PackDef &pk = UT_PACKS[t]; double x0 = x00 + i * (tw + gap), pw = std::min(tw * .62, th * .55 / 1.45);
    glassTop(x0, top, tw, th, hex(pk.col), .85);
    packAt(t, x0 + (tw - pw) / 2, top + .03 * U, pw);
    TXL = x0 + .01 * U; TXR = x0 + tw - .01 * U;
    tx(std::string(pk.n) + " PACK", x0 + tw / 2, top + .06 * U + pw * 1.45, .03, hex("#fff"), AL_CENTER, true);
    tx("x " + istr(cnt[t]), x0 + tw / 2, top + .11 * U + pw * 1.45, .04, hex("#fbbf24"), AL_CENTER, true);
    TXL = 0; TXR = 1e4;
    ui("inv:" + istr(t), x0 + tw * .08, top + th - .095 * U, tw * .84, .075 * U, "OPEN", pk.col, true, .032); }
  double bw = .4 * U;
  ui("ut:packs", W / 2 - bw - .015 * U, H - .12 * U, bw, .075 * U, "SHOP", "#334155", true, .032);
  ui("ut:hub", W / 2 + .015 * U, H - .12 * U, bw, .075 * U, "BACK", "#475569", true, .034);
}

// ---------------------------------------------------------------- opening a pack
// a card back turned by ang (drawn directly: cached blocks can't rotate)
static void utBackRot(double cx, double cy, double w, double ang) {
  ctx.save(); ctx.translate(cx, cy); ctx.rotate(ang); ctx.translate(-w / 2, -w * .7); utCardBack(w, false); ctx.restore();
}
// light pouring out of the open pack: more rays, longer and brighter for a better best card; SECRET cycles colours
static void packBeams(double ox, double oy, double pw, int r, double k, double t) {
  if (k <= 0) return; int nr = 4 + r * 2; double len = (H * .35 + r * H * .07) * k, a0 = .16 + r * .045;
  Col base = hex(RAR[r].c);
  for (int j = 0; j < 3; j++) { ctx.alpha(k * (.16 + r * .03) / (j + 1)); ctx.fill(base); ctx.oval(ox, oy, pw * (.45 + j * .3) * (1 + .08 * std::sin(t * 9)), pw * (.12 + j * .09)); }
  for (int i = 0; i < nr; i++) {
    double u = nr == 1 ? .5 : (double)i / (nr - 1), ang = -PI / 2 + (u - .5) * (1.0 + r * .1) + .05 * std::sin(t * 2.3 + i * 1.7), wd = .045 + .02 * std::sin(t * 3 + i);
    double L = len * (.75 + .25 * std::sin(t * 4.1 + i * 2.3));
    Col c = r == 6 ? hex(RAINBOW[(i + (int)(t * 6)) % 6]) : base;
    auto ray = [&](double half, double al, Col cc) { ctx.alpha(al * k); ctx.fill(cc); ctx.beginPath(); ctx.moveTo(ox + std::cos(ang - PI / 2) * pw * .06, oy); ctx.lineTo(ox + std::cos(ang - half) * L, oy + std::sin(ang - half) * L); ctx.lineTo(ox + std::cos(ang + half) * L, oy + std::sin(ang + half) * L); ctx.lineTo(ox + std::cos(ang + PI / 2) * pw * .06, oy); ctx.closePath(); ctx.fillPath(); };
    ray(wd, a0, c); ray(wd * .35, a0 * 1.4, rgba(255, 255, 255, 1));
  }
  if (r >= 5) for (int i = 0; i < 6 + r * 2; i++) { double a = t * 1.3 + i * 2.39, d = (.2 + .8 * (((i * 37) % 11) / 11.0)) * len; ctx.alpha(k * (.5 + .5 * std::sin(t * 7 + i))); sparkle(ox + std::cos(-PI / 2 + std::sin(a) * .7) * d, oy + std::sin(-PI / 2 + std::sin(a) * .7) * d, pw * .014, rgba(255, 255, 255, 1)); }
  ctx.alpha(1);
}
static void drawUTOpen(UTX &X) {
  UOpen &O = utOpen; const PackDef &pk = UT_PACKS[O.t]; int n = (int)O.cards.size(); double t = (now() - O.t0) / 1000;
  // the shake, the rip, the light, the burst, then a flip per card
  const double SHK = .85, TEAR = .4, EX = SHK + TEAR + .5, OUT = .55, FL = .5, flip0 = EX + OUT + .1;
  double cw = std::min(n == 1 ? .5 * U / 1.4 * 1.25 : (W - .1 * U) / n - .03 * U, (H - safeTop - .35 * U) / 1.4), gap = .03 * U, tot = n * cw + (n - 1) * gap, x0 = (W - tot) / 2, y0 = safeTop + .13 * U + (H - safeTop - .35 * U - cw * 1.4) / 2;
  double last = flip0 + n * FL;
  if (O.all && !O.done) { O.t0 = now() - (last + .05) * 1000; O.done = true; t = (now() - O.t0) / 1000; }
  int best = 0; for (auto &o : O.cards) best = std::max(best, o.c.r);
  utHead(std::string(pk.n) + " PACK", "");
  double pw = std::min(.32 * U, (H - safeTop - .3 * U) / 1.45), ph = pw * 1.45, px = W / 2 - pw / 2, py = H / 2 - ph / 2 + .03 * U, ox = W / 2, oy = py + ph * PK_TEAR;
  if (t < EX + .35) {
    double k = clamp(t / SHK, 0, 1), sh = t < SHK ? std::sin(t * 60) * k * k * .014 * U : 0, fall = t > EX ? (t - EX) / .35 : 0;
    if (t < SHK) { // a glow of the coming rarity leaks out as it shakes
      ctx.alpha(k * (.1 + best * .03)); ctx.fill(RAR[best].c); ctx.oval(ox, py + ph / 2, pw * (.7 + k * .2), ph * (.55 + k * .1)); ctx.alpha(1);
      packAt(O.t, px + sh, py, pw);
    } else {
      double tk = clamp((t - SHK) / TEAR, 0, 1), e = 1 - std::pow(1 - tk, 2);
      // the cards peek out of the opening
      double rise = clamp((t - SHK - TEAR * .4) / (EX - SHK - TEAR * .4), 0, 1);
      if (t < EX) utDrawCard(nullptr, ox - pw * .4, oy + pw * .1 - rise * pw * .35, pw * .8, true);
      ctx.alpha(1 - fall); packAt(O.t, px, py + fall * fall * .4 * H, pw, 1); ctx.alpha(1);
      // the top strip flies off, spinning
      if (tk < 1) { ctx.alpha(1 - tk * tk); ctx.save(); ctx.translate(px + pw / 2 + e * pw * .9, py + ph * PK_TEAR / 2 - e * .25 * H + tk * tk * .1 * H); ctx.rotate(e * 1.6);
        ctx.translate(-pw / 2, -ph * PK_TEAR / 2); utPackArt(pk, pw, packLvl(O.t), 2); ctx.restore(); ctx.alpha(1); }
      packBeams(ox, oy, pw, best, clamp((t - SHK) / (TEAR + .2), 0, 1) * (1 - fall), t);
    }
    if (t >= EX && t < EX + .3) { double f = 1 - (t - EX) / .3; ctx.alpha(f * (.3 + best * .08)); ctx.fill(best >= 4 ? hex(RAR[best].c) : rgba(255, 255, 255, 1)); ctx.fillRect(0, 0, W, H); ctx.alpha(1); }
    if (t < EX) { pushBtn("ut:reveal", 0, 0, W, H, "SKIP", true); return; }
  }
  for (int i = 0; i < n; i++) {
    UOpenCard &o = O.cards[i];
    double tx0 = x0 + i * (cw + gap), ft = t - flip0 - i * FL, out = clamp((t - EX - i * .05) / OUT, 0, 1);
    double eb = out >= 1 ? 1 : 1 + 2.2 * std::pow(out - 1, 3) + 1.2 * std::pow(out - 1, 2);   // ease out, a touch of overshoot
    double sc = .35 + .65 * std::min(1.0, out * 1.6), cx = ox - cw / 2 + (tx0 - (ox - cw / 2)) * eb, cy = oy - cw * .7 + (y0 - (oy - cw * .7)) * eb - std::sin(PI * out) * .14 * U;
    if (out <= 0) continue;
    if (out < 1) { double spin = ((i - (n - 1) / 2.0) * .7 + (i % 2 ? 1.1 : -1.1)) * (1 - out) * 3; utBackRot(cx + cw / 2, cy + cw * .7, cw * sc, spin); continue; }
    if (ft >= FL * .7) {   // revealed
      const RarDef &R = RAR[o.c.r];
      if (o.c.r >= 4) { double p = .5 + .5 * std::sin(now() / 260 + i); ctx.alpha(.22 + .18 * p); ctx.fill(R.c); ctx.rr(cx - cw * .07, cy - cw * .07, cw * 1.14, cw * 1.4 + cw * .14, cw * .1); ctx.fillPath(); ctx.alpha(1); }
      if (o.c.r == 6) { double a = now() / 1500; ctx.fill(rgba(255, 180, 230, .18)); double ccx = cx + cw / 2, ccy = cy + cw * .7, rr2 = cw * 1.2;
        for (int j = 0; j < 8; j++) { double a0 = a + j / 8.0 * PI * 2; ctx.beginPath(); ctx.moveTo(ccx, ccy); ctx.lineTo(ccx + std::cos(a0) * rr2, ccy + std::sin(a0) * rr2); ctx.lineTo(ccx + std::cos(a0 + .2) * rr2, ccy + std::sin(a0 + .2) * rr2); ctx.closePath(); ctx.fillPath(); } }
      utDrawCard(&o.c, cx, cy, cw);
      std::string tg = o.isNew ? "NEW" : "DUPLICATE"; ctx.font(fsz(.02) * U); double tw = ctx.measure(tg) + .025 * U;
      ctx.fill(o.isNew ? "#16a34a" : "#475569"); ctx.fillRect(cx + cw / 2 - tw / 2, cy + cw * 1.4 + .012 * U, tw, .035 * U); ctx.fill("#fff"); ctx.textMid(); ctx.fillText(tg, cx + cw / 2, cy + cw * 1.4 + .03 * U);
      if (ft < FL * .7 + .5 && o.c.r >= 4) { double k = (ft - FL * .7) / .5; ctx.alpha(1 - k); ctx.fill(R.c); ctx.font(.05 * U * (1 + k * .3)); ctx.textMid(); ctx.fillText(std::string(R.n) + "!", cx + cw / 2, cy - .03 * U - k * .03 * U); ctx.alpha(1); }
    } else if (ft > 0) { double k = ft / (FL * .7), sx = std::fabs(std::cos(k * PI)); utCardFlip(o.c, cx, cy, cw, sx, k < .5); }
    else utDrawCard(nullptr, cx, cy, cw, true);
  }
  if (t < last) { pushBtn("ut:reveal", 0, 0, W, H, "SKIP", true); tx(IS_VITA ? "X: REVEAL ALL" : "TAP: REVEAL ALL", W / 2, H - .06 * U, .022, "#94a3b8", AL_CENTER); return; }
  O.done = true;
  for (int i = 0; i < n; i++) { double bx = x0 + i * (cw + gap); pushBtn("uoc:" + istr(i), bx, y0, cw, cw * 1.4, "", false);   // X / tap: the card in the 3D viewer
    if (mFocus == "uoc:" + istr(i) && mPadUsed) { ctx.stroke("#fbbf24"); ctx.lineWidth(3); ctx.rr(bx - 4, y0 - 4, cw + 8, cw * 1.4 + 8, cw * .08); ctx.strokePath(); } }
  if (!utExOnF) tx(IS_VITA ? "SELECT A CARD + X: LOOK CLOSER" : "TAP A CARD: LOOK CLOSER", W / 2, y0 - .03 * U, .018, "#94a3b8", AL_CENTER);
  int left = 0; for (int q : X.inv) if (q == O.t) left++;
  double bw = .47 * U, bh = .08 * U, by = H - bh - .035 * U; bool can = O.free ? left > 0 : X.coins >= pk.c;
  ui("ut:again", W / 2 - bw - .015 * U, by, bw, bh, O.free ? (can ? "OPEN NEXT (" + istr(left) + " LEFT)" : std::string("NO MORE PACKS")) : can ? "OPEN ANOTHER (" + istr(pk.c) + ")" : std::string("NOT ENOUGH COINS"), can ? hex(pk.col) : hex("#334155"), can, .032);
  ui("ut:done", W / 2 + .015 * U, by, bw, bh, "DONE", "#475569", true, .034);
  bool has = false; for (auto &b : btns) if (b.id == mFocus) has = true; if (mFocus.empty() || !has) mFocus = "ut:done";
}

// ---------------------------------------------------------------- the roster: the card menu and the examine view
static const double UT_EXT = .42;
void utExOpen(int u, double x, double y, double w) {
  UCard *c = utCard(u); if (!c) return;
  utEx = UEx(); utEx.c = *c; utEx.u = u; utEx.fx = x; utEx.fy = y; utEx.fw = w; utEx.t0 = now(); utEx.closing = false; utEx.focus = utMenuOnF ? "uc:" + istr(u) : mFocus;
  utExOnF = true; utMenuOnF = false;
}
void utExClose() { if (utExOnF && !utEx.closing) { utEx.closing = true; utEx.t0 = now(); } }
struct RectW { double x, y, w; };
static RectW utExRect() { double w = std::round(std::min(.62 * U, (H - .05 * U) / 1.4)); return {(W - w) / 2, (H - w * 1.4) / 2, w}; }
static const char *utValCol(int v) { return v >= 90 ? "#facc15" : v >= 80 ? "#4ade80" : v >= 70 ? "#93c5fd" : v >= 60 ? "#fdba74" : "#f87171"; }
// the back of a card: every rating, the same ones the career modes use
static void utExBack(const UCard &c, double w) {
  static UTPDef dflt; if (dflt.nm.empty()) { dflt.nm = "?"; dflt.pos = 'F'; dflt.t = -1; }
  const UTPDef *P = UTM(c.p); if (!P) P = &dflt; const RarDef &R = RAR[c.r]; const URat &Rt = utRat(c); double h = w * 1.4, b = w * .035, ix = b, iy = b, iw = w - 2 * b; auto cl = utColOf(P); bool g = P->pos == 'G';
  Grad gr = gLin(0, 0, 0, h); gr.add(0, hex(R.c)); gr.add(1, hex(R.d)); ctx.fill(gr); ctx.rr(0, 0, w, h, w * .06); ctx.fillPath();
  ctx.fill("#0b1220"); ctx.rr(ix, iy, iw, h - 2 * b, w * .045); ctx.fillPath();
  Grad hg = gLin(0, iy, 0, iy + h * .2); hg.add(0, shade(cl.first, .15)); hg.add(1, shade(cl.first, -.5)); ctx.fill(hg); ctx.fillRect(ix, iy + w * .03, iw, h * .19);
  ctx.fill(R.c); ctx.fillRect(ix, iy + w * .03 + h * .19, iw, std::max(2.0, h * .006));
  ctx.baseline(BL_MIDDLE); ctx.align(AL_LEFT);
  ctx.fill("#fff"); ctx.font(w * .17); ctx.fillText(istr(Rt.ovr), ix + w * .04, iy + h * .085);
  ctx.fill(R.c); ctx.font(w * .05); ctx.fillText(g ? "GOALIE" : "SKATER", ix + w * .05, iy + h * .165);
  double nx = ix + w * .3, nw = iw - w * .32;
  ctx.fill("#e2e8f0"); utFitTx(upper(P->nm.substr(0, P->nm.find(' '))), nx, iy + h * .055, w * .05, nw, AL_LEFT);
  ctx.fill("#fff"); utFitTx(upper(utLast(P->nm)), nx, iy + h * .1, w * .085, nw, AL_LEFT);
  ctx.fill(cl.second == hex("#ffffff") ? hex("#e2e8f0") : cl.second);
  utFitTx(P->leg ? "RETIRED LEGEND" : P->t >= 0 ? (P->ahl ? upper(teamDef(P->t).n) + "  |  AHL" : upper(TDP[P->t].city + " " + TDP[P->t].n) + (P->dr ? "  |  2026 DRAFT" : "")) : "", nx, iy + h * .155, w * .045, nw, AL_LEFT);
  // rarity + style
  double sy = iy + h * .245; ctx.fill(c.r == 6 ? "#ff7ac8" : R.c); ctx.fillRect(ix + w * .04, sy - h * .022, iw * .46, h * .044);
  ctx.fill(c.r <= 1 ? "#1e293b" : "#0b1220"); utFitTx(c.r == 6 ? "SECRET  FULL ART" : R.n, ix + w * .04 + iw * .23, sy + 1, w * .045, iw * .42, AL_CENTER);
  ctx.fill("#cbd5e1"); utFitTx("STYLE: " + Rt.ar, ix + iw - w * .03, sy + 1, w * .045, iw * .46, AL_RIGHT);
  // ratings: two columns with bars
  auto pks = pkCard(c); std::vector<std::string> ks; if (g) for (auto k : UT_GKD) ks.push_back(k); else { for (auto k : UT_SK) ks.push_back(k); for (auto k : BHKEYS) ks.push_back(k); }
  int rows = ((int)ks.size() + 1) / 2; double y0 = iy + h * .3, y1 = iy + h * (!pks.empty() ? .765 : .89), rh = (y1 - y0) / rows, cw = (iw - w * .1) / 2;
  for (size_t i = 0; i < ks.size(); i++) {
    int col = (int)i / rows, row = (int)i % rows; double x0 = ix + w * .04 + col * (cw + w * .03), yy = y0 + row * rh; int v = Rt.get(ks[i]);
    ctx.fill("#94a3b8"); utFitTx(g ? UT_GN(ks[i]) : FNICE(ks[i]), x0, yy + rh * .3, w * .042, cw * .74, AL_LEFT);
    ctx.fill(utValCol(v)); ctx.font(w * .065); ctx.align(AL_RIGHT); ctx.fillText(istr(v), x0 + cw, yy + rh * .32);
    ctx.fill("#1e293b"); ctx.fillRect(x0, yy + rh * .64, cw, std::max(3.0, rh * .14));
    ctx.fill(utValCol(v)); ctx.fillRect(x0, yy + rh * .64, std::max(2.0, cw * clamp((v - 40) / 59.0, 0, 1)), std::max(3.0, rh * .14));
  }
  // perks: name, colour tag and what it does
  for (size_t i = 0; i < pks.size(); i++) { const PerkDef &q = PERKS[pks[i].id]; int t = pks[i].t; double py = iy + h * (.778 + i * .064), ph = h * .056, px = ix + w * .04, pw = iw - w * .08; std::string tn = TIERN[t];
    ctx.fill(rgba(30, 41, 59, .95)); ctx.rr(px, py, pw, ph, ph * .2); ctx.fillPath(); ctx.fill(TIERC[t]); ctx.rr(px, py, std::max(3.0, w * .018), ph, ph * .1); ctx.fillPath();
    ctx.font(w * .032); double tw = ctx.measure(tn) + w * .03; ctx.fill(TIERC[t]); ctx.rr(px + pw - tw - w * .015, py + ph * .1, tw, ph * .42, ph * .12); ctx.fillPath();
    ctx.fill("#0b1220"); ctx.align(AL_CENTER); ctx.fillText(tn, px + pw - w * .015 - tw / 2, py + ph * .32);
    ctx.fill(q.col); utFitTx(q.n, px + w * .04, py + ph * .32, w * .04, pw - tw - w * .08, AL_LEFT);
    ctx.fill("#cbd5e1"); utFitTx(q.td[t - 1], px + w * .04, py + ph * .74, w * .028, pw - w * .06, AL_LEFT); }
  ctx.fill("#64748b"); utFitTx("QUICK SELL  " + istr(utVal(c)) + " COINS", w / 2, iy + h * .925, w * .04, iw * .9, AL_CENTER);
}
// ---------------------------------------------------------------- the 3D card viewer
// the card is a thin slab turned in 3D: everything (the cached face, its text, the foil) is drawn through a
// perspective warp. Rarer cards get more foil: a glare for all, holo bands from RARE, sparkles from EPIC, gold
// rays from LEGENDARY, and a full prism on SECRET; it all moves with the tilt.
void utExFlip(int dir) { if (utExOnF && !utEx.closing) utEx.baseT += dir > 0 ? -PI : PI; }
// clip a convex polygon to a rectangle (Sutherland-Hodgman) and fill it
static void fillClip(std::vector<std::pair<double, double>> P, double x0, double y0, double x1, double y1) {
  for (int e = 0; e < 4 && !P.empty(); e++) { std::vector<std::pair<double, double>> O;
    auto in = [&](const std::pair<double, double> &q) { return e == 0 ? q.first >= x0 : e == 1 ? q.first <= x1 : e == 2 ? q.second >= y0 : q.second <= y1; };
    auto cut = [&](const std::pair<double, double> &a, const std::pair<double, double> &b) { double t = e < 2 ? ((e == 0 ? x0 : x1) - a.first) / (b.first - a.first) : ((e == 2 ? y0 : y1) - a.second) / (b.second - a.second); return std::make_pair(a.first + (b.first - a.first) * t, a.second + (b.second - a.second) * t); };
    for (size_t i = 0; i < P.size(); i++) { auto &a = P[i], &b = P[(i + 1) % P.size()]; bool ia = in(a), ib = in(b); if (ia) O.push_back(a); if (ia != ib) O.push_back(cut(a, b)); }
    P = O; }
  if (P.size() < 3) return; ctx.beginPath(); ctx.moveTo(P[0].first, P[0].second); for (size_t i = 1; i < P.size(); i++) ctx.lineTo(P[i].first, P[i].second); ctx.closePath(); ctx.fillPath();
}
static void utFoil(int r, double w, double h, double ya, double pb, double t, unsigned vs = 0) {
  double m = w * .03, x0 = m, y0 = m, x1 = w - m, y1 = h - m, tilt = std::min(1.0, std::sqrt(ya * ya + pb * pb) / .5);
  double vph = (vs % 97) / 97.0, vsl = .45 + .35 * ((vs >> 8) % 13) / 13.0;   // this copy's holo: where its bands sit, how steep they run
  auto band = [&](double c, double bw, double slope, Col col, double a) { if (a <= .003) return; ctx.alpha(a); ctx.fill(col);   // a diagonal stripe crossing the card at x = c (mid-height)
    fillClip({{c - bw / 2 - slope * h / 2, 0}, {c + bw / 2 - slope * h / 2, 0}, {c + bw / 2 + slope * h / 2, h}, {c - bw / 2 + slope * h / 2, h}}, x0, y0, x1, y1); };
  // the glare: where the light hits, moving across as you tilt
  double gx = w * (.5 - ya * 1.6) + pb * w * .8;
  for (int k = 0; k < 3; k++) band(gx, w * (.5 - k * .15), vsl, rgba(255, 255, 255, 1), .035 + .05 * tilt + (r >= 4 ? .03 : 0));
  if (r >= 3) { int nb = r == 6 ? 14 : 8; double sp = w * (r == 6 ? .16 : .22), off = std::fmod(ya * w * 2.2 + pb * w * 1.4 + t * (r == 6 ? w * .05 : 0) + vph * sp * 6, sp * 6); if (off < 0) off += sp * 6;
    for (int i = -4; i < nb; i++) band(i * sp + off - sp * 2, sp * .55, -vsl - .1, hex(RAINBOW[((i % 6) + 6) % 6]), (r == 6 ? .13 : r == 5 ? .09 : .07) + (r == 6 ? .2 : .14) * tilt); }
  if (r >= 5) { double cx = w / 2, cy = -h * .1; for (int i = 0; i < 14; i++) { double a = PI / 2 + (i - 6.5) * .11 + ya * .6, len = h * 1.3; ctx.alpha((.04 + .1 * tilt) * (i % 2 ? .6 : 1)); ctx.fill(r == 6 ? hex(RAINBOW[i % 6]) : hex("#ffd56a"));
      fillClip({{cx, cy}, {cx + std::cos(a - .035) * len, cy + std::sin(a - .035) * len}, {cx + std::cos(a + .035) * len, cy + std::sin(a + .035) * len}}, x0, y0, x1, y1); } }
  if (r >= 4) { int ns = r == 6 ? 26 : r == 5 ? 18 : 11;
    double sm = w * .045;   // (a sparkle's arms reach out: keep the whole star on the card)
    for (int i = 0; i < ns; i++) { int j = i + (int)(vs % 23); double sx = x0 + sm + (x1 - x0 - 2 * sm) * (((j * 37) % 29) / 29.0), sy = y0 + sm + (y1 - y0 - 2 * sm) * (((j * 61) % 31) / 31.0), tw = std::sin(ya * 11 + pb * 9 + i * 1.7 + t * 2);
      if (tw <= .2) continue; ctx.alpha((tw - .2) * (.5 + .5 * tilt)); sparkle(sx, sy, w * (.007 + .006 * tw), r == 5 ? rgba(255, 235, 170, 1) : rgba(255, 255, 255, 1)); } }
  ctx.alpha(1);
}
bool utExFull() { if (!utExOnF || !UT || utEx.closing) return false; return (now() - utEx.t0) / 1000 / UT_EXT >= 1; }
void drawUTEx() {
  if (!utExOnF || !UT) return; UTX &X = *UT; UEx &E = utEx;
  double k = clamp((now() - E.t0) / 1000 / UT_EXT, 0, 1); if (E.closing) k = 1 - k;
  if (E.closing && k <= 0) { mFocus = E.focus; utExOnF = false; return; }
  double e = k < .5 ? 2 * k * k : 1 - std::pow(-2 * k + 2, 2) / 2; RectW T = utExRect();
  btns.clear();
  ctx.fill(rgba(2, 6, 23, (float)(.9 * e))); ctx.fillRect(0, 0, W, H);
  ctx.fill(rgba(2, 6, 23, (float)(.97 * e))); ctx.fillRect(0, 0, W, safeTop + .11 * U);   // a solid strip up top: the screen behind has a header rule that showed through, across the OPTIONS button
  double w = E.fw + (T.w - E.fw) * e, x = E.fx + (T.x - E.fx) * e, y = E.fy + (T.y - E.fy) * e, h = T.w * 1.4, cx = T.x + T.w / 2, cy = T.y + h / 2;
  if (e < 1) {   // growing out of the list (the front, flat)
    ctx.save(); ctx.translate(x, y); double k2 = w / T.w; ctx.scale(k2, k2); { UCard c2 = E.c; if (!c2.u) c2.u = E.u; utCardFace(c2, T.w); } ctx.restore();
    pushBtn("ue:close", 0, 0, W, H, "BACK", true); return; }
  // input: the right stick tilts; held hard left / right it flips; a drag tilts, a tap or swipe flips
  double tn = now(), dt = E.lt > 0 ? clamp((tn - E.lt) / 1000, 0, .1) : 0; E.lt = tn;
  auto ax = [](int v) { double a = (v - 128) / 127.0; return std::fabs(a) < .16 ? 0.0 : clamp((a - (a > 0 ? .16 : -.16)) / .84, -1, 1); };
  double sx = ax(g_pad.rx), sy = ax(g_pad.ry), tY = -sx * .6, tP = sy * .42;
  if (std::fabs(sx) > .85) { E.hold += dt; if (E.hold > .3 && !E.latch) { utExFlip(sx > 0 ? 1 : -1); E.latch = true; } } else if (std::fabs(sx) < .5) { E.hold = 0; E.latch = false; }
  bool onCard = false; float txp = 0, typ = 0; if (g_touch.n > 0) { txp = g_touch.p[0].x; typ = g_touch.p[0].y; onCard = txp >= T.x && txp <= T.x + T.w && typ >= T.y && typ <= T.y + h; }
  if (g_touch.n > 0 && (E.drag || onCard)) { if (!E.drag) { E.drag = true; E.dx0 = txp; E.dy0 = typ; } E.dlx = txp; E.dly = typ; tY = -clamp((txp - E.dx0) / (T.w * .8), -1, 1) * .55; tP = clamp((typ - E.dy0) / (h * .6), -1, 1) * .38; }
  else if (E.drag) { E.drag = false; double ddx = E.dlx - E.dx0, ddy = E.dly - E.dy0; if (std::fabs(ddx) > T.w * .45) utExFlip(ddx > 0 ? 1 : -1); else if (hyp(ddx, ddy) < .03 * U && E.u && utCard(E.u)) uiTap("ue:opt"); }   // swipe: flip; tap: the options
  double ks = 1 - std::exp(-dt * 10), kb = 1 - std::exp(-dt * 7.5);
  E.yaw += (tY - E.yaw) * ks; E.pitch += (tP - E.pitch) * ks; E.base += (E.baseT - E.base) * kb; if (std::fabs(E.baseT - E.base) < .002) E.base = E.baseT;
  if (std::fabs(E.baseT) > 40) { double wrap = std::round(E.baseT / (2 * PI)) * 2 * PI; E.baseT -= wrap; E.base -= wrap; }
  double A = E.base + E.yaw, ca = std::cos(A); bool front = ca >= 0; double ya = front ? std::atan2(std::sin(A), ca) : std::atan2(std::sin(A - PI), std::cos(A - PI)), pb = E.pitch;
  const double D = h * 1.5, th = T.w * .025;
  // the shadow on the table
  ctx.alpha(.35); ctx.fill(rgba(0, 0, 0, 1)); ctx.oval(cx, T.y + h + .02 * U, T.w * .5 * std::max(.15, std::fabs(ca)), .018 * U); ctx.alpha(1);
  auto warpAt = [&](double z) { const float fcx = (float)cx, fcy = (float)cy; const double cy_ = std::cos(ya), sy_ = std::sin(ya), cp = std::cos(pb), sp = std::sin(pb);
    ctx.setWarp([=](float &px, float &py) { double u = px - fcx, v = py - fcy, X1 = u * cy_ + z * sy_, Z1 = -u * sy_ + z * cy_, Y2 = v * cp - Z1 * sp, Z2 = v * sp + Z1 * cp, f = D / std::max(D * .2, D + Z2); px = (float)(fcx + X1 * f); py = (float)(fcy + Y2 * f); }); };
  // the slab's edge (behind the face), then the face, then the foil
  const RarDef &R = RAR[E.c.r];
  warpAt(th); ctx.fill(shade(hex(R.d), -.35)); ctx.rr(T.x, T.y, T.w, h, T.w * .06); ctx.fillPath();
  warpAt(th * .5); ctx.fill(shade(hex(R.c), -.2)); ctx.rr(T.x, T.y, T.w, h, T.w * .06); ctx.fillPath();
  warpAt(0); ctx.save(); ctx.translate(T.x, std::round(T.y)); UCard cc = E.c; double tw = T.w;
  if (!cc.u) cc.u = E.u; unsigned cvs = cc.u ? ((unsigned)cc.u * 2654435761u) ^ 0x9e3779b9u : 0;
  if (front) { utCardFace(cc, tw); utFoil(cc.r, tw, tw * 1.4, ya, pb, tn / 1000, cvs); }
  else { cached(Key("utx") << E.c.p << E.c.r << (int)T.w << utBoostSum(E.c.p), [&] { utExBack(cc, tw); }); utFoil(std::min(cc.r, 2), tw, tw * 1.4, ya, pb, tn / 1000, cvs); }
  ctx.restore(); ctx.clearWarp();
    int ri = -1; for (int i = 0; i < (int)X.ro.size(); i++) if (X.ro[i] == E.u) ri = i; int own = 0; for (auto &q : X.cards) if (q.p == E.c.p) own++;
    double hx = T.x + T.w + .03 * U; TXR = W - 6;
    double y0 = H * .31;
    { auto pk = pkCard(E.c); double py = safeTop + .185 * U, pw = W - hx - .03 * U; int nl = pk.size() >= 3 ? 1 : 2;   // his perks, spelled out
      for (size_t i = 0; i < pk.size() && i < 3; i++) { const PerkDef &q = PERKS[pk[i].id]; int t = std::max(1, std::min(3, pk[i].t));
        pkBadge(pk[i].id, t, hx + .016 * U, py + .012 * U, .013 * U);
        txFit(std::string(q.n) + "  (" + TIERN[t] + ")", hx + .04 * U, py + .008 * U, .019, pw - .04 * U, hex(q.col), AL_LEFT);
        txWrap(std::string(q.d) + " (" + q.td[t - 1] + ")", hx + .04 * U, py + (.03 + .0095 * (nl - 1)) * U, .0145, pw - .04 * U, hex("#cbd5e1"), AL_LEFT, 700, nl);
        py += (.034 + .019 * nl) * U; } if (!pk.empty()) y0 = std::max(y0, py + .02 * U); }
    { const UBase &B = utBase(E.c.p); if (!B.g) { Size Z = skSize(&B.q); tx(fmtHt(Z.ht) + "  " + istr(Z.wt) + " LBS", hx, y0, .022, "#cbd5e1", AL_LEFT); } tx("SALARY: " + fmtM(utSal(E.c)), hx, y0 + .045 * U, .022, "#86efac", AL_LEFT); }
    tx(ri >= 0 ? "IN YOUR LINEUP: " + utSlotName(ri) : std::string("NOT IN YOUR LINEUP"), hx, y0 + .09 * U, .022, ri >= 0 ? "#7CFC9A" : "#cbd5e1", AL_LEFT);
    tx("COPIES OWNED: " + istr(own), hx, std::min(y0 + .135 * U, H * .53 - .02 * U), .022, "#cbd5e1", AL_LEFT);
    TXR = 1e4;
    { auto it = X.cs.find(E.c.p); const UCStat *q = it == X.cs.end() ? nullptr : &it->second; bool g = UTM(E.c.p) && UTM(E.c.p)->pos == 'G'; double bw = std::min(W - hx - .03 * U, .62 * U), by = H * .6, bh = H * .3;
      ctx.fill(rgba(15, 23, 42, .92)); ctx.rr(hx, by, bw, bh, .015 * U); ctx.fillPath(); ctx.fill("#fbbf24"); ctx.rr(hx, by, bw, .006 * U, .003 * U); ctx.fillPath();
      TXR = hx + bw - .02 * U; tx("WITH YOUR TEAM", hx + .02 * U, by + .04 * U, .02, "#fbbf24", AL_LEFT);
      if (!q) tx("No games yet - his line starts the first time he dresses for you.", hx + .02 * U, by + bh * .5, .018, "#94a3b8", AL_LEFT);
      else { std::vector<std::pair<std::string, std::string>> cells;
        if (g) cells = {{"GP", istr(q->gp)}, {"W-L", istr(q->w) + "-" + istr(q->l)}, {"SV%", q->sa ? svp3(q->sv, q->sa) : "-"}, {"GAA", q->gp ? fixed((double)q->ga / q->gp, 2) : "-"}, {"SAVES", istr(q->sv)}, {"SO", istr(q->so)}};
        else cells = {{"GP", istr(q->gp)}, {"G", istr(q->g)}, {"A", istr(q->a)}, {"PTS", istr(q->g + q->a)}, {"+/-", (q->pm > 0 ? "+" : "") + istr(q->pm)}, {"P/GP", q->gp ? fixed((double)(q->g + q->a) / q->gp, 2) : "-"}};
        for (size_t i = 0; i < cells.size(); i++) { double cx = hx + .02 * U + (i % 3) * (bw - .04 * U) / 3, cy = by + bh * (i < 3 ? .42 : .78);
          tx(cells[i].second, cx, cy, .034, i == 4 && !g ? (q->pm > 0 ? "#4ade80" : q->pm < 0 ? "#f87171" : "#fff") : "#fff", AL_LEFT); tx(cells[i].first, cx, cy - .03 * U, .016, "#94a3b8", AL_LEFT); } }
      TXR = 1e4; }
  { double hx = T.x + T.w + .03 * U; TXR = W - 6;
    tx(IS_VITA ? "R-STICK: TILT   HOLD R-STICK LEFT / RIGHT: FLIP" : "DRAG: TILT   SWIPE: FLIP", hx, H * .54, .018, "#94a3b8", AL_LEFT);
    tx(IS_VITA ? "L / R: FLIP   " + std::string(E.u && utCard(E.u) ? "TRIANGLE: OPTIONS   " : "") + "O: CLOSE" : std::string(E.u && utCard(E.u) ? "OPTIONS BELOW   " : "") + "TAP OUTSIDE: CLOSE", hx, H * .575, .018, "#64748b", AL_LEFT); TXR = 1e4;
    if (E.u && utCard(E.u)) { TXR = W - 6; tx("PRESS TRIANGLE OR TAP THE CARD TO OPEN OPTIONS", hx, safeTop + .145 * U, .0155, "#fde68a", AL_LEFT, true); TXR = 1e4; }
    if (E.u && utCard(E.u) && hx + .2 * U < W) { ui("ue:opt", hx, safeTop + .04 * U, std::min(.32 * U, W - hx - .03 * U), .07 * U, "OPTIONS", "#2563eb", true, .028); btns.back().np = true; } }
  // close by tapping anywhere off the card
  pushBtn("ue:close", 0, 0, W, T.y, "BACK", true); pushBtn("ue:close", 0, T.y + h, W, H - T.y - h, "BACK", true);   // (no pad focus: its outline was the line through the top of the screen)
  pushBtn("ue:close", 0, T.y, T.x, h, "BACK", true); pushBtn("ue:close", T.x + T.w, T.y, W - T.x - T.w, h, "BACK", true);
  mFocus = E.u && utCard(E.u) ? "ue:opt" : "";
}
static void drawUTMenu(UTX &X) {
  if (!utMenuOnF) return; UMenu &M = utMenu; UCard *c = utCard(M.u); if (!c) { utMenuOnF = false; return; }
  btns.clear();
  ctx.fill(rgba(2, 6, 23, .6)); ctx.fillRect(0, 0, W, H);
  utDrawCard(c, M.x, M.y, M.w); ctx.stroke("#fbbf24"); ctx.lineWidth(3); ctx.rr(M.x - 3, M.y - 3, M.w + 6, M.w * 1.4 + 6, M.w * .09); ctx.strokePath();
  double pw = .44 * U, bh = .066 * U, gp = .009 * U, ph = bh * 6 + gp * 5 + .11 * U;
  double px = M.x + M.w + .02 * U; if (px + pw > W - 8) px = M.x - pw - .02 * U; double py = clamp(M.y + M.w * .7 - ph / 2, safeTop + 8, H - ph - 8);
  glassTop(px, py, pw, ph, hex(RAR[c->r].c), .95);
  TXL = px; TXR = px + pw - .02 * U;
  tx(upper(UTM(c->p) ? UTM(c->p)->nm : "?"), px + .02 * U, py + .04 * U, .026, hex("#fff"), AL_LEFT, true);
  { const UBase &B = utBase(c->p); std::string z; if (!B.g) { Size Z = skSize(&B.q); z = "   |   " + fmtHt(Z.ht) + "  " + istr(Z.wt) + " LBS"; }
    tx(std::string(RAR[c->r].n) + "   |   OVR " + istr(utOv(*c)) + "   |   " + utRat(*c).ar + z, px + .02 * U, py + .077 * U, .018, "#94a3b8", AL_LEFT); }
  TXL = 0; TXR = 1e4;
  int ri = -1; for (int i = 0; i < (int)X.ro.size(); i++) if (X.ro[i] == M.u) ri = i; bool here = ri == utSel; std::string sl = utSlotName(utSel); double by = py + .105 * U;
  if (M.slot) ui("um:swap", px + .02 * U, by, pw - .04 * U, bh, "SWAP PLAYER", "#16a34a", true, .024);
  else ui("um:add", px + .02 * U, by, pw - .04 * U, bh, here ? "ALREADY IN " + sl : ri >= 0 ? "SWAP INTO " + sl : "ADD TO LINEUP (" + sl + ")", "#16a34a", !here, .026);
  ui("um:ex", px + .02 * U, by + bh + gp, pw - .04 * U, bh, "EXAMINE", "#2563eb", true, .026);
  int nd = (int)utDupesOf(*c).size();
  ui("um:up", px + .02 * U, by + 2 * (bh + gp), pw - .04 * U, bh, c->r >= 6 ? std::string("MAX RARITY") : nd >= 3 ? std::string("UPGRADE TO ") + RAR[c->r + 1].n : "UPGRADE (" + istr(nd) + "/3 SPARES)", "#b45309", c->r < 6 && nd >= 3, .024);
  { std::string why; bool ok = utCampOk(*c, &why); ui("um:camp", px + .02 * U, by + 3 * (bh + gp), pw - .04 * U, bh, ok ? std::string("TRAINING CAMP") : why, "#0f766e", ok, .022); }
  ui("um:sell", px + .02 * U, by + 4 * (bh + gp), pw - .04 * U, bh, "QUICK SELL  (" + istr(utVal(*c)) + ")", "#b91c1c", true, .024);
  ui("um:x", px + .02 * U, by + 5 * (bh + gp), pw - .04 * U, bh, "CANCEL", "#475569", true, .026);
  bool ok = false; for (auto &b : btns) if (b.id == mFocus) ok = true; if (!ok) mFocus = M.slot ? "um:swap" : here ? "um:ex" : "um:add";
}
static void drawUTRoster(UTX &X) {
  bool lockOn = X.cup && X.cup->phase != "done";
  utHead("MY ROSTER", lockOn ? "CUP RUN ACTIVE: THAT LINEUP IS LOCKED - CHANGES HERE ONLY AFFECT PLAY GAME" : std::string(utSell ? "SELL MODE: TAP A CARD TO QUICK SELL IT" : utSwap >= 0 ? "SWAP: PICK THE REPLACEMENT ON THE RIGHT" : "PICK A SLOT FOR ITS OPTIONS") + (IS_VITA ? "   |   L / R: PAGE   TRIANGLE: EXAMINE   SQUARE: SELL" : "   |   HOLD A CARD TO FLIP IT"));
  double m = .03 * U, top = safeTop + .12 * U, bot = H - .075 * U, lab = .03 * U, rowH = (bot - top) / 3, ch = rowH - lab - .012 * U, cw = ch / 1.4, cg = .012 * U;
  // left: three lines + the goalies
  for (int i = 0; i < 11; i++) {
    bool g = i >= 9; int col = g ? 3 : i % 3, row = g ? i - 9 : i / 3; double x0 = m + col * (cw + cg) + (g ? .02 * U : 0), y0 = top + row * rowH;
    if (col == 0 && !g) tx("L" + istr(row + 1) + " LW", x0, y0 + lab * .45, .017, ACC, AL_LEFT);
    else tx(g ? (i == 9 ? "G1" : "G2") : UT_POS[col], x0, y0 + lab * .45, .017, g ? "#93c5fd" : "#cbd5e1", AL_LEFT);
    double cy = y0 + lab; UCard *c = utCard(i < (int)X.ro.size() ? X.ro[i] : 0);
    if (c) { utDrawCard(c, x0, cy, cw); tx(fmtM(utSal(*c)), x0 + cw, y0 + lab * .45, .016, "#86efac", AL_RIGHT); }
    else { ctx.stroke(rgba(148, 163, 184, .5)); ctx.lineWidth(2); ctx.rr(x0 + 2, cy + 2, cw - 4, ch - 4, cw * .07); ctx.strokePath(); tx("EMPTY", x0 + cw / 2, cy + ch / 2, .02, "#64748b", AL_CENTER); }
    if (i == utSwap) { double p = .55 + .45 * std::sin(now() / 170); ctx.alpha(.25 * p); ctx.fill("#fbbf24"); ctx.rr(x0 - 4, cy - 4, cw + 8, ch + 8, cw * .09); ctx.fillPath(); ctx.alpha(1);
      ctx.stroke("#fbbf24"); ctx.lineWidth(4); ctx.rr(x0 - 4, cy - 4, cw + 8, ch + 8, cw * .09); ctx.strokePath();
      ctx.fill("#fbbf24"); ctx.fillRect(x0, cy + ch - .034 * U, cw, .034 * U); ctx.fill("#0f172a"); ctx.font(fsz(.017) * U); ctx.textMid(); ctx.fillText(c ? "REPLACING" : "FILLING", x0 + cw / 2, cy + ch - .017 * U); }
    else if (i == utSel) { ctx.stroke("#fbbf24"); ctx.lineWidth(3); ctx.rr(x0 - 3, cy - 3, cw + 6, ch + 6, cw * .09); ctx.strokePath(); }
    pushBtn("ur:" + istr(i), x0, cy, cw, ch, "SLOT");
  }
  { double x0 = m + 3 * (cw + cg) + .02 * U, y0 = top + 2 * rowH + lab; glass(x0, y0, cw, ch, .80);
    TXL = x0; TXR = x0 + cw; tx("TEAM", x0 + cw / 2, y0 + ch * .2, .02, "#94a3b8", AL_CENTER); tx("OVR", x0 + cw / 2, y0 + ch * .32, .02, "#94a3b8", AL_CENTER);
    tx(istr(utTeamOv(X)), x0 + cw / 2, y0 + ch * .5, .06, hex("#fff"), AL_CENTER, true);
    double pay = utPay(X), cap = utCapCheck(X); tx("PAYROLL", x0 + cw / 2, y0 + ch * .7, .016, "#94a3b8", AL_CENTER); tx(fmtM(pay) + " / " + fmtM(cap), x0 + cw / 2, y0 + ch * .8, .018, pay > cap + 1e-6 ? "#f87171" : "#7CFC9A", AL_CENTER);
    tx(istr(X.cards.size()) + " CARDS", x0 + cw / 2, y0 + ch * .9, .015, "#64748b", AL_CENTER); TXL = 0; TXR = 1e4; }
  // right: the cards that fit the slot
  double rx = m + 4 * (cw + cg) + .05 * U, rw = W - rx - m; auto L = utList(); const int cols = 4; double lcw = std::min((rw - (cols - 1) * .015 * U) / cols, (bot - top - .2 * U) / 2 / 1.4 - .02 * U), lch = lcw * 1.4; int per = cols * 2;
  int pages = std::max(1, (int)((L.size() + per - 1) / per)); utPage = std::min(utPage, pages - 1);
  std::string pos = utSel >= 9 ? (utSel == 9 ? "G1" : "G2") : "LINE " + istr(utSel / 3 + 1) + " " + UT_POS[utSel % 3];
  TXL = rx; TXR = rx + rw; tx(std::string(utSell ? "SELL FROM " : "CHOOSE FOR ") + pos + "   (" + istr(L.size()) + (utSel >= 9 ? " GOALIES)" : " SKATERS)"), rx, top + .012 * U, .022, "#fff", AL_LEFT); TXL = 0; TXR = 1e4;
  double ly0 = top + .04 * U, lg = (rw - cols * lcw) / (cols - 1);
  for (int k = 0; k < per && utPage * per + k < (int)L.size(); k++) {
    UCard *c = L[utPage * per + k]; double x0 = rx + (k % cols) * (lcw + lg), y0 = ly0 + (k / cols) * (lch + .04 * U); int ri = -1; for (int i = 0; i < (int)X.ro.size(); i++) if (X.ro[i] == c->u) ri = i;
    utDrawCard(c, x0, y0, lcw);
    auto tag = [&](const char *bg, const char *fg, const std::string &t) { ctx.fill(bg); ctx.fillRect(x0, y0 + lch + .004 * U, lcw, .028 * U); ctx.fill(fg); ctx.font(fsz(.017) * U); ctx.textMid(); ctx.fitPx(t, fsz(.017) * U, lcw - 4); ctx.fillText(t, x0 + lcw / 2, y0 + lch + .019 * U); };
    if (utOnCamp(c->u)) tag("#0f766e", "#ccfbf1", "AT CAMP - " + istr(X.campLeft) + " GP");
    else if (ri >= 0) tag(ri == utSel ? "#fbbf24" : "#2563eb", ri == utSel ? "#0f172a" : "#fff", "IN " + utSlotName(ri));
    else if (!utSell) tag("#14532d", "#bbf7d0", "SALARY " + fmtM(utSal(*c)));
    else tag("#b91c1c", "#fff", "SELL " + istr(utVal(*c)));
    pushBtn("uc:" + istr(c->u), x0, y0, lcw, lch, "CARD");
  }
  if (L.empty()) tx("NO CARDS FOR THIS SLOT YET", rx + rw / 2, ly0 + lch, .024, "#94a3b8", AL_CENTER);
  double py = ly0 + 2 * (lch + .04 * U) + .005 * U, pbw = .15 * U, pbh = .06 * U;
  ui("ut:prev", rx, py, pbw, pbh, "PREV", "#475569", utPage > 0, .026);
  tx("PAGE " + istr(utPage + 1) + " / " + istr(pages), rx + rw / 2, py + pbh / 2, .022, "#cbd5e1", AL_CENTER);
  ui("ut:next", rx + rw - pbw, py, pbw, pbh, "NEXT", "#475569", utPage < pages - 1, .026);
  double ay = py + pbh + .018 * U, abw = (rw - .03 * U) / 4, abh = std::min(.07 * U, bot + .06 * U - ay);
  ui("ut:auto", rx, ay, abw, abh, "AUTO BEST", "#16a34a", true, .024);
  ui("ut:sellm", rx + (abw + .01 * U), ay, abw, abh, utSell ? "SELL: ON" : "SELL: OFF", utSell ? "#dc2626" : "#334155", true, .024);
  ui("ut:dupes", rx + 2 * (abw + .01 * U), ay, abw, abh, "SELL DUPLICATES", "#b45309", true, .024);
  ui("ut:hub", rx + 3 * (abw + .01 * U), ay, abw, abh, utSwap >= 0 ? "CANCEL" : "BACK", "#475569", true, .024);
  if (utSwapFocus) { utSwapFocus = false; for (auto &b : btns) if (b.id.rfind("uc:", 0) == 0) { mFocus = b.id; break; } }
  drawUTMenu(X);
}

// ---------------------------------------------------------------- the screens
void drawUT() {
  UCR.clear();
  double m = .035 * U;
  if (screen == "utslots") {
    double w = std::min(W - 24.0, 1.7 * U), x = (W - w) / 2, y = safeTop + .02 * U, rh = .17 * U;
    tx("ULTIMATE FRANCHISE", W / 2, y + .05 * U, .075, hex("#fff"), AL_CENTER, true); tx("Choose a save file   (SQUARE: delete)", W / 2, y + .12 * U, .034, "#cbd5e1", AL_CENTER, 700);
    for (int i = 0; i < 3; i++) {
      double ry = y + .17 * U + i * (rh + .012 * U); UTX *d = utSlots[i].get();
      glass(x, ry, w, rh, .62);
      if (d) {
        accentBar(x, ry, rh, hex(UT_COLS[d->col % 12][0]));
        TXR = x + w - .27 * U;
        tx(d->nm, x + .035 * U, ry + rh * .28, .045, "#ffd54a", AL_LEFT);
        tx("TEAM OVR " + istr(utTeamOv(*d)) + "   |   " + istr(d->w) + "-" + istr(d->l), x + .035 * U, ry + rh * .56, .03, "#fff", AL_LEFT);
        tx(istr(d->cards.size()) + " CARDS   |   " + fmtN(d->coins) + " COINS   |   " + istr(d->packs) + " PACKS OPENED", x + .035 * U, ry + rh * .82, .023, "#94a3b8", AL_LEFT);
        TXR = 1e4;
        pushBtn("uslot:" + istr(i), x, ry, w - .25 * U, rh);
        ui("udel:" + istr(i), x + w - .24 * U, ry + rh * .3, .22 * U, rh * .4, "DELETE", "#475569", true, .026);
      } else { tx("FILE " + istr(i + 1) + " - NEW TEAM", W / 2, ry + rh / 2, .036, "#7aa7ff", AL_CENTER); pushBtn("uslot:" + istr(i), x, ry, w, rh); }
    }
    ui("ut:quit", (W - .5 * U) / 2, y + .17 * U + 3 * (rh + .012 * U) + .02 * U, .5 * U, .08 * U, "BACK", "#475569", true, .04);
    return;
  }
  if (!UT) { screen = "utslots"; return; } UTX &X = *UT;
  if (screen == "main") {
    bool land = W > H * 1.15; const char *const *cl = UT_COLS[X.col % 12];
    utHead(upper(X.nm), "ULTIMATE FRANCHISE   |   RECORD " + istr(X.w) + "-" + istr(X.l) + "   |   " + istr(X.cards.size()) + " CARDS");
    // menu, left
    double lx = m, lw = land ? W * .33 : W - 2 * m, ih = .075 * U, ly = safeTop + .17 * U; int ni = (int)X.inv.size();
    std::pair<std::string, std::string> it[8] = {{"ut:play", "PLAY GAME"}, {"ut:cup", "ROAD TO THE CUP"}, {"ut:roster", "MY ROSTER"}, {"ut:camp", X.campLeft > 0 ? "TRAINING CAMP (" + istr(X.campLeft) + ")" : std::string("TRAINING CAMP")}, {"ut:packs", "SHOP"}, {"ut:inv", "INVENTORY" + (ni ? " (" + istr(ni) + ")" : std::string())}, {"ut:set", "SETTINGS"}, {"ut:quit", "MAIN MENU"}};
    static const char *subs[8] = {"Pick an opponent and drop the puck", "A bracket of the best teams around", "Lines, cards and who plays where", "Boost players before the season", "Packs, boosts and the market", "Unopened packs and your items", "Rules, sound and controls", ""};
    static const char *acc[8] = {"#f26b5b", "#fbbf24", "#38bdf8", "#4ade80", "#a78bfa", "#f472b6", "#94a3b8", "#475569"};
    double rh0 = std::min(ih * .95, (H - ly - .25 * U) / 8.6);
    for (int k = 0; k < 8; k++) { double hh = k == 0 ? rh0 * 1.2 : rh0; menuCard(it[k].first, it[k].second, subs[k], lx, ly, lw, hh, hex(k == 0 ? cl[0] : acc[k]), k == 0); ly += hh + rh0 * .1; }
    // team OVR plate
    double py = ly + .03 * U; glass(lx, py, lw, .12 * U, .5); gradRect(lx + 2, py + 2, lw * .6, .12 * U - 4, hex(cl[0]), .16, hex(cl[0]), 0, false); accentBar(lx, py, .12 * U, hex(cl[0]));
    tx("TEAM OVR", lx + .03 * U, py + .035 * U, .022, "#94a3b8", AL_LEFT); tx(istr(utTeamOv(X)), lx + .03 * U, py + .083 * U, .055, hex("#fff"), AL_LEFT, true);
    TXR = lx + lw - .01 * U; tx(utFull(X) ? "LINEUP READY" : "LINEUP INCOMPLETE", lx + lw * .42, py + .06 * U, .024, utFull(X) ? "#7CFC9A" : "#ff9a7a", AL_LEFT); TXR = 1e4;
    // showcase: your three best cards
    std::vector<UCard *> rc; for (int u : X.ro) { UCard *c = utCard(u); if (c) rc.push_back(c); }
    std::stable_sort(rc.begin(), rc.end(), [](UCard *a, UCard *b) { return utOv(*b) < utOv(*a); }); if (rc.size() > 3) rc.resize(3);
    double sx0 = land ? W * .4 : m, sw = W - sx0 - m, chh = std::min(H - safeTop - .3 * U, .62 * U), cw = std::min(chh / 1.4, sw / 3.4), top = safeTop + .16 * U;
    { double ph = cw * 1.4 * 1.08 + .09 * U; softGlow(sx0 + sw / 2, top + ph * .45, sw * .5, ph * .7, hex(cl[0]), .3); softGlow(sx0 + sw / 2, top + ph * .3, sw * .3, ph * .4, hex(cl[1]), .08);   // a glow in the club's colours behind the cards
      double t = now() / 1000; softGlow(sx0 + sw / 2, top - .01 * U + ph * .93, sw * .45, ph * .07, Col(255, 245, 220), .2);
      for (int i = 0; i < 18; i++) { double a = std::fmod(t * .08 + i * .137, 1.0), px = sx0 + sw * (.08 + .84 * std::fmod(i * .618, 1.0)), py = top + ph * (1 - a) * .9; ctx.alpha((float)(std::sin(a * PI) * .5)); ctx.fill(i % 3 ? "#fde68a" : "#fff"); ctx.disc(px, py, 1.5 + (i % 3)); }   // gold dust rising
      ctx.alpha(1); }
    tx("TOP OF THE LINEUP", sx0 + .02 * U, top + .02 * U, .022, ACC, AL_LEFT);
    const int order[3] = {1, 0, 2};
    for (size_t i = 0; i < rc.size(); i++) { int k = order[i]; double w2 = i == 0 ? cw * 1.08 : cw * .92, cx = sx0 + sw / 2 + (k - 1) * cw * 1.12 - w2 / 2, cy = top + .05 * U + (i == 0 ? 0 : cw * .12); utDrawCard(rc[i], cx, cy, w2); }
    double ny = top + .05 * U + cw * 1.4 * 1.08 + .035 * U;
    if (X.opp.size() > 1) { const UOpp &nx = X.opp[1]; TXR = sx0 + sw; tx("NEXT EVEN MATCH:  " + upper(nx.nm) + "  (OVR " + istr(nx.tov ? nx.tov : nx.ov) + ")", sx0 + .02 * U, ny, .022, "#cbd5e1", AL_LEFT); TXR = 1e4; }
    footHints({{"D-PAD", "MOVE"}, {"X", "SELECT"}, {"O", "MAIN MENU"}});
  } else if (screen == "utopp") {
    utHead("PICK AN OPPONENT", "YOUR TEAM OVR " + istr(utTeamOv(X)) + "   |   WIN THE REWARD, A QUARTER OF IT FOR A LOSS, +10 A GOAL");
    int n = 3; double gap = .03 * U, cw = (W - 2 * m - gap * (n - 1)) / n, chh = std::min(H - safeTop - .36 * U, .62 * U), cy = safeTop + .15 * U;
    for (int i = 0; i < (int)X.opp.size() && i < 3; i++) {
      const UOpp &o = X.opp[i]; const OppDef &D = UT_OPP[o.k]; const char *const *cl = UT_COLS[o.col % 12]; double x0 = m + i * (cw + gap);
      glass(x0, cy, cw, chh, .88);
      { Col c0 = hex(cl[0]); ctx.fill(rgba((int)c0.r, (int)c0.g, (int)c0.b, .62f)); ctx.rr(x0 + 4, cy + 4, cw - 8, chh * .36 - 4, .016 * U); ctx.fillPath();   // the club's colours, a rounded block
        gradRect(x0 + 4, cy + 4, cw - 8, chh * .2, Col(255, 255, 255), .1, Col(255, 255, 255), 0, true); ctx.fill(cl[1]); ctx.rr(x0 + cw * .3, cy + chh * .36 - 2, cw * .4, 3, 1.5); ctx.fillPath(); }
      ctx.fill(D.col); ctx.rr(x0 + cw * .06, cy + chh * .06, cw * .36, chh * .09, chh * .03); ctx.fillPath();
      drawEmblem(o.nm, x0 + cw * .8, cy + chh * .19, std::min(cw * .14, chh * .13), hex(cl[0]), hex(cl[1]));
      TXL = x0; TXR = x0 + cw * .64;
      tx(D.n, x0 + cw * .24, cy + chh * .105, .028, hex("#fff"), AL_CENTER, true);
      tx(upper(firstWords(o.nm)), x0 + cw * .07, cy + chh * .22, .026, cl[1], AL_LEFT);
      tx(upper(nickOf(o.nm)), x0 + cw * .07, cy + chh * .3, .05, hex("#fff"), AL_LEFT, true);
      TXR = x0 + cw - .02 * U;
      tx("OVR", x0 + cw / 2, cy + chh * .46, .024, "#94a3b8", AL_CENTER);
      tx(istr(o.tov ? o.tov : o.ov), x0 + cw / 2, cy + chh * .57, .085, hex("#fff"), AL_CENTER, true);
      tx("WIN  +" + istr(D.c) + " COINS", x0 + cw / 2, cy + chh * .72, .03, "#fde68a", AL_CENTER);
      tx("LOSS  +" + istr((int)jround(D.c * .25)) + "   (+10 A GOAL)", x0 + cw / 2, cy + chh * .8, .024, "#94a3b8", AL_CENTER);
      TXL = 0; TXR = 1e4;
      ui("uo:" + istr(i), x0 + cw * .08, cy + chh * .86, cw * .84, chh * .11, "PLAY", D.col, true, .034);
    }
    ui("ut:hub", (W - .5 * U) / 2, cy + chh + .03 * U, .5 * U, .075 * U, "BACK", "#475569", true, .036);
  } else if (screen == "utpacks") {
    utHead("SHOP", "PACKS GO TO YOUR INVENTORY   |   SALARY CAP " + fmtM(utCapCheck(X)) + " (PAYROLL " + fmtM(utPay(X)) + ")   |   MORE CAP SPACE BELOW");
    int n = 5; double gap = .025 * U, tw = (W - 2 * m - gap * (n - 1)) / n, ty = safeTop + .14 * U, th = H - ty - .18 * U;
    for (int i = 0; i < n; i++) {
      const PackDef &pk = UT_PACKS[i]; double x0 = m + i * (tw + gap), pw = std::min(tw * .62, th * .5 / 1.45);
      glassTop(x0, ty, tw, th, hex(pk.col), .80);
      packAt(i, x0 + (tw - pw) / 2, ty + .025 * U, pw);
      double by = ty + .025 * U + pw * 1.45 + .035 * U; TXL = x0 + .01 * U; TXR = x0 + tw - .01 * U;
      tx(std::string(pk.n) + " PACK", x0 + tw / 2, by, .032, hex("#fff"), AL_CENTER, true);
      auto od = utOddsTxt(pk); tx(od.first, x0 + tw / 2, by + .042 * U, .019, "#cbd5e1", AL_CENTER); tx(od.second, x0 + tw / 2, by + .074 * U, .019, "#94a3b8", AL_CENTER);
      if (!pk.leg) tx("NHL PLAYERS " + istr((int)jround(UT_NHLP[i] * 100 < 1 ? 1 : UT_NHLP[i] * 100)) + "%" + (i == 0 ? " (STARS RARE)" : i == 1 ? " (1 STAR MAX)" : ""), x0 + tw / 2, by + .104 * U, .018, "#fbbf24", AL_CENTER);
      TXL = 0; TXR = 1e4;
      bool can = X.coins >= pk.c; double bh = .075 * U; int own = 0; for (int q : X.inv) if (q == i) own++;
      if (own) { TXL = x0; TXR = x0 + tw; tx("IN INVENTORY: " + istr(own), x0 + tw / 2, ty + th - bh - .05 * U, .019, "#fbbf24", AL_CENTER); TXL = 0; TXR = 1e4; }
      ui("ubuy:" + istr(i), x0 + tw * .08, ty + th - bh - .02 * U, tw * .84, bh, "BUY  " + fmtN(pk.c), can ? hex(pk.col) : hex("#334155"), can, .03);
    }
    int ni = (int)X.inv.size(); double bw2 = .3 * U; int cc = utCapCost(X); utCapCheck(X);
    ui("ut:inv", W / 2 - bw2 * 1.5 - .03 * U, ty + th + .025 * U, bw2, .075 * U, "INVENTORY" + (ni ? " (" + istr(ni) + ")" : std::string()), "#16a34a", true, .03);
    ui("ut:cap", W / 2 - bw2 / 2, ty + th + .025 * U, bw2, .075 * U, "CAP +" + fmtM(UT_CAPSTEP) + "  " + fmtN(cc), X.coins >= cc ? "#0e7490" : "#334155", true, .026);
    ui("ut:hub", W / 2 + bw2 / 2 + .03 * U, ty + th + .025 * U, bw2, .075 * U, "BACK", "#475569", true, .032);
  } else if (screen == "utopen" && utOpenOn) drawUTOpen(X);
  else if (screen == "utcup") drawUTCup(X);
  else if (screen == "utinv") drawUTInv(X);
  else if (screen == "utcamp") drawUTCamp(X);
  else if (screen == "utroster") drawUTRoster(X);
  else screen = "main";
  utToast();
}

// ---------------------------------------------------------------- touch: hold a card to flip it
static struct { bool on = false; int id = 0; float x = 0, y = 0; double t0 = 0; UCR_ r{}; bool done = false; } utLP;
bool utLPDown(float x, float y, int id) {
  if (mode != "ut" || !UT || utExOnF || modal.on || trActive()) return false;
  const UCR_ *hit = nullptr; for (int i = (int)UCR.size() - 1; i >= 0; i--) { const UCR_ &r = UCR[i]; if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) { hit = &r; break; } }
  if (!hit || !utCard(hit->u)) return false;
  utLP.on = true; utLP.id = id; utLP.x = x; utLP.y = y; utLP.t0 = now(); utLP.r = *hit; utLP.done = false; return true;
}
void utLPCheck() { if (!utLP.on || utLP.done) return; if (now() - utLP.t0 >= 450) { utLP.done = true; utMenuOnF = false; utExOpen(utLP.r.u, utLP.r.x, utLP.r.y, utLP.r.w); } }
// let go before it flips: it was a tap
bool utLPUp(int id, float x, float y, bool) {
  if (!utLP.on || utLP.id != id) return false; utLP.on = false;
  if (!utLP.done && hyp(x - utLP.x, y - utLP.y) < .05 * U) { mPadUsed = false; for (auto &b : btns) if (utLP.x >= b.x && utLP.x <= b.x + b.w && utLP.y >= b.y && utLP.y <= b.y + b.h) { if (!b.dis) { std::string bid = b.id; uiTap(bid); } break; } }
  return true;
}
// L / R page the card list, SQUARE sells (or deletes a save), TRIANGLE examines
void utShoulder(int d) { if (utExOnF) { utExFlip(d); return; } if (!utMenuOnF) utPage = std::max(0, utPage + d); }
void utPadSquare(const std::string &id) {
  if (screen == "utslots") { if (id.rfind("uslot:", 0) == 0) utAskDel(atoi(id.c_str() + 6)); else if (id.rfind("udel:", 0) == 0) utAskDel(atoi(id.c_str() + 5)); }
  else if (screen == "utroster" && !utMenuOnF && !utExOnF && id.rfind("uc:", 0) == 0) utSellOne(atoi(id.c_str() + 3));
}
void utPadTriangle(const Btn &b) {
  if (utExOnF) { if (utEx.u && utCard(utEx.u)) uiTap("ue:opt"); return; }
  if (screen != "utroster" || utMenuOnF || !UT) return;
  int u = 0; if (b.id.rfind("uc:", 0) == 0) u = atoi(b.id.c_str() + 3); else if (b.id.rfind("ur:", 0) == 0) { int i = atoi(b.id.c_str() + 3); if (i >= 0 && i < (int)UT->ro.size()) u = UT->ro[i]; }
  if (u) utExOpen(u, b.x, b.y, b.w);
}
#ifdef HOST_BUILD
// tests: copies of one card side by side (each copy its own print)
void utTestSheet(const std::string &k, int r0, int r1) {
  ctx.fill("#0b1220"); ctx.fillRect(0, 0, W, H); double w = W / 6.6, gap = w * .1;
  for (int i = 0; i < 6; i++) { UCard c; c.u = 101 + i * 37; c.p = k; c.r = i < 3 ? r0 : r1; utDrawCard(&c, gap + i * (w + gap), H * .2, w); }
}
#endif

// the main menu's / hub's 3D hero: the best card on your roster
bool utHeroSpec(const UTX &X, HeroSpec &h) {
  const UCard *best = nullptr; for (int u : X.ro) { const UCard *c = utCard(u); if (c && (!best || utOv(*c) > utOv(*best))) best = c; }
  if (!best) for (auto &c : X.cards) if (!best || utOv(c) > utOv(*best)) best = &c;
  if (!best) return false; const UTPDef *P = UTM(best->p); if (!P) return false;
  auto cl = utColOf(P); h.nm = P->nm; h.j = cl.first; h.s = cl.second; h.skin = skinOf(P->nm); h.team = P->t >= 0 && !P->leg ? teamDef(P->t).ab : std::string(); h.goalie = P->pos == 'G'; h.right = skHash(P->nm) % 3 == 0; h.num = (int)(skHash(P->nm) % 98) + 1;
  h.tag = upper(utLast(P->nm)) + "  |  " + istr(utOv(*best)) + " OVR  |  " + RAR[best->r].n; return true;
}

// ---------------------------------------------------------------- the Godot app's screens (gui.h)
// the ones it draws: the save files, the hub, the opponents, the shop - not while a card's being looked at, its menu
// or a pack's opening is up (those stay the game's)
bool utGuiOwns() {
  if (utExOnF || utMenuOnF) return false;
  if (utOpenOn) return UT && screen == "utopen";   // (a pack opening: Godot's too - scripts/gui/screens/ut_open.gd)
  if (screen == "utslots") return true;
  return UT && (screen == "main" || screen == "utopp" || screen == "utpacks" || screen == "utinv" || screen == "utcamp" || screen == "utcup" || screen == "utroster"); }
static J guiCard(const UCard &c) {
  J o = J::obj(); const URat &R = utRat(c); const RarDef &rd = RAR[std::max(0, std::min(6, c.r))];
  o["u"] = c.u; o["nm"] = upper(c.p); o["last"] = upper(utLast(c.p)); o["ovr"] = utOv(c); o["g"] = R.goalie;
  o["ar"] = upper(R.goalie ? std::string("GOALIE") : R.ar); o["rar"] = rd.n; o["rc"] = rd.c; o["rd"] = rd.d;
  if (const UTPDef *P = UTM(c.p)) {   // (his portrait, for the Godot app's studio: the real model in his colours and look)
    auto cl = utColOf(P); J &q = o["port"]; q["nm"] = P->nm; q["j"] = colHex(cl.first); q["s"] = colHex(cl.second); q["k"] = colHex(skinOf(P->nm)); q["g"] = P->pos == 'G';
    q["r"] = skHash(P->nm) % 3 == 0; q["num"] = (int)(skHash(P->nm) % 98) + 1; q["tm"] = P->t >= 0 && !P->leg ? teamDef(P->t).ab : std::string(); 
    { unsigned hs = skHash(P->nm) * 7u + (unsigned)c.r * 131u + (unsigned)P->t * 17u; q["pose"] = P->pos == 'G' ? (hs % 3 == 0 ? 1 : 0) : (int)(hs % 5); }   // (a goalie in his stance, or down in the butterfly)
    q["turn"] = .32; }
  return o; }
void utGui(J &o) {
  if (UT) o["coins"] = fmtN(UT->coins);
  if (!utMsg.s.empty() && (now() - utMsg.t) / 1000 < 2.6) { o["toast"] = utMsg.s; o["toastT"] = utMsg.t; }
  if (screen == "utslots") {
    J &S = o["slots"]; S = J::arr();
    for (int i = 0; i < 3; i++) { UTX *d = utSlots[i].get(); J s = J::obj(); s["i"] = i; s["on"] = d != nullptr;
      if (d) { const char *const *cl = UT_COLS[d->col % 12]; s["nm"] = upper(d->nm); s["c0"] = cl[0]; s["c1"] = cl[1]; s["ovr"] = utTeamOv(*d);
        s["rec"] = istr(d->w) + "-" + istr(d->l); s["cards"] = (int)d->cards.size(); s["coins"] = fmtN(d->coins); s["packs"] = d->packs; }
      S.push(s); }
    return; }
  UTX &X = *UT; const char *const *cl = UT_COLS[X.col % 12];
  o["nm"] = upper(X.nm); o["c0"] = cl[0]; o["c1"] = cl[1]; o["ovr"] = utTeamOv(X); o["rec"] = istr(X.w) + "-" + istr(X.l); o["ncards"] = (int)X.cards.size();
  if (screen == "utroster") {   // the roster: three lines and the goalies at the left, the cards that fit the picked slot at the right
    bool lockOn = X.cup && X.cup->phase != "done";
    o["sub"] = lockOn ? "CUP RUN ACTIVE: THAT LINEUP IS LOCKED - CHANGES HERE ONLY AFFECT PLAY GAME" : std::string(utSell ? "SELL MODE: PICK A CARD TO QUICK SELL IT" : utSwap >= 0 ? "SWAP: PICK THE REPLACEMENT ON THE RIGHT" : "PICK A SLOT FOR ITS OPTIONS");
    J &S = o["slots"]; S = J::arr();
    for (int i = 0; i < 11; i++) { bool g = i >= 9; int col = g ? 3 : i % 3; J e = J::obj(); e["id"] = "ur:" + istr(i);
      e["lab"] = col == 0 && !g ? "L" + istr(i / 3 + 1) + " LW" : g ? std::string(i == 9 ? "G1" : "G2") : std::string(UT_POS[col]);
      UCard *c = utCard(i < (int)X.ro.size() ? X.ro[i] : 0); if (c) { e["card"] = guiCard(*c); e["sal"] = fmtM(utSal(*c)); }
      if (i == utSwap) e["swap"] = c ? "REPLACING" : "FILLING"; else if (i == utSel) e["sel"] = true; S.push(e); }
    o["tovr"] = utTeamOv(X); { double pay = utPay(X), cap = utCapCheck(X); o["pay"] = fmtM(pay) + " / " + fmtM(cap); o["over"] = pay > cap + 1e-6; }
    auto L = utList(); const int per = 8; int pages = std::max(1, (int)((L.size() + per - 1) / per)); utPage = std::min(utPage, pages - 1);
    std::string pos = utSel >= 9 ? (utSel == 9 ? "G1" : "G2") : "LINE " + istr(utSel / 3 + 1) + " " + UT_POS[utSel % 3];
    o["ltitle"] = std::string(utSell ? "SELL FROM " : "CHOOSE FOR ") + pos + "   (" + istr(L.size()) + (utSel >= 9 ? " GOALIES)" : " SKATERS)"); o["page"] = utPage + 1; o["pages"] = pages;
    J &Ls = o["list"]; Ls = J::arr();
    for (int k = 0; k < per && utPage * per + k < (int)L.size(); k++) { UCard *c = L[utPage * per + k]; int ri = -1; for (int i = 0; i < (int)X.ro.size(); i++) if (X.ro[i] == c->u) ri = i;
      J e = J::obj(); e["id"] = "uc:" + istr(c->u); e["card"] = guiCard(*c);
      if (utOnCamp(c->u)) { e["tb"] = "#0f766e"; e["tf"] = "#ccfbf1"; e["tt"] = "AT CAMP - " + istr(X.campLeft) + " GP"; }
      else if (ri >= 0) { e["tb"] = ri == utSel ? "#fbbf24" : "#2563eb"; e["tf"] = ri == utSel ? "#0f172a" : "#fff"; e["tt"] = "IN " + utSlotName(ri); }
      else if (!utSell) { e["tb"] = "#14532d"; e["tf"] = "#bbf7d0"; e["tt"] = "SALARY " + fmtM(utSal(*c)); }
      else { e["tb"] = "#b91c1c"; e["tf"] = "#fff"; e["tt"] = "SELL " + istr(utVal(*c)); }
      Ls.push(e); }
    o["sell"] = utSell; o["swapping"] = utSwap >= 0;
  } else if (screen == "utopen" && utOpenOn) {   // a pack opening: the pack, its cards (new or not), what opening another costs; the clock (live: no rebuild)
    UOpen &O = utOpen; const PackDef &pk = UT_PACKS[O.t]; int n = (int)O.cards.size();
    const double last = 2.4 + n * .5; double t = (now() - O.t0) / 1000;   // (drawUTOpen's timings: the shake, the tear, the burst, out, a flip each)
    if (O.all && !O.done) { O.t0 = now() - (last + .05) * 1000; O.done = true; t = (now() - O.t0) / 1000; }
    if (t >= last) O.done = true;
    J &p = o["pack"]; p["n"] = std::string(pk.n) + " PACK"; p["c"] = pk.col; p["lvl"] = packLvl(O.t);
    J &C = o["cards"]; C = J::arr(); int best = 0;
    for (auto &q : O.cards) { J e = guiCard(q.c); e["new"] = q.isNew; C.push(e); best = std::max(best, q.c.r); }
    o["best"] = best; o["bestc"] = RAR[best].c;
    int left = 0; for (int q : X.inv) if (q == O.t) left++; bool can = O.free ? left > 0 : X.coins >= pk.c;
    o["again"] = O.free ? (can ? "OPEN NEXT (" + istr(left) + " LEFT)" : std::string("NO MORE PACKS")) : can ? "OPEN ANOTHER (" + istr(pk.c) + ")" : std::string("NOT ENOUGH COINS"); o["can"] = can;
    J &L = o["live"]; L["t"] = t; L["last"] = last;
  } else if (screen == "main") {
    int ni = (int)X.inv.size();
    struct It { const char *id, *t, *s, *acc; } it[8] = {{"ut:play", "PLAY GAME", "Pick an opponent and drop the puck", ""}, {"ut:cup", "ROAD TO THE CUP", "A bracket of the best teams around", "#fbbf24"},
      {"ut:roster", "MY ROSTER", "Lines, cards and who plays where", "#38bdf8"}, {"ut:camp", "TRAINING CAMP", "Boost players before the season", "#4ade80"},
      {"ut:packs", "SHOP", "Packs, boosts and the market", "#a78bfa"}, {"ut:inv", "INVENTORY", "Unopened packs and your items", "#f472b6"},
      {"ut:set", "SETTINGS", "Rules, sound and controls", "#94a3b8"}, {"ut:quit", "MAIN MENU", "", "#475569"}};
    J &I = o["items"]; I = J::arr();
    for (int k = 0; k < 8; k++) { J e = J::obj(); e["id"] = it[k].id; e["t"] = it[k].t; e["s"] = it[k].s; e["acc"] = k == 0 ? cl[0] : it[k].acc;
      if (k == 3 && X.campLeft > 0) e["badge"] = istr(X.campLeft) + (X.campLeft == 1 ? " GAME LEFT" : " GAMES LEFT");
      if (k == 5 && ni) e["badge"] = istr(ni);
      I.push(e); }
    o["ready"] = utFull(X);
    std::vector<UCard *> rc; for (int u : X.ro) { UCard *c = utCard(u); if (c) rc.push_back(c); }
    std::stable_sort(rc.begin(), rc.end(), [](UCard *a, UCard *b) { return utOv(*b) < utOv(*a); }); if (rc.size() > 3) rc.resize(3);
    J &B = o["best"]; B = J::arr(); for (UCard *c : rc) B.push(guiCard(*c));
    if (X.opp.size() > 1) { const UOpp &nx = X.opp[1]; o["next"] = upper(nx.nm) + "  (OVR " + istr(nx.tov ? nx.tov : nx.ov) + ")"; }
  } else if (screen == "utopp") {
    J &P = o["opp"]; P = J::arr();
    for (int i = 0; i < (int)X.opp.size() && i < 3; i++) { const UOpp &q = X.opp[i]; const OppDef &D = UT_OPP[q.k]; const char *const *oc = UT_COLS[q.col % 12];
      J e = J::obj(); e["id"] = "uo:" + istr(i); e["diff"] = D.n; e["dc"] = D.col; e["city"] = upper(firstWords(q.nm)); e["nick"] = upper(nickOf(q.nm)); e["full"] = q.nm;
      e["ovr"] = q.tov ? q.tov : q.ov; e["win"] = D.c; e["loss"] = (int)jround(D.c * .25); e["c0"] = oc[0]; e["c1"] = oc[1]; P.push(e); }
  } else if (screen == "utpacks") {
    J &P = o["packs"]; P = J::arr();
    for (int i = 0; i < 5; i++) { const PackDef &pk = UT_PACKS[i]; J e = J::obj(); auto od = utOddsTxt(pk); int own = 0; for (int q : X.inv) if (q == i) own++;
      e["id"] = "ubuy:" + istr(i); e["n"] = pk.n; e["price"] = fmtN(pk.c); e["col"] = pk.col; e["can"] = X.coins >= pk.c; e["k"] = pk.k; e["odds1"] = od.first; e["odds2"] = od.second; e["own"] = own;
      if (!pk.leg) e["nhl"] = "NHL PLAYERS " + istr((int)jround(UT_NHLP[i] * 100 < 1 ? 1 : UT_NHLP[i] * 100)) + "%" + (i == 0 ? " (STARS RARE)" : i == 1 ? " (1 STAR MAX)" : "");
      P.push(e); }
    int cc = utCapCost(X); o["cap"] = fmtM(utCapCheck(X)); o["pay"] = fmtM(utPay(X)); o["capStep"] = fmtM(UT_CAPSTEP); o["capCost"] = fmtN(cc); o["capCan"] = X.coins >= cc; o["ninv"] = (int)X.inv.size();
  } else if (screen == "utinv") {
    std::map<int, int> cnt; for (int t : X.inv) cnt[t]++;
    J &P = o["packs"]; P = J::arr();
    for (auto &e : cnt) { const PackDef &pk = UT_PACKS[e.first]; J q = J::obj(); q["id"] = "inv:" + istr(e.first); q["n"] = pk.n; q["col"] = pk.col; q["k"] = pk.k; q["own"] = e.second; P.push(q); }
  } else if (screen == "utcamp") {
    if (X.campLeft > 0) utCampSel = X.campU;
    UCard *c = utCard(utCampSel); const UTPDef *P = c ? UTM(c->p) : nullptr;
    if (c && P) {
      o["card"] = guiCard(*c); bool G = P->pos == 'G'; const CampGrp *gr = G ? UT_CGK : UT_CSK; int ng = G ? 3 : 4, amt = utCampAmt(c->r); const URat &R = utRat(*c);
      std::string why; bool ok = utCampOk(*c, &why); o["ok"] = ok; o["why"] = why; o["amt"] = amt; o["rar"] = RAR[c->r].n; o["pnm"] = upper(P->nm);
      if (X.campLeft > 0) { o["at"] = std::string(gr[std::max(0, std::min(X.campG, ng - 1))].n) + " +" + istr(utCampAmt(X.campR)); o["left"] = X.campLeft; o["atG"] = X.campG; }
      std::string tr; auto it = X.tm.find(c->p); for (int r = 0; r < 7; r++) if (it != X.tm.end() && (it->second >> r & 1)) tr += (tr.empty() ? "" : ", ") + std::string(RAR[r].n);
      o["trained"] = tr.empty() ? std::string("NOTHING YET") : tr;
      J &Gs = o["groups"]; Gs = J::arr();
      for (int g = 0; g < ng; g++) { int now2 = 0, nn = 0;
        for (int k = 0; k < gr[g].nk; k++) { int v = R.get(gr[g].k[k]); if (std::string(gr[g].k[k]).rfind("bh", 0) == 0) continue; now2 += v; nn++; }
        int av = nn ? (int)jround((double)now2 / nn) : 0; J q = J::obj(); q["id"] = "ucg:" + istr(g); q["n"] = gr[g].n; q["now"] = av; q["to"] = std::min(99, av + amt); Gs.push(q); }
    }
  } else if (screen == "utcup") {
    o["full"] = utFull(X);
    if (X.cup) { Cup &C2 = *X.cup; const CupTeam &me = C2.T[0];
      o["phase"] = C2.phase; o["g"] = std::min(C2.g + 1, CUP_N); o["n"] = CUP_N; o["rec"] = istr(me.w) + "-" + istr(me.l); o["rd"] = CUP_RN[std::min(C2.rd, 2)];
      auto team = [&](int ti) { const CupTeam &t = C2.T[ti]; J q = J::obj(); q["nm"] = upper(t.nm); q["c0"] = UT_COLS[t.col % 12][0]; q["me"] = t.me; q["rec"] = istr(t.w) + "-" + istr(t.l); q["pts"] = cupPts(t); return q; };
      if (C2.phase == "reg" || !C2.hasBr) { J &Dv = o["divs"]; Dv = J::arr(); for (int d = 0; d < 2; d++) { J dv = J::arr(); for (int ti : cupStand(C2, d)) dv.push(team(ti)); Dv.push(dv); } }
      else { J &Br = o["bracket"]; Br = J::arr();
        for (int r = 0; r < 3; r++) { J rr = J::obj(); rr["n"] = CUP_RN[r]; J &Ms = rr["m"]; Ms = J::arr(); int nm = r == 0 ? 4 : r == 1 ? 2 : 1;
          for (int i = 0; i < nm; i++) { J q = J::obj();
            if (r < (int)C2.br.size() && i < (int)C2.br[r].size()) { const CupMatch &M = C2.br[r][i]; J a = team(M.a), b = team(M.b); a["sc"] = M.sa; b["sc"] = M.sb; a["won"] = M.w == M.a; b["won"] = M.w == M.b; q["a"] = a; q["b"] = b; q["done"] = M.w >= 0; }
            Ms.push(q); }
          Br.push(rr); }
        if (C2.champ >= 0) o["champ"] = upper(C2.T[C2.champ].nm); }
      UOpp op; if (C2.phase != "done" && cupOppPick(X, op)) { J q = J::obj(); const char *const *oc = UT_COLS[op.col % 12]; q["city"] = upper(firstWords(op.nm)); q["nick"] = upper(nickOf(op.nm)); q["ovr"] = op.tov; q["c0"] = oc[0]; q["c1"] = oc[1]; q["mine"] = cupLockOv(C2.lock); o["next"] = q;
        auto ln = [&](int i) { if (i >= (int)C2.lock.size() || !C2.lock[i].on || !UTM(C2.lock[i].p)) return std::string("-"); return upper(utLast(UTM(C2.lock[i].p)->nm)); };
        J &L = o["lock"]; L = J::arr(); for (int l = 0; l < 3; l++) L.push("L" + istr(l + 1) + "   " + ln(l * 3) + "  " + ln(l * 3 + 1) + "  " + ln(l * 3 + 2)); L.push("G   " + ln(9) + "  /  " + ln(10)); }
      else { o["champs"] = C2.champ == 0; o["out"] = C2.champ == 0 ? std::string("3 STANDARD packs are waiting in your INVENTORY.") : C2.out + (C2.champ >= 0 ? ". The Cup went to the " + C2.T[C2.champ].nm + "." : ""); o["ninv"] = (int)X.inv.size(); }
    }
  }
}
