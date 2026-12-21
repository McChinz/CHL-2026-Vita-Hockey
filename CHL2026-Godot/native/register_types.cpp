// CHL 2026 in Godot: the native library's entry (chl.gdextension)
#include "chl_game.h"
#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

static void init_chl(ModuleInitializationLevel level) { if (level == MODULE_INITIALIZATION_LEVEL_SCENE) GDREGISTER_CLASS(ChlGame); }
static void term_chl(ModuleInitializationLevel level) { (void)level; }

extern "C" GDExtensionBool GDE_EXPORT chl_library_init(GDExtensionInterfaceGetProcAddress get, GDExtensionClassLibraryPtr lib, GDExtensionInitialization *init) {
  GDExtensionBinding::InitObject o(get, lib, init);
  o.register_initializer(init_chl); o.register_terminator(term_chl); o.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
  return o.init(); }
