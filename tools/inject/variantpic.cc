// Read-only: where does a missile variant (and its archetype) keep the name of its picture? Scans the variant object and the archetype for strings (direct or one pointer away) that look like sprite names.
#include <set>
#include "mk_magazine.h"
#include "nf_inject.h"
static bool printable(const std::string &s) { if (s.size() < 3 || s.size() > 80) return false; for (unsigned char c : s) if (c < 32 || c > 126) return false; return true; }
static void scan(const char *label, uintptr_t obj, int span) {
    for (int off = 0; off < span; off += 8) { std::string s = mag::read_std_string(obj + off); if (printable(s)) mk_log("INJ variantpic: %s+0x%x \"%s\"", label, off, s.c_str());
        uint64_t p = 0; if (mag::rd(obj + off, &p, 8) && mag::ptr_like(p)) for (int o2 : {0, 8, 0x10, 0x18, 0x20, 0x28, 0x30, 0x38, 0x40, 0x48, 0x50, 0x58}) { std::string t = mag::read_std_string(p + o2); if (printable(t) && (t.find("GFX") != std::string::npos || t.find("missile") != std::string::npos || t.find("icon") != std::string::npos)) { mk_log("INJ variantpic: %s+0x%x -> +0x%x \"%s\"", label, off, o2, t.c_str()); break; } } }
}
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int pc = mk::player_country(); std::vector<mag::Ship> ships; mag::player_ships(ships, true); std::set<std::string> done;
    for (auto &s : ships) for (auto &w : s.wings) { std::string n = mag::variant_name(w.equip); if (!w.equip || !done.insert(n).second || done.size() > 3) continue; mk_log("INJ variantpic: variant %s %p", n.c_str(), (void *)w.equip); scan("variant", w.equip, 0x500);
        uint64_t arch = 0; mag::rd(w.equip + 0x3e0, &arch, 8); if (mag::ptr_like(arch)) scan("arch", arch, 0x200); }
    (void)sl; (void)pc;
}
