// natworld.h - the players' poses for the Godot app's own 3D (CHL2026-Godot/native): when the game runs inside Godot,
// the skaters and goalies are drawn by Godot - skinned on the GPU from the data pack's models - and the game only works
// out their poses, exactly as it does for its own drawing (drawSkater3 / sk3Bones, drawGoalie3 / gBody), and writes
// them here instead of building their meshes. Everything else in a game (the rink, the crowd, the shadows, the
// numbers and crests, the rings, the puck, the HUD) the game still draws itself.
//
// Frames are 12 floats: origin, then the x, y and z axes - the game's own space (feet, x along the rink, y across,
// z up), mirrored by its camera exactly as the game shows it.
#pragma once
#include <cstdint>
#include <vector>

struct NatSk {   // a skater (sk3Draw's pose)
  uint8_t ok = 0, flip[2] = {0, 0};
  float bone[12][12];        // the 12 bones (pelvis, chest, clavicles, upper arms, forearms, thighs, shins), each its frame
  float hand[2][12];         // the gloves ([0] his left), flip: mirrored
  float foot[2][12];         // the skates ([1] mirrored)
  float head[12];            // the head's frame (the helmet's too)
  float top[3], blade[3], sd[3], side = 1, bladeYaw = 0, s = 1.6f;   // the stick: knob, heel, down the shaft; which side; the blade's turn
  uint8_t col[36][3];        // the kit: mc[0..30], glove, stripe, trim, helmet, skin
};
struct NatGk {   // a goalie (gBody)
  float v[48][3];            // the joints and axes, in the order Godot's goalie.gd reads them (see sk_draw3d.cpp natGoalie)
  float gm[12], bm[12], hm[12];   // the trapper, the blocker, the head
  float low = 0, s = 1.72f;
  uint8_t gmc[25][3], role[12][3]; int mstyle = 0;   // his sweater's 25 parts; acc acc2 lin pantsS stk gfx ma mb mline mbase mcage skin
};
struct NatWorld {
  bool on = false; float m16[16]; float camF[3] = {1, 0, 0}, half[3] = {0, 0, 1};
  std::vector<NatSk> sk; std::vector<NatGk> gk;
  void clear() { on = false; sk.clear(); gk.clear(); }
};
extern NatWorld g_natW;   // this frame's (filled while the game draws a game's 3D)
extern bool g_natOn;      // Godot draws the players (the Godot app; off in the C++ app)
