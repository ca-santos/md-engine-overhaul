// Read-only: land launchers found by the plugin code for the player (and why a land base with missiles may be missed).
#include <set>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
#include "mk_strike.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int pc = mk::player_country(); std::vector<mag::Ship> out; strike::land_launchers_of(pc, out); mk_log("INJ landlaunch: %zu land launchers for tag %d", out.size(), pc);
    for (auto &s : out) { std::string v; for (auto &w : s.wings) v += mag::variant_name(w.equip) + " x" + std::to_string(w.count) + "; "; mk_log("INJ landlaunch:   '%s' base %p: %s", s.name.c_str(), (void *)s.base, v.c_str()); }
    // every base of the container with wings holding missile equipment, whatever +0x68 says
    void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4); int land = 0, anyw = 0;
    for (int i = 0; i < n; i++) { uint64_t base = 0, l68 = 0; mag::rd(arr + 8 * (uint64_t)i, &base, 8); mag::rd(base + 0x68, &l68, 8); if (l68) land++; std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, false); for (auto &x : w) if (l68 && x.equip) { anyw++; mk_log("INJ landlaunch: land base %p wing %p %s x%d key %s", (void *)base, (void *)x.wp, mag::variant_name(x.equip).c_str(), x.count, strike::vkey(x.equip).c_str()); } }
    mk_log("INJ landlaunch: container bases %d, with +0x68 %d, wing records on them %d", n, land, anyw);
    // the same through the pools of the container (all wings of the country)
    uint64_t pools = 0; int np = 0; mag::rd((uintptr_t)cont + 0x58, &pools, 8); mag::rd((uintptr_t)cont + 0x64, &np, 4); int found = 0;
    for (int i = 0; i < np && i < 5000; i++) { uint64_t pool = 0; mag::rd(pools + 8 * (uint64_t)i, &pool, 8); uint64_t wd = 0; int wn = 0; mag::rd(pool + 0x28, &wd, 8); mag::rd(pool + 0x34, &wn, 4); if (!mag::ptr_like(wd) || wn < 1 || wn > 5000) continue;
        for (int k = 0; k < wn; k++) { uint64_t wp = 0; int cnt = 0; mag::rd(wd + 8 * (uint64_t)k, &wp, 8); if (!mag::ptr_like(wp) || !mag::rd(wp + 0x74, &cnt, 4) || cnt <= 0) continue; uint64_t ea = 0; int ec = 0; mag::rd(wp + 0x1c8 + 0x20, &ea, 8); mag::rd(wp + 0x1c8 + 0x2c, &ec, 4);
            for (int e = 0; e < ec && e < 8 && mag::ptr_like(ea); e++) { uint64_t ep = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &ep, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (mag::ptr_like(ep) && am > 0 && strike::is_missile(ep) && found < 12) { found++; mk_log("INJ landlaunch: pool wing %p %s x%lld", (void *)wp, mag::variant_name(ep).c_str(), (long long)(am / 100000)); } } } }
}
