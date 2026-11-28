// Read-only: eligible wings of the open raid (mgr+0xc8) distributed over the air bases of the player (same scan as plane_bases in mk_raidui.h).
#include <set>
#include <map>
#include "mk_magazine.h"
#include "mk_strike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) return; std::set<uintptr_t> elig; uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4);
    for (int i = 0; i < un && i < 20000 && mag::ptr_like(ua); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16) || (!u[2] && !u[3])) continue; uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (wp > 0x10) wp -= 0x10; elig.insert(wp); }
    int pc = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4);
    std::set<uintptr_t> found; for (int i = 0; i < n; i++) { uint64_t b = 0, land = 0; mag::rd(arr + 8 * (uint64_t)i, &b, 8); if (!mag::ptr_like(b)) continue; mag::rd(b + 0x68, &land, 8); std::vector<mag::Wing> w; mag::base_wings(b, w, true); int e = 0, tot = 0; for (auto &x : w) { tot++; if (elig.count(x.wp)) { e++; found.insert(x.wp); } } if (e) mk_log("INJ PB base %p land %d wings %d eligible %d", (void *)b, land != 0, tot, e); }
    mk_log("INJ PB eligible %zu, found in bases %zu (bases %d)", elig.size(), found.size(), n);
}
