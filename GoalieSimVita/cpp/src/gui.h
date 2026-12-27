// CHL 2026 native - the Godot app's menus (gui.cpp). The Godot app draws the screens it knows itself, in its own
// style (CHL2026-Godot/scripts/gui/): for those the game draws nothing and reads no menu input; each frame it describes
// the screen instead (guiState: JSON - what's on it, the ids its buttons press), and Godot hands back what was
// pressed (guiPush: the same ids the game's own buttons send, through uiTap). The rest of the screens, and all of the
// game's rules, stay here. Off everywhere but the Godot app (g_guiOn).
#pragma once
#include <string>
struct J;

extern bool g_guiOn;               // the Godot app is drawing the menus it knows (set as it starts)
extern std::string g_guiJson;      // this frame's screen for it (empty: the game drew it)
extern std::string g_hudJson;      // and in a game, its HUD (hud.cpp hudGui; empty: none this frame)
extern std::string g_musJson;      // the music's now-playing pop-up (music.cpp; empty: none this frame)
extern std::string g_trJson;       // the wipe between modes (ui.cpp drawTrans; empty: none this frame)
extern void (*g_guiFront)();       // (the Godot app: what the game draws after this goes over its menus - what came
                                   // before, the 3D and any picture behind a screen, under them)
bool guiOwns();                    // the screen on now is one the Godot app draws
void guiFrame();                   // (drawMenu, on those screens) describe it into g_guiJson
void guiPush(const std::string &key, const std::string &id);   // pressed in Godot (any thread): key = the screen it was on
void guiDrain();                   // (menuPad, the game's thread) do what was pressed, if still on that screen

// each mode's own screens (ut_draw.cpp, pro_draw.cpp): true if it's one of theirs that Godot draws; o: its details
bool utGuiOwns(); void utGui(J &o);
bool proGuiOwns(); void proGui(J &o); void proGuiBackdrop();   // (behind Be a Pro's: the apartment)
// a screen's part, where one screen has several (Be a Pro's "main": the apartment as you walk round it, its panels -
// the front door, the store, the counter, the computer, a call - or the phone): its key is mode|screen|part
std::string proGuiSub();
// (a screen Godot draws whose input stays the game's: Be a Pro's apartment as you walk round it - its HUD)
bool guiPassive(); bool proGuiPassive();
