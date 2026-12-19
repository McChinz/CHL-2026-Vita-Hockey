// CHL 2026 native - the menu system, ported from the legacy build: the broadcast look (buttons, menu items,
// headings, hint bars, key art), D-pad / stick navigation with the focus marker, the YES / NO modal and the
// screen router. Ultimate Franchise (ut.cpp) and the other modes draw their screens with these.
#pragma once
#include "game.h"

extern const Col ACC;
// a button this frame (tap / pad target). np: not reachable with the D-pad (full-screen taps, tab rows)
struct Btn { std::string id; double x, y, w, h; std::string lb; bool dis = false, np = false, nr = false; };   // nr: draws its own focus, no ring
extern std::vector<Btn> btns;
extern std::string mFocus; extern bool mPadUsed;
void pushBtn(const std::string &id, double x, double y, double w, double h, const std::string &lb = "", bool np = false);

// where you are: mode "quick" / "ut" / "pro" / "practice", screen "modes" / "main" / "settings" / "name" / "result" / "ut..."
extern std::string mode, screen;
void proNameStart(int i);   // Be a Pro: the first / last name screen for career slot i
void proCreateStart(int i);  // Be a Pro: a new career in slot i - the look (creator), then name, number and position
void proNameEdit();          // Be a Pro: the name screen from the player screen (back there after)
void proCreateReset();       // (pro_draw: a fresh look and the defaults for a new career)
extern std::string pname;      // the name being typed on the name screen
extern std::string nameFor;    // "pro" or "ut"
extern int nameTarget;

// settings (saved): goalie assist, auto aim, sound; the difficulty is per mode
struct Settings { bool autoPad = false, gAssist = true, autoAim = true, sfx = true, music = true, view3d = true, camHigh = false, shotB = false, textures = true, fpsUnlock = false, showFps = false, rOff = true, rIce = true, rPen = true; int sfxV = 100, musV = 100, camMode = 0; };   // camMode: 0 broadcast, 1 classic, 2 high (camHigh: the old two-way setting, kept so older saves read)   // volumes 0-100 (sfx / music = on when above 0)
void setVolume(bool music, int v, bool save = true);   // clamps, applies to the mixer, keeps the on/off flags in step
extern int g_paceN;   // frame pacing: 2 = 30 FPS cap, 1 = unlocked (60 max)
extern Settings settings;

// the YES / NO box
struct Modal { bool on = false; std::string t, s; std::function<void()> yes; };
extern Modal modal;
void askModal(const std::string &t, const std::string &s, std::function<void()> yes);
void drawModal();

// drawing helpers (legacy names and sizes; sizes are fractions of U)
void ui(const std::string &id, double x, double y, double w, double h, const std::string &label, Col col, bool on = true, double fs = .04);
inline void ui(const std::string &id, double x, double y, double w, double h, const std::string &label, const char *col, bool on = true, double fs = .04) { ui(id, x, y, w, h, label, hex(col), on, fs); }
void menuItem(const std::string &id, const std::string &label, double x, double y, double w, double h, bool big, bool on);
Col lerpC(Col a, Col b, double k);
void softGlow(double cx, double cy, double rx, double ry, Col c, double a);
void gradRect(double x, double y, double w, double h, Col a, double aa, Col b, double ba, bool vert);
// the look: rounded, see-through glass panels; the one with focus breathes (same brightness everywhere)
double pulseK();
void glass(double x, double y, double w, double h, double dark = .55);
void glassTop(double x, double y, double w, double h, Col c, double dark = .55);   // a glass panel with a wash of colour from the top and a thin colour line
void glassHi(double x, double y, double w, double h, double a = 1);                   // the focus: a soft fill and a pulsing edge
void accentBar(double x, double y, double h, Col c);
void topLine(double x, double y, double w, Col c);
void menuCard(const std::string &id, const std::string &label, const std::string &sub, double x, double y, double w, double h, Col acc, bool big);   // a menu row with a line under it
void tx(const std::string &t, double x, double y, double sz, const char *c, Align al = AL_LEFT, int wt = 800, bool it = false);
void txWrap(const std::string &t, double x, double y, double sz, double maxW, Col c, Align al = AL_LEFT, int wt = 800, int maxL = 2);
void txFit(const std::string &t, double x, double y, double sz, double maxW, Col c, Align al = AL_LEFT);
double utFitTx(const std::string &t, double x, double y, double px, double maxW, Align al = AL_LEFT);
std::vector<std::string> wrapText(const std::string &t, double maxW);
double wordmarkW(double s);
void wordmarkC(double cx, double y, double s);
struct HeroSpec;
void heroArt(double x, double y, double w, double h, const HeroSpec &s, int seed);
// a 3D player standing at (cx, feetY), hgt tall (helmet to skates); cached per look / pose / turn. clip: only inside that box
void model3D(double cx, double feetY, double hgt, const HeroSpec &s, int pose, float turn, bool refl = false, double cx0 = -1e9, double cy0 = -1e9, double cx1 = 1e9, double cy1 = 1e9);
// the 3D hero: a real player model (your Be a Pro player, your best Ultimate Franchise card, or the best of the quick-play
// team you played last) on a lit stage, turning slowly and cycling through poses
struct HeroSpec { std::string nm, tag, team;   // (team: its key, for a logo of your own on his chest)
  Col j = Col(200, 16, 46), s = Col(255, 255, 255), skin = Col(224, 168, 120); bool goalie = false, right = false; int num = -1; };
void hero3D(double x, double y, double w, double h, const HeroSpec &s, bool stage = true, bool model = true);
bool quickHero(HeroSpec &h);   // the quick-play team you played last as (its best player), if any
void setQuickHero(const HeroSpec &h);
void footHints(const std::vector<std::pair<std::string, std::string>> &h);
void menuBG();
void menuSnow();
void drawFocus();
void rrPath(double x, double y, double w, double h, double r);
std::string fmtN(double n);
std::string fmtM(double v);
std::string fixed(double v, int d);
std::string svp3(double a, double b);   // ".912", ".000" with no shots

// the screens
void uiTap(const std::string &id);
void startGame();             // the game for the current mode
void afterGame(bool won, bool quit);   // a game finished (or was quit): results, rewards, back to the menus
extern bool g_lastQuit;
struct RSum { std::string hn, an, note; int hs = 0, as = 0, hsh = 0, ash = 0, cash = 0, xp = 0, np = 3; bool so = false, hasF = false; MeStats f; int pg[2][4] = {{0}}, ps[2][4] = {{0}}; };
void drawSettingsBody();   // the settings screen's contents (menu.cpp; the phone's Settings app too)
extern RSum rs; extern double lockUntil;

// saves (save.cpp)
void saveInit();               // load settings, Ultimate Franchise files, last played (imports legacy files once)
void saveSettings();
J &lastSave();                 // {m, i}
void setLast(const std::string &m, int i);
