// CHL 2026 native - the data pack (see pack.h)
#include "pack.h"
#include "platform.h"
#include <cstdlib>
#include <cstdio>
bool pngDecode(const std::string &f, int &w, int &h, std::string &out, std::string *why);   // (logos.cpp)
std::string plat_asset_dir();                                                                // (music.h)
static int g_state = -1; static std::string g_status = "no pack";
// Android reads the pack; the Vita doesn't (its memory and GPU are sized for the built-in textures); the PC test builds
// do when asked (CHL_PACK=1)
static bool platformWants() {
#if defined(__ANDROID__) || defined(CHL_GODOT)
  return true;
#else
  const char *e = getenv("CHL_PACK"); return e && atoi(e) != 0;
#endif
}
// where the pack is: the one built into the app (its assets' pack/: the Android APK's) if it has one this game can read,
// else your data folder's pack/
static std::string g_base;
static int packVersionAt(const std::string &dir) {
  std::string t; if (!plat_read_file(dir + "pack.txt", t)) return -1;
  int v = 0; return sscanf(t.c_str(), "CHL2026 PACK %d", &v) == 1 ? v : 0; }
bool packOn() {
  if (g_state >= 0) return g_state == 1; g_state = 0;
  if (!platformWants()) { g_status = "pack not used on this system"; return false; }
  const std::string inApp = plat_asset_dir() + "pack/", yours = plat_data_dir() + "pack/";
  const int va = packVersionAt(inApp), vy = packVersionAt(yours);
  if (va == PACK_VERSION) { g_base = inApp; g_status = "pack " + std::to_string(va) + " in use (built into the app)"; }
  else if (vy == PACK_VERSION) { g_base = yours; g_status = "pack " + std::to_string(vy) + " in use (your data folder's)"; }
  else {
    const int v = vy >= 0 ? vy : va;
    g_status = v < 0 ? "no pack (pack/pack.txt not found)" : v == 0 ? "pack.txt not recognised" : "pack version " + std::to_string(v) + ", this game needs " + std::to_string(PACK_VERSION);
    plat_log("data pack: " + g_status); return false; }
  g_state = 1; plat_log("data pack: " + g_status); return true; }
bool packRead(const std::string &name, std::string &out) { return packOn() && plat_read_file(g_base + name, out); }
bool packImage(const std::string &name, int &w, int &h, std::vector<unsigned char> &rgba) {
  std::string f, px, why; if (!packRead(name, f)) return false;
  if (!pngDecode(f, w, h, px, &why)) { plat_log("data pack: " + name + " unreadable (" + why + ")"); return false; }
  rgba.assign(px.begin(), px.end()); return true; }
std::string packStatus() { packOn(); return g_status; }
