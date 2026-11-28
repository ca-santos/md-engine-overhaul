// Read-only: where is the picture of an aircraft variant stored? For one variant of every distinct aircraft type among the eligible wings of the open raid, print every string (C string, or libc++ std::string at the pointer or at pointer+0x10)
// reachable from variant+0..0x700 that looks like an icon / sprite / entity name. Owner wants the picture per model (F-16C, P-3 Orion...), not per archetype.
#include <set>
#include <cstring>
#include "mk_airstrike.h"
#include "nf_inject.h"
static bool printable(const char *s, size_t n) { if (n < 4) return false; for (size_t i = 0; i < n; i++) if ((unsigned char)s[i] < 32 || (unsigned char)s[i] > 126) return false; return true; }
static std::string str_at(uint64_t a) {   // libc++ std::string at a, else C string at a
    uint8_t f[24]; if (!mag::ptr_like(a) || !mag::rd(a, f, 24)) return ""; char buf[200] = {0};
    if (f[0] & 1) { uint64_t n = 0, d = 0; memcpy(&n, f + 8, 8); memcpy(&d, f + 16, 8); if (n > 0 && n < 190 && mag::ptr_like(d) && mag::rd(d, buf, n) && printable(buf, n)) return buf; }
    else { size_t n = f[0] >> 1; if (n > 3 && n <= 22) { memcpy(buf, f + 1, n); if (printable(buf, n)) return buf; } }
    if (mag::rd(a, buf, 120)) { buf[120] = 0; size_t n = strlen(buf); if (printable(buf, n)) return buf; }
    return "";
}
extern "C" void nf_inject_main(const NfEnv *env) {
    setenv("NF_DATA_DIR", "/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/build/game/modkit/plugins/missile-system/data", 0);
    uintptr_t mgr = env->mgr; if (!mgr) { mk_log("INJ ICON no raid manager (open the raid setup window first)"); return; }
    std::vector<air::BaseRow> rows; std::map<uintptr_t, air::Plane> planes; air::bases_of_player(mgr + 0x58, mgr, rows, &planes); int shown = 0;
    for (auto &kv : planes) { uintptr_t v = kv.second.variant; if (!v || shown >= 8) continue; shown++; mk_log("INJ ICON variant %p '%s' type '%s'", (void *)v, kv.second.name.c_str(), kv.second.type_key.c_str());
        for (int k = 0; k < 0x700; k += 8) { uint64_t q = 0; if (!mag::rd(v + k, &q, 8)) continue; std::string s = str_at(v + k); if (!s.empty()) mk_log("INJ ICON   +%x inline '%s'", k, s.c_str());
            if (mag::ptr_like(q)) { for (int off : {0, 0x10, 0x20, 0x28}) { std::string t = str_at(q + off); if (t.empty()) continue; if (t.find("gfx/") != std::string::npos || t.find("GFX_") != std::string::npos || t.find(".dds") != std::string::npos || t.find("entity") != std::string::npos || t.find("icon") != std::string::npos) mk_log("INJ ICON   +%x -> +%x '%s'", k, off, t.c_str()); } } } }
    mk_log("INJ ICON done (%d variants)", shown);
}
