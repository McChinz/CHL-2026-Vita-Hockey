// CHL 2026 native - the Godot app's menus: see gui.h
#include "gui.h"
#include "menu.h"
#include "game.h"
#include "json.h"
#include <deque>
#include <mutex>

bool g_guiOn = false;
std::string g_guiJson, g_hudJson, g_musJson, g_trJson;
void (*g_guiFront)() = nullptr;
static std::mutex g_mx;
static std::deque<std::pair<std::string, std::string>> g_q;

bool menuGuiOwns(); std::string menuGuiKey(); void menuGui(J &o);   // (menu.cpp: the screens every mode shares)
static std::string key() { if (state == ST_PLAY) return "game|pause";
  if (menuGuiOwns()) return menuGuiKey();
  std::string s = mode == "pro" ? proGuiSub() : std::string(); return mode + "|" + screen + (s.empty() ? "" : "|" + s); }
bool guiPassive() { return guiOwns() && mode == "pro" && proGuiPassive(); }

void pauseGui(J &o);   // (ui.cpp)
bool guiOwns() {
  if (!g_guiOn) return false;
  if (state == ST_PLAY) return paused && SK;   // (the pause screen)
  if (state != ST_MENU && state != ST_RESULT) return false;   // (the menus, and a game's result)
  if (menuGuiOwns()) return true;
  if (mode == "ut") return utGuiOwns();
  if (mode == "pro") return proGuiOwns();
  return false; }

void guiPush(const std::string &k, const std::string &id) { std::lock_guard<std::mutex> lk(g_mx); if (g_q.size() < 32) g_q.emplace_back(k, id); }

void guiDrain() {
  std::deque<std::pair<std::string, std::string>> q; { std::lock_guard<std::mutex> lk(g_mx); q.swap(g_q); }
  for (auto &a : q) {
    if (!guiOwns() || a.first != key()) continue;   // (pressed on a screen that's gone: dropped)
    uiTap(a.second); }
}

void guiFrame() {
  J o = J::obj(); o["key"] = key(); o["mode"] = mode; o["screen"] = screen;
  if (state == ST_PLAY) { o["bg"] = "game"; pauseGui(o); }   // (the game behind it, held and soft)
  else if (menuGuiOwns()) menuGui(o);
  else { if (mode == "pro") proGuiBackdrop();   // (the 3D behind a screen, where it has one of its own)
    if (mode == "ut") utGui(o); else if (mode == "pro") proGui(o); }
  if (modal.on) { J &m = o["modal"]; m["t"] = modal.t; m["s"] = modal.s; }
  g_guiJson = o.dump(); }
