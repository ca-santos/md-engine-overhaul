// Read-only (Phase 0 of docs/missile-air-launch-plan.md): how does a CAirWingPool of the country's flat pool list (container+0x58, count +0x64) reach its base?
// 1) size of the flat list and the wings in it; 2) for pools holding eligible wings of the open raid: every qword of the pool (0x100 bytes) that equals a base of the container list (+0x28) or points to an object whose +0x7c is 0/1/2 (base kind);
// 3) every qword of every base (0x400 bytes) that equals a pool of the flat list.  Needs the raid window open (eligible units).
#include <set>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; int pc = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return;
    uint64_t barr = 0, parr = 0; int bn = 0, pn = 0; mag::rd((uintptr_t)cont + 0x28, &barr, 8); mag::rd((uintptr_t)cont + 0x34, &bn, 4); mag::rd((uintptr_t)cont + 0x58, &parr, 8); mag::rd((uintptr_t)cont + 0x64, &pn, 4);
    mk_log("INJ PB bases(+0x28) %d, flat pools(+0x58) %d", bn, pn);
    std::set<uint64_t> bases; for (int i = 0; i < bn && i < 20000; i++) { uint64_t b = 0; if (mag::rd(barr + 8 * (uint64_t)i, &b, 8) && mag::ptr_like(b)) bases.insert(b); }
    std::set<uintptr_t> elig; if (mgr) { uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4); for (int i = 0; i < un && mag::ptr_like(ua); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16)) continue; uintptr_t w = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (w > 0x10) elig.insert(w - 0x10); } }
    std::set<uint64_t> pools; long totw = 0, eligw = 0; int withelig = 0, shown = 0;
    for (int i = 0; i < pn && i < 20000; i++) { uint64_t p = 0, wd = 0; int wn = 0; if (!mag::rd(parr + 8 * (uint64_t)i, &p, 8) || !mag::ptr_like(p)) continue; pools.insert(p); mag::rd(p + 0x28, &wd, 8); mag::rd(p + 0x34, &wn, 4); if (wn < 1 || wn > 5000 || !mag::ptr_like(wd)) continue; totw += wn; int e = 0;
        for (int k = 0; k < wn; k++) { uint64_t w = 0; if (mag::rd(wd + 8 * (uint64_t)k, &w, 8) && elig.count(w)) e++; } eligw += e; if (!e) continue; withelig++;
        if (shown < 6) { shown++; uint64_t q[32]; mag::rd(p, q, 256); std::string s; for (int j = 0; j < 32; j++) { if (!q[j]) continue; char t[80]; bool isb = bases.count(q[j]) > 0; uint32_t k7 = 99; if (mag::ptr_like(q[j])) mag::rd(q[j] + 0x7c, &k7, 4); snprintf(t, sizeof t, " +%x:%llx%s%s", j * 8, (unsigned long long)q[j], isb ? "[BASE]" : "", (!isb && k7 <= 2) ? "[kind?]" : ""); s += t; }
            mk_log("INJ PB pool %p wings %d eligible %d:%s", (void *)p, wn, e, s.c_str()); } }
    mk_log("INJ PB flat pools hold %ld wings, %ld eligible, %d pools with eligible", totw, eligw, withelig);
    int hits = 0; for (uint64_t b : bases) { uint64_t q[128]; if (!mag::rd(b, q, 1024)) continue; for (int j = 0; j < 128; j++) if (pools.count(q[j]) && hits < 10) { hits++; uint64_t kind = 0, land = 0; mag::rd(b + 0x7c, &kind, 4); mag::rd(b + 0x68, &land, 8); mk_log("INJ PB base %p (kind %llu land %llx) holds pool pointer %llx at +%x", (void *)b, (unsigned long long)(kind & 0xffffffff), (unsigned long long)land, (unsigned long long)q[j], j * 8); } }
    mk_log("INJ PB done: %d base->pool pointers found directly in the base object", hits);
}
