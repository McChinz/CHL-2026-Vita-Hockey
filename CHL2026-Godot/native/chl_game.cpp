// CHL 2026 in Godot: the node that runs the game and draws its frames (see chl_bridge.h).
//
// Each frame the game made is drawn the way the GL ES renderer drew it (platform_gles.cpp):
//  - the 2D layer: coloured triangles, the font's glyphs and the game's pictures, in the order the game drew them, on
//    two canvas items - what came before the frame's first 3D (backgrounds) under the 3D, the rest (HUD, menus) over it;
//  - the 3D: each batch a mesh in the 3D world (a SubViewport set up by game.gd), drawn with the game's own clip matrix
//    and blending (solid; painted on the ice; see-through; shadows; added light), the broadcast grade on the scene.
#include <atomic>
extern std::atomic<bool> g_replayHold;   // (sk_flow.cpp: the goal's celebration waits for the replay)
#include "chl_game.h"
#include "gui.h"
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/projection.hpp>
#include <godot_cpp/variant/transform2d.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <cstring>
#include <cstdlib>
#include <algorithm>

using namespace godot;

static const char *SHADER = R"(
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled, %MODE%;
uniform mat4 uM;
uniform vec4 vs = vec4(1.0, 1.0, 0.0, 0.0);
uniform vec4 clip = vec4(0.0, 0.0, 1.0, 1.0);
uniform sampler2D tex : filter_linear_mipmap, repeat_enable;
uniform float use_tex = 0.0;
uniform float grade = 1.0;
varying float vD;
void vertex() {
  vec4 p = uM * vec4(VERTEX, 1.0);
  vD = p.w;
  p.xy = p.xy * vs.xy + vs.zw * p.w;
  p.y *= sign(PROJECTION_MATRIX[1][1]);   // (Godot draws into a picture upside down and turns it over: its own projection says so)
  p.z = -p.z;                              // (and Godot 4.3's depth runs the other way: near is 1, far is -1)
  POSITION = p;
}
void fragment() {
  if (SCREEN_UV.x < clip.x || SCREEN_UV.y < clip.y || SCREEN_UV.x > clip.z || SCREEN_UV.y > clip.w) discard;
  vec4 c = COLOR;
  if (use_tex > 0.5) c *= texture(tex, UV);
  if (grade > 0.5) {
    vec3 x = c.rgb;
    float l = dot(x, vec3(0.299, 0.587, 0.114)); x = mix(vec3(l), x, 1.1);
    x = clamp(x, 0.0, 1.0); x = mix(x, x * x * (3.0 - 2.0 * x), 0.32 * (1.0 - smoothstep(0.55, 0.9, l)));
    x = x * (1.0 - 0.07 * smoothstep(0.7, 1.0, l));
    x *= mix(vec3(0.965, 0.985, 1.035), vec3(1.025, 1.0, 0.97), smoothstep(0.25, 0.85, l));
    float f = smoothstep(110.0, 340.0, vD) * 0.28; x = mix(x, vec3(0.50, 0.56, 0.66), f);
    c.rgb = x;
  }
  ALBEDO = clamp(c.rgb, 0.0, 1.0);   // (as it is: Godot's Compatibility renderer works in the screen's own colours, like the game's GL)
  %ALPHA%
}
)";

ChlGame::ChlGame() {}
ChlGame::~ChlGame() { chlb::stop(); }

void ChlGame::_bind_methods() {
  ClassDB::bind_method(D_METHOD("start", "data_dir", "asset_dir"), &ChlGame::start);
  ClassDB::bind_method(D_METHOD("stop"), &ChlGame::stop);
  ClassDB::bind_method(D_METHOD("running"), &ChlGame::running);
  ClassDB::bind_method(D_METHOD("setup", "back_item", "front_item", "scenario"), &ChlGame::setup);
  ClassDB::bind_method(D_METHOD("set_view", "scale", "ox", "oy", "vw", "vh"), &ChlGame::set_view);
  ClassDB::bind_method(D_METHOD("set_input", "btn", "lx", "ly", "rx", "ry", "touches"), &ChlGame::set_input);
  ClassDB::bind_method(D_METHOD("quit_asked"), &ChlGame::quit_asked);
  ClassDB::bind_method(D_METHOD("draw_frame"), &ChlGame::draw_frame);
  ClassDB::bind_method(D_METHOD("fill_audio", "playback", "rate"), &ChlGame::fill_audio);
  ClassDB::bind_method(D_METHOD("frames_drawn"), &ChlGame::frames_drawn);
  ClassDB::bind_method(D_METHOD("stats"), &ChlGame::stats);
  ClassDB::bind_method(D_METHOD("world"), &ChlGame::world);
  ClassDB::bind_method(D_METHOD("crest", "team"), &ChlGame::crest);
  ClassDB::bind_method(D_METHOD("apt_state"), &ChlGame::apt_state);
  ClassDB::bind_method(D_METHOD("apt_layout"), &ChlGame::apt_layout);
  ClassDB::bind_method(D_METHOD("apt_crest"), &ChlGame::apt_crest);
  ClassDB::bind_method(D_METHOD("gui_state"), &ChlGame::gui_state);
  ClassDB::bind_method(D_METHOD("hud_state"), &ChlGame::hud_state);
  ClassDB::bind_method(D_METHOD("music_state"), &ChlGame::music_state);
  ClassDB::bind_method(D_METHOD("wipe_state"), &ChlGame::wipe_state);
  ClassDB::bind_method(D_METHOD("portrait", "key", "spec"), &ChlGame::portrait);
  ClassDB::bind_method(D_METHOD("portraits"), &ChlGame::portraits);
  ClassDB::bind_method(D_METHOD("gui_tap", "key", "id"), &ChlGame::gui_tap);
  ClassDB::bind_method(D_METHOD("replay_hold", "on"), &ChlGame::replay_hold);
  ClassDB::bind_method(D_METHOD("mix_world", "a", "b", "k"), &ChlGame::mix_world);
}

void ChlGame::start(const String &data_dir, const String &asset_dir) { chlb::start(data_dir.utf8().get_data(), asset_dir.utf8().get_data()); }
void ChlGame::stop() { chlb::stop(); }
bool ChlGame::running() const { return chlb::running(); }
bool ChlGame::quit_asked() const { return chlb::quitAsked(); }

void ChlGame::setup(const RID &back_item, const RID &front_item, const RID &scen) {
  back = back_item; front = front_item; scenario = scen;
  RenderingServer *rs = RenderingServer::get_singleton();
  static const char *MODES[5] = {"blend_mix, depth_draw_opaque", "blend_mix, depth_draw_never", "blend_mix, depth_draw_never", "blend_mix, depth_draw_never", "blend_add, depth_draw_never"};
  for (int m = 0; m < 5; m++) {
    String code = String(SHADER).replace("%MODE%", MODES[m]).replace("%ALPHA%", m == 0 ? "ALPHA = c.a; ALPHA_SCISSOR_THRESHOLD = 0.02;" : "ALPHA = c.a;");
    shader[m] = rs->shader_create(); rs->shader_set_code(shader[m], code); }
  for (RID it : {back, front}) rs->canvas_item_set_default_texture_filter(it, RenderingServer::CANVAS_ITEM_TEXTURE_FILTER_LINEAR);
  ready = true; }

void ChlGame::set_view(float scale, float ox, float oy, float vw, float vh) {
  vScale = scale; vOx = ox; vOy = oy; vW = vw; vH = vh;
  if (!ready) return; RenderingServer *rs = RenderingServer::get_singleton();
  Transform2D t(scale, 0, 0, scale, ox, oy); rs->canvas_item_set_transform(back, t); rs->canvas_item_set_transform(front, t); }

void ChlGame::set_input(int btn, int lx, int ly, int rx, int ry, const PackedVector3Array &touches) {
  Pad p; p.btn = (uint32_t)btn; p.lx = lx; p.ly = ly; p.rx = rx; p.ry = ry; Touch t;
  for (int i = 0; i < touches.size() && t.n < 6; i++) { Vector3 q = touches[i]; t.p[t.n++] = {(int)q.x, q.y, q.z}; }
  chlb::setInput(p, t); }

void ChlGame::fill_audio(const Ref<AudioStreamGeneratorPlayback> &pb, int rate) {
  if (pb.is_null()) return; int n = pb->get_frames_available(); if (n <= 0) return;
  static std::vector<int16_t> buf; buf.resize((size_t)n * 2); chlb::mixAudio(buf.data(), n, rate);
  PackedVector2Array a; a.resize(n); Vector2 *w = a.ptrw();
  for (int i = 0; i < n; i++) w[i] = Vector2(buf[i * 2] / 32768.f, buf[i * 2 + 1] / 32768.f);
  pb->push_buffer(a); }

ChlGame::Slot ChlGame::makeSlot() {
  RenderingServer *rs = RenderingServer::get_singleton(); Slot s;
  s.mesh = rs->mesh_create(); s.mat = rs->material_create(); s.inst = rs->instance_create2(s.mesh, scenario);
  rs->instance_set_custom_aabb(s.inst, AABB(Vector3(-1e6, -1e6, -1e6), Vector3(2e6, 2e6, 2e6)));
  rs->instance_geometry_set_cast_shadows_setting(s.inst, RenderingServer::SHADOW_CASTING_SETTING_OFF);
  rs->instance_set_visible(s.inst, false); return s; }

static inline Color col(uint32_t c) { return Color((c & 255) / 255.f, ((c >> 8) & 255) / 255.f, ((c >> 16) & 255) / 255.f, (c >> 24) / 255.f); }

static Array arrays(const V3c *v, int n, bool is2d) {
  Array a; a.resize(Mesh::ARRAY_MAX);
  PackedColorArray C; C.resize(n); Color *cw = C.ptrw(); PackedVector2Array T; T.resize(n); Vector2 *tw = T.ptrw();
  for (int i = 0; i < n; i++) { cw[i] = col(v[i].c); tw[i] = Vector2(v[i].u, v[i].v); }
  if (is2d) { PackedVector2Array P; P.resize(n); Vector2 *pw = P.ptrw(); for (int i = 0; i < n; i++) pw[i] = Vector2(v[i].x, v[i].y); a[Mesh::ARRAY_VERTEX] = P; }
  else { PackedVector3Array P; P.resize(n); Vector3 *pw = P.ptrw(); for (int i = 0; i < n; i++) pw[i] = Vector3(v[i].x, v[i].y, v[i].z); a[Mesh::ARRAY_VERTEX] = P; }
  a[Mesh::ARRAY_COLOR] = C; a[Mesh::ARRAY_TEX_UV] = T; return a; }

void ChlGame::draw3d(const chlb::Cmd &c, const chlb::Frame &f, Slot &s, int order) {
  RenderingServer *rs = RenderingServer::get_singleton();
  if (c.n > 0) { rs->mesh_clear(s.mesh); rs->mesh_add_surface_from_arrays(s.mesh, RenderingServer::PRIMITIVE_TRIANGLES, arrays(&f.v[c.first], (int)c.n, false)); rs->mesh_surface_set_material(s.mesh, 0, s.mat); }
  if (s.mode != c.mode) { rs->material_set_shader(s.mat, shader[std::min<int>(c.mode, 4)]); s.mode = c.mode; }
  const float *m = c.m;
  Projection P(Vector4(m[0], m[1], m[2], m[3]), Vector4(m[4], m[5], m[6], m[7]), Vector4(m[8], m[9], m[10], m[11]), Vector4(m[12], m[13], m[14], m[15]));
  rs->material_set_param(s.mat, "uM", P);
  const float gw = 960 * vScale, gh = 544 * vScale;
  rs->material_set_param(s.mat, "vs", Vector4(gw / vW, gh / vH, (2 * vOx + gw) / vW - 1, 1 - (2 * vOy + gh) / vH));
  if (c.clip[2] > 0) rs->material_set_param(s.mat, "clip", Vector4((vOx + c.clip[0] * vScale) / vW, (vOy + c.clip[1] * vScale) / vH, (vOx + (c.clip[0] + c.clip[2]) * vScale) / vW, (vOy + (c.clip[1] + c.clip[3]) * vScale) / vH));
  else rs->material_set_param(s.mat, "clip", Vector4((vOx) / vW, vOy / vH, (vOx + gw) / vW, (vOy + gh) / vH));
  const bool t = c.tex >= 0 && tex[c.tex].is_valid();
  rs->material_set_param(s.mat, "use_tex", t ? 1.f : 0.f); if (t) rs->material_set_param(s.mat, "tex", tex[c.tex]);
  rs->material_set_param(s.mat, "grade", c.mode == 3 || c.mode == 4 ? 0.f : 1.f);
  rs->material_set_render_priority(s.mat, c.mode == 0 ? 0 : std::min(127, -120 + order));
  if (!s.vis) { rs->instance_set_visible(s.inst, true); s.vis = true; }
  s.used = nFrames; }

bool ChlGame::draw_frame() {
  if (!ready || !chlb::take(fr)) return false;
  RenderingServer *rs = RenderingServer::get_singleton(); nFrames++;
  if (!fontTex.is_valid()) { int w = 0, h = 0; std::vector<uint8_t> px; chlb::fontAtlas(w, h, px);
    if (w > 0) { PackedByteArray b; b.resize((int64_t)px.size()); memcpy(b.ptrw(), px.data(), px.size()); Ref<Image> im = Image::create_from_data(w, h, false, Image::FORMAT_RGBA8, b); im->generate_mipmaps(); fontTex = rs->texture_2d_create(im); } }
  for (const chlb::TexUp &t : fr.tex) {
    PackedByteArray b; b.resize((int64_t)t.px.size()); memcpy(b.ptrw(), t.px.data(), t.px.size());
    Ref<Image> im = Image::create_from_data(t.w, t.h, false, Image::FORMAT_RGBA8, b); im->generate_mipmaps();
    if (tex[t.slot].is_valid() && texW[t.slot] == t.w && texH[t.slot] == t.h) rs->texture_2d_update(tex[t.slot], im, 0);
    else { if (tex[t.slot].is_valid()) rs->free_rid(tex[t.slot]); tex[t.slot] = rs->texture_2d_create(im); texW[t.slot] = t.w; texH[t.slot] = t.h; } }
  rs->canvas_item_clear(back); rs->canvas_item_clear(front);
  // the bars round the game's picture, and the frame's own clear colour under everything
  { const float gw = 960 * vScale, gh = 544 * vScale; (void)gh;
    rs->canvas_item_add_rect(back, Rect2(-vOx / vScale - 4, -vOy / vScale - 4, vW / vScale + 8, vH / vScale + 8), Color(0, 0, 0, 1));
    rs->canvas_item_add_rect(back, Rect2(0, 0, 960, 544), col(fr.clear | 0xff000000u)); (void)gw; }
  bool seen3d = false, front2 = false; int n2 = 0, n3 = 0, order = 0; size_t dyn = 0;   // (front2: the rest of the 2D goes over the Godot app's menus - gui.h)
  { static const char *dc = getenv("CHL_DUMPCMD"); if (dc && nFrames == (uint64_t)atoi(dc)) for (const chlb::Cmd &c : fr.cmd) {   // (tests: what a frame drew)
      float zmin = 1e9, zmax = -1e9; for (uint32_t i = 0; i < c.n; i++) { const V3c &q = fr.v[c.first + i]; zmin = std::min(zmin, q.z); zmax = std::max(zmax, q.z); }
      UtilityFunctions::print("cmd kind ", c.kind, " mode ", c.mode, " tex ", c.tex, " n ", (int64_t)c.n, " z ", zmin, "..", zmax, " m0 ", c.m[0], " m5 ", c.m[5], " m10 ", c.m[10], " m14 ", c.m[14], " clip ", c.clip[2]); } }
  for (const chlb::Cmd &c : fr.cmd) {
    if (c.kind == 0) {
      RID item = seen3d || front2 ? front : back; const int n = (int)c.n; if (n < 3) continue;
      Array a = arrays(&fr.v[c.first], n, true);
      PackedInt32Array idx; idx.resize(n); int32_t *iw = idx.ptrw(); for (int i = 0; i < n; i++) iw[i] = i;
      RID t = c.tex == -2 ? fontTex : (c.tex >= 0 ? tex[c.tex] : RID());
      rs->canvas_item_add_triangle_array(item, idx, a[Mesh::ARRAY_VERTEX], a[Mesh::ARRAY_COLOR], a[Mesh::ARRAY_TEX_UV], PackedInt32Array(), PackedFloat32Array(), t);
      n2++; }
    else if (c.kind == 4) front2 = true;
    else if (c.kind == 1 && hide3d) { seen3d = true; continue; }   // (the replay's on: what the game draws itself belongs to the live picture - its kept meshes are hidden below)
    else if (c.kind == 1) { seen3d = true; if (dyn >= pool.size()) pool.push_back(makeSlot()); draw3d(c, fr, pool[dyn++], order++); n3++; }
    else if (c.kind == 2) { seen3d = true; auto it = statics.find(c.key);
      if (it == statics.end()) { if (c.n == 0) continue; it = statics.emplace(c.key, makeSlot()).first; }
      draw3d(c, fr, it->second, order++); n3++; }
    else if (c.kind == 3) { auto it = statics.find(c.key); if (it != statics.end()) { rs->free_rid(it->second.inst); rs->free_rid(it->second.mesh); rs->free_rid(it->second.mat); statics.erase(it); } } }
  for (size_t i = dyn; i < pool.size(); i++) if (pool[i].vis) { rs->instance_set_visible(pool[i].inst, false); pool[i].vis = false; }
  for (auto it = statics.begin(); it != statics.end();) {
    Slot &s = it->second;
    if ((s.used != nFrames || hide3d) && s.vis) { rs->instance_set_visible(s.inst, false); s.vis = false; }   // (kept until the game says it's done with it; hidden while the replay's on)
    ++it; }
  last2d = n2; last3d = n3; lastV = (int)fr.v.size();
  return true; }

Dictionary ChlGame::stats() const { Dictionary d; d["frames"] = (int64_t)nFrames; d["draws2d"] = last2d; d["draws3d"] = last3d; d["verts"] = lastV; d["statics"] = (int64_t)statics.size(); return d; }

// the players' poses for Godot's own models (natives.gd reads it): on, skaters, goalies, the clip matrix, the camera's
// facing and the light's half vector, then each skater (352 floats: his pose, his kit's colours, then his number, team,
// name and the colours on his sweater) and each goalie (324: the same, after his pose and colours), then the arena's (ARF: the eye, the puck, the teams'
// colours, the phase, who scored, how long ago, a big hit, a practice, then each net's bulge and water bottle, then the
// teams' names - nat_arena.gd - which crest picture each team has: crest() - and the score, the clock and the period)
// the menu screen the Godot app draws (gui.h: JSON; empty when the game drew it), and what was pressed on it
String ChlGame::gui_state() const { return String::utf8(fr.gui.c_str()); }
String ChlGame::hud_state() const { return String::utf8(fr.hud.c_str()); }
String ChlGame::music_state() const { return String::utf8(fr.mus.c_str()); }
String ChlGame::wipe_state() const { return String::utf8(fr.tr.c_str()); }
void ChlGame::gui_tap(const String &key, const String &id) { guiPush(key.utf8().get_data(), id.utf8().get_data()); }
PackedByteArray ChlGame::crest(int team) const {
  PackedByteArray b; if (team < 0 || team > 1 || !fr.nat.crest[team]) return b; const std::vector<uint8_t> &px = *fr.nat.crest[team];
  b.resize((int64_t)px.size()); memcpy(b.ptrw(), px.data(), px.size()); return b; }
// the apartment (apt.cpp; scripts/apt): on, the layout's version, the eye and the way you look (game space), the
// switches that are on (bits), build mode, seated, what you're looking at (apt.h APT_*), the hallway doors' swing (3),
// the crest's version
PackedFloat32Array ChlGame::apt_state() const {
  PackedFloat32Array a; const NatApt &A = fr.nat.apt; a.resize(18); float *o = a.ptrw(); memset(o, 0, 18 * sizeof(float));
  if (!A.on || !A.lay) return a;
  o[0] = 1; o[1] = (float)A.layVer; memcpy(o + 2, A.eye, 12); memcpy(o + 5, A.fwd, 12); o[8] = (float)A.lit; o[9] = A.build ? 1.f : 0.f; o[10] = A.sit ? 1.f : 0.f;
  o[11] = (float)A.look; memcpy(o + 12, A.door, 12); o[15] = (float)A.crestVer;
  return a;
}
// what's in it, as JSON (apt.cpp aptLayout)
String ChlGame::apt_layout() const { const NatApt &A = fr.nat.apt; return A.lay ? String::utf8(A.lay->c_str()) : String(); }
// your team's crest (256 x 256 RGBA)
PackedByteArray ChlGame::apt_crest() const {
  PackedByteArray b; const NatApt &A = fr.nat.apt; if (!A.crest) return b; b.resize((int64_t)A.crest->size()); memcpy(b.ptrw(), A.crest->data(), A.crest->size()); return b;
}
static PackedFloat32Array natFloats(const NatWorld &W);
PackedFloat32Array ChlGame::world() const { return natFloats(fr.nat); }
void ChlGame::replay_hold(bool on) { ::g_replayHold.store(on); hide3d = on; }
// a frame between two of world()'s (k: 0 a, 1 b), for the replay's slow motion: the positions, the bones and the camera
// blended; anything that counts or names (who's who, the phase, a hand's side) from the nearer frame. If the two aren't
// the same people in the same order (a change, a man off to the bench) it's simply the nearer frame
PackedFloat32Array ChlGame::mix_world(const PackedFloat32Array &a, const PackedFloat32Array &b, float k) const {
  k = std::clamp(k, 0.f, 1.f); const PackedFloat32Array &n = k < .5f ? a : b;
  const int64_t N = a.size(); if (N != b.size() || N < 25 || a[0] < .5f || b[0] < .5f || a[1] != b[1] || a[2] != b[2]) return n;
  const int SKF = 408, GKF = 324, ARF = 80; const int nsk = (int)a[1], ngk = (int)a[2]; const int64_t arO = 25 + (int64_t)nsk * SKF + (int64_t)ngk * GKF;
  if (arO + ARF + 2 > N) return n;
  for (int i = 0; i < nsk; i++) { const int64_t o = 25 + (int64_t)i * SKF; for (int f : {326, 327, 352, 390, 391}) if (a[o + f] != b[o + f]) return n; }
  for (int i = 0; i < ngk; i++) { const int64_t o = 25 + (int64_t)nsk * SKF + (int64_t)i * GKF; for (int f : {293, 294, 295}) if (a[o + f] != b[o + f]) return n; }
  if (a[arO + 18] != b[arO + 18] || a[arO + ARF] != b[arO + ARF] || a[arO + ARF + 1] != b[arO + ARF + 1]) return n;   // (the phase; the rings and snow on the ice)
  PackedFloat32Array o; o.resize(N); const float *pa = a.ptr(), *pb = b.ptr(), *pn = n.ptr(); float *q = o.ptrw();
  for (int64_t i = 0; i < N; i++) q[i] = pa[i] + (pb[i] - pa[i]) * k;
  auto near = [&](int64_t i, int cnt) { for (int j = 0; j < cnt; j++) q[i + j] = pn[i + j]; };
  near(0, 3);
  for (int i = 0; i < nsk; i++) { const int64_t s = 25 + (int64_t)i * SKF; near(s + 168, 2); near(s + 215, 2); near(s + 326, 2); near(s + 328, 25); near(s + 390, 2); }   // (his hands' sides, the stick's side and its blade's yaw; his number, team, name, colours, kind; his face's codes)
  for (int i = 0; i < ngk; i++) { const int64_t g = 25 + (int64_t)nsk * SKF + (int64_t)i * GKF; near(g + 180, 1); near(g + 293, GKF - 293); }
  near(arO + 18, 2); near(arO + 22, 56); near(arO + 79, 1); near(arO + ARF, N - arO - ARF);   // (the phase and whose goal; the nets, names, crests, the score, the period - the clock blended; what's painted on the ice)
  return o; }
// a player's still for a card or a panel (scripts/gui/studio.gd): asked for by key (spec: JSON - nm, j, s, k (skin),
// g (a goalie), r (shoots right), num, tm (his club), pose, turn); the game's thread poses him (a couple a frame) and
// portraits() hands over the ones done since: key -> {w: his world (as world()), crest: his club's crest (RGBA)}
void ChlGame::portrait(const String &key, const String &spec) { chlb::portraitAsk(key.utf8().get_data(), spec.utf8().get_data()); }
Dictionary ChlGame::portraits() {
  std::vector<std::pair<std::string, NatWorld>> v; chlb::portraitsTake(v); Dictionary d;
  for (auto &p : v) { Dictionary e; e["w"] = natFloats(p.second); PackedByteArray b;
    if (p.second.crest[0]) { const std::vector<uint8_t> &px = *p.second.crest[0]; b.resize((int64_t)px.size()); memcpy(b.ptrw(), px.data(), px.size()); }
    e["crest"] = b; d[String::utf8(p.first.c_str())] = e; }
  return d; }
static PackedFloat32Array natFloats(const NatWorld &W) {
  PackedFloat32Array a;
  if (!W.on) { a.resize(1); a.set(0, 0.f); return a; }
  const int SKF = 408, GKF = 324, ARF = 80, FXH = 40, RGF = 14; const NatFx &X = W.fx; const int nS = (int)(X.spray.size() / 5);
  const int64_t arO = 25 + (int64_t)W.sk.size() * SKF + (int64_t)W.gk.size() * GKF;
  a.resize(arO + ARF + FXH + (int64_t)X.ring.size() * RGF + nS * 5); float *o = a.ptrw();
  { float *q = o + arO + ARF;   // (then what's painted on the ice and the snow: nat_fx.gd)
    q[0] = (float)X.ring.size(); q[1] = (float)nS; q[2] = X.fo ? 1.f : 0.f; memcpy(q + 3, X.foR, 24); q[9] = X.tgt ? 1.f : 0.f; memcpy(q + 10, X.tg, 12); q[13] = (float)X.tgK;
    q[14] = (float)X.lamp; q[15] = X.aim ? 1.f : 0.f; memcpy(q + 16, X.aimP, 8); memcpy(q + 18, X.aimT, 8); q[20] = X.aimW; q[21] = (float)X.aimZone; memcpy(q + 22, X.aimO, 56);
    for (int k = 36; k < FXH; k++) q[k] = 0;
    q += FXH;
    for (const NatRing &R : X.ring) { q[0] = R.x; q[1] = R.y; q[2] = R.r; q[3] = R.w; q[4] = R.f; q[5] = R.fill; for (int k = 0; k < 4; k++) { q[6 + k] = R.c[k] / 255.f; q[10 + k] = R.rest[k] / 255.f; } q += RGF; }
    if (nS) memcpy(q, X.spray.data(), (size_t)nS * 5 * 4); }
  { float *q = o + arO; const NatArena &A = W.ar;
    memcpy(q, A.eye, 12); memcpy(q + 3, A.puck, 12); q += 6;
    for (const uint8_t *c : {A.home, A.homeS, A.away, A.awayS}) for (int k = 0; k < 3; k++) *q++ = c[k] / 255.f;
    q[0] = (float)A.phase; q[1] = (float)A.cel; q[2] = A.goalT; q[3] = A.hitFl; q[4] = (float)A.empty; q[5] = (float)A.homeTi; q += 6;
    memcpy(q, A.nb, sizeof A.nb); q += 8; memcpy(q, A.bt, sizeof A.bt); q += 10;   // (then the nets: their bulges, their bottles)
    for (int k = 0; k < 16; k++) { q[k] = (float)(unsigned char)A.hn[k]; q[16 + k] = (float)(unsigned char)A.an[k]; } q += 32;   // (and the teams' names)
    q[0] = (float)(W.crest[0] ? W.crestId[0] : 0); q[1] = (float)(W.crest[1] ? W.crestId[1] : 0);
    q[2] = A.score[0]; q[3] = A.score[1]; q[4] = A.clock; q[5] = (float)A.per; }   // (the scoreboard: the score, the clock, the period)
  o[0] = 1; o[1] = (float)W.sk.size(); o[2] = (float)W.gk.size(); memcpy(o + 3, W.m16, 64); memcpy(o + 19, W.camF, 12); memcpy(o + 22, W.half, 12); o += 25;
  for (const NatSk &n : W.sk) { float *q = o;
    memcpy(q, n.bone, sizeof n.bone); q += 144; memcpy(q, n.hand, sizeof n.hand); q += 24; q[0] = n.flip[0]; q[1] = n.flip[1]; q += 2; memcpy(q, n.foot, sizeof n.foot); q += 24;
    memcpy(q, n.head, 48); q += 12; memcpy(q, n.top, 12); q += 3; memcpy(q, n.blade, 12); q += 3; memcpy(q, n.sd, 12); q += 3; q[0] = n.side; q[1] = n.bladeYaw; q[2] = n.s; q += 3;
    for (int i = 0; i < 36; i++) for (int c = 0; c < 3; c++) *q++ = n.col[i][c];
    q[0] = (float)n.num; q[1] = (float)n.team; q += 2; for (int k = 0; k < 12; k++) *q++ = (float)(unsigned char)n.nm[k];
    for (const uint8_t *c : {n.numC, n.numO, n.numSh, n.lace}) for (int k = 0; k < 3; k++) *q++ = c[k];
    q[0] = (float)n.kind; q += 1;   // (who he is: on the ice, the bench, an official)
    memcpy(q, n.fw, 31 * 4); q += 31; memcpy(q, n.eyeS, 6 * 4); q += 6;   // (his face: the head's offsets, his eyes)
    q[0] = (float)(n.face + 16 * n.brow + 256 * n.eyeC + 4096 * n.hair); q[1] = (float)(n.hairC[0] + 256 * n.hairC[1] + 65536 * n.hairC[2]); q[2] = n.wt; q[3] = n.bld;   // (and his build)
    memcpy(q + 4, n.fw + 31, 8 * 4); q[12] = n.eyeS[6]; q[13] = n.eyeS[7];   // (394-401: his heritage's bones, the offsets 31-38; 402-403: the eyes' fold, the lids' fullness)
    o += SKF; }
  for (const NatGk &n : W.gk) { float *q = o;
    memcpy(q, n.v, sizeof n.v); q += 144; memcpy(q, n.gm, 48); q += 12; memcpy(q, n.bm, 48); q += 12; memcpy(q, n.hm, 48); q += 12; q[0] = n.low; q[1] = n.s; q += 2;
    for (int i = 0; i < 25; i++) for (int c = 0; c < 3; c++) *q++ = n.gmc[i][c];
    for (int i = 0; i < 12; i++) for (int c = 0; c < 3; c++) *q++ = n.role[i][c];
    *q++ = (float)n.mstyle;
    q[0] = (float)n.num; q[1] = (float)n.team; q += 2; for (int k = 0; k < 12; k++) *q++ = (float)(unsigned char)n.nm[k];
    for (const uint8_t *c : {n.numC, n.numO, n.lace, n.collar, n.vneck}) for (int k = 0; k < 3; k++) *q++ = c[k];
    o += GKF; }
  return a; }
