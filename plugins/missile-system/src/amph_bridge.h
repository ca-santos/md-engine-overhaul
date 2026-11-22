// Bridge from the missile-system plugin to the amphibious-ops plugin (separate dylib, loaded next to this one). Plugins do not export symbols globally, so the other dylib is looked up by
// path (../amphibious-ops/amphibious_ops.dylib relative to this dylib) with RTLD_NOLOAD. All functions are no-ops when the amphibious plugin is not loaded.
#pragma once
#include <dlfcn.h>
#include <string>
static inline void *amph_plugin() {
    static void *h = nullptr; static bool tried = false; if (tried) return h; tried = true; Dl_info di;
    if (dladdr((void *)&amph_plugin, &di) && di.dli_fname) { std::string p = di.dli_fname; size_t a = p.rfind('/'); if (a != std::string::npos) { std::string dir = p.substr(0, a); size_t b = dir.rfind('/'); if (b != std::string::npos) h = dlopen((dir.substr(0, b) + "/amphibious-ops/amphibious_ops.dylib").c_str(), RTLD_NOLOAD | RTLD_NOW); } }
    return h;
}
// called every frame (also while the game is paused): lets the amphibious plugin remember the divisions the player selected (the engine drops the selection when a task force is selected)
static inline void amph_poll() { static void (*f)() = nullptr; static bool tried = false; if (!tried) { tried = true; void *h = amph_plugin(); if (h) f = (void (*)())dlsym(h, "mk_amph_poll"); } if (f) f(); }
