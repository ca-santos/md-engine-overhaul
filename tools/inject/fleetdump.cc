// Dumps the raw words of the fleet object of the first two launcher ships' fleets (offsets 0x330..0x500) to find "idle" / "moving" / "ordered to port" fields.
#include <set>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); std::set<uint64_t> seen; int n = 0;
    for (auto &s : ships) { uint64_t fl = 0; mag::rd(s.ship + 0x6f0, &fl, 8); if (!mag::ptr_like(fl) || !seen.insert(fl).second || n++ >= 3) continue;
        char line[1200]; for (int off = 0x4a0; off < 0x500; off += 0x30) { line[0] = 0; for (int k = 0; k < 6; k++) { uint64_t v = 0; mag::rd(fl + off + 8 * k, &v, 8); char t[24]; snprintf(t, sizeof t, " %llx", (unsigned long long)v); strcat(line, t); } mk_log("INJ fleet %p ('%s') +0x%x:%s", (void *)fl, s.name.c_str(), off, line); } }
}
