// Looks for the integer 7115 (the port the idle rule ordered) in the Porter's fleet object and in the movement sub-objects it points to (first 0x600 bytes of each), to find the movement destination field.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); if (ships.empty()) return; uint64_t fl = 0; mag::rd(ships[0].ship + 0x6f0, &fl, 8); int hits = 0;
    auto scan = [&](uintptr_t base, const char *tag) { for (int off = 0; off < 0x600 && hits < 20; off += 4) { int v = 0; if (mag::rd(base + off, &v, 4) && v == 7115) { mk_log("INJ found 7115 at %s+0x%x", tag, off); hits++; } } };
    scan(fl, "fleet"); for (int off = 0; off < 0x600; off += 8) { uint64_t p = 0; if (mag::rd(fl + off, &p, 8) && mag::ptr_like(p) && p > 0x7f0000000000ULL) { char tag[48]; snprintf(tag, sizeof tag, "*(fleet+0x%x)", off); scan(p, tag); } }
    mk_log("INJ destscan done (%d hits)", hits);
}
