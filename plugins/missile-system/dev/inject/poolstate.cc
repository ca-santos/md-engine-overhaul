// Read-only (Phase 0): test pool+0x18 as the location id of a CAirWingPool. For every pool of the country's flat list (container+0x58): +0x18 value, whether it equals the state id (state+0x40) of a land base of the container list (+0x28, base+0x68 = state),
// the wings it holds and whether they are eligible units of the open raid; also the distinct +0x20 pointers. Needs the raid window open for the eligible flag.
#include <set>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; int pc = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return;
    uint64_t barr = 0, parr = 0; int bn = 0, pn = 0; mag::rd((uintptr_t)cont + 0x28, &barr, 8); mag::rd((uintptr_t)cont + 0x34, &bn, 4); mag::rd((uintptr_t)cont + 0x58, &parr, 8); mag::rd((uintptr_t)cont + 0x64, &pn, 4);
    std::map<int, std::vector<uint64_t>> by_state; int landb = 0, shipb = 0;
    for (int i = 0; i < bn && i < 20000; i++) { uint64_t b = 0, st = 0; int id = 0; if (!mag::rd(barr + 8 * (uint64_t)i, &b, 8) || !mag::ptr_like(b)) continue; mag::rd(b + 0x68, &st, 8); if (st && mag::ptr_like(st) && mag::rd(st + 0x40, &id, 4)) { by_state[id].push_back(b); landb++; } else shipb++; }
    mk_log("INJ PS bases: %d land (%zu states), %d without state; flat pools %d", landb, by_state.size(), shipb, pn);
    std::set<uintptr_t> elig; if (mgr) { uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4); for (int i = 0; i < un && mag::ptr_like(ua); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16)) continue; uintptr_t w = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (w > 0x10) elig.insert(w - 0x10); } }
    std::map<uint64_t, int> p20; int match = 0, nomatch = 0, shown = 0; long wm = 0, wn_ = 0, em = 0, en = 0;
    for (int i = 0; i < pn && i < 20000; i++) { uint64_t p = 0, wd = 0, p20v = 0; int wn = 0; uint32_t id18 = 0, id1c = 0; if (!mag::rd(parr + 8 * (uint64_t)i, &p, 8) || !mag::ptr_like(p)) continue; mag::rd(p + 0x18, &id18, 4); mag::rd(p + 0x1c, &id1c, 4); mag::rd(p + 0x20, &p20v, 8); mag::rd(p + 0x28, &wd, 8); mag::rd(p + 0x34, &wn, 4); p20[p20v]++;
        int e = 0; for (int k = 0; k < wn && k < 5000 && mag::ptr_like(wd); k++) { uint64_t w = 0; if (mag::rd(wd + 8 * (uint64_t)k, &w, 8) && elig.count(w)) e++; }
        bool m = by_state.count((int)id18) > 0; if (m) { match++; wm += wn; em += e; } else { nomatch++; wn_ += wn; en += e; }
        if (shown < 14 && (!m || e)) { shown++; mk_log("INJ PS pool %p +18 %u +1c %u +20 %llx wings %d eligible %d %s", (void *)p, id18, id1c, (unsigned long long)p20v, wn, e, m ? "STATE-MATCH" : "no state"); } }
    mk_log("INJ PS pools matching a land base state: %d (wings %ld, eligible %ld); not matching: %d (wings %ld, eligible %ld); distinct +0x20: %zu", match, wm, em, nomatch, wn_, en, p20.size());
}
