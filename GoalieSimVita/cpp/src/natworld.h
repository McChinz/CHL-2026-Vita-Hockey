// natworld.h - the players' poses for the Godot app's own 3D (CHL2026-Godot/native): when the game runs inside Godot,
// the skaters and goalies are drawn by Godot - skinned on the GPU from the data pack's models - and the game only works
// out their poses, exactly as it does for its own drawing (drawSkater3 / sk3Bones, drawGoalie3 / gBody), and writes
// them here instead of building their meshes. Godot draws the rink round them too (the ice and its paint, the boards,
// glass and nets, the stands and a crowd of 3D fans, the roof): the game sends the camera's eye, the puck, the teams'
// colours and the crowd's mood (NatArena). Godot casts the players' shadows and puts their numbers, names and crests on
// the jerseys (the game sends each one's number, name and colours, and each team's crest as a picture: NatSk, crest).
// The centre-ice logo, the rings, the puck, the benches and the HUD the game still draws itself.
//
// Frames are 12 floats: origin, then the x, y and z axes - the game's own space (feet, x along the rink, y across,
// z up), mirrored by its camera exactly as the game shows it.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct NatSk {   // a skater (sk3Draw's pose)
  uint8_t ok = 0, flip[2] = {0, 0};
  float bone[12][12];        // the 12 bones (pelvis, chest, clavicles, upper arms, forearms, thighs, shins), each its frame
  float hand[2][12];         // the gloves ([0] his left), flip: mirrored
  float foot[2][12];         // the skates ([1] mirrored)
  float head[12];            // the head's frame (the helmet's too)
  float top[3], blade[3], sd[3], side = 1, bladeYaw = 0, s = 1.6f;   // the stick: knob, heel, down the shaft; which side; the blade's turn
  uint8_t col[36][3];        // the kit: mc[0..30], glove, stripe, trim, helmet, skin
  int num = 0, team = 0;     // his number, his team (0 or 1: which crest)
  char nm[12] = {};          // his last name, in capitals (the bar across his shoulders)
  uint8_t numC[3], numO[3], numSh[3], lace[3];   // the number's fill and outline, the sleeves' numbers, the collar's lace
};
struct NatGk {   // a goalie (gBody)
  float v[48][3];            // the joints and axes, in the order Godot's goalie.gd reads them (see sk_draw3d.cpp natGoalie)
  float gm[12], bm[12], hm[12];   // the trapper, the blocker, the head
  float low = 0, s = 1.72f;
  uint8_t gmc[25][3], role[12][3]; int mstyle = 0;   // his sweater's 25 parts; acc acc2 lin pantsS stk gfx ma mb mline mbase mcage skin
  int num = 0, team = 0; char nm[12] = {};             // what's on his sweater (as NatSk's), and the collar's V
  uint8_t numC[3], numO[3], lace[3], collar[3], vneck[3];
};
struct NatArena {   // the rink round them (Godot draws it too: nat_arena.gd) - what it needs from the game each frame
  float eye[3] = {0, 0, 0}, puck[3] = {100, 42.5f, 0};
  uint8_t home[3] = {37, 99, 235}, homeS[3] = {248, 250, 252}, away[3] = {220, 38, 38}, awayS[3] = {248, 250, 252};
  int phase = 3, cel = -1, empty = 0;   // the game's phase; who just scored (0 the home side, 1 the visitors, -1 nobody); a practice (no crowd)
  float goalT = 0, hitFl = 0;           // how long since the goal; a big hit's flash (0..1)
  float nb[2][4] = {};                  // each net's bulge (game.h NetBulge): on, where across (y), how hard, how long ago
  float bt[2][5] = {};                  // each net's water bottle (game.h Bottle): where it is (0 on the net, 1 flying, 2 on the ice), x, y, z, its spin
  char hn[16] = {}, an[16] = {};        // the teams' names (capitals; the boards' LED ads spell them out for a goal)
};
// the Be a Pro apartment, when Godot builds it (CHL2026-Godot scripts/apt): what's where as words - a JSON layout (the
// rooms, the walls and their openings, the floors, each spot's pick and colour, the mess, the bulbs, the switches;
// made again when anything changes: lay / layVer) and your team's crest for the jersey on the door - and each frame
// where you stand and look, the switches, the doors' swing, what you're looking at.
struct NatApt {
  bool on = false; uint32_t layVer = 0, crestVer = 0;
  std::shared_ptr<const std::string> lay; std::shared_ptr<const std::vector<uint8_t>> crest;   // (the crest: 128 x 128 RGBA)
  float eye[3], fwd[3]; float door[3] = {0, 0, 0};        // the camera (game space: feet, z up), the hallway doors (0 shut .. 1 open)
  int lit = 0, look = -1; bool build = false, sit = false; // the switches that are on (bits), what you're looking at (apt.h APT_*), build mode
};
extern bool g_natAptOn;   // the Godot app builds the apartment (set as it starts: apt.cpp)
// a team's crest as a picture (128 x 128 RGBA; sk_draw3d.cpp): its own logo, else the league's emblem in its colours
struct Col; std::shared_ptr<const std::vector<uint8_t>> teamCrestPx(const std::string &key, Col prim, Col sec, Col bg);

struct NatWorld {
  bool on = false; float m16[16]; float camF[3] = {1, 0, 0}, half[3] = {0, 0, 1};
  std::vector<NatSk> sk; std::vector<NatGk> gk; NatArena ar;
  // each team's crest, as its sweater wears it (128 x 128 RGBA, top row first; the team's own logo if it has one), and
  // which picture it is (a new id when it changes: Godot only remakes its texture then)
  std::shared_ptr<const std::vector<uint8_t>> crest[2]; uint32_t crestId[2] = {0, 0};
  NatApt apt;
  void clear() { on = false; sk.clear(); gk.clear(); apt.on = false; }
};
extern NatWorld g_natW;   // this frame's (filled while the game draws a game's 3D)
extern bool g_natOn;      // Godot draws the players (the Godot app; off in the C++ app)
