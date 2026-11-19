// Scans the first launcher ship (+0x88 definition) and the first missile variant for ASCII strings (inline or behind pointers) to find the class / archetype / generation names.
#include <set>
#include "mk_magazine.h"
#include "nf_inject.h"
static void scan(const char *tag, uintptr_t base, int len) {
    std::set<std::string> seen;
    for (int off = 0; off < len; off += 8) { uint64_t p = 0; if (!mag::rd(base + off, &p, 8)) continue; char buf[96] = {0};
        if (mag::ptr_like(p) && mag::rd(p, buf, 64)) { int n = 0; while (n < 64 && buf[n] >= 32 && buf[n] < 127) n++; if (n >= 6 && n < 64 && seen.insert(std::string(buf, n)).second) mk_log("INJ %s +0x%x -> \"%.*s\"", tag, off, n, buf); }
        char in[24] = {0}; memcpy(in, &p, 8); int n = 0; while (n < 8 && in[n] >= 32 && in[n] < 127) n++; if (n >= 6) mk_log("INJ %s +0x%x inline \"%.*s\"", tag, off, n, in); }
}
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships); if (ships.empty()) return; uint64_t def = 0; mag::rd(ships[0].ship + 0x88, &def, 8); mk_log("INJ ship '%s' definition %p", ships[0].name.c_str(), (void *)def);
    scan("ship", ships[0].ship, 0x800); if (mag::ptr_like(def)) scan("shipdef", def, 0x300);
    auto v = mag::by_variant(ships); if (!v.empty()) { mk_log("INJ variant %p '%s'", (void *)v[0].equip, v[0].name.c_str()); scan("variant", v[0].equip, 0x700); uint64_t arch = 0; mag::rd(v[0].equip + 0x3e0, &arch, 8); if (mag::ptr_like(arch)) scan("variant.type(+0x3e0)", arch, 0x200); }
}
