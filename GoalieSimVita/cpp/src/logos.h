#pragma once
// YOUR OWN TEAM LOGOS: a PNG named after a team (TOR.png, BOS.png ... - the team keys are listed in assets/logos/README.md)
// replaces that team's logo on its jerseys and at centre ice. Read from assets/logos (packed into the game when it's
// built) and from the save folder's logos folder on the memory card (ux0:data/GoalieSimNative/logos - wins, no rebuild)
#include <string>
#include <vector>
#include "util.h"
void customLogosInit();                                     // find and read them (once)
bool customLogoHas(const std::string &key);                 // this team has a logo of its own
// for the 3D view: the picture of this team at 512 (hi, close up) or 128 pixels (far off - a sharp picture squeezed small
// shimmers), loaded when first asked for (the two teams of a game; texture slots 4 and 5). tex: the slot, uv: where
void customLogoPreload(const std::string &a, const std::string &b);   // both teams' logos, as a game starts
bool customLogo(const std::string &key, float uv[4], double px, int &tex);   // px: how wide it is on screen (picks the copy)
int customLogoCount();
// for the 2D screens (scoreboard, menus, cards): the picture in texture slot 6, at a size to suit px (how wide it is drawn)
bool customLogo2D(const std::string &key, double px, float uv[4], int &tex, bool live = false);   // live: not being recorded for replay (may use the big copies)
// the same picture as shaded triangles, for the screens drawn without its texture (scoreboard, menus, card portraits):
// a g x g grid over the square -1..1 (y up), each corner its own colour and alpha; opaque: only the solid parts (for
// places that can't blend). Null if the team has no logo of its own. Reads the folders on first use
struct LTri { float x[3], y[3]; Col c[3]; };
const std::vector<LTri> *customLogoTris(const std::string &key, int g, bool opaque = false);
// the team's own logo fitted into an S x S square, RGBA (8 bits a channel, straight alpha, top row first): for the
// Godot app's jerseys. False if it has none
bool customLogoPixels(const std::string &key, int S, std::vector<unsigned char> &out);
// a PNG file's bytes -> RGBA (8 bits a channel). Plain PNGs: any colour type, 8 or 16 bits (1/2/4 for palettes and
// greys), not interlaced. False (and why) for anything else
bool pngDecode(const std::string &file, int &w, int &h, std::string &rgba, std::string *why = nullptr);
