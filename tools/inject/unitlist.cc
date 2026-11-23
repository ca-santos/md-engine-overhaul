// Lists the raid units the game offers (raid manager unit array mgr+0xc8): wing, missile variant, count, and whether the wing belongs to a ship that player_ships() found.
#include <set>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr; if (!mgr) { mk_log("INJ unitlist: no manager (open the raid window first)"); return; }
    std::vector<mag::Ship> ships; mag::player_ships(ships, true); std::set<uintptr_t> mine; for (auto &s : ships) for (auto &w : s.wings) mine.insert(w.wp);
    uint64_t uarr = 0; int un = 0; mag::rd(mgr + 0xc8, &uarr, 8); mag::rd(mgr + 0xd4, &un, 4); mk_log("INJ unitlist: %d eligible units, %zu wings on %zu launcher ships", un, mine.size(), ships.size());
    std::map<std::string, int> byname; int inmine = 0, k = 0;
    for (int i = 0; i < un && i < 5000 && mag::ptr_like(uarr); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(uarr + 16 * (uint64_t)i, u, 16) || (!u[2] && !u[3])) continue;
        uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + env->slide))(u + 2); if (wp > 0x10) wp -= 0x10; if (!mag::ptr_like(wp)) continue;
        int cnt = 0; mag::rd(wp + 0x74, &cnt, 4); uint64_t arr = 0, equip = 0; int ec = 0; mag::rd(wp + 0x1c8 + 0x20, &arr, 8); mag::rd(wp + 0x1c8 + 0x2c, &ec, 4); if (mag::ptr_like(arr)) mag::rd(arr, &equip, 8);
        std::string nm = mag::ptr_like(equip) ? mag::variant_name(equip) : "?"; bool m = mine.count(wp) > 0; if (m) inmine++; byname[nm + (m ? " [ship]" : " [other]")] += cnt; if (k < 6) for (int e = 0; e < ec && e < 10 && mag::ptr_like(arr); e++) { uint64_t ep = 0; int64_t am = 0; mag::rd(arr + 16 * (uint64_t)e, &ep, 8); mag::rd(arr + 16 * (uint64_t)e + 8, &am, 8); mk_log("INJ unitlist:    entry %d: %s amount %.2f", e, mag::ptr_like(ep) ? mag::variant_name(ep).c_str() : "?", am / 1e5); }
        if (k++ < 12) mk_log("INJ unitlist: wp %p count %d equip %s ec %d %s", (void *)wp, cnt, nm.c_str(), ec, m ? "ON a launcher ship" : "not on a launcher ship"); }
    for (auto &kv : byname) mk_log("INJ unitlist: %s = %d missiles", kv.first.c_str(), kv.second); mk_log("INJ unitlist: %d of the offered units are wings of launcher ships", inmine);
}
