// Dumps the mission object (fleet+0x338) of each launcher fleet: first 0xa0 bytes as 32-bit words, to tell a patrol mission from "no mission".
#include <set>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); std::set<uint64_t> seen;
    for (auto &s : ships) { uint64_t fl = 0, m = 0; mag::rd(s.ship + 0x6f0, &fl, 8); if (!mag::ptr_like(fl) || !seen.insert(fl).second) continue; mag::rd(fl + 0x338, &m, 8); if (!mag::ptr_like(m)) continue;
        uint64_t vt = 0; mag::rd(m, &vt, 8); char line[700] = ""; for (int k = 2; k < 20; k++) { uint32_t v = 0; mag::rd(m + 4 * k, &v, 4); char t[16]; snprintf(t, sizeof t, " %x", v); strcat(line, t); }
        mk_log("INJ mission of '%s' fleet %p: obj %p vtable %p words:%s", s.name.c_str(), (void *)fl, (void *)m, (void *)(vt - env->slide), line); }
}
