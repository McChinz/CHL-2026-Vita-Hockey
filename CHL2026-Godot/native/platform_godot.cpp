// CHL 2026 in Godot - the game's platform layer (platform.h) when it runs inside the Godot app.
//
// The whole game - menus, Quick Play, Be a Pro, Ultimate Franchise, the league, the settings, the HUD - is the same C++
// as the Android build, running its own loop on its own thread. What it draws each frame is recorded here (exactly
// what platform_gles.cpp would have sent to GL) and handed over to Godot's thread, which draws it (chl_game.cpp).
// The two run a frame apart: while Godot draws one frame, the game works out the next.
//
// Files: your data folder (saves, logs, your own logos and music) and the game's assets folder (the soundtrack,
// logos, looks; the data pack is copied into data/pack/) are real folders, picked by the Godot side (game.gd).
// Sound: the game's own synthesized sounds and its soundtrack decoder (Android's MP3 decoder), mixed by the game's
// mixer and pulled by Godot's audio stream.
#include "chl_bridge.h"
#include "canvas.h"
#include "audio.h"
#include "music.h"
#include "font_atlas.h"
#include "pack.h"
#include "game.h"
#include "gui.h"
#include <deque>
#include "json.h"
#include "menu.h"
#include <zlib.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#ifdef __ANDROID__
#include <android/log.h>
#include <media/NdkMediaExtractor.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaFormat.h>
#endif

void appInit();
void frameStep(bool draw);

namespace chlb { bool g_nativeWorld = false; }
using namespace chlb;

static std::string g_data, g_assets;
static std::mutex g_mx; static std::condition_variable g_cv;
static Frame g_rec, g_ready; static bool g_hasReady = false; static uint64_t g_seq = 0;
static std::vector<Cmd> g_pendFree; static std::vector<TexUp> g_pendTex;   // (sent with the next frame, even if made between frames)
static std::atomic<bool> g_quit{false}, g_started{false};
static std::thread g_game, g_mus, g_synth;
static std::mutex g_inMx; static Pad g_inPad; static Touch g_inTouch;
static float g_clip[4] = {0, 0, 0, 0};
static bool g_texSet[10] = {false};
struct Sig { int n = -1; uint32_t ver = 0; const void *data = nullptr; int mode = 0, tex = 0; };
static std::unordered_map<const void *, Sig> g_sent;
static std::mutex g_fontMx; static int g_fontW = 0, g_fontH = 0; static std::vector<uint8_t> g_font;

// ---- time and the log
double plat_now_ms() { using namespace std::chrono; return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count(); }
void plat_log(const std::string &s) {
#ifdef __ANDROID__
  __android_log_print(ANDROID_LOG_INFO, "CHL2026", "%s", s.c_str());
#else
  fprintf(stderr, "CHL: %s\n", s.c_str());
#endif
  if (g_data.empty()) return; FILE *f = fopen((g_data + "log.txt").c_str(), "a"); if (f) { fputs(s.c_str(), f); fputc('\n', f); fclose(f); } }

// ---- files (real folders)
bool plat_read_file(const std::string &path, std::string &out) {
  FILE *f = fopen(path.c_str(), "rb"); if (!f) return false;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  out.resize(n > 0 ? n : 0); size_t got = n > 0 ? fread(&out[0], 1, n, f) : 0; fclose(f); out.resize(got); return true; }
bool plat_write_file(const std::string &path, const std::string &data) {
  std::string tmp = path + ".tmp"; FILE *f = fopen(tmp.c_str(), "wb"); if (!f) return false;
  bool ok = fwrite(data.data(), 1, data.size(), f) == data.size(); fflush(f); fsync(fileno(f)); fclose(f);
  if (ok) { remove(path.c_str()); ok = rename(tmp.c_str(), path.c_str()) == 0; }
  return ok; }
std::vector<std::string> plat_list_dir(const std::string &dir) {
  std::vector<std::string> o; DIR *d = opendir(dir.c_str()); if (!d) return o;
  while (dirent *e = readdir(d)) { if (e->d_name[0] == '.') continue; struct stat st; if (stat((dir + "/" + e->d_name).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) continue; o.push_back(e->d_name); }
  closedir(d); return o; }
std::string plat_data_dir() { return g_data; }
std::string plat_legacy_dir() { return g_data + "legacy/"; }
std::string plat_asset_dir() { return g_assets; }

// ---- the frame: recorded
bool plat_init() { return true; }
void plat_shutdown() {}
bool plat_running() { return !g_quit; }
bool plat_gpu3d() { return true; }
void plat_begin_frame(uint32_t clear) { g_rec.cmd.clear(); g_rec.v.clear(); g_rec.clear = clear; g_clip[0] = g_clip[1] = g_clip[2] = g_clip[3] = 0; }
static inline V3c vx(float x, float y, uint32_t c, float u = 0, float v = 0) { V3c q; q.x = x; q.y = y; q.z = 0; q.c = c; q.u = u; q.v = v; return q; }
static V3c *add2d(int tex, int n) {   // n more 2D corners with this texture (joined to the last draw when it's the same)
  if (g_rec.cmd.empty() || g_rec.cmd.back().kind != 0 || g_rec.cmd.back().tex != tex) { Cmd c; c.kind = 0; c.tex = (int8_t)tex; c.first = (uint32_t)g_rec.v.size(); c.n = 0; g_rec.cmd.push_back(c); }
  g_rec.cmd.back().n += (uint32_t)n; const size_t at = g_rec.v.size(); g_rec.v.resize(at + (size_t)n); return &g_rec.v[at]; }
void plat_tris(const float *p, const uint32_t *c, int n, float ox, float oy, float k) {
  n -= n % 3; if (n <= 0) return; V3c *o = add2d(-1, n);
  for (int i = 0; i < n; i++) o[i] = vx(p[i * 2] * k + ox, p[i * 2 + 1] * k + oy, c[i]); }
void plat_glyphs(const float *g, int n, uint32_t col, float ox, float oy, float k) {
  if (n <= 0) return; V3c *o = add2d(-2, n * 6);
  for (int i = 0; i < n; i++, g += 7, o += 6) {
    float x0 = g[0] * k + ox, y0 = g[1] * k + oy, s = g[6] * k, x1 = x0 + g[4] * s, y1 = y0 + g[5] * s;
    float u0 = g[2] / FONT_W, v0 = g[3] / FONT_H, u1 = (g[2] + g[4]) / FONT_W, v1 = (g[3] + g[5]) / FONT_H;
    o[0] = vx(x0, y0, col, u0, v0); o[1] = vx(x1, y0, col, u1, v0); o[2] = vx(x1, y1, col, u1, v1); o[3] = o[0]; o[4] = o[2]; o[5] = vx(x0, y1, col, u0, v1); } }
void plat_glyph_quads(const float *q, int n, uint32_t col) {
  if (n <= 0) return; V3c *o = add2d(-2, n * 6);
  for (int i = 0; i < n; i++, q += 12, o += 6) {
    float u0 = q[8] / FONT_W, v0 = q[9] / FONT_H, u1 = q[10] / FONT_W, v1 = q[11] / FONT_H;
    o[0] = vx(q[0], q[1], col, u0, v0); o[1] = vx(q[2], q[3], col, u1, v0); o[2] = vx(q[4], q[5], col, u1, v1); o[3] = o[0]; o[4] = o[2]; o[5] = vx(q[6], q[7], col, u0, v1); } }
void plat_tex_tris(const float *q, const uint32_t *c, int n, int tex, float ox, float oy, float k) {
  n -= n % 3; if (n <= 0 || tex < 0 || tex >= 10 || !g_texSet[tex]) return; V3c *o = add2d(tex, n);
  for (int i = 0; i < n; i++) o[i] = vx(q[i * 4] * k + ox, q[i * 4 + 1] * k + oy, c[i], q[i * 4 + 2], q[i * 4 + 3]); }
void plat_tex(int slot, int w, int h, const unsigned char *rgba) {
  if (slot < 0 || slot >= 10 || !rgba || w <= 0 || h <= 0) return; g_texSet[slot] = true;
  TexUp t; t.slot = slot; t.w = w; t.h = h; t.px.assign(rgba, rgba + (size_t)w * h * 4);
  for (auto it = g_pendTex.begin(); it != g_pendTex.end();) { if (it->slot == slot) it = g_pendTex.erase(it); else ++it; }   // (only the newest picture in a slot matters)
  g_pendTex.push_back(std::move(t)); }
void plat_clip3d(float x, float y, float w, float h) { if (w <= 0 || h <= 0) { g_clip[0] = g_clip[1] = g_clip[2] = g_clip[3] = 0; return; } g_clip[0] = x; g_clip[1] = y; g_clip[2] = w; g_clip[3] = h; }
static Cmd cmd3(int kind, const float *m16, int mode, int tex) {
  Cmd c; c.kind = (uint8_t)kind; c.mode = (uint8_t)mode; c.tex = (int8_t)(tex >= 0 && tex < 10 ? tex : -1); memcpy(c.m, m16, 64); memcpy(c.clip, g_clip, 16); return c; }
void plat_draw3d(const float *m16, const V3c *v, int n, int mode, int tex) {
  n -= n % 3; if (n <= 0) return; Cmd c = cmd3(1, m16, mode, tex); c.first = (uint32_t)g_rec.v.size(); c.n = (uint32_t)n;
  g_rec.v.insert(g_rec.v.end(), v, v + n); g_rec.cmd.push_back(c); }
void plat_draw3d_static(const float *m16, const void *key, const V3c *v, int n, int mode, int tex, uint32_t ver) {
  n -= n % 3; if (n <= 0) return; Cmd c = cmd3(2, m16, mode, tex); c.key = key;
  Sig &S = g_sent[key];
  if (S.n != n || S.ver != ver || S.data != (const void *)v) { S.n = n; S.ver = ver; S.data = v; c.first = (uint32_t)g_rec.v.size(); c.n = (uint32_t)n; g_rec.v.insert(g_rec.v.end(), v, v + n); }
  else c.n = 0;
  g_rec.cmd.push_back(c); }
static void frontFromHere() { Cmd c; c.kind = 4; g_rec.cmd.push_back(c); }   // (gui.h: what's drawn after this goes over Godot's menus)
void plat_draw3d_free(const void *key) { g_sent.erase(key); Cmd c; c.kind = 3; c.key = key; g_pendFree.push_back(c); }
// ---- players' stills for the cards (chl_game.cpp portrait): asked for on Godot's thread, posed on the game's
static std::mutex g_portMx; static std::deque<std::pair<std::string, std::string>> g_portQ; static std::vector<std::pair<std::string, NatWorld>> g_portDone;
void chlb::portraitAsk(const std::string &k, const std::string &spec) { std::lock_guard<std::mutex> lk(g_portMx); if (g_portQ.size() < 96) g_portQ.emplace_back(k, spec); }
void chlb::portraitsTake(std::vector<std::pair<std::string, NatWorld>> &out) { std::lock_guard<std::mutex> lk(g_portMx); out.swap(g_portDone); g_portDone.clear(); }
void sk3PortraitNat(NatWorld &out, const HeroSpec &hs, int pose, float turn);
static void portraitsRun() {
  for (int n = 0; n < 3; n++) { std::pair<std::string, std::string> job;
    { std::lock_guard<std::mutex> lk(g_portMx); if (g_portQ.empty()) return; job = g_portQ.front(); g_portQ.pop_front(); }
    J o = J::parse(job.second); HeroSpec hs; hs.nm = o("nm").str(); hs.j = hex(o("j").str()); hs.s = hex(o("s").str()); hs.skin = o("k").str().empty() ? skinOf(hs.nm) : hex(o("k").str());
    hs.goalie = o("g").truthy(); hs.right = o("r").truthy(); hs.num = o("num").i(-1); hs.team = o("tm").str();
    NatWorld W; sk3PortraitNat(W, hs, o("pose").i(4), (float)o("turn").num(.3));
    { std::lock_guard<std::mutex> lk(g_portMx); g_portDone.emplace_back(job.first, std::move(W)); } } }
void plat_end_frame() {
  portraitsRun();
  std::unique_lock<std::mutex> lk(g_mx);
  g_cv.wait(lk, [] { return !g_hasReady || g_quit; });   // (Godot hasn't drawn the last one yet: wait for it)
  if (g_quit) return;
  g_rec.tex.swap(g_pendTex); g_pendTex.clear();
  if (!g_pendFree.empty()) { g_rec.cmd.insert(g_rec.cmd.begin(), g_pendFree.begin(), g_pendFree.end()); g_pendFree.clear(); }
  std::swap(g_rec.nat, g_natW); g_natW.clear();   // (this frame's players, if it drew a game)
  g_rec.gui = g_guiJson;                            // (the menu screen Godot draws, if it's one of those)
  g_rec.hud = g_hudJson;                            // (and a game's HUD)
  g_rec.mus = g_musJson;                            // (and the music's pop-up)
  g_rec.tr = g_trJson;                              // (and the wipe between modes)
  g_rec.seq = ++g_seq; std::swap(g_ready, g_rec); g_hasReady = true; lk.unlock(); g_cv.notify_all();
  g_rec.tex.clear(); }

bool chlb::take(Frame &out) {
  std::lock_guard<std::mutex> lk(g_mx); if (!g_hasReady) return false;
  std::swap(out, g_ready); g_hasReady = false; g_cv.notify_all(); return true; }

// ---- input (Godot's thread writes it, the game reads it)
void chlb::setInput(const Pad &p, const Touch &t) { std::lock_guard<std::mutex> lk(g_inMx); g_inPad = p; g_inTouch = t; }
void plat_input(Pad &pad, Touch &touch) { std::lock_guard<std::mutex> lk(g_inMx); pad = g_inPad; touch = g_inTouch; }
bool chlb::quitAsked() { std::lock_guard<std::mutex> lk(g_inMx); return (g_inPad.btn & B_START) && (g_inPad.btn & B_SELECT); }

// ---- sound
int snd_play(int id, float vol, float rate, bool loop) { return au_play(id, vol, rate, loop); }
void snd_set(int v, float vol) { au_set(v, vol); }
void snd_stop(int v) { au_stop(v); }
void chlb::mixAudio(int16_t *out, int frames, int rate) { if (!g_started) { memset(out, 0, (size_t)frames * 4); return; } au_mix(out, frames, rate); }

// the soundtrack's decoder
#ifdef __ANDROID__
struct MDec { AMediaExtractor *ex = nullptr; AMediaCodec *co = nullptr; int fd = -1; int ch = 2; bool inEnd = false, outEnd = false; std::vector<int16_t> left; size_t lpos = 0; };
void mdec_close(MDec *d) {
  if (!d) return; if (d->co) { AMediaCodec_stop(d->co); AMediaCodec_delete(d->co); } if (d->ex) AMediaExtractor_delete(d->ex);
  if (d->fd >= 0) close(d->fd); delete d; }
MDec *mdec_open(const std::string &path, int *rate, std::string *err) {
  MDec *d = new MDec(); off64_t len = 0;
  d->fd = open(path.c_str(), O_RDONLY); if (d->fd >= 0) { struct stat st; fstat(d->fd, &st); len = st.st_size; }
  if (d->fd < 0) { if (err) *err = "MISSING: " + path; mdec_close(d); return nullptr; }
  d->ex = AMediaExtractor_new();
  if (AMediaExtractor_setDataSourceFd(d->ex, d->fd, 0, len) != AMEDIA_OK) { if (err) *err = "CAN'T READ: " + path; mdec_close(d); return nullptr; }
  for (size_t i = 0; i < AMediaExtractor_getTrackCount(d->ex); i++) {
    AMediaFormat *f = AMediaExtractor_getTrackFormat(d->ex, i); const char *mime = nullptr; AMediaFormat_getString(f, AMEDIAFORMAT_KEY_MIME, &mime);
    if (mime && !strncmp(mime, "audio/", 6)) { int32_t r = 44100, c = 2; AMediaFormat_getInt32(f, AMEDIAFORMAT_KEY_SAMPLE_RATE, &r); AMediaFormat_getInt32(f, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &c);
      d->co = AMediaCodec_createDecoderByType(mime);
      if (d->co && AMediaCodec_configure(d->co, f, nullptr, nullptr, 0) == AMEDIA_OK && AMediaCodec_start(d->co) == AMEDIA_OK) { AMediaExtractor_selectTrack(d->ex, i); *rate = r; d->ch = std::max(1, (int)c); AMediaFormat_delete(f); return d; }
      if (d->co) { AMediaCodec_delete(d->co); d->co = nullptr; } }
    AMediaFormat_delete(f); }
  if (err) *err = "NO DECODER: " + path; mdec_close(d); return nullptr; }
int mdec_read(MDec *d, int16_t *out, int maxFrames) {
  int got = 0;
  for (int spins = 0; got < maxFrames && spins < 400; spins++) {
    if (d->lpos < d->left.size()) { const size_t n = std::min((size_t)(maxFrames - got) * 2, d->left.size() - d->lpos); memcpy(out + got * 2, &d->left[d->lpos], n * 2); d->lpos += n; got += (int)(n / 2); continue; }
    if (d->outEnd) break;
    if (!d->inEnd) { ssize_t ib = AMediaCodec_dequeueInputBuffer(d->co, 2000);
      if (ib >= 0) { size_t cap = 0; uint8_t *buf = AMediaCodec_getInputBuffer(d->co, (size_t)ib, &cap); ssize_t n = AMediaExtractor_readSampleData(d->ex, buf, cap);
        if (n < 0) { AMediaCodec_queueInputBuffer(d->co, (size_t)ib, 0, 0, 0, AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM); d->inEnd = true; }
        else { AMediaCodec_queueInputBuffer(d->co, (size_t)ib, 0, (size_t)n, AMediaExtractor_getSampleTime(d->ex), 0); AMediaExtractor_advance(d->ex); } } }
    AMediaCodecBufferInfo info; ssize_t ob = AMediaCodec_dequeueOutputBuffer(d->co, &info, 2000);
    if (ob >= 0) { size_t cap = 0; uint8_t *buf = AMediaCodec_getOutputBuffer(d->co, (size_t)ob, &cap);
      const int16_t *s = (const int16_t *)(buf + info.offset); const size_t ns = (size_t)info.size / 2, fr = ns / (size_t)d->ch;
      d->left.resize(fr * 2); d->lpos = 0;
      for (size_t i = 0; i < fr; i++) { d->left[i * 2] = s[i * d->ch]; d->left[i * 2 + 1] = s[i * d->ch + (d->ch > 1 ? 1 : 0)]; }
      AMediaCodec_releaseOutputBuffer(d->co, (size_t)ob, false);
      if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) d->outEnd = true; }
    else if (ob == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) { AMediaFormat *f = AMediaCodec_getOutputFormat(d->co); int32_t c = d->ch; AMediaFormat_getInt32(f, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &c); d->ch = std::max(1, (int)c); AMediaFormat_delete(f); } }
  return got; }
#else
struct MDec { int x; };   // (the PC build of the Godot app: no soundtrack decoder - the game plays on without music)
MDec *mdec_open(const std::string &path, int *, std::string *err) { if (err) *err = "NO DECODER ON THIS SYSTEM: " + path; return nullptr; }
int mdec_read(MDec *, int16_t *, int) { return 0; }
void mdec_close(MDec *d) { delete d; }
#endif

// ---- the font's picture: the data pack's sharp one (twice the size, the same letters in the same places) or the
// game's own
static void loadFont() {
  std::lock_guard<std::mutex> lk(g_fontMx);
  { int w = 0, h = 0; std::vector<unsigned char> px;
    if (packImage("font.png", w, h, px) && w == FONT_W * 2 && h == FONT_H * 2) { g_fontW = w; g_fontH = h; g_font.assign(px.begin(), px.end()); return; } }
  std::vector<unsigned char> a((size_t)FONT_W * FONT_H); uLongf len = (uLongf)a.size();
  if (uncompress(a.data(), &len, FONT_Z, FONT_Z_LEN) != Z_OK) return;
  g_font.resize(a.size() * 4); for (size_t i = 0; i < a.size(); i++) { g_font[i * 4] = g_font[i * 4 + 1] = g_font[i * 4 + 2] = 255; g_font[i * 4 + 3] = a[i]; }
  g_fontW = FONT_W; g_fontH = FONT_H; }
void chlb::fontAtlas(int &w, int &h, std::vector<uint8_t> &rgba) { std::lock_guard<std::mutex> lk(g_fontMx); w = g_fontW; h = g_fontH; rgba = g_font; }

// ---- starting and stopping
extern bool g_autoplay;   // (sk_play.cpp)
static std::string slash(std::string d) { if (!d.empty() && d.back() != '/') d += '/'; return d; }
void chlb::start(const std::string &dataDir, const std::string &assetDir) {
  if (g_started.exchange(true)) return;
  g_data = slash(dataDir); g_assets = slash(assetDir); g_guiOn = getenv("CHL_NO_GUI") == nullptr; g_natAptOn = getenv("CHL_NO_NATAPT") == nullptr; g_guiFront = frontFromHere;   // (Godot draws the menus it knows: gui.h)
  mkdir(g_data.c_str(), 0777); for (const char *sub : {"logos", "music", "legacy", "pack"}) mkdir((g_data + sub).c_str(), 0777);
  plat_log("CHL 2026 (Godot): data folder " + g_data + ", assets " + g_assets);
  g_synth = std::thread([] { au_synth_all(); });
  g_game = std::thread([] {
    loadFont(); mus_init();
    g_mus = std::thread([] { while (!g_quit) { mus_pump(); usleep(5000); } });
    g_rng.s ^= (uint64_t)(plat_now_ms() * 1000) | 1; appInit();
    if (getenv("CHL_AUTOPLAY")) g_autoplay = true;   // (tests: the AI plays your man too - recordings of a game)
    while (!g_quit) frameStep(true); });
}
bool chlb::running() { return g_started && !g_quit; }
void chlb::stop() {
  if (!g_started) return; { std::lock_guard<std::mutex> lk(g_mx); g_quit = true; } g_cv.notify_all();
  if (g_game.joinable()) g_game.join(); if (g_mus.joinable()) g_mus.join(); if (g_synth.joinable()) g_synth.join(); }
