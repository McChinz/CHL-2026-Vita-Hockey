// CHL 2026 native - the data pack: the big extras (sharper textures and font, the sculpted player bodies). The Android
// APK carries it inside (its assets' pack/, put there when GitHub builds it), so there's nothing to install; a pack in
// your data folder's pack/ (Android: /storage/emulated/0/CHL2026/pack/) is used only when the app has none of its own
// (a build made without one). Everything in it is optional: without it, or with an old one, the game runs on what's
// built in.
#pragma once
#include <string>
#include <vector>
static const int PACK_VERSION = 4;     // the pack this build reads (pack/pack.txt: "CHL2026 PACK 4"; 2: the sweater cut with a yoke and collar V, the new gloves; 3: stripes in narrow bands for the sweater styles, smaller gloves; 4: the goalie in his club's sweater design, a squarer chest protector)
bool packOn();                         // a pack of the right version is there (and this platform uses it)
bool packRead(const std::string &name, std::string &out);            // a file from the pack
bool packImage(const std::string &name, int &w, int &h, std::vector<unsigned char> &rgba);   // a PNG from the pack
std::string packStatus();              // for the settings screen / log: what was found
