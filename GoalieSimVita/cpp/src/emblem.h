// emblem.h - every team's emblem: an original badge with a symbol drawn for its city, in the real club's colours.
// Each of the 32 NHL clubs and their 32 AHL affiliates has its own, designed here (nothing taken from any club's
// actual logo); any other team (Ultimate Franchise clubs and opponents) gets one picked from its letters.
// Drawn in 2D (menus, the scorebug) and on the jerseys and centre ice in 3D.
#pragma once
#include <string>
#include <vector>
#include "canvas.h"

// the colours an emblem is painted in: 0 the team's jersey colour, 1 its stripe, 2 its trim, 3 its accent,
// 4 a light (the usual symbol colour), 5 a dark detail, 6 a shadow under the symbol
constexpr int ECN = 7;
// a triangle in the emblem's own space (-1..1, y up) and which of those colours it takes
struct ETri { float x[3], y[3]; unsigned char c; };
const std::vector<ETri> &emblemTris(const std::string &key);
// the same with fewer triangles and no shadow: the small crest on a jersey, drawn for every player
const std::vector<ETri> &emblemTrisLite(const std::string &key);
// an emblem's colours: from the real club's palette when key is one (prim/sec are then ignored), else from prim/sec
void emblemCols(const std::string &key, Col prim, Col sec, Col out[ECN]);
// 2D: the emblem centred at (cx, cy), r its radius. key: the team's abbreviation (EDM) or, failing that, its name
void drawEmblem(const std::string &key, double cx, double cy, double r, Col prim, Col sec, double alpha = 1);
// the real club's colours (its home sweater): jersey, stripe, trim, accent. false: not one of the 64 clubs
bool teamPal(const std::string &ab, Col out[4]);
// true: the symbol is worn on its own, with no badge round it
bool emblemBare(const std::string &key);
// the same, found by a jersey and stripe colour (a card portrait knows only those)
bool teamPalByCols(Col jersey, Col stripe, Col out[4]);
