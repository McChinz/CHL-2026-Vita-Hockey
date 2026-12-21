// CHL 2026 native - the data pack (see pack.h)
#include "pack.h"
#include "platform.h"
#include <cstdlib>
#include <cstdio>
bool pngDecode(const std::string &f, int &w, int &h, std::string &out, std::string *why);   // (logos.cpp)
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
bool packOn() {
  if (g_state >= 0) return g_state == 1; g_state = 0;
  if (!platformWants()) { g_status = "pack not used on this system"; return false; }
  std::string t; if (!plat_read_file(plat_data_dir() + "pack/pack.txt", t)) { g_status = "no pack (pack/pack.txt not found)"; plat_log("data pack: " + g_status); return false; }
  int v = 0; if (sscanf(t.c_str(), "CHL2026 PACK %d", &v) != 1) { g_status = "pack.txt not recognised"; plat_log("data pack: " + g_status); return false; }
  if (v != PACK_VERSION) { g_status = "pack version " + std::to_string(v) + ", this game needs " + std::to_string(PACK_VERSION); plat_log("data pack: " + g_status); return false; }
  g_state = 1; g_status = "pack " + std::to_string(v) + " in use"; plat_log("data pack: " + g_status); return true; }
bool packRead(const std::string &name, std::string &out) { return packOn() && plat_read_file(plat_data_dir() + "pack/" + name, out); }
bool packImage(const std::string &name, int &w, int &h, std::vector<unsigned char> &rgba) {
  std::string f, px, why; if (!packRead(name, f)) return false;
  if (!pngDecode(f, w, h, px, &why)) { plat_log("data pack: " + name + " unreadable (" + why + ")"); return false; }
  rgba.assign(px.begin(), px.end()); return true; }
std::string packStatus() { packOn(); return g_status; }
