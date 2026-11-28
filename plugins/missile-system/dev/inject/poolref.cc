// Read-only (Phase 0): resolve the _AirBase reference of every CAirWingPool of the country (pool+0x14 = {u32,u32}, FUN_10280ef30; CAirWingPool::vfn5 reads it that way) and print the base found:
// kind (+0x7c), state/province pointer (+0x68), whether it is in the container list, ship (+0x6f8 owner check), plus the pool's wings (eligible of the open raid).
#include <set>
#include <map>
#include "mk_magazine.h"
#include "mk_strike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; int pc = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return;
    uint64_t barr = 0, parr = 0; int bn = 0, pn = 0; mag::rd((uintptr_t)cont + 0x28, &barr, 8); mag::rd((uintptr_t)cont + 0x34, &bn, 4); mag::rd((uintptr_t)cont + 0x58, &parr, 8); mag::rd((uintptr_t)cont + 0x64, &pn, 4);
    std::set<uint64_t> bases; for (int i = 0; i < bn && i < 20000; i++) { uint64_t b = 0; if (mag::rd(barr + 8 * (uint64_t)i, &b, 8) && mag::ptr_like(b)) bases.insert(b); }
    std::set<uintptr_t> elig; if (mgr) { uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4); for (int i = 0; i < un && mag::ptr_like(ua); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16)) continue; uintptr_t w = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (w > 0x10) elig.insert(w - 0x10); } }
    std::map<uint64_t, std::pair<int, int>> perbase; int unresolved = 0, inlist = 0, notlist = 0, shown = 0; std::map<int, int> kinds;
    for (int i = 0; i < pn && i < 20000; i++) { uint64_t p = 0, wd = 0; int wn = 0; if (!mag::rd(parr + 8 * (uint64_t)i, &p, 8) || !mag::ptr_like(p)) continue; mag::rd(p + 0x28, &wd, 8); mag::rd(p + 0x34, &wn, 4); uint32_t key[2] = {0, 0}; mag::rd(p + 0x14, key, 8);
        uintptr_t o = (key[0] || key[1]) ? (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(key) : 0; if (!mag::ptr_like(o)) { unresolved++; continue; }
        int e = 0; for (int k = 0; k < wn && k < 5000 && mag::ptr_like(wd); k++) { uint64_t w = 0; if (mag::rd(wd + 8 * (uint64_t)k, &w, 8) && elig.count(w)) e++; }
        for (int adj = 0; adj < 2; adj++) { uintptr_t b = adj ? o - 0x10 : o; int kind = -1; uint64_t st = 0; mag::rd(b + 0x7c, &kind, 4); mag::rd(b + 0x68, &st, 8);
            if (adj == 0 && shown < 12) { shown++; mk_log("INJ PR pool %p key %u/%u -> obj %p: kind@7c(obj) %d, +68 %llx, inlist(obj) %d inlist(obj-10) %d wings %d eligible %d", (void *)p, key[0], key[1], (void *)o, kind, (unsigned long long)st, (int)bases.count(o), (int)bases.count(o - 0x10), wn, e); } }
        auto &pb = perbase[o]; pb.first += wn; pb.second += e; if (bases.count(o) || bases.count(o - 0x10)) inlist++; else notlist++; int kk = -1; mag::rd(o + 0x7c, &kk, 4); kinds[kk]++; }
    mk_log("INJ PR pools %d: unresolved %d, in container list %d, not in list %d; distinct bases %zu", pn, unresolved, inlist, notlist, perbase.size());
    for (auto &kv : kinds) mk_log("INJ PR kind@7c(obj) = %d : %d pools", kv.first, kv.second);
    for (auto &kv : perbase) if (kv.second.second) mk_log("INJ PR base-obj %p: wings %d eligible %d", (void *)kv.first, kv.second.first, kv.second.second);
}
