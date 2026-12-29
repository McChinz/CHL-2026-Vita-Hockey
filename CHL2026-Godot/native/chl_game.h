// CHL 2026 in Godot: the node that runs the game (its thread: platform_godot.cpp) and draws what it draws.
#pragma once
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/audio_stream_generator_playback.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <unordered_map>
#include <vector>
#include "chl_bridge.h"

namespace godot {

class ChlGame : public Node {
  GDCLASS(ChlGame, Node)
protected:
  static void _bind_methods();
public:
  ChlGame();
  ~ChlGame();
  void start(const String &data_dir, const String &asset_dir);
  void stop();
  bool running() const;
  void setup(const RID &back_item, const RID &front_item, const RID &scenario);
  void set_view(float scale, float ox, float oy, float vw, float vh);
  void set_input(int btn, int lx, int ly, int rx, int ry, const PackedVector3Array &touches);
  bool quit_asked() const;
  bool draw_frame();
  void fill_audio(const Ref<AudioStreamGeneratorPlayback> &pb, int rate);
  int frames_drawn() const { return (int)nFrames; }
  Dictionary stats() const;
  PackedFloat32Array world() const;
  PackedByteArray crest(int team) const;
  PackedFloat32Array apt_state() const;          // the Be a Pro apartment this frame, when Godot builds it (natworld.h NatApt)
  String apt_layout() const;                     // what's in it (JSON)
  PackedByteArray apt_crest() const;             // your team's crest (128 x 128 RGBA)
  String gui_state() const;                      // the menu screen Godot draws (gui.h), and what's pressed on it
  String hud_state() const;                      // a game's HUD (gui.h g_hudJson), for scripts/gui/hud.gd
  String music_state() const;                    // the music's now-playing pop-up (gui.h g_musJson)
  String wipe_state() const;                     // the wipe between modes (gui.h g_trJson)
  void portrait(const String &key, const String &spec);   // a player's still for a card (scripts/gui/studio.gd)
  Dictionary portraits();                        // the ones posed since: key -> {w, crest}
  void replay_hold(bool on);                     // the instant replay's on (scripts/replay.gd): the goal's celebration waits, the game's own 3D is hidden
  PackedFloat32Array mix_world(const PackedFloat32Array &a, const PackedFloat32Array &b, float k) const;   // between two of world()'s frames (the replay's slow motion)
  void gui_tap(const String &key, const String &id);   // this frame's crest of a team (natworld.h): 128 x 128 RGBA, empty if none
private:
  struct Slot { RID inst, mesh, mat; bool vis = false; uint64_t used = 0; int mode = -1; };
  void draw3d(const chlb::Cmd &c, const chlb::Frame &f, Slot &s, int order);
  Slot makeSlot();
  RID back, front, scenario, shader[5], fontTex, tex[10];
  int texW[10] = {0}, texH[10] = {0};
  std::vector<Slot> pool; std::unordered_map<const void *, Slot> statics;
  chlb::Frame fr;
  float vScale = 2, vOx = 0, vOy = 0, vW = 1920, vH = 1080;
  uint64_t nFrames = 0; int last3d = 0, last2d = 0, lastV = 0;
  bool ready = false; bool hide3d = false;
};

}
