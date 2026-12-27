// CHL 2026 in Godot: what the game's thread (platform_godot.cpp) hands to Godot's (chl_game.cpp) each frame.
//
// The game runs exactly as it does on Android - its own loop, on its own thread - and each frame it draws is recorded
// instead of sent to GL: the 2D layer (menus, HUD, text: coloured triangles, the font's glyphs, pictures) and the 3D
// batches (each with its clip matrix, how it blends, its texture). Godot draws the frame the way the GL ES renderer
// would (platform_gles.cpp), and its pad, touch screen and speakers feed the game.
#pragma once
#include "platform.h"
#include "natworld.h"
#include <cstdint>
#include <string>
#include <vector>

namespace chlb {

// one draw: kind 0 = 2D triangles (tex -1 none, -2 the font, 0..9 a game texture), 1 = 3D triangles, 2 = a static
// 3D batch (key; n == 0: the copy Godot already has), 3 = forget a static batch
struct Cmd { uint8_t kind = 0, mode = 0; int8_t tex = -1; uint32_t first = 0, n = 0; float m[16]; float clip[4] = {0, 0, 0, 0}; const void *key = nullptr; };
struct TexUp { int slot = 0, w = 0, h = 0; std::vector<uint8_t> px; };
struct Frame {
  uint32_t clear = 0xff000000u; uint64_t seq = 0;
  std::vector<Cmd> cmd; std::vector<V3c> v; std::vector<TexUp> tex;
  NatWorld nat;                                // the players' poses, when Godot draws them (natworld.h)
  std::string gui;                             // the menu screen Godot draws, if it's one of those (gui.h: JSON); the 2D
                                               // after a kind 4 command goes over it (the music pop-up, wipes)
  std::string hud;                             // and in a game, its HUD (hud.cpp hudGui: JSON; scripts/gui/hud.gd)
  std::string mus;                             // the music's now-playing pop-up (music.cpp: JSON; scripts/gui/music_pop.gd)
  std::string tr;                              // the wipe between modes (ui.cpp drawTrans: JSON; scripts/gui/wipe.gd)
  void reset() { cmd.clear(); v.clear(); tex.clear(); }
};

// the game's side
void start(const std::string &dataDir, const std::string &assetDir);
bool running();
void stop();
// Godot's side
bool take(Frame &out);                         // the newest finished frame, if there's one (the game goes on to the next)
void portraitAsk(const std::string &key, const std::string &spec);   // a player's still to pose (the game's thread does it)
void portraitsTake(std::vector<std::pair<std::string, NatWorld>> &out);   // the ones done since
void setInput(const Pad &p, const Touch &t);
bool quitAsked();                              // START + SELECT held
void fontAtlas(int &w, int &h, std::vector<uint8_t> &rgba);   // the font's picture (the pack's sharp one, or the built-in)
void mixAudio(int16_t *out, int frames, int rate);
// the match, for Godot's own 3D (chl_game.cpp reads it on Godot's thread between frames)
extern bool g_nativeWorld;

}
