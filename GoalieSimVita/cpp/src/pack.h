// CHL 2026 native - the data pack: the big extras (sharper textures and font, the sculpted player bodies) that live
// beside the app instead of inside it, in your data folder's pack/ (Android: /storage/emulated/0/CHL2026/pack/).
// Everything in it is optional: without it, or with an old one, the game runs on what's built in.
#pragma once
#include <string>
#include <vector>
static const int PACK_VERSION = 2;     // the pack this build reads (pack/pack.txt: "CHL2026 PACK 2"; 2: the sweater cut with a yoke and collar V, the new gloves)
bool packOn();                         // a pack of the right version is there (and this platform uses it)
bool packRead(const std::string &name, std::string &out);            // a file from the pack
bool packImage(const std::string &name, int &w, int &h, std::vector<unsigned char> &rgba);   // a PNG from the pack
std::string packStatus();              // for the settings screen / log: what was found
