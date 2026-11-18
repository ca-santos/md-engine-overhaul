// Prints the naval mission fields of every launcher ship's fleet: +0x338 (mission pointer), +0x35c (type?), +0x360 (mission id).
#include <set>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); std::set<uint64_t> seen;
    for (auto &s : ships) { uint64_t fl = 0; mag::rd(s.ship + 0x6f0, &fl, 8); if (!mag::ptr_like(fl) || !seen.insert(fl).second) continue; uint64_t m = 0; int t = -9, id = -9, st = -9, ac = -9; mag::rd(fl + 0x338, &m, 8); mag::rd(fl + 0x35c, &t, 4); mag::rd(fl + 0x360, &id, 4); mag::rd(fl + 0x34c, &st, 4); mag::rd(fl + 0x4b0, &ac, 4);
        mk_log("INJ fleet %p ('%s'): ships %d, mission ptr %p, +0x35c=%d, mission id (+0x360)=%d, activity (+0x4b0)=%d", (void *)fl, s.name.c_str(), st, (void *)m, t, id, ac); }
}
