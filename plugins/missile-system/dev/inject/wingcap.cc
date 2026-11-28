// Read-only. The header of a launcher base (FUN_101bffa80) shows free = base+0x78 - D*nWings + sum(FUN_10004dc20(wing)), D = DAT_103728588 (ship) / DAT_10371efd8 (land).
// Prints D, E, and per player ship: capacity, wings, per-wing capacity and the computed free value, plus the variant of each wing.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    int D = 0, E = 0; mag::rd((uintptr_t)(0x103728588 + env->slide), &D, 4); mag::rd((uintptr_t)(0x10371efd8 + env->slide), &E, 4);
    int S = 0; mag::rd((uintptr_t)(0x103728578 + env->slide), &S, 4); mk_log("INJ WC D(ship)=%d E(land)=%d slots(ship)=%d", D, E, S);
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); int n = 0; typedef int (*cap_t)(uintptr_t);
    for (auto &s : ships) { if (n++ > 40) break; int cap = 0; mag::rd(s.base + 0x78, &cap, 4);
        std::vector<mag::Wing> all; mag::base_wings(s.base, all, true); uintptr_t last = 0; int nw = 0, sum = 0; std::string d;
        for (auto &w : all) { if (w.wp == last) continue; last = w.wp; int c = ((cap_t)(uintptr_t)(0x10004dc20 + env->slide))(w.wp); int c74 = 0; mag::rd(w.wp + 0x74, &c74, 4); nw++; sum += c; char b[120]; snprintf(b, sizeof b, " [%s cnt%d wcap%d]", mag::variant_name(w.equip).c_str(), c74, c); d += b; }
        mk_log("INJ WC ship %-24s cap78=%d wings=%d sumwcap=%d free=%d |%s", s.name.c_str(), cap, nw, sum, cap - D * nw + sum, d.c_str()); }
    mk_log("INJ WC done");
}
