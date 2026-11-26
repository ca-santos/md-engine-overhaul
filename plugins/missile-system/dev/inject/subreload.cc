// Per launcher ship: in port, wings (count, real capacity from FUN_10004dc20, equipment entries), stockpile of each equipment, ship flags. Read-only.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    typedef int (*capf)(uintptr_t); capf cf = (capf)(uintptr_t)(0x10004dc20 + env->slide);
    int slotcap = 4; mag::rd(0x103728588ULL + env->slide, &slotcap, 4);
    std::vector<mag::Ship> ships; mag::player_ships(ships, true);
    for (auto &s : ships) {
        uint64_t fl = 0, prov = 0; int owner = -9; mag::rd(s.ship + 0x6f0, &fl, 8); if (mag::ptr_like(fl)) mag::rd(fl + 0x1f0, &prov, 8); if (mag::ptr_like(prov)) mag::rd(prov + 0x188, &owner, 4);
        uint8_t f0 = 0, f4 = 0; mag::rd(s.ship + 0x5f0, &f0, 1); mag::rd(s.ship + 0x5f4, &f4, 1); int64_t str = 0; mag::rd(s.ship + 0x6c0, &str, 8);
        uint64_t airb = 0; mag::rd(s.ship + 0x6f8, &airb, 8);
        mk_log("INJ SUB '%s' owner %d sub %d launcher %d nwings %d total %ld slotcap %d airbase %p base %p strength %.2f", s.name.c_str(), owner, (f0 & 0x80) != 0, (f4 & 0x20) != 0, s.nwings, s.total, slotcap, (void *)airb, (void *)s.base, str / 1e5);
        for (auto &w : s.wings) {
            int cnt = -1; mag::rd(w.wp + 0x74, &cnt, 4); int cap = cf(w.wp);
            mk_log("INJ SUB   wing %p wcount %d cap(real) %d equip %s count %d", (void *)w.wp, cnt, cap, mag::variant_name(w.equip).c_str(), w.count);
            uint64_t ea = 0; int ec = 0; mag::rd(w.wp + 0x1c8 + 0x20, &ea, 8); mag::rd(w.wp + 0x1c8 + 0x2c, &ec, 4);
            for (int e = 0; e < ec && e < 12 && mag::ptr_like(ea); e++) { uint64_t ep = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &ep, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (mag::ptr_like(ep)) mk_log("INJ SUB     entry %d %s amount %.2f", e, mag::variant_name(ep).c_str(), am / 1e5); }
        }
    }
    std::vector<mag::VariantStock> st; 
    mk_log("INJ SUB done, game hour %d", mk::hours());
}
