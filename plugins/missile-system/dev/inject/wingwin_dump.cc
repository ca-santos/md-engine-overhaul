// Read-only. Questions of docs/missile-wing-window-research.md section 5 (1, 2): for every missile variant in the stockpile print the fields that decide whether the engine window
// "Create new Air Wing" (air_wing_reorganization) keeps it in the left list, and for every player launcher ship print the base fields the window reads.
//   variant  +0x3f8 mask, +0x3e0 type T, +0x410 manpower per unit (Ok button needs a sum > 0)
//   type T   +0x118 own category index, +0x420 byte (gate 3), +0x558/+0x560 flags (mask 0x1f0037fc00 display gate, 0x10036fc00 carrier gate), +0x4f8 archetype A
//   arch A   +0x118 interface_overview_category_index (must be >= 0, else the entry is skipped), +0x558 flags
//   base     +0x7c kind, +0x88 type mask (second argument of the stockpile copy FUN_1011e2410), +0x68 province (0 = ship base), ship +0x7b1/+0x7b2 cached "has hangar module" (FUN_1009de460)
#include "mk_magazine.h"
#include "nf_inject.h"
static uint64_t rq(uintptr_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
extern "C" void nf_inject_main(const NfEnv *env) {
    int pc = mk::player_country(); typedef void *(*cf)(const int *); void *cp = ((cf)(uintptr_t)(0x101277ac0 + env->slide))(&pc); if (!cp) { mk_log("INJ WW no country"); return; }
    uint64_t E = rq((uintptr_t)cp + 0xd10); uint64_t sa = rq(E + 0x200 + 0x20); int sn = 0; mag::rd(E + 0x200 + 0x2c, &sn, 4);
    mk_log("INJ WW stock entries %d", sn); int shown = 0;
    for (int e = 0; e < sn && e < 6000; e++) {
        uint64_t ent[2]; if (!mag::rd(sa + 16 * (uint64_t)e, ent, 16) || !mag::ptr_like(ent[0])) continue; uint64_t v = ent[0];
        uint64_t m = rq(v + 0x3f8); if (!(m & 0x1c00010000ULL)) continue;
        uint64_t T = rq(v + 0x3e0); uint64_t A = mag::ptr_like(T) ? rq(T + 0x4f8) : 0; int man = 0; mag::rd(v + 0x410, &man, 4);
        int tidx = -9, aidx = -9; uint8_t b420 = 0xff; mag::rd(T + 0x118, &tidx, 4); mag::rd(A + 0x118, &aidx, 4); mag::rd(T + 0x420, &b420, 1);
        mk_log("INJ WW %-34s amt %.1f m=%llx T=%llx A=%llx manpower/unit=%d Tidx=%d Aidx=%d T420=%u T558=%llx T560=%llx A558=%llx", mag::variant_name(v).c_str(), (int64_t)ent[1] / 1e5, (unsigned long long)m,
               (unsigned long long)T, (unsigned long long)A, man, tidx, aidx, b420, (unsigned long long)rq(T + 0x558), (unsigned long long)rq(T + 0x560), (unsigned long long)rq(A + 0x558));
        shown++;
    }
    mk_log("INJ WW missile stock variants %d", shown);
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); int n = 0;
    for (auto &s : ships) { if (n++ > 40) break; int kind = -1; uint64_t mask = rq(s.base + 0x88); uint64_t prov = rq(s.base + 0x68); uint8_t c1 = 0, c2 = 0; mag::rd(s.ship + 0x7b1, &c1, 1); mag::rd(s.ship + 0x7b2, &c2, 1); mag::rd(s.base + 0x7c, &kind, 4);
        mk_log("INJ WW ship %-28s base %llx kind %d mask88=%llx prov68=%llx hangarflag7b1=%u cached7b2=%u wings=%zu", s.name.c_str(), (unsigned long long)s.base, kind, (unsigned long long)mask, (unsigned long long)prov, c1, c2, s.wings.size()); }
    mk_log("INJ WW done");
}
